#include "Dialogs_for_row_add/FilesAdd/FilesTreeModel.h"

#include <algorithm>
#include <QStandardItem>

FilesTreeModel::FilesTreeModel(QObject* parent)
    : QStandardItemModel(parent)
{
    clearAndSetupHeaders();
    connect(this, &QStandardItemModel::itemChanged, this, [this](QStandardItem* item) { onItemChanged(item); });
}

void FilesTreeModel::clearAndSetupHeaders()
{
    clear();
    setColumnCount(ColumnCount);
    setHorizontalHeaderLabels(
        { QStringLiteral("Имя"), QStringLiteral("Размер"), QStringLiteral("MIME"), QStringLiteral("Роль"), QStringLiteral("Источник") });
}

void FilesTreeModel::setAllChecked(Qt::CheckState state)
{
    m_updatingCheckStates = true;
    for (int row = 0; row < rowCount(); ++row) {
        QStandardItem* root = item(row, Name);
        if (!root || !(root->flags() & Qt::ItemIsUserCheckable)) {
            continue;
        }
        setCheckStateDown(root, state);
    }
    m_updatingCheckStates = false;
}

void FilesTreeModel::excludeChecked()
{
    setAllChecked(Qt::Unchecked);
}

void FilesTreeModel::removeSelected(const QModelIndexList& selectedRows, bool removeReadOnly)
{
    if (selectedRows.isEmpty()) {
        return;
    }

    QVector<QPersistentModelIndex> persistentRows;
    persistentRows.reserve(selectedRows.size());
    for (const QModelIndex& index : selectedRows) {
        if (index.column() != Name) {
            continue;
        }
        persistentRows.push_back(QPersistentModelIndex(index));
    }

    std::sort(persistentRows.begin(), persistentRows.end(), [](const QPersistentModelIndex& lhs, const QPersistentModelIndex& rhs) {
        if (lhs.parent() == rhs.parent()) {
            return lhs.row() > rhs.row();
        }
        return lhs.row() > rhs.row();
    });

    for (const QPersistentModelIndex& idx : persistentRows) {
        if (!idx.isValid()) {
            continue;
        }
        QStandardItem* rowNameItem = itemFromIndex(idx);
        if (!rowNameItem) {
            continue;
        }

        const bool isReadOnly = rowNameItem->data(IsReadOnlyRole).toBool();
        if (isReadOnly && !removeReadOnly) {
            continue;
        }

        removeRow(idx.row(), idx.parent());
    }
}

QVector<FileEntry> FilesTreeModel::collectAllFiles() const
{
    QVector<FileEntry> out;
    for (int row = 0; row < rowCount(); ++row) {
        const QStandardItem* root = item(row, Name);
        if (!root) {
            continue;
        }
        collectFilesRecursive(root, &out, false);
    }
    return out;
}

QVector<FileEntry> FilesTreeModel::collectCheckedFiles() const
{
    QVector<FileEntry> out;
    for (int row = 0; row < rowCount(); ++row) {
        const QStandardItem* root = item(row, Name);
        if (!root) {
            continue;
        }
        collectFilesRecursive(root, &out, true);
    }
    return out;
}

QSet<QString> FilesTreeModel::collectExcludedRelativePaths() const
{
    QSet<QString> excluded;
    const QVector<FileEntry> all = collectAllFiles();
    for (const FileEntry& entry : all) {
        if (!entry.isReadOnly && !entry.checked) {
            excluded.insert(entry.relativePath);
        }
    }
    return excluded;
}

bool FilesTreeModel::isDirectoryItem(const QStandardItem* item)
{
    if (!item) {
        return false;
    }
    return item->data(IsDirRole).toBool();
}

FileEntry FilesTreeModel::entryFromItem(const QStandardItem* item)
{
    FileEntry entry;
    if (!item) {
        return entry;
    }

    entry.relativePath = item->data(RelativePathRole).toString();
    entry.localPath = item->data(LocalPathRole).toString();
    entry.fileId = item->data(FileIdRole).toString();
    entry.size = item->data(FileSizeRole).toLongLong();
    entry.mime = item->data(MimeRole).toString();
    // entry.fileRole = item->data(FileRoleRole).toString(); // file_role временно отключен.
    entry.source = static_cast<FileSource>(item->data(SourceRole).toInt());
    entry.isReadOnly = item->data(IsReadOnlyRole).toBool();
    entry.checked = (item->flags() & Qt::ItemIsUserCheckable) ? (item->checkState() == Qt::Checked) : true;
    entry.displayName = item->data(DisplayNameRole).toString();
    entry.isReplacement = item->data(IsReplacementRole).toBool();
    return entry;
}

void FilesTreeModel::onItemChanged(QStandardItem* item)
{
    if (!item || item->column() != Name || m_updatingCheckStates || !(item->flags() & Qt::ItemIsUserCheckable)) {
        return;
    }

    m_updatingCheckStates = true;
    setCheckStateDown(item, item->checkState());
    updateAncestorsState(item);
    m_updatingCheckStates = false;
}

void FilesTreeModel::setCheckStateDown(QStandardItem* root, Qt::CheckState state)
{
    if (!root) {
        return;
    }

    if (root->flags() & Qt::ItemIsUserCheckable) {
        root->setCheckState(state);
    }

    for (int row = 0; row < root->rowCount(); ++row) {
        QStandardItem* child = root->child(row, Name);
        if (!child) {
            continue;
        }
        setCheckStateDown(child, state);
    }
}

void FilesTreeModel::updateAncestorsState(QStandardItem* item)
{
    QStandardItem* parentItem = item ? item->parent() : nullptr;
    while (parentItem) {
        int checkedCount = 0;
        int uncheckedCount = 0;
        int partialCount = 0;

        for (int row = 0; row < parentItem->rowCount(); ++row) {
            QStandardItem* child = parentItem->child(row, Name);
            if (!child || !(child->flags() & Qt::ItemIsUserCheckable)) {
                continue;
            }

            switch (child->checkState()) {
            case Qt::Checked:
                ++checkedCount;
                break;
            case Qt::Unchecked:
                ++uncheckedCount;
                break;
            case Qt::PartiallyChecked:
                ++partialCount;
                break;
            }
        }

        if (partialCount > 0 || (checkedCount > 0 && uncheckedCount > 0)) {
            parentItem->setCheckState(Qt::PartiallyChecked);
        } else if (checkedCount > 0 && uncheckedCount == 0) {
            parentItem->setCheckState(Qt::Checked);
        } else {
            parentItem->setCheckState(Qt::Unchecked);
        }

        parentItem = parentItem->parent();
    }
}

void FilesTreeModel::collectFilesRecursive(const QStandardItem* item, QVector<FileEntry>* out, bool onlyChecked) const
{
    if (!item || !out) {
        return;
    }

    if (!isDirectoryItem(item)) {
        const FileEntry entry = entryFromItem(item);
        if (!onlyChecked || entry.checked) {
            out->push_back(entry);
        }
    }

    for (int row = 0; row < item->rowCount(); ++row) {
        const QStandardItem* child = item->child(row, Name);
        if (!child) {
            continue;
        }
        collectFilesRecursive(child, out, onlyChecked);
    }
}
