#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QtGlobal>

class QNetworkAccessManager;

class BlueprintUploadConnector : public QObject
{
    Q_OBJECT

public:
    struct UploadRequest {
        quint64 rowId = 0;
        quint64 blueprintId = 0;
        QString correlationId;
        QString table;
        QString dbName;
        QVariantMap draft;
        QString filePath;
    };

    explicit BlueprintUploadConnector(QString serverBaseUrl, QObject *parent = nullptr);

    void setEndpointPath(QString path);
    void uploadOne(const UploadRequest &request, const QString &token);

signals:
    void uploadStarted(const QString &correlationId);
    void uploadProgress(const QString &correlationId, qint64 sent, qint64 total);
    void uploadFinished(const QString &correlationId, bool success, const QString &errorText);

private:
    QString m_serverBaseUrl;
    QString m_uploadPath = QStringLiteral("/row/addBlueprint");
    QNetworkAccessManager *m_networkManager = nullptr;
};
