#pragma once

#include <QModelIndexList>
#include <QSet>
#include <QStandardItemModel>
#include <QVector>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"

class QStandardItem;

// Модель дерева файлов с tri-state выбором и доменными метаданными в UserRole.
class FilesTreeModel : public QStandardItemModel
{
public:
    // Колонки, отображаемые в QTreeView.
    enum Column {
        Name = 0,
        Size,
        Mime,
        Role,
        Source,
        ColumnCount
    };

    // Пользовательские роли для хранения метаданных узла.
    enum ItemRole {
        RelativePathRole = Qt::UserRole + 1,
        LocalPathRole,
        FileIdRole,
        IsDirRole,
        IsReadOnlyRole,
        SourceRole,
        FileSizeRole,
        MimeRole,
        DisplayNameRole,
        IsReplacementRole
        // FileRoleRole // file_role временно отключен.
    };

    explicit FilesTreeModel(QObject* parent = nullptr);

    // Полностью очищает модель и выставляет заголовки колонок.
    void clearAndSetupHeaders();

    // Массово проставляет состояние check-box всем checkable-узлам.
    void setAllChecked(Qt::CheckState state);

    // Быстрое исключение: эквивалент "снять выбор везде".
    void excludeChecked();

    // Удаляет выбранные строки из модели (используется в upload-режиме).
    void removeSelected(const QModelIndexList& selectedRows, bool removeReadOnly = false);

    // Сбор всех файлов из модели независимо от check-state.
    QVector<FileEntry> collectAllFiles() const;

    // Сбор только выбранных (checked) файлов.
    QVector<FileEntry> collectCheckedFiles() const;

    // Возвращает relative_path файлов, которые присутствуют в дереве, но сняты пользователем.
    QSet<QString> collectExcludedRelativePaths() const;

private:
    // Защита от рекурсивных itemChanged при массовой смене check-state.
    bool m_updatingCheckStates = false;

    // Определяет, что элемент является папкой (виртуальный или реальный узел дерева).
    static bool isDirectoryItem(const QStandardItem* item);

    // Преобразует узел-файл модели в доменную структуру FileEntry.
    static FileEntry entryFromItem(const QStandardItem* item);

    // Обработчик tri-state логики при ручной смене check-box пользователем.
    void onItemChanged(QStandardItem* item);

    // Рекурсивно проталкивает check-state по поддереву вниз.
    void setCheckStateDown(QStandardItem* root, Qt::CheckState state);

    // Пересчитывает состояние предков (Checked/Unchecked/PartiallyChecked).
    void updateAncestorsState(QStandardItem* item);

    // Рекурсивный сбор файлов из дерева с опциональной фильтрацией по checked.
    void collectFilesRecursive(const QStandardItem* item, QVector<FileEntry>* out, bool onlyChecked) const;
};
