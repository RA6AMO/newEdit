#pragma once

#include <QVector>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"

class QWidget;

// Сервис работы с дефолтными системными диалогами выбора файлов/папок.
class LocalFileCollector
{
public:
    // Открывает системный диалог выбора нескольких файлов и возвращает FileEntry-список.
    QVector<FileEntry> pickFiles(QWidget* parent) const;

    // Открывает системный диалог выбора папки и рекурсивно собирает файлы из нее.
    QVector<FileEntry> pickFolder(QWidget* parent) const;
};
