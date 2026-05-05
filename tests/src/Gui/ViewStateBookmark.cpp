// SPDX-License-Identifier: LGPL-2.1-or-later

#include <gtest/gtest.h>

#include <memory>
#include <string>

#include <Base/Writer.h>
#include <Base/Reader.h>
#include <Base/Tools.h>
#include <App/Application.h>
#include <App/Document.h>

#include <Gui/ViewStateBookmark.h>
#include <Gui/ViewStateBookmarkManager.h>

#include "src/App/InitApplication.h"


class ViewStateBookmarkTest: public ::testing::Test
{
protected:
    static void SetUpTestSuite()
    {
        tests::initApplication();
    }
};

TEST_F(ViewStateBookmarkTest, testDefaultConstructor)
{
    Gui::ViewStateBookmark bookmark;
    EXPECT_TRUE(bookmark.getName().empty());
    EXPECT_TRUE(bookmark.getDescription().empty());
    EXPECT_TRUE(bookmark.getCameraSettings().empty());
    EXPECT_TRUE(bookmark.getWorkbenchName().empty());
    EXPECT_EQ(bookmark.getVisibilityStates().size(), 0);
    EXPECT_EQ(bookmark.getSelectedObjects().size(), 0);
    EXPECT_FALSE(bookmark.isValid());
}

TEST_F(ViewStateBookmarkTest, testNamedConstructor)
{
    const std::string name = "Test Bookmark";
    Gui::ViewStateBookmark bookmark(name);
    EXPECT_EQ(bookmark.getName(), name);
    EXPECT_TRUE(bookmark.isValid());
}

TEST_F(ViewStateBookmarkTest, testSetName)
{
    Gui::ViewStateBookmark bookmark;
    const std::string name = "New Name";
    bookmark.setName(name);
    EXPECT_EQ(bookmark.getName(), name);
    EXPECT_TRUE(bookmark.isValid());
}

TEST_F(ViewStateBookmarkTest, testSetDescription)
{
    Gui::ViewStateBookmark bookmark("Test");
    const std::string desc = "This is a description";
    bookmark.setDescription(desc);
    EXPECT_EQ(bookmark.getDescription(), desc);
}

TEST_F(ViewStateBookmarkTest, testSetCameraSettings)
{
    Gui::ViewStateBookmark bookmark("Test");
    const std::string settings = "#Inventor V2.1 ascii\n\nPerspectiveCamera { position 0 0 10 }";
    bookmark.setCameraSettings(settings);
    EXPECT_EQ(bookmark.getCameraSettings(), settings);
}

TEST_F(ViewStateBookmarkTest, testSetWorkbenchName)
{
    Gui::ViewStateBookmark bookmark("Test");
    const std::string wb = "PartDesignWorkbench";
    bookmark.setWorkbenchName(wb);
    EXPECT_EQ(bookmark.getWorkbenchName(), wb);
}

TEST_F(ViewStateBookmarkTest, testSetVisibilityStates)
{
    Gui::ViewStateBookmark bookmark("Test");
    std::vector<Gui::ObjectVisibilityState> states;
    states.emplace_back("Cube", true);
    states.emplace_back("Cylinder", false);
    bookmark.setVisibilityStates(states);
    
    const auto& result = bookmark.getVisibilityStates();
    ASSERT_EQ(result.size(), 2);
    EXPECT_EQ(result[0].objectName, "Cube");
    EXPECT_TRUE(result[0].isVisible);
    EXPECT_EQ(result[1].objectName, "Cylinder");
    EXPECT_FALSE(result[1].isVisible);
}

TEST_F(ViewStateBookmarkTest, testSetSelectedObjects)
{
    Gui::ViewStateBookmark bookmark("Test");
    std::vector<Gui::SelectedObjectState> objects;
    objects.emplace_back("Cube", "Face1", 1.0f, 2.0f, 3.0f);
    objects.emplace_back("Cylinder", "", 0.0f, 0.0f, 0.0f);
    bookmark.setSelectedObjects(objects);
    
    const auto& result = bookmark.getSelectedObjects();
    ASSERT_EQ(result.size(), 2);
    EXPECT_EQ(result[0].objectName, "Cube");
    EXPECT_EQ(result[0].subName, "Face1");
    EXPECT_FLOAT_EQ(result[0].x, 1.0f);
    EXPECT_FLOAT_EQ(result[0].y, 2.0f);
    EXPECT_FLOAT_EQ(result[0].z, 3.0f);
    EXPECT_EQ(result[1].objectName, "Cylinder");
    EXPECT_TRUE(result[1].subName.empty());
}

