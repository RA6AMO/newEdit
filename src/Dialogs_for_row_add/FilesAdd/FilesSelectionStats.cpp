#include "Dialogs_for_row_add/FilesAdd/FilesSelectionStats.h"

#include <QFileInfo>
#include <QJsonObject>

qint64 FilesSelectionStats::totalBytes(const QVector<FileEntry> &files)
{
    qint64 sum = 0;
    for (const FileEntry &entry : files) {
        if (entry.size > 0) {
            sum += entry.size;
        }
    }
    return sum;
}

bool FilesSelectionStats::exceedsTotalBytesLimit(const QVector<FileEntry> &files, qint64 limitBytes)
{
    if (limitBytes <= 0) {
        return false;
    }
    return totalBytes(files) > limitBytes;
}

QJsonArray FilesSelectionStats::buildUploadManifest(const QVector<FileEntry> &files)
{
    QJsonArray manifest;

    for (int i = 0; i < files.size(); ++i) {
        const FileEntry &entry = files[i];
        const QFileInfo fileInfo(entry.localPath);
        QJsonObject fileObj;
        fileObj.insert(QStringLiteral("partName"), QStringLiteral("file_%1").arg(i));
        fileObj.insert(QStringLiteral("relativePath"), entry.relativePath);
        fileObj.insert(QStringLiteral("filenameOriginal"), fileInfo.fileName());
        fileObj.insert(QStringLiteral("sizeBytes"), entry.size);
        fileObj.insert(QStringLiteral("mimeType"), entry.mime);
        // fileObj.insert(QStringLiteral("fileRole"), entry.fileRole.isEmpty() ? QStringLiteral("attachment") : entry.fileRole); // file_role временно отключен.
        manifest.append(fileObj);
    }

    return manifest;
}
