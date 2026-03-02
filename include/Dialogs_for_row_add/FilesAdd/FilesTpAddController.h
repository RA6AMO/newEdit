#pragma once

#include <QObject>
#include <QVector>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"

class FilesTpAddDialog;
class FilesTreeModel;

// Контроллер диалога: связывает UI-кнопки, модель и сервисы сбора/нормализации файлов.
class FilesTpAddController : public QObject
{
    Q_OBJECT
public:
    // dialog/model не владеются контроллером и живут дольше него.
    FilesTpAddController(FilesTpAddDialog* dialog, FilesTreeModel* model, QObject* parent = nullptr);

    // Инициализирует upload-режим: очистка состояния и подготовка UI.
    void initUploadMode();
    void initUploadMode(const QVector<FileEntry>& readOnlyEntries);

    // Инициализирует download-режим из серверного списка метаданных.
    void initDownloadMode(const QVector<FileEntry>& serverEntries);
    void initEditMode(const QVector<FileEntry>& serverEntries);

    // Последний собранный результат подтверждения.
    FilesDialogResult result() const;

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

private:
    // Ссылки на слой представления и модель.
    FilesTpAddDialog* m_dialog = nullptr;
    FilesTreeModel* m_model = nullptr;

    // Текущий режим работы и накопленные данные.
    DialogMode m_mode = DialogMode::Upload;
    FilesDialogResult m_result;
    QVector<FileEntry> m_editableEntries;
    QVector<FileEntry> m_readOnlyEntries;

    // Технические методы orchestration.
    void connectUi();
    void rebuildTree();
    void mergeEditableEntries(const QVector<FileEntry>& incoming);
    void applyModeToUi();
};
