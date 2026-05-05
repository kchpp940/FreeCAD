// SPDX-License-Identifier: LGPL-2.1-or-later

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include <App/Application.h>
#include <App/Document.h>
#include <App/DocumentObject.h>
#include <Gui/Application.h>
#include <Gui/Document.h>
#include <Gui/Selection.h>
#include <Gui/ViewProvider.h>

#include <src/App/InitApplication.h>


namespace
{

class ViewStateQuality: public ::testing::Test
{
protected:
    static void SetUpTestSuite()
    {
        tests::initApplication();
    }

    void SetUp() override
    {
        docName = "ViewStateQualityTest_" + std::to_string(testCount++);
        appDoc = App::GetApplication().newDocument(docName.c_str());
        ASSERT_TRUE(appDoc != nullptr);

        if (Gui::Application::Instance != nullptr) {
            guiDoc = Gui::Application::Instance->getDocument(appDoc);
        }
    }

    void TearDown() override
    {
        Gui::Selection().clearSelection(docName.c_str());
        if (appDoc != nullptr) {
            App::GetApplication().closeDocument(docName.c_str());
        }
    }

    bool hasGui() const
    {
        return Gui::Application::Instance != nullptr && guiDoc != nullptr;
    }

    static int testCount;
    std::string docName;
    App::Document* appDoc {nullptr};
    Gui::Document* guiDoc {nullptr};
};

int ViewStateQuality::testCount = 0;


TEST_F(ViewStateQuality, testAppLayerInitialization)
{
    EXPECT_TRUE(appDoc != nullptr);
    EXPECT_EQ(appDoc->getName(), docName);
}

TEST_F(ViewStateQuality, testSelectionSingletonAvailable)
{
    auto& selection = Gui::Selection();
    EXPECT_TRUE(selection.getSelection(docName.c_str()).empty());
}

TEST_F(ViewStateQuality, testSelectionAddRemoveClear)
{
    auto* obj = appDoc->addObject("App::FeaturePython", "SelTest");
    ASSERT_TRUE(obj != nullptr);

    auto& selection = Gui::Selection();

    EXPECT_TRUE(selection.getSelection(docName.c_str()).empty());

    selection.addSelection(docName.c_str(), "SelTest", "Vertex1");
    auto sels = selection.getSelection(docName.c_str());
    EXPECT_EQ(sels.size(), 1);
    EXPECT_EQ(sels[0].getObjectName(), "SelTest");

    selection.addSelection(docName.c_str(), "SelTest", "Edge1");
    sels = selection.getSelection(docName.c_str());
    EXPECT_EQ(sels.size(), 2);

    EXPECT_TRUE(selection.isSelected(docName.c_str(), "SelTest", "Vertex1"));
    EXPECT_TRUE(selection.isSelected(docName.c_str(), "SelTest", "Edge1"));

    selection.rmvSelection(docName.c_str(), "SelTest", "Vertex1");
    sels = selection.getSelection(docName.c_str());
    EXPECT_EQ(sels.size(), 1);
    EXPECT_FALSE(selection.isSelected(docName.c_str(), "SelTest", "Vertex1"));
    EXPECT_TRUE(selection.isSelected(docName.c_str(), "SelTest", "Edge1"));

    selection.clearSelection(docName.c_str());
    EXPECT_TRUE(selection.getSelection(docName.c_str()).empty());
}

TEST_F(ViewStateQuality, testSelectionSubElementHandling)
{
    auto* obj = appDoc->addObject("App::FeaturePython", "SubElemTest");
    ASSERT_TRUE(obj != nullptr);

    auto& selection = Gui::Selection();
    selection.clearSelection(docName.c_str());

    const std::vector<std::string> subElements = {"Vertex1", "Vertex2", "Edge1", "Edge2", "Face1"};
    for (const auto& subElem : subElements) {
        selection.addSelection(docName.c_str(), "SubElemTest", subElem.c_str());
    }

    auto sels = selection.getSelection(docName.c_str());
    EXPECT_EQ(sels.size(), subElements.size());

    for (const auto& subElem : subElements) {
        EXPECT_TRUE(selection.isSelected(docName.c_str(), "SubElemTest", subElem.c_str()));
    }

    for (size_t i = 0; i < subElements.size(); ++i) {
        selection.rmvSelection(docName.c_str(), "SubElemTest", subElements[i].c_str());
        sels = selection.getSelection(docName.c_str());
        EXPECT_EQ(sels.size(), subElements.size() - i - 1);
    }

    EXPECT_TRUE(selection.getSelection(docName.c_str()).empty());
}

TEST_F(ViewStateQuality, testGuiLayerAvailability)
{
    if (!hasGui()) {
        GTEST_SKIP() << "GUI layer not available (Gui::Application::Instance is nullptr), "
                      << "skipping GUI-dependent tests. These tests require a running "
                      << "FreeCAD GUI environment or proper GUI initialization.";
    }

    EXPECT_TRUE(guiDoc != nullptr);
    EXPECT_EQ(guiDoc->getDocument(), appDoc);
}

TEST_F(ViewStateQuality, testDefaultGuiBehaviorConsistency)
{
    if (!hasGui()) {
        GTEST_SKIP() << "GUI layer not available, skipping GUI-dependent tests";
    }

    EXPECT_EQ(guiDoc->getUndoVector().size(), 0);
    EXPECT_EQ(guiDoc->getRedoVector().size(), 0);

    const char* cameraSettings = guiDoc->getCameraSettings();
    EXPECT_TRUE(cameraSettings != nullptr);
}

TEST_F(ViewStateQuality, testCameraSettingsPersistence)
{
    if (!hasGui()) {
        GTEST_SKIP() << "GUI layer not available, skipping GUI-dependent tests";
    }

    const char* initialSettings = guiDoc->getCameraSettings();
    ASSERT_TRUE(initialSettings != nullptr);
    std::string savedSettings = initialSettings;

    EXPECT_TRUE(guiDoc->saveCameraSettings(savedSettings.c_str()));

    const char* restoredSettings = guiDoc->getCameraSettings();
    EXPECT_TRUE(restoredSettings != nullptr);
    EXPECT_STREQ(restoredSettings, savedSettings.c_str());

    std::string testCamera = "PerspectiveCamera {\n"
                             "  viewportMapping ADJUST_CAMERA\n"
                             "  position 0 0 100\n"
                             "  orientation 0 0 1  0\n"
                             "  nearDistance 85.857864\n"
                             "  farDistance 114.14214\n"
                             "  focalDistance 100\n"
                             "  heightAngle 0.78539819\n"
                             "}\n";

    EXPECT_TRUE(guiDoc->saveCameraSettings(testCamera.c_str()));
    const char* newSettings = guiDoc->getCameraSettings();
    EXPECT_STREQ(newSettings, testCamera.c_str());

    EXPECT_TRUE(guiDoc->saveCameraSettings(savedSettings.c_str()));
    const char* revertedSettings = guiDoc->getCameraSettings();
    EXPECT_STREQ(revertedSettings, savedSettings.c_str());
}

TEST_F(ViewStateQuality, testViewProviderVisibility)
{
    if (!hasGui()) {
        GTEST_SKIP() << "GUI layer not available, skipping GUI-dependent tests";
    }

    auto* obj = appDoc->addObject("App::FeaturePython", "VisibilityTest");
    ASSERT_TRUE(obj != nullptr);

    auto* vp = guiDoc->getViewProvider(obj);
    ASSERT_TRUE(vp != nullptr);

    EXPECT_TRUE(vp->isShow());
    EXPECT_TRUE(vp->isVisible());

    vp->hide();
    EXPECT_FALSE(vp->isShow());
    EXPECT_FALSE(vp->isVisible());

    vp->show();
    EXPECT_TRUE(vp->isShow());
    EXPECT_TRUE(vp->isVisible());

    vp->setVisible(false);
    EXPECT_FALSE(vp->isVisible());

    vp->setVisible(true);
    EXPECT_TRUE(vp->isVisible());

    EXPECT_TRUE(guiDoc->isShow("VisibilityTest"));
    guiDoc->setHide("VisibilityTest");
    EXPECT_FALSE(guiDoc->isShow("VisibilityTest"));
    guiDoc->setShow("VisibilityTest");
    EXPECT_TRUE(guiDoc->isShow("VisibilityTest"));
}

TEST_F(ViewStateQuality, testSelectionDoesNotPolluteUndoStack)
{
    if (!hasGui()) {
        GTEST_SKIP() << "GUI layer not available, skipping GUI-dependent tests";
    }

    auto* obj = appDoc->addObject("App::FeaturePython", "UndoTest");
    ASSERT_TRUE(obj != nullptr);

    size_t initialUndoSize = guiDoc->getUndoVector().size();
    size_t initialRedoSize = guiDoc->getRedoVector().size();

    Gui::Selection().addSelection(docName.c_str(), "UndoTest", "Vertex1");
    Gui::Selection().addSelection(docName.c_str(), "UndoTest", "Edge1");
    Gui::Selection().addSelection(docName.c_str(), "UndoTest", "Face1");

    EXPECT_EQ(guiDoc->getUndoVector().size(), initialUndoSize);
    EXPECT_EQ(guiDoc->getRedoVector().size(), initialRedoSize);

    Gui::Selection().rmvSelection(docName.c_str(), "UndoTest", "Vertex1");
    EXPECT_EQ(guiDoc->getUndoVector().size(), initialUndoSize);
    EXPECT_EQ(guiDoc->getRedoVector().size(), initialRedoSize);

    Gui::Selection().clearSelection(docName.c_str());
    EXPECT_EQ(guiDoc->getUndoVector().size(), initialUndoSize);
    EXPECT_EQ(guiDoc->getRedoVector().size(), initialRedoSize);
}

TEST_F(ViewStateQuality, testVisibilityDoesNotPolluteUndoStack)
{
    if (!hasGui()) {
        GTEST_SKIP() << "GUI layer not available, skipping GUI-dependent tests";
    }

    auto* obj = appDoc->addObject("App::FeaturePython", "VisUndoTest");
    ASSERT_TRUE(obj != nullptr);

    auto* vp = guiDoc->getViewProvider(obj);
    ASSERT_TRUE(vp != nullptr);

    size_t initialUndoSize = guiDoc->getUndoVector().size();
    size_t initialRedoSize = guiDoc->getRedoVector().size();

    vp->hide();
    EXPECT_EQ(guiDoc->getUndoVector().size(), initialUndoSize);
    EXPECT_EQ(guiDoc->getRedoVector().size(), initialRedoSize);

    vp->show();
    EXPECT_EQ(guiDoc->getUndoVector().size(), initialUndoSize);
    EXPECT_EQ(guiDoc->getRedoVector().size(), initialRedoSize);

    guiDoc->setHide("VisUndoTest");
    EXPECT_EQ(guiDoc->getUndoVector().size(), initialUndoSize);
    EXPECT_EQ(guiDoc->getRedoVector().size(), initialRedoSize);

    guiDoc->setShow("VisUndoTest");
    EXPECT_EQ(guiDoc->getUndoVector().size(), initialUndoSize);
    EXPECT_EQ(guiDoc->getRedoVector().size(), initialRedoSize);
}

TEST_F(ViewStateQuality, testWorkbenchNamePersistence)
{
    if (!hasGui()) {
        GTEST_SKIP() << "GUI layer not available, skipping GUI-dependent tests";
    }

    std::string initialWorkbench = guiDoc->workbench();
    EXPECT_FALSE(initialWorkbench.empty());

    std::string testWorkbench = "PartDesignWorkbench";
    guiDoc->setWorkbench(testWorkbench);
    EXPECT_EQ(guiDoc->workbench(), testWorkbench);

    guiDoc->setWorkbench(initialWorkbench);
    EXPECT_EQ(guiDoc->workbench(), initialWorkbench);
}

TEST_F(ViewStateQuality, testDocumentStateConsistency)
{
    if (!hasGui()) {
        GTEST_SKIP() << "GUI layer not available, skipping GUI-dependent tests";
    }

    auto* obj1 = appDoc->addObject("App::FeaturePython", "Object1");
    auto* obj2 = appDoc->addObject("App::FeaturePython", "Object2");
    ASSERT_TRUE(obj1 != nullptr);
    ASSERT_TRUE(obj2 != nullptr);

    auto* vp1 = guiDoc->getViewProvider(obj1);
    auto* vp2 = guiDoc->getViewProvider(obj2);
    ASSERT_TRUE(vp1 != nullptr);
    ASSERT_TRUE(vp2 != nullptr);

    const char* cameraBefore = guiDoc->getCameraSettings();
    ASSERT_TRUE(cameraBefore != nullptr);
    std::string cameraSnapshot = cameraBefore;

    vp1->hide();
    Gui::Selection().addSelection(docName.c_str(), "Object2", "Vertex1");

    EXPECT_EQ(guiDoc->getDocument(), appDoc);
    EXPECT_FALSE(vp1->isShow());
    EXPECT_TRUE(vp2->isShow());
    EXPECT_EQ(Gui::Selection().getSelection(docName.c_str()).size(), 1);

    Gui::Selection().clearSelection(docName.c_str());
    vp1->show();

    EXPECT_TRUE(vp1->isShow());
    EXPECT_TRUE(Gui::Selection().getSelection(docName.c_str()).empty());

    const char* cameraAfter = guiDoc->getCameraSettings();
    EXPECT_STREQ(cameraAfter, cameraSnapshot.c_str());
}

}  // namespace
