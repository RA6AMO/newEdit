#include "Dialogs_for_row_add/FilesAdd/FilesTpAddController.h"

#include <QHash>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QPushButton>

#include "Dialogs_for_row_add/FilesAdd/FilesTpAddDialog.h"
#include "Dialogs_for_row_add/FilesAdd/FilesTreeModel.h"
#include "Dialogs_for_row_add/FilesAdd/LocalFileCollector.h"
#include "Dialogs_for_row_add/FilesAdd/PathNormalizer.h"
#include "Dialogs_for_row_add/FilesAdd/TreeBuilder.h"

FilesTpAddController::FilesTpAddController(FilesTpAddDialog* dialog, FilesTreeModel* model, QObject* parent)
    : QObject(parent)
    , m_dialog(dialog)
    , m_model(model)
{
    connectUi();
}

void FilesTpAddController::initUploadMode()
{
    initUploadMode({});
}

void FilesTpAddController::initUploadMode(const QVector<FileEntry>& readOnlyEntries)
{
    m_mode = DialogMode::Upload;
    m_result = FilesDialogResult {};

    m_editableEntries.clear();
    QStringList readOnlyErrors;
    m_readOnlyEntries = PathNormalizer::normalizeEntries(readOnlyEntries, &readOnlyErrors);
    for (FileEntry& entry : m_readOnlyEntries) {
        entry.isReadOnly = true;
        entry.checked = true;
    }

    rebuildTree();
    applyModeToUi();

    if (!readOnlyErrors.isEmpty()) {
        QMessageBox::warning(m_dialog,
                             QStringLiteral("Часть read-only путей пропущена"),
                             readOnlyErrors.join(QLatin1Char('\n')));
    }
}

void FilesTpAddController::initDownloadMode(const QVector<FileEntry>& serverEntries)
{
    m_mode = DialogMode::Download;
    m_result = FilesDialogResult {};

    QStringList errors;
    m_editableEntries.clear();
    m_readOnlyEntries = PathNormalizer::normalizeEntries(serverEntries, &errors);
    for (FileEntry& entry : m_readOnlyEntries) {
        entry.isReadOnly = false;
    }
    rebuildTree();
    applyModeToUi();

    if (!errors.isEmpty()) {
        QMessageBox::warning(m_dialog,
                             QStringLiteral("Часть путей пропущена"),
                             errors.join(QLatin1Char('\n')));
    }
}

void FilesTpAddController::initEditMode(const QVector<FileEntry>& serverEntries)
{
    m_mode = DialogMode::Edit;
    m_result = FilesDialogResult {};

    QStringList errors;
    m_editableEntries.clear();
    m_readOnlyEntries = PathNormalizer::normalizeEntries(serverEntries, &errors);
    for (FileEntry& entry : m_readOnlyEntries) {
        entry.source = FileSource::Server;
        entry.isReadOnly = false;
        entry.checked = true;
    }
    rebuildTree();
    applyModeToUi();

    if (!errors.isEmpty()) {
        QMessageBox::warning(m_dialog,
                             QStringLiteral("Часть путей пропущена"),
                             errors.join(QLatin1Char('\n')));
    }
}

FilesDialogResult FilesTpAddController::result() const
{
    return m_result;
}

void FilesTpAddController::onAddFilesClicked()
{
    LocalFileCollector collector;
    mergeEditableEntries(collector.pickFiles(m_dialog));
}

void FilesTpAddController::onAddFolderClicked()
{
    LocalFileCollector collector;
    mergeEditableEntries(collector.pickFolder(m_dialog));
}

void FilesTpAddController::onSelectAllClicked()
{
    m_model->setAllChecked(Qt::Checked);
}

void FilesTpAddController::onUnselectAllClicked()
{
    m_model->setAllChecked(Qt::Unchecked);
}

