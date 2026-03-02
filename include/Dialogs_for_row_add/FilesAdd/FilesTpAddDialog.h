#pragma once

#include <QDialog>
#include <memory>

#include "Dialogs_for_row_add/ValueDialogFactory.h"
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
    static constexpr int ResultPrev = 5001;
    static constexpr int ResultNext = 5002;

    explicit FilesTpAddDialog(QWidget* parent = nullptr);
    ~FilesTpAddDialog() override;

    // Режим выбора локальных файлов перед отправкой на сервер.
    void setUploadMode();
    void setUploadMode(const QVector<FileEntry>& readOnlyEntries);

    // Режим выбора серверных файлов для скачивания.
    void setDownloadMode(const QVector<FileEntry>& serverEntries);
    void setEditMode(const QVector<FileEntry>& serverEntries);

    // Результат подтверждения действия пользователем.
    FilesDialogResult result() const;

    static EditResult editForRowCreate(QWidget *parent,
                                       const QString &fieldTitle,
                                       const EditResult &initial,
                                       bool canGoBack,
                                       bool isLast);

private:
    // Владеемые объектом ресурсы диалога.
    std::unique_ptr<FilesTreeModel> m_model;
    std::unique_ptr<FilesTpAddController> m_controller;

    friend class FilesTpAddController;
};
