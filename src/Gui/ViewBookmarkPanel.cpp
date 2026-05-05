#include "PreCompiled.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidgetItem>
#include <QInputDialog>
#include <QMessageBox>
#include <QMenu>
#include <QAction>
#include <QToolButton>
#include <QLabel>
#include <QHeaderView>
#include <QDateTime>

#include <App/Application.h>
#include <App/Document.h>
#include <Base/Console.h>
#include <Base/Parameter.h>

#include "ViewBookmarkPanel.h"
#include "ViewStateBookmark.h"
#include "ViewStateBookmarkManager.h"
#include "Application.h"
#include "Document.h"
#include "MainWindow.h"
#include "Selection.h"

using namespace Gui;

ViewBookmarkPanel::ViewBookmarkPanel(Gui::Document* pcDocument, QWidget* parent)
    : DockWindow(pcDocument, parent)
    , bookmarkList(nullptr)
    , addButton(nullptr)
    , removeButton(nullptr)
    , renameButton(nullptr)
    , updateButton(nullptr)
    , actAdd(nullptr)
    , actRemove(nullptr)
    , actRename(nullptr)
    , actUpdate(nullptr)
    , actRestore(nullptr)
    , contextMenu(nullptr)
    , _currentBookmarkIndex(-1)
{
    setupUI();

    _connBookmarksChanged = ViewStateBookmarkManager::instance().signalBookmarksChanged.connect(
        [this](const std::string& docName) {
            Gui::Document* activeDoc = Application::Instance->activeDocument();
            if (activeDoc && activeDoc->getDocument() &&
                std::string(activeDoc->getDocument()->getName()) == docName) {
                this->refreshBookmarkList();
            }
        }
    );

    _connActiveDocumentChanged = Application::Instance->signalActiveDocument.connect(
        [this](Gui::Document*) {
            this->onActiveDocumentChanged();
        }
    );

    refreshBookmarkList();
}

ViewBookmarkPanel::~ViewBookmarkPanel()
{
    if (_connBookmarksChanged.connected()) {
        _connBookmarksChanged.disconnect();
    }
    if (_connActiveDocumentChanged.connected()) {
        _connActiveDocumentChanged.disconnect();
    }
}

void ViewBookmarkPanel::setupUI()
{
    setObjectName(QStringLiteral("View Bookmark Panel"));
    setWindowTitle(tr("View Bookmarks"));
    setMinimumWidth(200);

    QVBoxLayout* mainLayout = new QVBoxLayout();
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    bookmarkList = new QListWidget(this);
    bookmarkList->setContextMenuPolicy(Qt::CustomContextMenu);
    bookmarkList->setSelectionMode(QAbstractItemView::SingleSelection);
    connect(bookmarkList, &QListWidget::itemDoubleClicked,
            this, &ViewBookmarkPanel::onItemDoubleClicked);
    connect(bookmarkList, &QListWidget::customContextMenuRequested,
            this, &ViewBookmarkPanel::onContextMenuRequested);
    connect(bookmarkList, &QListWidget::currentRowChanged,
            this, [this](int) { updateActions(); });

    mainLayout->addWidget(bookmarkList);

    QHBoxLayout* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(4);

    actAdd = new QAction(QIcon::fromTheme(QStringLiteral("bookmark-new")), tr("Add"), this);
    actAdd->setToolTip(tr("Add a new view bookmark"));
    connect(actAdd, &QAction::triggered, this, &ViewBookmarkPanel::onAddBookmark);

    actRemove = new QAction(QIcon::fromTheme(QStringLiteral("edit-delete")), tr("Remove"), this);
    actRemove->setToolTip(tr("Remove the selected bookmark"));
    connect(actRemove, &QAction::triggered, this, &ViewBookmarkPanel::onRemoveBookmark);

    actRename = new QAction(tr("Rename"), this);
    actRename->setToolTip(tr("Rename the selected bookmark"));
    connect(actRename, &QAction::triggered, this, &ViewBookmarkPanel::onRenameBookmark);

    actUpdate = new QAction(tr("Update"), this);
    actUpdate->setToolTip(tr("Update the selected bookmark with current view state"));
    connect(actUpdate, &QAction::triggered, this, &ViewBookmarkPanel::onUpdateBookmark);

    actRestore = new QAction(tr("Restore"), this);
    actRestore->setToolTip(tr("Restore the selected bookmark"));
    connect(actRestore, &QAction::triggered, this, qOverload<>(&ViewBookmarkPanel::onRestoreBookmark));

    addButton = new QPushButton(tr("Add"), this);
    addButton->setDefaultAction(actAdd);

    removeButton = new QPushButton(tr("Remove"), this);
    removeButton->setDefaultAction(actRemove);

    renameButton = new QPushButton(tr("Rename"), this);
    renameButton->setDefaultAction(actRename);

    updateButton = new QPushButton(tr("Update"), this);
    updateButton->setDefaultAction(actUpdate);

    buttonLayout->addWidget(addButton);
    buttonLayout->addWidget(removeButton);
    buttonLayout->addWidget(renameButton);
    buttonLayout->addWidget(updateButton);

    mainLayout->addLayout(buttonLayout);

    QWidget* contentWidget = new QWidget(this);
    contentWidget->setLayout(mainLayout);
    setWidget(contentWidget);

    contextMenu = new QMenu(this);
    contextMenu->addAction(actAdd);
    contextMenu->addSeparator();
    contextMenu->addAction(actRestore);
    contextMenu->addAction(actUpdate);
    contextMenu->addSeparator();
    contextMenu->addAction(actRename);
    contextMenu->addAction(actRemove);

    updateActions();
}

