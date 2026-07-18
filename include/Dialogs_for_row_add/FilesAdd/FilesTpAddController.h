#pragma once

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVector>
#include <memory>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"

class FilesTpAddDialog;
class FilesTreeModel;
class QEvent;
class QFileSystemWatcher;
class QStandardItem;
class QTemporaryDir;
class QTimer;
class TechProcessFilesDownloadConnector;

// Контроллер диалога: связывает UI-кнопки, модель и сервисы сбора/нормализации файлов.
class FilesTpAddController : public QObject
{
    Q_OBJECT
public:
    // dialog/model не владеются контроллером и живут дольше него.
    FilesTpAddController(FilesTpAddDialog* dialog, FilesTreeModel* model, QObject* parent = nullptr);
    ~FilesTpAddController() override;

    // Инициализирует upload-режим: очистка состояния и подготовка UI.
    void initUploadMode();
    void initUploadMode(const QVector<FileEntry>& readOnlyEntries);

    // Инициализирует download-режим из серверного списка метаданных.
    void initDownloadMode(const QVector<FileEntry>& serverEntries);
    void initEditMode(const QVector<FileEntry>& serverEntries);

    // Последний собранный результат подтверждения.
    FilesDialogResult result() const;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    // Действия UI.
    void onAddFilesClicked();
    void onAddFolderClicked();
    void onSelectAllClicked();
    void onUnselectAllClicked();
    void onDeleteSelectedClicked();
    void onExcludeCheckedClicked();
    void onSubmitClicked();
    void onCancelClicked();
    void onBackClicked();
    void onEditOrPreviewClicked();
    void onWatchedFileChanged(const QString &path);
    void onWatchDebounceTimeout();
    void onModelItemChanged(QStandardItem *item);

private:
    struct OpenWatchSession {
        QString relativePathKey;
        QString watchedPath;
        qint64 baselineSize = 0;
        QDateTime baselineMtime;
        bool replacementCreated = false;
    };

    // Ссылки на слой представления и модель.
    FilesTpAddDialog* m_dialog = nullptr;
    FilesTreeModel* m_model = nullptr;

    // Текущий режим работы и накопленные данные.
    DialogMode m_mode = DialogMode::Upload;
    FilesDialogResult m_result;
    QVector<FileEntry> m_editableEntries;
    QVector<FileEntry> m_readOnlyEntries;

    std::unique_ptr<QTemporaryDir> m_sessionTempDir;
    TechProcessFilesDownloadConnector *m_previewDownloadConnector = nullptr;
    QFileSystemWatcher *m_fileWatcher = nullptr;
    QTimer *m_watchDebounceTimer = nullptr;
    OpenWatchSession m_activeWatch;
    QSet<QString> m_pathsWithReplacement;
    bool m_enforcingChecks = false;

    // Технические методы orchestration.
    void connectUi();
    void rebuildTree();
    void mergeEditableEntries(const QVector<FileEntry>& incoming);
    void applyModeToUi();
    void resetSessionState();
    void ensureSessionServices();

    bool tryGetSingleSelectedFile(FileEntry *outEntry, QString *errorText) const;
    bool validateOpenSize(qint64 size, QString *errorText) const;
    bool hasReplacementFor(const QString &relativePath) const;
    QString ensureSessionTempDir(QString *errorText);
    QString downloadServerFileToTemp(const FileEntry &entry, QString *errorText);
    QString copyLocalFileToTemp(const FileEntry &entry, QString *errorText);
    bool openLocalPath(const QString &localPath, QString *errorText) const;
    void startWatchingForEdit(const QString &relativePath, const QString &watchedPath);
    void stopWatching();
    void checkWatchedFileForChanges();
    void commitReplacementFromWatch();
    void uncheckOriginsForPath(const QString &relativePath);
    void restoreOriginCheckForPath(const QString &relativePath);
    void syncReplacementTrackingFromModel();
    void enforceOriginChecksLocked();
    bool preflightSelectedFilesReadable(QString *errorText) const;
    bool stageSelectedFilesForUpload(QString *errorText);
    static bool copyFileContents(const QString &sourcePath, const QString &targetPath, QString *errorText);
    static QString pathKey(const QString &relativePath);
    static QString makeReplacementDisplayName(const QString &relativePath, const QDateTime &when);
};
