#pragma once

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <FCGlobal.h>
#include <fastsignals/signal.h>

namespace Base
{
class Writer;
class XMLReader;
}

namespace App
{
class Document;
}

namespace Gui
{
class Document;
class ViewStateBookmark;

class GuiExport ViewStateBookmarkManager
{
public:
    static ViewStateBookmarkManager& instance();
    static void destruct();

    ViewStateBookmarkManager(const ViewStateBookmarkManager&) = delete;
    ViewStateBookmarkManager& operator=(const ViewStateBookmarkManager&) = delete;

    bool addBookmark(const std::string& docName, std::unique_ptr<ViewStateBookmark> bookmark);
    bool removeBookmark(const std::string& docName, const std::string& bookmarkName);
    bool renameBookmark(const std::string& docName, const std::string& oldName, const std::string& newName);
    bool updateBookmark(const std::string& docName, const std::string& bookmarkName);
    ViewStateBookmark* getBookmark(const std::string& docName, const std::string& bookmarkName) const;
    std::vector<ViewStateBookmark*> getBookmarks(const std::string& docName) const;

    bool restoreBookmark(const std::string& docName, const std::string& bookmarkName) const;
    bool restoreNextBookmark(const std::string& docName);
    bool restorePreviousBookmark(const std::string& docName);
    int getCurrentBookmarkIndex(const std::string& docName) const;
    void setCurrentBookmarkIndex(const std::string& docName, int index);

    bool hasBookmarks(const std::string& docName) const;
    size_t getBookmarkCount(const std::string& docName) const;
    void clearBookmarks(const std::string& docName);

    std::string generateUniqueName(const std::string& docName, const std::string& baseName = "Bookmark") const;

    void saveToDocument(Gui::Document* doc, Base::Writer& writer) const;
    void restoreFromDocument(Gui::Document* doc, Base::XMLReader& reader);

    bool getSaveBookmarksToDocument() const;
    void setSaveBookmarksToDocument(bool enable);
    bool getRestoreWorkbenchOnRestore() const;
    void setRestoreWorkbenchOnRestore(bool enable);
    bool getRestoreSelectionOnRestore() const;
    void setRestoreSelectionOnRestore(bool enable);

    fastsignals::signal<void(const std::string& docName)> signalBookmarksChanged;
    fastsignals::signal<void(const std::string& docName, const std::string& bookmarkName)> signalBookmarkRestored;

private:
    ViewStateBookmarkManager();
    ~ViewStateBookmarkManager();

    void onDocumentClosed(const App::Document& doc);

private:
    static ViewStateBookmarkManager* _instance;

    std::map<std::string, std::vector<std::unique_ptr<ViewStateBookmark>>> _bookmarks;
    mutable std::map<std::string, int> _currentBookmarkIndex;

    fastsignals::connection _connDocumentClosed;
};

}