TEST_F(ViewStateBookmarkTest, testTimestamp)
{
    Gui::ViewStateBookmark bookmark("Test");
    long long ts = 1234567890LL;
    bookmark.setTimestamp(ts);
    EXPECT_EQ(bookmark.getTimestamp(), ts);
}


class ViewStateBookmarkManagerTest: public ::testing::Test
{
protected:
    static void SetUpTestSuite()
    {
        tests::initApplication();
    }
    
    void SetUp() override
    {
        manager = &Gui::ViewStateBookmarkManager::instance();
        docName = "TestDocument";
        manager->clearBookmarks(docName);
    }
    
    void TearDown() override
    {
        manager->clearBookmarks(docName);
    }
    
    Gui::ViewStateBookmarkManager* manager;
    std::string docName;
};

TEST_F(ViewStateBookmarkManagerTest, testSingletonInstance)
{
    Gui::ViewStateBookmarkManager& inst1 = Gui::ViewStateBookmarkManager::instance();
    Gui::ViewStateBookmarkManager& inst2 = Gui::ViewStateBookmarkManager::instance();
    EXPECT_EQ(&inst1, &inst2);
}

TEST_F(ViewStateBookmarkManagerTest, testAddBookmark)
{
    auto bookmark = std::make_unique<Gui::ViewStateBookmark>("TestBookmark");
    EXPECT_TRUE(manager->addBookmark(docName, std::move(bookmark)));
    
    EXPECT_EQ(manager->getBookmarkCount(docName), 1);
    EXPECT_TRUE(manager->hasBookmarks(docName));
    
    Gui::ViewStateBookmark* retrieved = manager->getBookmark(docName, "TestBookmark");
    ASSERT_NE(retrieved, nullptr);
    EXPECT_EQ(retrieved->getName(), "TestBookmark");
}

TEST_F(ViewStateBookmarkManagerTest, testAddDuplicateBookmark)
{
    auto bookmark1 = std::make_unique<Gui::ViewStateBookmark>("Duplicate");
    auto bookmark2 = std::make_unique<Gui::ViewStateBookmark>("Duplicate");
    
    EXPECT_TRUE(manager->addBookmark(docName, std::move(bookmark1)));
    EXPECT_FALSE(manager->addBookmark(docName, std::move(bookmark2)));
    EXPECT_EQ(manager->getBookmarkCount(docName), 1);
}

TEST_F(ViewStateBookmarkManagerTest, testAddInvalidBookmark)
{
    auto bookmark = std::make_unique<Gui::ViewStateBookmark>();
    EXPECT_FALSE(manager->addBookmark(docName, std::move(bookmark)));
    EXPECT_EQ(manager->getBookmarkCount(docName), 0);
}

TEST_F(ViewStateBookmarkManagerTest, testRemoveBookmark)
{
    auto bookmark = std::make_unique<Gui::ViewStateBookmark>("ToRemove");
    manager->addBookmark(docName, std::move(bookmark));
    ASSERT_EQ(manager->getBookmarkCount(docName), 1);
    
    EXPECT_TRUE(manager->removeBookmark(docName, "ToRemove"));
    EXPECT_EQ(manager->getBookmarkCount(docName), 0);
    EXPECT_FALSE(manager->hasBookmarks(docName));
}

TEST_F(ViewStateBookmarkManagerTest, testRemoveNonExistentBookmark)
{
    EXPECT_FALSE(manager->removeBookmark(docName, "NonExistent"));
}

TEST_F(ViewStateBookmarkManagerTest, testRenameBookmark)
{
    auto bookmark = std::make_unique<Gui::ViewStateBookmark>("OldName");
    manager->addBookmark(docName, std::move(bookmark));
    
    EXPECT_TRUE(manager->renameBookmark(docName, "OldName", "NewName"));
    
    EXPECT_EQ(manager->getBookmark(docName, "OldName"), nullptr);
    Gui::ViewStateBookmark* renamed = manager->getBookmark(docName, "NewName");
    ASSERT_NE(renamed, nullptr);
    EXPECT_EQ(renamed->getName(), "NewName");
}

