#pragma once

#include <QVector>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"

class FilesTreeModel;

// Построитель иерархии папок/файлов из плоского списка relativePath.
class TreeBuilder
{
public:
    // Полностью перестраивает модель: создает промежуточные папки и добавляет файлы.
    static void buildIntoModel(FilesTreeModel* model, const QVector<FileEntry>& entries);
};
