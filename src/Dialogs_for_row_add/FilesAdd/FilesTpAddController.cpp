#include "Dialogs_for_row_add/FilesAdd/FilesTpAddController.h"

#include <QAbstractItemView>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHash>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardItem>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QUuid>

#include "Dialogs_for_row_add/FilesAdd/FilesTpAddDialog.h"
#include "Dialogs_for_row_add/FilesAdd/FilesTreeModel.h"
#include "Dialogs_for_row_add/FilesAdd/LocalFileCollector.h"
#include "Dialogs_for_row_add/FilesAdd/PathNormalizer.h"
#include "Dialogs_for_row_add/FilesAdd/TreeBuilder.h"
#include "Lan/TechProcessFilesDownloadConnector.h"

namespace {
constexpr qint64 kMaxOpenFileBytes = 10LL * 1024LL * 1024LL;
constexpr int kWatchDebounceMs = 1500;
}

FilesTpAddController::FilesTpAddController(FilesTpAddDialog* dialog, FilesTreeModel* model, QObject* parent)
    : QObject(parent)
    , m_dialog(dialog)
    , m_model(model)
{
    connectUi();
    if (m_dialog) {
        m_dialog->installEventFilter(this);
    }
    if (m_model) {
        connect(m_model, &QStandardItemModel::itemChanged, this, &FilesTpAddController::onModelItemChanged);
    }
}

FilesTpAddController::~FilesTpAddController()
{
    stopWatching();
}

void FilesTpAddController::initUploadMode()
{
    initUploadMode({});
}

void FilesTpAddController::initUploadMode(const QVector<FileEntry>& readOnlyEntries)
{
    resetSessionState();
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
    resetSessionState();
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
    resetSessionState();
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

bool FilesTpAddController::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_dialog
        && event
        && event->type() == QEvent::WindowActivate
        && m_mode == DialogMode::Edit
        && !m_activeWatch.watchedPath.isEmpty()
        && !m_activeWatch.replacementCreated) {
        checkWatchedFileForChanges();
    }
    return QObject::eventFilter(watched, event);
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
    enforceOriginChecksLocked();
}

