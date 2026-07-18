#include "Dialogs_for_row_add/FilesAdd/FilesTpAddDialog.h"

#include <QAbstractItemView>
#include <QHeaderView>
#include <QVariantList>

#include "Dialogs_for_row_add/FilesAdd/FilesTpAddController.h"
#include "Dialogs_for_row_add/FilesAdd/FilesTreeModel.h"
#include "Dialogs_for_row_add/DialogUiUtils.h"

namespace {
QVariantMap serializeEntry(const FileEntry &entry)
{
    QVariantMap out;
    out.insert(QStringLiteral("relativePath"), entry.relativePath);
    out.insert(QStringLiteral("localPath"), entry.localPath);
    out.insert(QStringLiteral("fileId"), entry.fileId);
    out.insert(QStringLiteral("size"), entry.size);
    out.insert(QStringLiteral("mime"), entry.mime);
    // out.insert(QStringLiteral("fileRole"), entry.fileRole); // file_role временно отключен.
    out.insert(QStringLiteral("source"), static_cast<int>(entry.source));
    out.insert(QStringLiteral("checked"), entry.checked);
    out.insert(QStringLiteral("isReadOnly"), entry.isReadOnly);
    out.insert(QStringLiteral("displayName"), entry.displayName);
    out.insert(QStringLiteral("isReplacement"), entry.isReplacement);
    return out;
}

QVariantList serializeEntries(const QVector<FileEntry> &entries)
{
    QVariantList list;
    list.reserve(entries.size());
    for (const FileEntry &entry : entries) {
        list.push_back(serializeEntry(entry));
    }
    return list;
}
} // namespace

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

void FilesTpAddDialog::setEditMode(const QVector<FileEntry>& serverEntries)
{
    m_controller->initEditMode(serverEntries);
}

FilesDialogResult FilesTpAddDialog::result() const
{
    return m_controller ? m_controller->result() : FilesDialogResult {};
}

EditResult FilesTpAddDialog::editForRowCreate(
    QWidget *parent,
    const QString &fieldTitle,
    const EditResult &initial,
    bool canGoBack,
    bool isLast)
{
    Q_UNUSED(initial);

    FilesTpAddDialog dlg(parent);
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);
    DialogUiUtils::configureNavButtons(
        dlg.BackBTN,
        dlg.pushButtonSendOrDonwload,
        canGoBack,
        isLast);
    dlg.setUploadMode();

    const int resultCode = dlg.exec();

    EditResult out;
    out.itsNullable = initial.itsNullable;
    out.itsNull = false;

    if (resultCode == ResultPrev) {
        out.nav = EditNav::Prev;
        return out;
    }
    if (resultCode != ResultNext) {
        out.nav = EditNav::Cancel;
        return out;
    }

    const FilesDialogResult dialogResult = dlg.result();
    out.nav = EditNav::Next;
    out.setScalarPayload(dialogResult.selectedFiles.size());
    if (out.payload) {
        out.payload->meta.insert(
            QStringLiteral("selectedFiles"),
            serializeEntries(dialogResult.selectedFiles));
    }
    return out;
}
