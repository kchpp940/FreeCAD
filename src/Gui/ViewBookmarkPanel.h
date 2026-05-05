#pragma once

#include "DockWindow.h"
#include <QListWidget>
#include <QPushButton>
#include <QMenu>
#include <QAction>
#include <QPointer>
#include <fastsignals/signal.h>

class QListWidgetItem;
class QToolBar;
class QVBoxLayout;

namespace Gui
{

class ViewStateBookmark;

class GuiExport ViewBookmarkPanel: public Gui::DockWindow
{
    Q_OBJECT

public:
    explicit ViewBookmarkPanel(Gui::Document* pcDocument, QWidget* parent = nullptr);
    ~ViewBookmarkPanel() override;

    const char* getName() const override
    {
        return "ViewBookmarkPanel";
    }

    bool onMsg(const char* pMsg) override;

public Q_SLOTS:
    void onAddBookmark();
    void onRemoveBookmark();
    void onRenameBookmark();
    void onUpdateBookmark();
    void onRestoreBookmark(QListWidgetItem* item = nullptr);
    void onItemDoubleClicked(QListWidgetItem* item);
    void onContextMenuRequested(const QPoint& pos);
    void onActiveDocumentChanged();
    void refreshBookmarkList();

protected:
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;

private:
    void setupUI();
    void updateActions();
    ViewStateBookmark* getCurrentBookmark() const;
    QString formatBookmarkLabel(const ViewStateBookmark* bookmark) const;

private:
    QListWidget* bookmarkList;
    QPushButton* addButton;
    QPushButton* removeButton;
    QPushButton* renameButton;
    QPushButton* updateButton;

    QAction* actAdd;
    QAction* actRemove;
    QAction* actRename;
    QAction* actUpdate;
    QAction* actRestore;

    QMenu* contextMenu;

    fastsignals::connection _connBookmarksChanged;
    fastsignals::connection _connBookmarkRestored;
    fastsignals::connection _connActiveDocumentChanged;

    int _currentBookmarkIndex;
};

}
