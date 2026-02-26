#include "Dialogs_for_row_add/FilesAdd/FilesTpAddDialog.h"

#include <QAbstractItemView>
#include <QHeaderView>

#include "Dialogs_for_row_add/FilesAdd/FilesTpAddController.h"
#include "Dialogs_for_row_add/FilesAdd/FilesTreeModel.h"

/*
Как это инициализировать и использовать
Upload-сценарий
Создать диалог
setUploadMode()
exec()
Если result().accepted:
взять selectedFiles и отправить на backend (manifest + upload)
excludedRelativePaths можно использовать для логов/UI
Пример:
FilesTpAddDialog dlg(parent);dlg.setUploadMode();if (dlg.exec() == QDialog::Accepted) {    const FilesDialogResult res = dlg.result();    // res.selectedFiles -> на upload}
Download-сценарий
С сервера получить список файлов версии
Маппнуть в QVector<FileEntry> (relativePath, fileId, size, mime, role, source=Server)
setDownloadMode(serverEntries)
exec()
result().selectedFiles -> отправить как selection на /downloads
*/

FilesTpAddDialog::FilesTpAddDialog(QWidget* parent)
    : QDialog(parent)
    , m_model(std::make_unique<FilesTreeModel>(this))
{
    setupUi(this);

    treeViewFolders->setModel(m_model.get());
    treeViewFolders->setSelectionMode(QAbstractItemView::ExtendedSelection);
    treeViewFolders->setSelectionBehavior(QAbstractItemView::SelectRows);
    treeViewFolders->setUniformRowHeights(true);
    treeViewFolders->setAlternatingRowColors(true);
    treeViewFolders->setEditTriggers(QAbstractItemView::NoEditTriggers);
    treeViewFolders->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    treeViewFolders->header()->setStretchLastSection(true);

    m_controller = std::make_unique<FilesTpAddController>(this, m_model.get(), this);
    m_controller->initUploadMode();
}

FilesTpAddDialog::~FilesTpAddDialog() = default;

void FilesTpAddDialog::setUploadMode()
{
    m_controller->initUploadMode();
}

void FilesTpAddDialog::setUploadMode(const QVector<FileEntry>& readOnlyEntries)
{
    m_controller->initUploadMode(readOnlyEntries);
}

void FilesTpAddDialog::setDownloadMode(const QVector<FileEntry>& serverEntries)
{
    m_controller->initDownloadMode(serverEntries);
}

FilesDialogResult FilesTpAddDialog::result() const
{
    return m_controller ? m_controller->result() : FilesDialogResult {};
}
