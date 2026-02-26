#pragma once

#include <QJsonArray>
#include <QString>
#include <QVector>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"

class FilesSelectionStats
{
public:
    static constexpr qint64 MaxTotalBytes = 1024LL * 1024LL * 1024LL; // 1 GiB

    static qint64 totalBytes(const QVector<FileEntry> &files);
    static bool exceedsTotalBytesLimit(const QVector<FileEntry> &files, qint64 limitBytes = MaxTotalBytes);
    static QJsonArray buildUploadManifest(const QVector<FileEntry> &files);
};