void FilesTpAddController::onDeleteSelectedClicked()
{
    if (m_mode == DialogMode::Download) {
        return;
    }

    QItemSelectionModel* selectionModel = m_dialog->treeViewFolders->selectionModel();
    if (!selectionModel) {
        return;
    }

    QModelIndexList rowsToRemove = selectionModel->selectedRows(FilesTreeModel::Name);
    if (m_mode == DialogMode::Edit) {
        QModelIndexList localRows;
        localRows.reserve(rowsToRemove.size());
        for (const QModelIndex &idx : rowsToRemove) {
            const int source = idx.data(FilesTreeModel::SourceRole).toInt();
            if (static_cast<FileSource>(source) == FileSource::Local) {
                localRows.push_back(idx);
            }
        }
        rowsToRemove = localRows;
    }

    m_model->removeSelected(rowsToRemove, false);
    QVector<FileEntry> allFiles = m_model->collectAllFiles();
    QVector<FileEntry> editableOnly;
    editableOnly.reserve(allFiles.size());
    for (const FileEntry& entry : allFiles) {
        if (m_mode == DialogMode::Edit) {
            if (entry.source == FileSource::Local) {
                editableOnly.push_back(entry);
            }
        } else if (!entry.isReadOnly) {
            editableOnly.push_back(entry);
        }
    }
    m_editableEntries = editableOnly;
}

void FilesTpAddController::onExcludeCheckedClicked()
{
    m_model->excludeChecked();
}

void FilesTpAddController::onSubmitClicked()
{
    m_result.accepted = true;
    m_result.serverFileIdsToDelete.clear();
    const QVector<FileEntry> checkedFiles = m_model->collectCheckedFiles();
    m_result.selectedFiles.clear();
    m_result.selectedFiles.reserve(checkedFiles.size());
    for (const FileEntry& entry : checkedFiles) {
        const bool isEditableForCurrentMode = (m_mode == DialogMode::Edit)
                                                  ? (entry.source == FileSource::Local)
                                                  : !entry.isReadOnly;
        if (isEditableForCurrentMode) {
            m_result.selectedFiles.push_back(entry);
        }
    }

    if (m_mode == DialogMode::Edit) {
        const QVector<FileEntry> allFiles = m_model->collectAllFiles();
        for (const FileEntry &entry : allFiles) {
            if (entry.source == FileSource::Server && !entry.checked && !entry.fileId.trimmed().isEmpty()) {
                m_result.serverFileIdsToDelete.push_back(entry.fileId);
            }
        }
    }

    m_result.excludedRelativePaths = m_model->collectExcludedRelativePaths();
    m_dialog->done(FilesTpAddDialog::ResultNext);
}

void FilesTpAddController::onCancelClicked()
{
    m_result = FilesDialogResult {};
    m_dialog->reject();
}

void FilesTpAddController::onBackClicked()
{
    m_result = FilesDialogResult {};
    m_dialog->done(FilesTpAddDialog::ResultPrev);
}

void FilesTpAddController::connectUi()
{
    connect(m_dialog->pushButtonAddFile, &QPushButton::clicked, this, &FilesTpAddController::onAddFilesClicked);
    connect(m_dialog->pushButtonAddFolder, &QPushButton::clicked, this, &FilesTpAddController::onAddFolderClicked);
    connect(m_dialog->pushButtonMarkedAll, &QPushButton::clicked, this, &FilesTpAddController::onSelectAllClicked);
    connect(m_dialog->pushButtonDeleteAllMarked, &QPushButton::clicked, this, &FilesTpAddController::onUnselectAllClicked);
    connect(m_dialog->pushButtonDelete, &QPushButton::clicked, this, &FilesTpAddController::onDeleteSelectedClicked);
    connect(m_dialog->pushButtonDeleteMarked, &QPushButton::clicked, this, &FilesTpAddController::onExcludeCheckedClicked);
    connect(m_dialog->pushButtonSendOrDonwload, &QPushButton::clicked, this, &FilesTpAddController::onSubmitClicked);
    connect(m_dialog->CancelBTN, &QPushButton::clicked, this, &FilesTpAddController::onCancelClicked);
    connect(m_dialog->BackBTN, &QPushButton::clicked, this, &FilesTpAddController::onBackClicked);
}