void ViewBookmarkPanel::updateActions()
{
    bool hasSelection = bookmarkList->currentItem() != nullptr;
    bool hasDocument = Application::Instance->activeDocument() != nullptr;

    actAdd->setEnabled(hasDocument);
    actRemove->setEnabled(hasSelection);
    actRename->setEnabled(hasSelection);
    actUpdate->setEnabled(hasSelection && hasDocument);
    actRestore->setEnabled(hasSelection);
}

ViewStateBookmark* ViewBookmarkPanel::getCurrentBookmark() const
{
    QListWidgetItem* current = bookmarkList->currentItem();
    if (!current) {
        return nullptr;
    }

    std::string docName;
    Gui::Document* activeDoc = Application::Instance->activeDocument();
    if (activeDoc && activeDoc->getDocument()) {
        docName = activeDoc->getDocument()->getName();
    }

    QString name = current->data(Qt::UserRole).toString();
    return ViewStateBookmarkManager::instance().getBookmark(docName, name.toStdString());
}

QString ViewBookmarkPanel::formatBookmarkLabel(const ViewStateBookmark* bookmark) const
{
    if (!bookmark) {
        return QString();
    }

    QString label = QString::fromStdString(bookmark->getName());

    if (!bookmark->getWorkbenchName().empty()) {
        label += QString(" [%1]").arg(QString::fromStdString(bookmark->getWorkbenchName()));
    }

    long long ts = bookmark->getTimestamp();
    if (ts > 0) {
        QDateTime dt = QDateTime::fromMSecsSinceEpoch(ts);
        label += QString(" (%1)").arg(dt.toString(tr("hh:mm:ss")));
    }

    return label;
}

void ViewBookmarkPanel::refreshBookmarkList()
{
    bookmarkList->clear();

    std::string docName;
    Gui::Document* activeDoc = Application::Instance->activeDocument();
    if (activeDoc && activeDoc->getDocument()) {
        docName = activeDoc->getDocument()->getName();
    }

    if (docName.empty()) {
        updateActions();
        return;
    }

    std::vector<ViewStateBookmark*> bookmarks =
        ViewStateBookmarkManager::instance().getBookmarks(docName);

    for (const auto& bookmark : bookmarks) {
        QListWidgetItem* item = new QListWidgetItem(formatBookmarkLabel(bookmark), bookmarkList);
        item->setData(Qt::UserRole, QString::fromStdString(bookmark->getName()));
        item->setToolTip(QString::fromStdString(bookmark->getDescription()));
    }

    updateActions();
}

void ViewBookmarkPanel::onActiveDocumentChanged()
{
    refreshBookmarkList();
}

void ViewBookmarkPanel::onAddBookmark()
{
    Gui::Document* activeDoc = Application::Instance->activeDocument();
    if (!activeDoc || !activeDoc->getDocument()) {
        return;
    }

    std::string docName = activeDoc->getDocument()->getName();

    bool ok = false;
    QString suggestedName = QString::fromStdString(
        ViewStateBookmarkManager::instance().generateUniqueName(docName, "Bookmark")
    );

    QString name = QInputDialog::getText(
        this,
        tr("Add View Bookmark"),
        tr("Bookmark name:"),
        QLineEdit::Normal,
        suggestedName,
        &ok
    );

    if (ok && !name.trimmed().isEmpty()) {
        auto bookmark = std::make_unique<ViewStateBookmark>(name.trimmed().toStdString());
        if (bookmark->captureFromDocument(activeDoc)) {
            if (ViewStateBookmarkManager::instance().addBookmark(docName, std::move(bookmark))) {
                Base::Console().Message("Added view bookmark '%s'\n",
                    name.toUtf8().constData());
                refreshBookmarkList();
            }
        }
        else {
            QMessageBox::warning(
                this,
                tr("Add View Bookmark"),
                tr("Failed to capture view state. Make sure a 3D view is active.")
            );
        }
    }
}