void FilesTpAddController::onUnselectAllClicked()
{
    m_model->setAllChecked(Qt::Unchecked);
    syncReplacementTrackingFromModel();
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

    QStringList removedReplacementKeys;
    for (const QModelIndex &idx : rowsToRemove) {
        if (idx.data(FilesTreeModel::IsReplacementRole).toBool()) {
            removedReplacementKeys.push_back(pathKey(idx.data(FilesTreeModel::RelativePathRole).toString()));
        }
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

    for (const QString &key : removedReplacementKeys) {
        m_pathsWithReplacement.remove(key);
        if (m_activeWatch.relativePathKey == key) {
            stopWatching();
        }
        for (const FileEntry &entry : m_readOnlyEntries) {
            if (pathKey(entry.relativePath) == key) {
                restoreOriginCheckForPath(entry.relativePath);
                break;
            }
        }
        for (const FileEntry &entry : m_editableEntries) {
            if (pathKey(entry.relativePath) == key && !entry.isReplacement) {
                restoreOriginCheckForPath(entry.relativePath);
                break;
            }
        }
    }

    if (!removedReplacementKeys.isEmpty()) {
        rebuildTree();
    }

    syncReplacementTrackingFromModel();
}

void FilesTpAddController::onExcludeCheckedClicked()
{
    m_model->excludeChecked();
    syncReplacementTrackingFromModel();
}

void FilesTpAddController::onSubmitClicked()
{
    if (m_mode == DialogMode::Edit) {
        // Отпускаем watcher до копирования в staging — меньше шансов упереться в блокировку.
        stopWatching();

        QString lockError;
        if (!preflightSelectedFilesReadable(&lockError)) {
            QMessageBox::warning(m_dialog, QStringLiteral("Файл занят"), lockError);
            return;
        }
    }

    m_result.accepted = true;
    m_result.serverFileIdsToDelete.clear();
    m_result.uploadStagingDir.clear();
    const QVector<FileEntry> checkedFiles = m_model->collectCheckedFiles();
    m_result.selectedFiles.clear();
    m_result.selectedFiles.reserve(checkedFiles.size());
    for (const FileEntry& entry : checkedFiles) {
        const bool isEditableForCurrentMode = (m_mode == DialogMode::Edit)
                                                  ? (entry.source == FileSource::Local)
                                                  : !entry.isReadOnly;
        if (isEditableForCurrentMode) {
            FileEntry uploadEntry = entry;
            if (!uploadEntry.localPath.trimmed().isEmpty()) {
                const QFileInfo fi(uploadEntry.localPath);
                if (fi.exists()) {
                    uploadEntry.size = fi.size();
                }
            }
            m_result.selectedFiles.push_back(uploadEntry);
        }
    }

    if (m_mode == DialogMode::Edit) {
        const QVector<FileEntry> allFiles = m_model->collectAllFiles();
        for (const FileEntry &entry : allFiles) {
            if (entry.source == FileSource::Server && !entry.checked && !entry.fileId.trimmed().isEmpty()) {
                m_result.serverFileIdsToDelete.push_back(entry.fileId);
            }
        }

        // Копии вне QTemporaryDir диалога: иначе каталог удалится при закрытии,
        // а async upload ещё читает файлы → delete на сервере без успешного add → 404.
        if (!m_result.selectedFiles.isEmpty()) {
            QString stageError;
            if (!stageSelectedFilesForUpload(&stageError)) {
                QMessageBox::warning(
                    m_dialog,
                    QStringLiteral("Не удалось подготовить файлы"),
                    stageError);
                m_result = FilesDialogResult {};
                return;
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

void FilesTpAddController::onEditOrPreviewClicked()
{
    if (m_mode != DialogMode::Edit && m_mode != DialogMode::Download) {
        return;
    }

    FileEntry selected;
    QString error;
    if (!tryGetSingleSelectedFile(&selected, &error)) {
        QMessageBox::information(m_dialog, QStringLiteral("Выбор файла"), error);
        return;
    }

    if (selected.source == FileSource::Local && !selected.localPath.trimmed().isEmpty()) {
        const QFileInfo localInfo(selected.localPath);
        if (localInfo.exists()) {
            selected.size = localInfo.size();
        }
    }

    if (!validateOpenSize(selected.size, &error)) {
        QMessageBox::warning(m_dialog, QStringLiteral("Размер файла"), error);
        return;
    }

    if (m_mode == DialogMode::Edit && !selected.isReplacement && hasReplacementFor(selected.relativePath)) {
        QMessageBox::information(
            m_dialog,
            QStringLiteral("Редактирование"),
            QStringLiteral("Для этого файла уже есть локальная замена. Удалите её из списка, чтобы редактировать оригинал снова."));
        return;
    }

    if (m_mode == DialogMode::Edit && selected.isReplacement) {
        // Re-open existing replacement for further editing.
        if (selected.localPath.trimmed().isEmpty() || !QFileInfo::exists(selected.localPath)) {
            QMessageBox::warning(m_dialog, QStringLiteral("Редактирование"), QStringLiteral("Локальный файл замены не найден."));
            return;
        }
        if (!openLocalPath(selected.localPath, &error)) {
            QMessageBox::warning(m_dialog, QStringLiteral("Редактирование"), error);
            return;
        }
        startWatchingForEdit(selected.relativePath, selected.localPath);
        m_activeWatch.replacementCreated = true;
        return;
    }

    QString localPath;
    if (selected.source == FileSource::Server) {
        localPath = downloadServerFileToTemp(selected, &error);
    } else {
        localPath = copyLocalFileToTemp(selected, &error);
    }
    if (localPath.isEmpty()) {
        QMessageBox::warning(m_dialog,
                             m_mode == DialogMode::Download ? QStringLiteral("Предпросмотр") : QStringLiteral("Редактирование"),
                             error);
        return;
    }

    if (!openLocalPath(localPath, &error)) {
        QMessageBox::warning(m_dialog,
                             m_mode == DialogMode::Download ? QStringLiteral("Предпросмотр") : QStringLiteral("Редактирование"),
                             error);
        return;
    }

    if (m_mode == DialogMode::Edit) {
        startWatchingForEdit(selected.relativePath, localPath);
    }
}

void FilesTpAddController::onWatchedFileChanged(const QString &path)
{
    Q_UNUSED(path);
    if (!m_watchDebounceTimer) {
        return;
    }
    m_watchDebounceTimer->start(kWatchDebounceMs);
}

void FilesTpAddController::onWatchDebounceTimeout()
{
    checkWatchedFileForChanges();
}

void FilesTpAddController::onModelItemChanged(QStandardItem *item)
{
    if (!item || m_enforcingChecks || m_mode != DialogMode::Edit) {
        return;
    }
    if (item->column() != FilesTreeModel::Name) {
        return;
    }
    if (item->data(FilesTreeModel::IsDirRole).toBool()) {
        return;
    }

    const QString relativePath = item->data(FilesTreeModel::RelativePathRole).toString();
    const QString key = pathKey(relativePath);
    const bool isReplacement = item->data(FilesTreeModel::IsReplacementRole).toBool();

    if (!isReplacement && m_pathsWithReplacement.contains(key) && item->checkState() == Qt::Checked) {
        m_enforcingChecks = true;
        item->setCheckState(Qt::Unchecked);
        m_enforcingChecks = false;
        return;
    }

    if (isReplacement && item->checkState() != Qt::Checked) {
        restoreOriginCheckForPath(relativePath);
        m_pathsWithReplacement.remove(key);
        if (m_activeWatch.relativePathKey == key) {
            stopWatching();
        }
        // Keep unchecked replacement in editable list; sync checked flags.
        for (FileEntry &entry : m_editableEntries) {
            if (pathKey(entry.relativePath) == key && entry.isReplacement) {
                entry.checked = false;
            }
        }
        return;
    }

    if (isReplacement && item->checkState() == Qt::Checked) {
        uncheckOriginsForPath(relativePath);
        m_pathsWithReplacement.insert(key);
        for (FileEntry &entry : m_editableEntries) {
            if (pathKey(entry.relativePath) == key && entry.isReplacement) {
                entry.checked = true;
            }
        }
    }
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
    connect(m_dialog->pushButtonEditOrPreview, &QPushButton::clicked, this, &FilesTpAddController::onEditOrPreviewClicked);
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
    enforceOriginChecksLocked();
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
        existingEditable.insert(pathKey(entry.relativePath));
    }

    QHash<QString, int> serverIndexByPath;
    serverIndexByPath.reserve(m_readOnlyEntries.size());
    for (int i = 0; i < m_readOnlyEntries.size(); ++i) {
        serverIndexByPath.insert(pathKey(m_readOnlyEntries[i].relativePath), i);
    }

    QStringList duplicates;
    QVector<FileEntry> toAppend;
    toAppend.reserve(normalizedIncoming.size());
    for (const FileEntry& entry : normalizedIncoming) {
        const QString key = pathKey(entry.relativePath);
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
        editableEntry.isReplacement = false;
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
    const bool downloadMode = (m_mode == DialogMode::Download);
    const bool allowsLocalManagement = uploadMode || editMode;
    const bool allowsOpen = editMode || downloadMode;

    m_dialog->pushButtonAddFile->setVisible(allowsLocalManagement);
    m_dialog->pushButtonAddFolder->setVisible(allowsLocalManagement);
    m_dialog->pushButtonDelete->setEnabled(allowsLocalManagement);
    m_dialog->pushButtonDelete->setVisible(allowsLocalManagement);
    m_dialog->pushButtonEditOrPreview->setVisible(allowsOpen);
    m_dialog->pushButtonEditOrPreview->setEnabled(allowsOpen);

    if (uploadMode) {
        m_dialog->pushButtonSendOrDonwload->setText(QStringLiteral("Отправить"));
    } else if (editMode) {
        m_dialog->pushButtonSendOrDonwload->setText(QStringLiteral("Изменить"));
        m_dialog->pushButtonEditOrPreview->setText(QStringLiteral("Редактировать"));
    } else {
        m_dialog->pushButtonSendOrDonwload->setText(QStringLiteral("Скачать"));
        m_dialog->pushButtonEditOrPreview->setText(QStringLiteral("Предпросмотр"));
    }
}

void FilesTpAddController::resetSessionState()
{
    stopWatching();
    m_pathsWithReplacement.clear();
    m_sessionTempDir.reset();
    m_activeWatch = OpenWatchSession {};
}

void FilesTpAddController::ensureSessionServices()
{
    if (!m_previewDownloadConnector) {
        m_previewDownloadConnector = new TechProcessFilesDownloadConnector(this);
        if (m_dialog) {
            m_previewDownloadConnector->setDialogParent(m_dialog);
        }
    }
    if (!m_fileWatcher) {
        m_fileWatcher = new QFileSystemWatcher(this);
        connect(m_fileWatcher, &QFileSystemWatcher::fileChanged, this, &FilesTpAddController::onWatchedFileChanged);
    }
    if (!m_watchDebounceTimer) {
        m_watchDebounceTimer = new QTimer(this);
        m_watchDebounceTimer->setSingleShot(true);
        connect(m_watchDebounceTimer, &QTimer::timeout, this, &FilesTpAddController::onWatchDebounceTimeout);
    }
}

bool FilesTpAddController::tryGetSingleSelectedFile(FileEntry *outEntry, QString *errorText) const
{
    if (!outEntry) {
        return false;
    }
    QItemSelectionModel *selectionModel = m_dialog ? m_dialog->treeViewFolders->selectionModel() : nullptr;
    if (!selectionModel) {
        if (errorText) {
            *errorText = QStringLiteral("Нет выделения.");
        }
        return false;
    }

    const QModelIndexList rows = selectionModel->selectedRows(FilesTreeModel::Name);
    if (rows.size() != 1) {
        if (errorText) {
            *errorText = QStringLiteral("Выберите ровно один файл.");
        }
        return false;
    }

    const QModelIndex &idx = rows.first();
    if (idx.data(FilesTreeModel::IsDirRole).toBool()) {
        if (errorText) {
            *errorText = QStringLiteral("Папки открывать нельзя. Выберите файл.");
        }
        return false;
    }

    outEntry->relativePath = idx.data(FilesTreeModel::RelativePathRole).toString();
    outEntry->localPath = idx.data(FilesTreeModel::LocalPathRole).toString();
    outEntry->fileId = idx.data(FilesTreeModel::FileIdRole).toString();
    outEntry->size = idx.data(FilesTreeModel::FileSizeRole).toLongLong();
    outEntry->mime = idx.data(FilesTreeModel::MimeRole).toString();
    outEntry->source = static_cast<FileSource>(idx.data(FilesTreeModel::SourceRole).toInt());
    outEntry->isReadOnly = idx.data(FilesTreeModel::IsReadOnlyRole).toBool();
    outEntry->checked = (idx.flags() & Qt::ItemIsUserCheckable)
                            ? (static_cast<Qt::CheckState>(idx.data(Qt::CheckStateRole).toInt()) == Qt::Checked)
                            : true;
    outEntry->displayName = idx.data(FilesTreeModel::DisplayNameRole).toString();
    outEntry->isReplacement = idx.data(FilesTreeModel::IsReplacementRole).toBool();
    return true;
}

bool FilesTpAddController::validateOpenSize(qint64 size, QString *errorText) const
{
    if (size <= 0) {
        if (errorText) {
            *errorText = QStringLiteral("Размер файла неизвестен или равен нулю. Открытие заблокировано.");
        }
        return false;
    }
    if (size > kMaxOpenFileBytes) {
        if (errorText) {
            *errorText = QStringLiteral("Файл больше 10 МБ. Открытие заблокировано.");
        }
        return false;
    }
    return true;
}

bool FilesTpAddController::hasReplacementFor(const QString &relativePath) const
{
    const QString key = pathKey(relativePath);
    for (const FileEntry &entry : m_editableEntries) {
        if (entry.isReplacement && pathKey(entry.relativePath) == key) {
            return true;
        }
    }
    return false;
}

QString FilesTpAddController::ensureSessionTempDir(QString *errorText)
{
    if (!m_sessionTempDir) {
        m_sessionTempDir = std::make_unique<QTemporaryDir>();
    }
    if (!m_sessionTempDir->isValid()) {
        if (errorText) {
            *errorText = QStringLiteral("Не удалось создать временную папку сессии.");
        }
        return {};
    }
    return m_sessionTempDir->path();
}

QString FilesTpAddController::downloadServerFileToTemp(const FileEntry &entry, QString *errorText)
{
    ensureSessionServices();
    const QString tempRoot = ensureSessionTempDir(errorText);
    if (tempRoot.isEmpty()) {
        return {};
    }
    if (entry.fileId.trimmed().isEmpty()) {
        if (errorText) {
            *errorText = QStringLiteral("У файла нет идентификатора на сервере.");
        }
        return {};
    }

    QString downloadError;
    bool finishedOk = false;
    QEventLoop loop;
    const auto finishedConn = connect(
        m_previewDownloadConnector,
        &TechProcessFilesDownloadConnector::downloadFinished,
        &loop,
        [&](const QString &) {
            finishedOk = true;
            loop.quit();
        });
    const auto errorConn = connect(
        m_previewDownloadConnector,
        &TechProcessFilesDownloadConnector::downloadError,
        &loop,
        [&](const QString &message) {
            downloadError = message;
            finishedOk = false;
            loop.quit();
        });

    m_dialog->pushButtonEditOrPreview->setEnabled(false);
    m_previewDownloadConnector->downloadFiles({ entry }, tempRoot);
    loop.exec();
    m_dialog->pushButtonEditOrPreview->setEnabled(true);

    disconnect(finishedConn);
    disconnect(errorConn);

    if (!finishedOk) {
        if (errorText) {
            *errorText = downloadError.isEmpty() ? QStringLiteral("Не удалось скачать файл.") : downloadError;
        }
        return {};
    }

    const QString filePath = QDir(tempRoot).filePath(entry.relativePath);
    if (!QFileInfo::exists(filePath)) {
        if (errorText) {
            *errorText = QStringLiteral("Скачанный файл не найден: %1").arg(filePath);
        }
        return {};
    }
    return QFileInfo(filePath).absoluteFilePath();
}

QString FilesTpAddController::copyLocalFileToTemp(const FileEntry &entry, QString *errorText)
{
    const QString tempRoot = ensureSessionTempDir(errorText);
    if (tempRoot.isEmpty()) {
        return {};
    }
    if (entry.localPath.trimmed().isEmpty() || !QFileInfo::exists(entry.localPath)) {
        if (errorText) {
            *errorText = QStringLiteral("Локальный файл не найден.");
        }
        return {};
    }

    const QString targetPath = QDir(tempRoot).filePath(entry.relativePath);
    const QFileInfo targetInfo(targetPath);
    if (!QDir().mkpath(targetInfo.absolutePath())) {
        if (errorText) {
            *errorText = QStringLiteral("Не удалось создать папку для копии файла.");
        }
        return {};
    }
    if (QFile::exists(targetPath) && !QFile::remove(targetPath)) {
        if (errorText) {
            *errorText = QStringLiteral("Не удалось перезаписать временную копию файла.");
        }
        return {};
    }
    if (!QFile::copy(entry.localPath, targetPath)) {
        if (errorText) {
            *errorText = QStringLiteral("Не удалось скопировать файл во временную папку.");
        }
        return {};
    }
    return QFileInfo(targetPath).absoluteFilePath();
}

bool FilesTpAddController::openLocalPath(const QString &localPath, QString *errorText) const
{
    if (localPath.trimmed().isEmpty() || !QFileInfo::exists(localPath)) {
        if (errorText) {
            *errorText = QStringLiteral("Файл для открытия не найден.");
        }
        return false;
    }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(localPath))) {
        if (errorText) {
            *errorText = QStringLiteral("Не удалось открыть файл приложением по умолчанию.");
        }
        return false;
    }
    return true;
}

void FilesTpAddController::startWatchingForEdit(const QString &relativePath, const QString &watchedPath)
{
    ensureSessionServices();
    stopWatching();

    const QFileInfo info(watchedPath);
    m_activeWatch.relativePathKey = pathKey(relativePath);
    m_activeWatch.watchedPath = QFileInfo(watchedPath).absoluteFilePath();
    m_activeWatch.baselineSize = info.size();
    m_activeWatch.baselineMtime = info.lastModified();
    m_activeWatch.replacementCreated = false;

    if (!m_fileWatcher->files().contains(m_activeWatch.watchedPath)) {
        m_fileWatcher->addPath(m_activeWatch.watchedPath);
    }
}

void FilesTpAddController::stopWatching()
{
    if (m_watchDebounceTimer) {
        m_watchDebounceTimer->stop();
    }
    if (m_fileWatcher) {
        const QStringList files = m_fileWatcher->files();
        if (!files.isEmpty()) {
            m_fileWatcher->removePaths(files);
        }
    }
    m_activeWatch = OpenWatchSession {};
}

void FilesTpAddController::checkWatchedFileForChanges()
{
    if (m_mode != DialogMode::Edit || m_activeWatch.watchedPath.isEmpty() || m_activeWatch.replacementCreated) {
        return;
    }

    const QFileInfo info(m_activeWatch.watchedPath);
    if (!info.exists()) {
        // Some editors replace via rename; re-add watch if file reappears shortly.
        if (m_fileWatcher && !m_fileWatcher->files().contains(m_activeWatch.watchedPath)) {
            QTimer::singleShot(300, this, [this]() {
                if (!m_activeWatch.watchedPath.isEmpty() && QFileInfo::exists(m_activeWatch.watchedPath)) {
                    m_fileWatcher->addPath(m_activeWatch.watchedPath);
                    checkWatchedFileForChanges();
                }
            });
        }
        return;
    }

    if (info.size() == m_activeWatch.baselineSize && info.lastModified() == m_activeWatch.baselineMtime) {
        return;
    }

    commitReplacementFromWatch();
}

void FilesTpAddController::commitReplacementFromWatch()
{
    if (m_activeWatch.watchedPath.isEmpty() || m_activeWatch.relativePathKey.isEmpty()) {
        return;
    }

    const QFileInfo info(m_activeWatch.watchedPath);
    if (!info.exists()) {
        return;
    }

    // Recover original relativePath from entries.
    QString relativePath;
    for (const FileEntry &entry : m_readOnlyEntries) {
        if (pathKey(entry.relativePath) == m_activeWatch.relativePathKey) {
            relativePath = entry.relativePath;
            break;
        }
    }
    if (relativePath.isEmpty()) {
        for (const FileEntry &entry : m_editableEntries) {
            if (pathKey(entry.relativePath) == m_activeWatch.relativePathKey && !entry.isReplacement) {
                relativePath = entry.relativePath;
                break;
            }
        }
    }
    if (relativePath.isEmpty()) {
        relativePath = QFileInfo(m_activeWatch.watchedPath).fileName();
    }

    const QDateTime now = QDateTime::currentDateTime();
    FileEntry replacement;
    replacement.relativePath = relativePath;
    replacement.localPath = m_activeWatch.watchedPath;
    replacement.size = info.size();
    replacement.source = FileSource::Local;
    replacement.checked = true;
    replacement.isReadOnly = false;
    replacement.isReplacement = true;
    replacement.displayName = makeReplacementDisplayName(relativePath, now);

    uncheckOriginsForPath(relativePath);

    // Replace existing replacement for this path if any.
    QVector<FileEntry> kept;
    kept.reserve(m_editableEntries.size() + 1);
    for (const FileEntry &entry : m_editableEntries) {
        if (pathKey(entry.relativePath) == m_activeWatch.relativePathKey && entry.isReplacement) {
            continue;
        }
        kept.push_back(entry);
    }
    kept.push_back(replacement);
    m_editableEntries = kept;
    m_pathsWithReplacement.insert(m_activeWatch.relativePathKey);
    m_activeWatch.replacementCreated = true;
    m_activeWatch.baselineSize = info.size();
    m_activeWatch.baselineMtime = info.lastModified();

    rebuildTree();
}

void FilesTpAddController::uncheckOriginsForPath(const QString &relativePath)
{
    const QString key = pathKey(relativePath);
    for (FileEntry &entry : m_readOnlyEntries) {
        if (pathKey(entry.relativePath) == key) {
            entry.checked = false;
        }
    }
    for (FileEntry &entry : m_editableEntries) {
        if (pathKey(entry.relativePath) == key && !entry.isReplacement) {
            entry.checked = false;
        }
    }

    if (!m_model) {
        return;
    }

    m_enforcingChecks = true;
    const auto visit = [&](auto &&self, QStandardItem *item) -> void {
        if (!item) {
            return;
        }
        if (!item->data(FilesTreeModel::IsDirRole).toBool()) {
            if (pathKey(item->data(FilesTreeModel::RelativePathRole).toString()) == key
                && !item->data(FilesTreeModel::IsReplacementRole).toBool()
                && (item->flags() & Qt::ItemIsUserCheckable)) {
                item->setCheckState(Qt::Unchecked);
            }
        }
        for (int row = 0; row < item->rowCount(); ++row) {
            self(self, item->child(row, FilesTreeModel::Name));
        }
    };
    for (int row = 0; row < m_model->rowCount(); ++row) {
        visit(visit, m_model->item(row, FilesTreeModel::Name));
    }
    m_enforcingChecks = false;
}

void FilesTpAddController::restoreOriginCheckForPath(const QString &relativePath)
{
    const QString key = pathKey(relativePath);
    for (FileEntry &entry : m_readOnlyEntries) {
        if (pathKey(entry.relativePath) == key) {
            entry.checked = true;
        }
    }
    for (FileEntry &entry : m_editableEntries) {
        if (pathKey(entry.relativePath) == key && !entry.isReplacement) {
            entry.checked = true;
        }
    }

    if (!m_model) {
        return;
    }

    m_enforcingChecks = true;
    const auto visit = [&](auto &&self, QStandardItem *item) -> void {
        if (!item) {
            return;
        }
        if (!item->data(FilesTreeModel::IsDirRole).toBool()) {
            if (pathKey(item->data(FilesTreeModel::RelativePathRole).toString()) == key
                && !item->data(FilesTreeModel::IsReplacementRole).toBool()
                && (item->flags() & Qt::ItemIsUserCheckable)) {
                item->setCheckState(Qt::Checked);
            }
        }
        for (int row = 0; row < item->rowCount(); ++row) {
            self(self, item->child(row, FilesTreeModel::Name));
        }
    };
    for (int row = 0; row < m_model->rowCount(); ++row) {
        visit(visit, m_model->item(row, FilesTreeModel::Name));
    }
    m_enforcingChecks = false;
}

void FilesTpAddController::syncReplacementTrackingFromModel()
{
    if (!m_model) {
        return;
    }

    m_pathsWithReplacement.clear();
    QSet<QString> uncheckedReplacements;

    const QVector<FileEntry> all = m_model->collectAllFiles();
    QVector<FileEntry> editableOnly;
    for (const FileEntry &entry : all) {
        if (entry.source == FileSource::Local) {
            editableOnly.push_back(entry);
            if (entry.isReplacement && entry.checked) {
                m_pathsWithReplacement.insert(pathKey(entry.relativePath));
            }
            if (entry.isReplacement && !entry.checked) {
                uncheckedReplacements.insert(pathKey(entry.relativePath));
            }
        }
    }

    if (m_mode == DialogMode::Edit) {
        m_editableEntries = editableOnly;
        for (const FileEntry &entry : all) {
            if (entry.source == FileSource::Server) {
                for (FileEntry &serverEntry : m_readOnlyEntries) {
                    if (pathKey(serverEntry.relativePath) == pathKey(entry.relativePath)) {
                        serverEntry.checked = entry.checked;
                    }
                }
            }
        }
        for (const QString &key : uncheckedReplacements) {
            if (!m_pathsWithReplacement.contains(key)) {
                // Find original relative path for restore.
                for (const FileEntry &entry : all) {
                    if (pathKey(entry.relativePath) == key) {
                        restoreOriginCheckForPath(entry.relativePath);
                        break;
                    }
                }
            }
        }
    }

    enforceOriginChecksLocked();
}

void FilesTpAddController::enforceOriginChecksLocked()
{
    if (!m_model || m_pathsWithReplacement.isEmpty()) {
        return;
    }

    m_enforcingChecks = true;
    const auto visit = [&](auto &&self, QStandardItem *item) -> void {
        if (!item) {
            return;
        }
        if (!item->data(FilesTreeModel::IsDirRole).toBool()) {
            const QString key = pathKey(item->data(FilesTreeModel::RelativePathRole).toString());
            if (m_pathsWithReplacement.contains(key)
                && !item->data(FilesTreeModel::IsReplacementRole).toBool()
                && (item->flags() & Qt::ItemIsUserCheckable)
                && item->checkState() != Qt::Unchecked) {
                item->setCheckState(Qt::Unchecked);
            }
        }
        for (int row = 0; row < item->rowCount(); ++row) {
            self(self, item->child(row, FilesTreeModel::Name));
        }
    };
    for (int row = 0; row < m_model->rowCount(); ++row) {
        visit(visit, m_model->item(row, FilesTreeModel::Name));
    }
    m_enforcingChecks = false;
}

bool FilesTpAddController::preflightSelectedFilesReadable(QString *errorText) const
{
    if (!m_model) {
        return true;
    }
    const QVector<FileEntry> checked = m_model->collectCheckedFiles();
    for (const FileEntry &entry : checked) {
        if (entry.source != FileSource::Local) {
            continue;
        }
        if (entry.localPath.trimmed().isEmpty()) {
            if (errorText) {
                *errorText = QStringLiteral("У выбранного файла нет локального пути: %1").arg(entry.relativePath);
            }
            return false;
        }
        QFile file(entry.localPath);
        if (!file.open(QIODevice::ReadOnly)) {
            if (errorText) {
                *errorText = QStringLiteral(
                    "Не удалось прочитать файл «%1». Закройте его в редакторе и повторите.")
                                 .arg(QFileInfo(entry.localPath).fileName());
            }
            return false;
        }
        file.close();
    }
    return true;
}

bool FilesTpAddController::copyFileContents(const QString &sourcePath, const QString &targetPath, QString *errorText)
{
    QFile in(sourcePath);
    if (!in.open(QIODevice::ReadOnly)) {
        if (errorText) {
            *errorText = QStringLiteral(
                "Не удалось прочитать «%1». Закройте файл в редакторе и повторите.")
                             .arg(QFileInfo(sourcePath).fileName());
        }
        return false;
    }

    const QFileInfo targetInfo(targetPath);
    if (!QDir().mkpath(targetInfo.absolutePath())) {
        if (errorText) {
            *errorText = QStringLiteral("Не удалось создать папку staging: %1").arg(targetInfo.absolutePath());
        }
        return false;
    }
    if (QFile::exists(targetPath) && !QFile::remove(targetPath)) {
        if (errorText) {
            *errorText = QStringLiteral("Не удалось перезаписать staging-файл: %1").arg(targetPath);
        }
        return false;
    }

    QFile out(targetPath);
    if (!out.open(QIODevice::WriteOnly)) {
        if (errorText) {
            *errorText = QStringLiteral("Не удалось записать staging-файл: %1").arg(targetPath);
        }
        return false;
    }

    constexpr qint64 kChunk = 1024 * 1024;
    while (!in.atEnd()) {
        const QByteArray chunk = in.read(kChunk);
        if (chunk.isEmpty() && in.error() != QFile::NoError) {
            out.remove();
            if (errorText) {
                *errorText = QStringLiteral("Ошибка чтения при копировании в staging: %1").arg(sourcePath);
            }
            return false;
        }
        if (out.write(chunk) != chunk.size()) {
            out.remove();
            if (errorText) {
                *errorText = QStringLiteral("Ошибка записи при копировании в staging: %1").arg(targetPath);
            }
            return false;
        }
    }
    return true;
}

bool FilesTpAddController::stageSelectedFilesForUpload(QString *errorText)
{
    if (m_result.selectedFiles.isEmpty()) {
        return true;
    }

    const QString stagingRoot = QDir::temp().filePath(
        QStringLiteral("tp_edit_stage_%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
    if (!QDir().mkpath(stagingRoot)) {
        if (errorText) {
            *errorText = QStringLiteral("Не удалось создать staging-каталог для отправки файлов.");
        }
        return false;
    }

    QVector<FileEntry> staged;
    staged.reserve(m_result.selectedFiles.size());
    for (const FileEntry &entry : m_result.selectedFiles) {
        if (entry.localPath.trimmed().isEmpty()) {
            QDir(stagingRoot).removeRecursively();
            if (errorText) {
                *errorText = QStringLiteral("Пустой localPath у файла %1").arg(entry.relativePath);
            }
            return false;
        }

        const QString targetPath = QDir(stagingRoot).filePath(entry.relativePath);
        QString copyError;
        if (!copyFileContents(entry.localPath, targetPath, &copyError)) {
            QDir(stagingRoot).removeRecursively();
            if (errorText) {
                *errorText = copyError;
            }
            return false;
        }

        FileEntry copy = entry;
        copy.localPath = QFileInfo(targetPath).absoluteFilePath();
        copy.size = QFileInfo(copy.localPath).size();
        if (copy.size <= 0) {
            QDir(stagingRoot).removeRecursively();
            if (errorText) {
                *errorText = QStringLiteral(
                    "Staging-копия файла «%1» пустая. Закройте редактор, сохраните файл и повторите.")
                                 .arg(QFileInfo(entry.localPath).fileName());
            }
            return false;
        }
        staged.push_back(copy);
    }

    m_result.selectedFiles = staged;
    m_result.uploadStagingDir = stagingRoot;
    return true;
}

QString FilesTpAddController::pathKey(const QString &relativePath)
{
    return relativePath.trimmed().toLower();
}

QString FilesTpAddController::makeReplacementDisplayName(const QString &relativePath, const QDateTime &when)
{
    const int slash = relativePath.lastIndexOf('/');
    const QString baseName = slash >= 0 ? relativePath.mid(slash + 1) : relativePath;
    return QStringLiteral("%1  ·  %2").arg(baseName, when.toString(QStringLiteral("dd.MM.yyyy HH:mm")));
}
