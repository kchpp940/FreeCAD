#include "PreCompiled.h"

#include <sstream>
#include <algorithm>

#include <App/Application.h>
#include <App/Document.h>
#include <Base/Console.h>
#include <Base/Reader.h>
#include <Base/Writer.h>

#include "ViewStateBookmarkManager.h"
#include "ViewStateBookmark.h"
#include "Document.h"
#include "Application.h"

using namespace Gui;

ViewStateBookmarkManager* ViewStateBookmarkManager::_instance = nullptr;

ViewStateBookmarkManager::ViewStateBookmarkManager()
{
    _connDocumentClosed = App::GetApplication().signalDocumentDeleted.connect(
        std::bind(&ViewStateBookmarkManager::onDocumentClosed, this, std::placeholders::_1)
    );
}

ViewStateBookmarkManager::~ViewStateBookmarkManager()
{
    if (_connDocumentClosed.connected()) {
        _connDocumentClosed.disconnect();
    }
}

ViewStateBookmarkManager& ViewStateBookmarkManager::instance()
{
    if (!_instance) {
        _instance = new ViewStateBookmarkManager();
    }
    return *_instance;
}

void ViewStateBookmarkManager::destruct()
{
    delete _instance;
    _instance = nullptr;
}

void ViewStateBookmarkManager::onDocumentClosed(const App::Document& doc)
{
    const char* docName = doc.getName();
    if (docName) {
        _bookmarks.erase(docName);
        _currentBookmarkIndex.erase(docName);
        signalBookmarksChanged(docName);
    }
}

bool ViewStateBookmarkManager::addBookmark(const std::string& docName, std::unique_ptr<ViewStateBookmark> bookmark)
{
    if (!bookmark || bookmark->getName().empty()) {
        return false;
    }

    for (const auto& existing : _bookmarks[docName]) {
        if (existing->getName() == bookmark->getName()) {
            Base::Console().Warning("Bookmark '%s' already exists in document '%s'\n",
                bookmark->getName().c_str(), docName.c_str());
            return false;
        }
    }

    _bookmarks[docName].push_back(std::move(bookmark));
    signalBookmarksChanged(docName);
    return true;
}

bool ViewStateBookmarkManager::removeBookmark(const std::string& docName, const std::string& bookmarkName)
{
    auto it = _bookmarks.find(docName);
    if (it == _bookmarks.end()) {
        return false;
    }

    auto& bookmarks = it->second;
    auto bookmarkIt = std::find_if(bookmarks.begin(), bookmarks.end(),
        [&bookmarkName](const std::unique_ptr<ViewStateBookmark>& b) {
            return b->getName() == bookmarkName;
        });

    if (bookmarkIt == bookmarks.end()) {
        return false;
    }

    bookmarks.erase(bookmarkIt);

    if (bookmarks.empty()) {
        _bookmarks.erase(it);
    }

    signalBookmarksChanged(docName);
    return true;
}

bool ViewStateBookmarkManager::renameBookmark(const std::string& docName, const std::string& oldName, const std::string& newName)
{
    if (oldName == newName || newName.empty()) {
        return false;
    }

    ViewStateBookmark* bookmark = getBookmark(docName, oldName);
    if (!bookmark) {
        return false;
    }

    ViewStateBookmark* existing = getBookmark(docName, newName);
    if (existing) {
        Base::Console().Warning("Bookmark '%s' already exists in document '%s'\n",
            newName.c_str(), docName.c_str());
        return false;
    }

    bookmark->setName(newName);
    signalBookmarksChanged(docName);
    return true;
}

bool ViewStateBookmarkManager::updateBookmark(const std::string& docName, const std::string& bookmarkName)
{
    ViewStateBookmark* bookmark = getBookmark(docName, bookmarkName);
    if (!bookmark) {
        return false;
    }

    Gui::Document* doc = Application::Instance->getDocument(docName.c_str());
    if (!doc) {
        return false;
    }

    bool success = bookmark->captureFromDocument(doc);
    if (success) {
        signalBookmarksChanged(docName);
    }
    return success;
}

ViewStateBookmark* ViewStateBookmarkManager::getBookmark(const std::string& docName, const std::string& bookmarkName) const
{
    auto it = _bookmarks.find(docName);
    if (it == _bookmarks.end()) {
        return nullptr;
    }

    for (const auto& bookmark : it->second) {
        if (bookmark->getName() == bookmarkName) {
            return bookmark.get();
        }
    }

    return nullptr;
}

std::vector<ViewStateBookmark*> ViewStateBookmarkManager::getBookmarks(const std::string& docName) const
{
    std::vector<ViewStateBookmark*> result;

    auto it = _bookmarks.find(docName);
    if (it == _bookmarks.end()) {
        return result;
    }

    for (const auto& bookmark : it->second) {
        result.push_back(bookmark.get());
    }

    return result;
}

bool ViewStateBookmarkManager::restoreBookmark(const std::string& docName, const std::string& bookmarkName) const
{
    const ViewStateBookmark* bookmark = getBookmark(docName, bookmarkName);
    if (!bookmark) {
        return false;
    }

    Gui::Document* doc = Application::Instance->getDocument(docName.c_str());
    if (!doc) {
        return false;
    }

    bool success = bookmark->applyToDocument(doc);
    if (success) {
        signalBookmarkRestored(docName, bookmarkName);
    }
    return success;
}

bool ViewStateBookmarkManager::hasBookmarks(const std::string& docName) const
{
    auto it = _bookmarks.find(docName);
    return it != _bookmarks.end() && !it->second.empty();
}

size_t ViewStateBookmarkManager::getBookmarkCount(const std::string& docName) const
{
    auto it = _bookmarks.find(docName);
    return (it != _bookmarks.end()) ? it->second.size() : 0;
}

