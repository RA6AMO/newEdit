#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"

// Результат нормализации относительного пути.
struct NormalizeResult {
    bool ok = false;              // true, если путь валиден и нормализован.
    QString normalizedPath;       // Канонический путь с '/'.
    QString errorMessage;         // Причина ошибки, если ok == false.
};

// Утилита защиты и унификации путей перед построением дерева/отправкой на сервер.
class PathNormalizer
{
public:
    // Нормализует relative path: заменяет '\' на '/', удаляет '.', запрещает '..' и абсолютные пути.
    static NormalizeResult normalizeRelativePath(const QString& rawPath);

    // Нормализует список файлов; невалидные элементы отбрасывает, ошибки пишет в errors.
    static QVector<FileEntry> normalizeEntries(const QVector<FileEntry>& entries, QStringList* errors = nullptr);

    // Проверяет дубликаты по relativePath (регистронезависимо), при наличии возвращает первый дубликат.
    static bool hasDuplicateRelativePaths(const QVector<FileEntry>& entries, QString* duplicatePath = nullptr);
};
