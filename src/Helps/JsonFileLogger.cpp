#include "Helps/JsonFileLogger.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QJsonObject>
#include <QSaveFile>

namespace {
constexpr qint64 kMaxBytes = 5LL * 1024 * 1024;

QString sanitizePrefix(const QString &prefix)
{
    if (prefix.isEmpty()) {
        return QStringLiteral("Json");
    }
    QString out;
    out.reserve(prefix.size());
    for (const QChar ch : prefix) {
        if (ch.isLetterOrNumber() || ch == QChar('_') || ch == QChar('-')) {
            out.push_back(ch);
        } else {
            out.push_back(QChar('_'));
        }
    }
    return out;
}

QByteArray buildTruncatedJson(const QByteArray &originalBytes, qint64 maxBytes)
{
    qint64 previewMax = qMax<qint64>(1024, maxBytes / 2);
    QByteArray result;

    for (int attempt = 0; attempt < 6; ++attempt) {
        const QByteArray previewBytes = originalBytes.left(previewMax);
        QJsonObject obj;
        obj.insert(QStringLiteral("truncated"), true);
        obj.insert(QStringLiteral("originalSize"), static_cast<double>(originalBytes.size()));
        obj.insert(QStringLiteral("maxSize"), static_cast<double>(maxBytes));
        obj.insert(QStringLiteral("preview"), QString::fromUtf8(previewBytes));
        result = QJsonDocument(obj).toJson(QJsonDocument::Indented);
        if (result.size() <= maxBytes) {
            break;
        }
        previewMax = qMax<qint64>(512, previewMax / 2);
    }
    if (result.size() > maxBytes) {
        result = result.left(maxBytes);
    }
    return result;
}
} // namespace

void JsonFileLogger::write(const QJsonDocument &doc, const QString &prefix)
{
    const QString safePrefix = sanitizePrefix(prefix.trimmed());
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss_zzz"));
    QDir baseDir(QCoreApplication::applicationDirPath());
    if (baseDir.dirName().compare(QStringLiteral("build"), Qt::CaseInsensitive) == 0) {
        baseDir.cdUp();
    }
    const QString logsDir = baseDir.filePath(QStringLiteral("logs"));
    QDir().mkpath(logsDir);

    QByteArray bytes = doc.toJson(QJsonDocument::Indented);
    QString fileName = QStringLiteral("%1_%2.json").arg(timestamp, safePrefix);
    if (bytes.size() > kMaxBytes) {
        bytes = buildTruncatedJson(bytes, kMaxBytes);
        fileName = QStringLiteral("%1_%2_truncated.json").arg(timestamp, safePrefix);
    }

    const QString filePath = QDir(logsDir).filePath(fileName);
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        return;
    }
    file.write(bytes);
    file.commit();
}