void FilesTpAddController::rebuildTree()
{
    QVector<FileEntry> merged = m_editableEntries;
    merged.reserve(m_editableEntries.size() + m_readOnlyEntries.size());
    for (const FileEntry& entry : m_readOnlyEntries) {
        merged.push_back(entry);
    }
    TreeBuilder::buildIntoModel(m_model, merged);
    m_dialog->treeViewFolders->expandAll();
}

void FilesTpAddController::mergeEditableEntries(const QVector<FileEntry>& incoming)
{
    if (incoming.isEmpty()) {
        return;
    }

    QStringList errors;
    QVector<FileEntry> normalizedIncoming = PathNormalizer::normalizeEntries(incoming, &errors);
    if (!errors.isEmpty()) {
        QMessageBox::warning(m_dialog,
                             QStringLiteral("Некоторые элементы пропущены"),
                             errors.join(QLatin1Char('\n')));
    }

    if (normalizedIncoming.isEmpty()) {
        return;
    }

    QSet<QString> existingEditable;
    existingEditable.reserve(m_editableEntries.size());
    for (const FileEntry& entry : m_editableEntries) {
        existingEditable.insert(entry.relativePath.toLower());
    }

    QHash<QString, int> serverIndexByPath;
    serverIndexByPath.reserve(m_readOnlyEntries.size());
    for (int i = 0; i < m_readOnlyEntries.size(); ++i) {
        serverIndexByPath.insert(m_readOnlyEntries[i].relativePath.toLower(), i);
    }

    QStringList duplicates;
    QVector<FileEntry> toAppend;
    toAppend.reserve(normalizedIncoming.size());
    for (const FileEntry& entry : normalizedIncoming) {
        const QString key = entry.relativePath.toLower();
        if (existingEditable.contains(key)) {
            duplicates.append(entry.relativePath);
            continue;
        }

        if (m_mode == DialogMode::Edit && serverIndexByPath.contains(key)) {
            FileEntry &serverEntry = m_readOnlyEntries[serverIndexByPath.value(key)];
            serverEntry.checked = false;
        }

        existingEditable.insert(key);
        FileEntry editableEntry = entry;
        editableEntry.isReadOnly = false;
        editableEntry.source = FileSource::Local;
        toAppend.push_back(editableEntry);
    }

    if (!duplicates.isEmpty()) {
        QMessageBox::information(
            m_dialog,
            QStringLiteral("Дубликаты путей"),
            QStringLiteral("Некоторые элементы уже есть в списке и были пропущены:\n%1").arg(duplicates.join(QLatin1Char('\n'))));
    }

    if (!toAppend.isEmpty()) {
        m_editableEntries += toAppend;
        rebuildTree();
    }
}

void FilesTpAddController::applyModeToUi()
{
    const bool uploadMode = (m_mode == DialogMode::Upload);
    const bool editMode = (m_mode == DialogMode::Edit);
    const bool allowsLocalManagement = uploadMode || editMode;

    m_dialog->pushButtonAddFile->setVisible(allowsLocalManagement);
    m_dialog->pushButtonAddFolder->setVisible(allowsLocalManagement);
    m_dialog->pushButtonDelete->setEnabled(allowsLocalManagement);
    m_dialog->pushButtonDelete->setVisible(allowsLocalManagement);

    if (uploadMode) {
        m_dialog->pushButtonSendOrDonwload->setText(QStringLiteral("Отправить"));
    } else if (editMode) {
        m_dialog->pushButtonSendOrDonwload->setText(QStringLiteral("Изменить"));
    } else {
        m_dialog->pushButtonSendOrDonwload->setText(QStringLiteral("Скачать"));
    }
}
