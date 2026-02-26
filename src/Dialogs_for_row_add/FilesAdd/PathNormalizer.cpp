#include "Dialogs_for_row_add/FilesAdd/PathNormalizer.h"

#include <QRegularExpression>
#include <QSet>

namespace {

bool isAbsoluteLikePath(const QString& path)
{
    if (path.startsWith('/')) {
        return true;
    }
    if (path.startsWith("//")) {
        return true;
    }
    static const QRegularExpression drivePrefix(QStringLiteral("^[A-Za-z]:/"));
    return drivePrefix.match(path).hasMatch();
}

} // namespace

NormalizeResult PathNormalizer::normalizeRelativePath(const QString& rawPath)
{
    const QString trimmed = rawPath.trimmed();
    if (trimmed.isEmpty()) {
        return { false, QString(), QStringLiteral("Пустой путь.") };
    }

    QString path = trimmed;
    path.replace('\\', '/');

    while (path.contains(QStringLiteral("//"))) {
        path.replace(QStringLiteral("//"), QStringLiteral("/"));
    }

    if (isAbsoluteLikePath(path)) {
        return { false, QString(), QStringLiteral("Абсолютные пути запрещены: %1").arg(rawPath) };
    }

    const QStringList parts = path.split('/', Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        return { false, QString(), QStringLiteral("Некорректный путь: %1").arg(rawPath) };
    }

    QStringList normalizedParts;
    normalizedParts.reserve(parts.size());
    for (const QString& rawPart : parts) {
        const QString part = rawPart.trimmed();
        if (part.isEmpty() || part == QStringLiteral(".")) {
            continue;
        }
        if (part == QStringLiteral("..")) {
            return { false, QString(), QStringLiteral("Сегмент '..' запрещен: %1").arg(rawPath) };
        }
        normalizedParts.append(part);
    }

    if (normalizedParts.isEmpty()) {
        return { false, QString(), QStringLiteral("Путь не содержит валидных сегментов: %1").arg(rawPath) };
    }

    return { true, normalizedParts.join('/'), QString() };
}

QVector<FileEntry> PathNormalizer::normalizeEntries(const QVector<FileEntry>& entries, QStringList* errors)
{
    QVector<FileEntry> normalized;
    normalized.reserve(entries.size());

    for (const FileEntry& entry : entries) {
        const NormalizeResult result = normalizeRelativePath(entry.relativePath);
        if (!result.ok) {
            if (errors) {
                errors->append(result.errorMessage);
            }
            continue;
        }

        FileEntry copy = entry;
        copy.relativePath = result.normalizedPath;
        normalized.push_back(copy);
    }

    return normalized;
}

bool PathNormalizer::hasDuplicateRelativePaths(const QVector<FileEntry>& entries, QString* duplicatePath)
{
    QSet<QString> seen;
    for (const FileEntry& entry : entries) {
        const QString key = entry.relativePath.toLower();
        if (seen.contains(key)) {
            if (duplicatePath) {
                *duplicatePath = entry.relativePath;
            }
            return true;
        }
        seen.insert(key);
    }
    return false;
}