void ViewStateBookmarkManager::clearBookmarks(const std::string& docName)
{
    _bookmarks.erase(docName);
    signalBookmarksChanged(docName);
}

std::string ViewStateBookmarkManager::generateUniqueName(const std::string& docName, const std::string& baseName) const
{
    int counter = 1;
    std::string name;

    do {
        std::ostringstream oss;
        oss << baseName << " " << counter;
        name = oss.str();
        counter++;
    } while (getBookmark(docName, name) != nullptr);

    return name;
}

void ViewStateBookmarkManager::saveToDocument(Gui::Document* doc, Base::Writer& writer) const
{
    if (!doc) {
        return;
    }

    if (!getSaveBookmarksToDocument()) {
        return;
    }

    const std::string docName = doc->getDocument()->getName();
    auto it = _bookmarks.find(docName);
    if (it == _bookmarks.end() || it->second.empty()) {
        return;
    }

    writer.incInd();
    writer.Stream() << writer.ind() << "<ViewBookmarks Count=\"" << it->second.size() << "\">" << std::endl;

    for (const auto& bookmark : it->second) {
        bookmark->save(writer);
    }

    writer.Stream() << writer.ind() << "</ViewBookmarks>" << std::endl;
    writer.decInd();
}

void ViewStateBookmarkManager::restoreFromDocument(Gui::Document* doc, Base::XMLReader& reader)
{
    if (!doc) {
        return;
    }

    const std::string docName = doc->getDocument()->getName();

    reader.readElement("ViewBookmarks");
    int count = reader.getAttribute<int>("Count");

    for (int i = 0; i < count && reader.isNameElement("Bookmark"); ++i) {
        auto bookmark = std::make_unique<ViewStateBookmark>();
        bookmark->restore(reader);

        if (bookmark->isValid()) {
            _bookmarks[docName].push_back(std::move(bookmark));
        }
    }

    reader.readEndElement("ViewBookmarks");
    signalBookmarksChanged(docName);
}

bool ViewStateBookmarkManager::getSaveBookmarksToDocument() const
{
    return App::GetApplication()
        .GetParameterGroupByPath("User parameter:BaseApp/Preferences/Document")
        ->GetBool("SaveViewBookmarks", true);
}

void ViewStateBookmarkManager::setSaveBookmarksToDocument(bool enable)
{
    App::GetApplication()
        .GetParameterGroupByPath("User parameter:BaseApp/Preferences/Document")
        ->SetBool("SaveViewBookmarks", enable);
}

bool ViewStateBookmarkManager::getRestoreWorkbenchOnRestore() const
{
    return App::GetApplication()
        .GetParameterGroupByPath("User parameter:BaseApp/Preferences/View")
        ->GetBool("RestoreWorkbenchWithBookmark", true);
}

void ViewStateBookmarkManager::setRestoreWorkbenchOnRestore(bool enable)
{
    App::GetApplication()
        .GetParameterGroupByPath("User parameter:BaseApp/Preferences/View")
        ->SetBool("RestoreWorkbenchWithBookmark", enable);
}

bool ViewStateBookmarkManager::getRestoreSelectionOnRestore() const
{
    return App::GetApplication()
        .GetParameterGroupByPath("User parameter:BaseApp/Preferences/View")
        ->GetBool("RestoreSelectionWithBookmark", true);
}

void ViewStateBookmarkManager::setRestoreSelectionOnRestore(bool enable)
{
    App::GetApplication()
        .GetParameterGroupByPath("User parameter:BaseApp/Preferences/View")
        ->SetBool("RestoreSelectionWithBookmark", enable);
}

int ViewStateBookmarkManager::getCurrentBookmarkIndex(const std::string& docName) const
{
    auto it = _currentBookmarkIndex.find(docName);
    if (it != _currentBookmarkIndex.end()) {
        return it->second;
    }
    return -1;
}

void ViewStateBookmarkManager::setCurrentBookmarkIndex(const std::string& docName, int index)
{
    auto it = _bookmarks.find(docName);
    if (it == _bookmarks.end()) {
        return;
    }
    
    if (index >= 0 && index < static_cast<int>(it->second.size())) {
        _currentBookmarkIndex[docName] = index;
    }
    else if (index < 0 && !it->second.empty()) {
        _currentBookmarkIndex[docName] = 0;
    }
}

bool ViewStateBookmarkManager::restoreNextBookmark(const std::string& docName)
{
    auto it = _bookmarks.find(docName);
    if (it == _bookmarks.end() || it->second.empty()) {
        return false;
    }

    int currentIndex = getCurrentBookmarkIndex(docName);
    int nextIndex;
    
    if (currentIndex < 0 || currentIndex >= static_cast<int>(it->second.size()) - 1) {
        nextIndex = 0;
    }
    else {
        nextIndex = currentIndex + 1;
    }

    _currentBookmarkIndex[docName] = nextIndex;
    
    const std::string& bookmarkName = it->second[nextIndex]->getName();
    return restoreBookmark(docName, bookmarkName);
}

bool ViewStateBookmarkManager::restorePreviousBookmark(const std::string& docName)
{
    auto it = _bookmarks.find(docName);
    if (it == _bookmarks.end() || it->second.empty()) {
        return false;
    }

    int currentIndex = getCurrentBookmarkIndex(docName);
    int prevIndex;
    
    if (currentIndex <= 0) {
        prevIndex = static_cast<int>(it->second.size()) - 1;
    }
    else {
        prevIndex = currentIndex - 1;
    }

    _currentBookmarkIndex[docName] = prevIndex;
    
    const std::string& bookmarkName = it->second[prevIndex]->getName();
    return restoreBookmark(docName, bookmarkName);
}