void ViewBookmarkPanel::onRemoveBookmark()
{
    ViewStateBookmark* bookmark = getCurrentBookmark();
    if (!bookmark) {
        return;
    }

    std::string docName;
    Gui::Document* activeDoc = Application::Instance->activeDocument();
    if (activeDoc && activeDoc->getDocument()) {
        docName = activeDoc->getDocument()->getName();
    }

    QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        tr("Remove Bookmark"),
        tr("Are you sure you want to remove the bookmark '%1'?")
            .arg(QString::fromStdString(bookmark->getName())),
        QMessageBox::Yes | QMessageBox::No
    );

    if (reply == QMessageBox::Yes) {
        std::string name = bookmark->getName();
        if (ViewStateBookmarkManager::instance().removeBookmark(docName, name)) {
            Base::Console().Message("Removed view bookmark '%s'\n", name.c_str());
            refreshBookmarkList();
        }
    }
}

void ViewBookmarkPanel::onRenameBookmark()
{
    ViewStateBookmark* bookmark = getCurrentBookmark();
    if (!bookmark) {
        return;
    }

    std::string docName;
    Gui::Document* activeDoc = Application::Instance->activeDocument();
    if (activeDoc && activeDoc->getDocument()) {
        docName = activeDoc->getDocument()->getName();
    }

    bool ok = false;
    QString oldName = QString::fromStdString(bookmark->getName());
    QString newName = QInputDialog::getText(
        this,
        tr("Rename Bookmark"),
        tr("New name:"),
        QLineEdit::Normal,
        oldName,
        &ok
    );

    if (ok && !newName.trimmed().isEmpty() && newName.trimmed() != oldName) {
        if (ViewStateBookmarkManager::instance().renameBookmark(
                docName, oldName.toStdString(), newName.trimmed().toStdString())) {
            Base::Console().Message("Renamed bookmark from '%s' to '%s'\n",
                oldName.toUtf8().constData(), newName.trimmed().toUtf8().constData());
            refreshBookmarkList();
        }
        else {
            QMessageBox::warning(
                this,
                tr("Rename Bookmark"),
                tr("Failed to rename bookmark. A bookmark with name '%1' may already exist.")
                    .arg(newName.trimmed())
            );
        }
    }
}

void ViewBookmarkPanel::onUpdateBookmark()
{
    ViewStateBookmark* bookmark = getCurrentBookmark();
    if (!bookmark) {
        return;
    }

    std::string docName;
    Gui::Document* activeDoc = Application::Instance->activeDocument();
    if (activeDoc && activeDoc->getDocument()) {
        docName = activeDoc->getDocument()->getName();
    }

    if (ViewStateBookmarkManager::instance().updateBookmark(docName, bookmark->getName())) {
        Base::Console().Message("Updated bookmark '%s'\n", bookmark->getName().c_str());
        refreshBookmarkList();
    }
    else {
        QMessageBox::warning(
            this,
            tr("Update Bookmark"),
            tr("Failed to update bookmark. Make sure a 3D view is active.")
        );
    }
}

void ViewBookmarkPanel::onRestoreBookmark(QListWidgetItem* item)
{
    if (!item) {
        item = bookmarkList->currentItem();
    }

    if (!item) {
        return;
    }

    std::string docName;
    Gui::Document* activeDoc = Application::Instance->activeDocument();
    if (activeDoc && activeDoc->getDocument()) {
        docName = activeDoc->getDocument()->getName();
    }

    QString name = item->data(Qt::UserRole).toString();
    if (ViewStateBookmarkManager::instance().restoreBookmark(docName, name.toStdString())) {
        Base::Console().Message("Restored bookmark '%s'\n", name.toUtf8().constData());
    }
}

void ViewBookmarkPanel::onItemDoubleClicked(QListWidgetItem* item)
{
    if (item) {
        onRestoreBookmark(item);
    }
}

void ViewBookmarkPanel::onContextMenuRequested(const QPoint& pos)
{
    QListWidgetItem* item = bookmarkList->itemAt(pos);

    actRestore->setEnabled(item != nullptr);
    actUpdate->setEnabled(item != nullptr && Application::Instance->activeDocument() != nullptr);
    actRename->setEnabled(item != nullptr);
    actRemove->setEnabled(item != nullptr);

    if (item) {
        bookmarkList->setCurrentItem(item);
    }

    contextMenu->exec(bookmarkList->mapToGlobal(pos));
}

bool ViewBookmarkPanel::onMsg(const char* pMsg)
{
    if (strcmp(pMsg, "Refresh") == 0) {
        refreshBookmarkList();
        return true;
    }
    return false;
}

void ViewBookmarkPanel::showEvent(QShowEvent* e)
{
    DockWindow::showEvent(e);
    refreshBookmarkList();
}

void ViewBookmarkPanel::hideEvent(QHideEvent* e)
{
    DockWindow::hideEvent(e);
}
