#pragma once

#include <QDialog>
#include <memory>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"
#include "Dialogs_for_row_add/FilesAdd/ui_FileTPAdd.h"

class FilesTreeModel;
class FilesTpAddController;

// Фасад диалога выбора файлов/папок для upload/download.
// Содержит только инициализацию UI и публичный API запуска режимов.
class FilesTpAddDialog : public QDialog, private Ui::FilesForTpAdd
{
    Q_OBJECT
public:
    explicit FilesTpAddDialog(QWidget* parent = nullptr);
    ~FilesTpAddDialog() override;

    // Режим выбора локальных файлов перед отправкой на сервер.
    void setUploadMode();
    void setUploadMode(const QVector<FileEntry>& readOnlyEntries);

    // Режим выбора серверных файлов для скачивания.
    void setDownloadMode(const QVector<FileEntry>& serverEntries);

    // Результат подтверждения действия пользователем.
    FilesDialogResult result() const;

private:
    // Владеемые объектом ресурсы диалога.
    std::unique_ptr<FilesTreeModel> m_model;
    std::unique_ptr<FilesTpAddController> m_controller;

    friend class FilesTpAddController;
};
