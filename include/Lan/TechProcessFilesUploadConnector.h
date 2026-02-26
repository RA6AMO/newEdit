#pragma once

#include <QObject>
#include <QHash>
#include <QString>
#include <QVector>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"

class QNetworkAccessManager;

class TechProcessFilesUploadConnector : public QObject
{
    Q_OBJECT
public:
    struct PendingUpload {
        QString table;
        QString dbName;
        qint64 totalBytes = 0;
        QVector<FileEntry> files;
    };

    explicit TechProcessFilesUploadConnector(QString serverBaseUrl, QObject *parent = nullptr);

    void setEndpointPath(QString path);
    bool stagePending(const QString &correlationId, const PendingUpload &pending);
    void discardPending(const QString &correlationId);
    void discardMany(const QHash<QString, QString> &correlationByDbName);
    void startUpload(const QString &correlationId, quint64 rowId, const QString &token);

signals:
    void uploadStarted(const QString &correlationId);
    void uploadProgress(const QString &correlationId, qint64 sent, qint64 total);
    void uploadFinished(const QString &correlationId, bool success, const QString &errorText);

private:
    void startUploadInternal(const QString &correlationId, quint64 rowId, const QString &token, const PendingUpload &pending);

private:
    QString m_serverBaseUrl;
    QString m_uploadPath = QStringLiteral("/tech_process_files/upload_batch");
    QNetworkAccessManager *m_networkManager = nullptr;
    QHash<QString, PendingUpload> m_pendingByCorrelation;
};
