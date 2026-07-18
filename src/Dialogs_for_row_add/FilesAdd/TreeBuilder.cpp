#include "Dialogs_for_row_add/FilesAdd/TreeBuilder.h"

#include <functional>
#include <QHash>
#include <QLocale>
#include <QStandardItem>

#include "Dialogs_for_row_add/FilesAdd/FilesTreeModel.h"

namespace {

QString sourceToString(FileSource source)
{
    return source == FileSource::Server ? QStringLiteral("server") : QStringLiteral("local");
}

QList<QStandardItem*> makeFolderRow(const QString& folderName, const QString& relativePath)
{
    auto* nameItem = new QStandardItem(folderName);
    nameItem->setEditable(false);
    nameItem->setCheckable(true);
    nameItem->setFlags(nameItem->flags() | Qt::ItemIsUserTristate);
    nameItem->setCheckState(Qt::Checked);
    nameItem->setData(true, FilesTreeModel::IsDirRole);
    nameItem->setData(false, FilesTreeModel::IsReadOnlyRole);
    nameItem->setData(relativePath, FilesTreeModel::RelativePathRole);

    auto* sizeItem = new QStandardItem(QString());
    sizeItem->setEditable(false);
    auto* mimeItem = new QStandardItem(QString());
    mimeItem->setEditable(false);
    auto* roleItem = new QStandardItem(QString());
    roleItem->setEditable(false);
    auto* sourceItem = new QStandardItem(QString());
    sourceItem->setEditable(false);
    return { nameItem, sizeItem, mimeItem, roleItem, sourceItem };
}

QList<QStandardItem*> makeFileRow(const FileEntry& entry, const QString& fileName)
{
    const QString shownName = entry.displayName.trimmed().isEmpty() ? fileName : entry.displayName;
    auto* nameItem = new QStandardItem(shownName);
    nameItem->setEditable(false);
    nameItem->setCheckable(!entry.isReadOnly);
    if (!entry.isReadOnly) {
        nameItem->setCheckState(entry.checked ? Qt::Checked : Qt::Unchecked);
    }
    nameItem->setData(false, FilesTreeModel::IsDirRole);
    nameItem->setData(entry.isReadOnly, FilesTreeModel::IsReadOnlyRole);
    nameItem->setData(entry.relativePath, FilesTreeModel::RelativePathRole);
    nameItem->setData(entry.localPath, FilesTreeModel::LocalPathRole);
    nameItem->setData(entry.fileId, FilesTreeModel::FileIdRole);
    nameItem->setData(static_cast<int>(entry.source), FilesTreeModel::SourceRole);
    nameItem->setData(entry.size, FilesTreeModel::FileSizeRole);
    nameItem->setData(entry.mime, FilesTreeModel::MimeRole);
    nameItem->setData(entry.displayName, FilesTreeModel::DisplayNameRole);
    nameItem->setData(entry.isReplacement, FilesTreeModel::IsReplacementRole);
    // nameItem->setData(entry.fileRole, FilesTreeModel::FileRoleRole); // file_role временно отключен.

    auto* sizeItem = new QStandardItem(QLocale().formattedDataSize(entry.size));
    sizeItem->setEditable(false);
    auto* mimeItem = new QStandardItem(entry.mime);
    mimeItem->setEditable(false);
    auto* roleItem = new QStandardItem(QString()); // file_role временно отключен.
    roleItem->setEditable(false);
    auto* sourceItem = new QStandardItem(sourceToString(entry.source));
    sourceItem->setEditable(false);
    if (entry.isReadOnly) {
        sourceItem->setText(sourceItem->text() + QStringLiteral(" (read-only)"));
        nameItem->setToolTip(QStringLiteral("Элемент только для просмотра"));
    }

    return { nameItem, sizeItem, mimeItem, roleItem, sourceItem };
}

bool markFolderReadOnlyState(QStandardItem* folderNameItem)
{
    if (!folderNameItem) {
        return false;
    }

    bool allChildrenReadOnly = folderNameItem->rowCount() > 0;
    for (int row = 0; row < folderNameItem->rowCount(); ++row) {
        QStandardItem* child = folderNameItem->child(row, FilesTreeModel::Name);
        if (!child) {
            continue;
        }

        const bool childIsDir = child->data(FilesTreeModel::IsDirRole).toBool();
        const bool childReadOnly = childIsDir ? markFolderReadOnlyState(child) : child->data(FilesTreeModel::IsReadOnlyRole).toBool();
        if (!childReadOnly) {
            allChildrenReadOnly = false;
        }
    }

    folderNameItem->setData(allChildrenReadOnly, FilesTreeModel::IsReadOnlyRole);
    if (allChildrenReadOnly) {
        folderNameItem->setCheckable(false);
        folderNameItem->setFlags(folderNameItem->flags() & ~Qt::ItemIsUserTristate);
        folderNameItem->setToolTip(QStringLiteral("Папка только для просмотра"));
    } else {
        folderNameItem->setCheckable(true);
        folderNameItem->setFlags(folderNameItem->flags() | Qt::ItemIsUserTristate);
    }

    return allChildrenReadOnly;
}

} // namespace

void TreeBuilder::buildIntoModel(FilesTreeModel* model, const QVector<FileEntry>& entries)
{
    if (!model) {
        return;
    }

    model->clearAndSetupHeaders();

    QHash<QString, QStandardItem*> folderByPath;

    std::function<QStandardItem*(const QString&)> ensureFolder = [&](const QString& folderPath) -> QStandardItem* {
        if (folderPath.isEmpty()) {
            return nullptr;
        }
        if (folderByPath.contains(folderPath)) {
            return folderByPath.value(folderPath);
        }

        const int slashIndex = folderPath.lastIndexOf('/');
        const QString parentPath = slashIndex >= 0 ? folderPath.left(slashIndex) : QString();
        const QString folderName = slashIndex >= 0 ? folderPath.mid(slashIndex + 1) : folderPath;

        QStandardItem* parentItem = ensureFolder(parentPath);
        QList<QStandardItem*> folderRow = makeFolderRow(folderName, folderPath);
        QStandardItem* folderNameItem = folderRow.at(FilesTreeModel::Name);

        if (parentItem) {
            parentItem->appendRow(folderRow);
        } else {
            model->appendRow(folderRow);
        }
        folderByPath.insert(folderPath, folderNameItem);
        return folderNameItem;
    };

    for (const FileEntry& entry : entries) {
        const int slashIndex = entry.relativePath.lastIndexOf('/');
        const QString folderPath = slashIndex >= 0 ? entry.relativePath.left(slashIndex) : QString();
        const QString fileName = slashIndex >= 0 ? entry.relativePath.mid(slashIndex + 1) : entry.relativePath;

        QStandardItem* parentFolder = ensureFolder(folderPath);
        QList<QStandardItem*> fileRow = makeFileRow(entry, fileName);

        if (parentFolder) {
            parentFolder->appendRow(fileRow);
        } else {
            model->appendRow(fileRow);
        }
    }

    for (int row = 0; row < model->rowCount(); ++row) {
        QStandardItem* rootNameItem = model->item(row, FilesTreeModel::Name);
        if (!rootNameItem || !rootNameItem->data(FilesTreeModel::IsDirRole).toBool()) {
            continue;
        }
        markFolderReadOnlyState(rootNameItem);
    }
}
