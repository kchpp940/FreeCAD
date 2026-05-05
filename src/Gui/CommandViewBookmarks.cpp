#include "PreCompiled.h"

#include <QInputDialog>
#include <QMessageBox>
#include <QDockWidget>
#include <QAction>

#include <App/Application.h>
#include <Base/Console.h>
#include <Base/Parameter.h>

#include "Command.h"
#include "Application.h"
#include "Document.h"
#include "MainWindow.h"
#include "DockWindowManager.h"
#include "ViewStateBookmark.h"
#include "ViewStateBookmarkManager.h"
#include "View3DInventor.h"

using namespace Gui;

//===========================================================================
// Std_AddViewBookmark
//===========================================================================
DEF_STD_CMD_A(StdCmdAddViewBookmark)

StdCmdAddViewBookmark::StdCmdAddViewBookmark()
    : Command("Std_AddViewBookmark")
{
    sGroup = "Standard-View";
    sMenuText = QT_TR_NOOP("Add &View Bookmark");
    sToolTipText = QT_TR_NOOP("Add a new view state bookmark for the current document");
    sStatusTip = sToolTipText;
    sWhatsThis = "Std_AddViewBookmark";
    sAccel = "Ctrl+Shift+B";
    sPixmap = "bookmark-new";
    eType = NoTransaction;
}

void StdCmdAddViewBookmark::activated(int iMsg)
{
    Q_UNUSED(iMsg);

    Gui::Document* activeDoc = getActiveGuiDocument();
    if (!activeDoc) {
        Base::Console().Warning("No active document to add view bookmark\n");
        return;
    }

    const std::string docName = activeDoc->getDocument()->getName();

    bool ok = false;
    QString suggestedName = QString::fromStdString(
        ViewStateBookmarkManager::instance().generateUniqueName(docName, "Bookmark")
    );

    QString name = QInputDialog::getText(
        Gui::getMainWindow(),
        QObject::tr("Add View Bookmark"),
        QObject::tr("Bookmark name:"),
        QLineEdit::Normal,
        suggestedName,
        &ok
    );

    if (ok && !name.trimmed().isEmpty()) {
        auto bookmark = std::make_unique<ViewStateBookmark>(name.trimmed().toStdString());
        if (bookmark->captureFromDocument(activeDoc)) {
            if (ViewStateBookmarkManager::instance().addBookmark(docName, std::move(bookmark))) {
                Base::Console().Message("Added view bookmark '%s' to document '%s'\n",
                    name.toUtf8().constData(), docName.c_str());
            }
        }
        else {
            QMessageBox::warning(
                Gui::getMainWindow(),
                QObject::tr("Add View Bookmark"),
                QObject::tr("Failed to capture view state. Make sure a 3D view is active.")
            );
        }
    }
}

bool StdCmdAddViewBookmark::isActive()
{
    return getActiveGuiDocument() != nullptr;
}

//===========================================================================
// Std_ShowViewBookmarkPanel
//===========================================================================
DEF_STD_CMD_A(StdCmdShowViewBookmarkPanel)

StdCmdShowViewBookmarkPanel::StdCmdShowViewBookmarkPanel()
    : Command("Std_ShowViewBookmarkPanel")
{
    sGroup = "Standard-View";
    sMenuText = QT_TR_NOOP("View &Bookmarks");
    sToolTipText = QT_TR_NOOP("Show or hide the view bookmarks panel");
    sStatusTip = sToolTipText;
    sWhatsThis = "Std_ShowViewBookmarkPanel";
    sPixmap = "view-bookmarks";
    eType = NoTransaction;
}

void StdCmdShowViewBookmarkPanel::activated(int iMsg)
{
    Q_UNUSED(iMsg);
    
    DockWindowManager* pDockMgr = DockWindowManager::instance();
    QDockWidget* dock = pDockMgr->getDockContainer("Std_ViewBookmarkPanel");
    if (dock) {
        QAction* action = dock->toggleViewAction();
        if (action) {
            action->trigger();
        }
    }
}

bool StdCmdShowViewBookmarkPanel::isActive()
{
    return true;
}

//===========================================================================
// Std_NextViewBookmark
//===========================================================================
DEF_STD_CMD_A(StdCmdNextViewBookmark)

StdCmdNextViewBookmark::StdCmdNextViewBookmark()
    : Command("Std_NextViewBookmark")
{
    sGroup = "Standard-View";
    sMenuText = QT_TR_NOOP("&Next Bookmark");
    sToolTipText = QT_TR_NOOP("Restore the next view bookmark");
    sStatusTip = sToolTipText;
    sWhatsThis = "Std_NextViewBookmark";
    sAccel = "Ctrl+PageDown";
    eType = NoTransaction;
}

void StdCmdNextViewBookmark::activated(int iMsg)
{
    Q_UNUSED(iMsg);
    
    Gui::Document* activeDoc = getActiveGuiDocument();
    if (!activeDoc) {
        return;
    }
    
    const std::string docName = activeDoc->getDocument()->getName();
    if (ViewStateBookmarkManager::instance().restoreNextBookmark(docName)) {
        Base::Console().Message("Restored next view bookmark for document '%s'\n", docName.c_str());
    }
}

bool StdCmdNextViewBookmark::isActive()
{
    Gui::Document* activeDoc = getActiveGuiDocument();
    if (!activeDoc) {
        return false;
    }
    return ViewStateBookmarkManager::instance().hasBookmarks(activeDoc->getDocument()->getName());
}

//===========================================================================
// Std_PrevViewBookmark
//===========================================================================
DEF_STD_CMD_A(StdCmdPrevViewBookmark)

StdCmdPrevViewBookmark::StdCmdPrevViewBookmark()
    : Command("Std_PrevViewBookmark")
{
    sGroup = "Standard-View";
    sMenuText = QT_TR_NOOP("&Previous Bookmark");
    sToolTipText = QT_TR_NOOP("Restore the previous view bookmark");
    sStatusTip = sToolTipText;
    sWhatsThis = "Std_PrevViewBookmark";
    sAccel = "Ctrl+PageUp";
    eType = NoTransaction;
}

void StdCmdPrevViewBookmark::activated(int iMsg)
{
    Q_UNUSED(iMsg);
    
    Gui::Document* activeDoc = getActiveGuiDocument();
    if (!activeDoc) {
        return;
    }
    
    const std::string docName = activeDoc->getDocument()->getName();
    if (ViewStateBookmarkManager::instance().restorePreviousBookmark(docName)) {
        Base::Console().Message("Restored previous view bookmark for document '%s'\n", docName.c_str());
    }
}

bool StdCmdPrevViewBookmark::isActive()
{
    Gui::Document* activeDoc = getActiveGuiDocument();
    if (!activeDoc) {
        return false;
    }
    return ViewStateBookmarkManager::instance().hasBookmarks(activeDoc->getDocument()->getName());
}

//===========================================================================
// CreateViewBookmarkCommands
//===========================================================================
namespace Gui
{

void CreateViewBookmarkCommands()
{
    CommandManager& rcCmdMgr = Application::Instance->commandManager();

    rcCmdMgr.addCommand(new StdCmdAddViewBookmark());
    rcCmdMgr.addCommand(new StdCmdShowViewBookmarkPanel());
    rcCmdMgr.addCommand(new StdCmdNextViewBookmark());
    rcCmdMgr.addCommand(new StdCmdPrevViewBookmark());
}

}