TEST_F(ViewStateBookmarkManagerTest, testRenameToSameName)
{
    auto bookmark = std::make_unique<Gui::ViewStateBookmark>("SameName");
    manager->addBookmark(docName, std::move(bookmark));
    
    EXPECT_FALSE(manager->renameBookmark(docName, "SameName", "SameName"));
}

TEST_F(ViewStateBookmarkManagerTest, testRenameNonExistentBookmark)
{
    EXPECT_FALSE(manager->renameBookmark(docName, "NonExistent", "NewName"));
}

TEST_F(ViewStateBookmarkManagerTest, testRenameToExistingName)
{
    auto bookmark1 = std::make_unique<Gui::ViewStateBookmark>("Bookmark1");
    auto bookmark2 = std::make_unique<Gui::ViewStateBookmark>("Bookmark2");
    manager->addBookmark(docName, std::move(bookmark1));
    manager->addBookmark(docName, std::move(bookmark2));
    
    EXPECT_FALSE(manager->renameBookmark(docName, "Bookmark1", "Bookmark2"));
}

TEST_F(ViewStateBookmarkManagerTest, testClearBookmarks)
{
    manager->addBookmark(docName, std::make_unique<Gui::ViewStateBookmark>("B1"));
    manager->addBookmark(docName, std::make_unique<Gui::ViewStateBookmark>("B2"));
    ASSERT_EQ(manager->getBookmarkCount(docName), 2);
    
    manager->clearBookmarks(docName);
    EXPECT_EQ(manager->getBookmarkCount(docName), 0);
    EXPECT_FALSE(manager->hasBookmarks(docName));
}

TEST_F(ViewStateBookmarkManagerTest, testGetBookmarks)
{
    manager->addBookmark(docName, std::make_unique<Gui::ViewStateBookmark>("B1"));
    manager->addBookmark(docName, std::make_unique<Gui::ViewStateBookmark>("B2"));
    
    std::vector<Gui::ViewStateBookmark*> bookmarks = manager->getBookmarks(docName);
    EXPECT_EQ(bookmarks.size(), 2);
}

TEST_F(ViewStateBookmarkManagerTest, testGetBookmarksEmpty)
{
    std::vector<Gui::ViewStateBookmark*> bookmarks = manager->getBookmarks(docName);
    EXPECT_TRUE(bookmarks.empty());
}

TEST_F(ViewStateBookmarkManagerTest, testGenerateUniqueName)
{
    std::string name1 = manager->generateUniqueName(docName, "Bookmark");
    EXPECT_EQ(name1, "Bookmark 1");
    
    manager->addBookmark(docName, std::make_unique<Gui::ViewStateBookmark>(name1));
    
    std::string name2 = manager->generateUniqueName(docName, "Bookmark");
    EXPECT_EQ(name2, "Bookmark 2");
}

TEST_F(ViewStateBookmarkManagerTest, testPreferenceSettings)
{
    bool originalSave = manager->getSaveBookmarksToDocument();
    bool originalWorkbench = manager->getRestoreWorkbenchOnRestore();
    bool originalSelection = manager->getRestoreSelectionOnRestore();
    
    manager->setSaveBookmarksToDocument(false);
    EXPECT_FALSE(manager->getSaveBookmarksToDocument());
    manager->setSaveBookmarksToDocument(true);
    EXPECT_TRUE(manager->getSaveBookmarksToDocument());
    
    manager->setRestoreWorkbenchOnRestore(false);
    EXPECT_FALSE(manager->getRestoreWorkbenchOnRestore());
    manager->setRestoreWorkbenchOnRestore(true);
    EXPECT_TRUE(manager->getRestoreWorkbenchOnRestore());
    
    manager->setRestoreSelectionOnRestore(false);
    EXPECT_FALSE(manager->getRestoreSelectionOnRestore());
    manager->setRestoreSelectionOnRestore(true);
    EXPECT_TRUE(manager->getRestoreSelectionOnRestore());
    
    manager->setSaveBookmarksToDocument(originalSave);
    manager->setRestoreWorkbenchOnRestore(originalWorkbench);
    manager->setRestoreSelectionOnRestore(originalSelection);
}
