#include "Dialogs_for_row_add/FilesAdd/LocalFileCollector.h"

#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QMimeDatabase>

namespace {

FileEntry makeLocalEntry(const QString& absolutePath, const QString& relativePath)
{
    const QFileInfo info(absolutePath);
    const QMimeDatabase mimeDb;

    FileEntry entry;
    entry.relativePath = relativePath;
    entry.localPath = info.absoluteFilePath();
    entry.size = info.size();
    entry.mime = mimeDb.mimeTypeForFile(info).name();
    entry.source = FileSource::Local;
    entry.checked = true;
    return entry;
}

} // namespace

QVector<FileEntry> LocalFileCollector::pickFiles(QWidget* parent) const
{
    const QStringList filePaths = QFileDialog::getOpenFileNames(parent, QStringLiteral("Выберите файлы"));
    QVector<FileEntry> entries;
    entries.reserve(filePaths.size());

    for (const QString& filePath : filePaths) {
        const QFileInfo info(filePath);
        if (!info.exists() || !info.isFile()) {
            continue;
        }
        entries.push_back(makeLocalEntry(info.absoluteFilePath(), info.fileName()));
    }

    return entries;
}

QVector<FileEntry> LocalFileCollector::pickFolder(QWidget* parent) const
{
    const QString folderPath = QFileDialog::getExistingDirectory(parent, QStringLiteral("Выберите папку"));
    if (folderPath.isEmpty()) {
        return {};
    }

    const QDir rootDir(folderPath);
    const QString rootName = rootDir.dirName().isEmpty() ? QStringLiteral("root") : rootDir.dirName();

    QVector<FileEntry> entries;
    QDirIterator it(folderPath, QDir::Files | QDir::NoSymLinks | QDir::Readable, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString absolutePath = it.next();
        const QString relativeInsideRoot = rootDir.relativeFilePath(absolutePath);
        const QString relativePath = QStringLiteral("%1/%2").arg(rootName, relativeInsideRoot);
        entries.push_back(makeLocalEntry(absolutePath, relativePath));
    }

    return entries;
}
