#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QtGlobal>

class QNetworkAccessManager;

class BlueprintDetailsAddConnector : public QObject
{
    Q_OBJECT

public:
    explicit BlueprintDetailsAddConnector(QObject *parent = nullptr);

    void setEndpointPath(QString path);
    void send(qint64 detailGlobalId, const QVariantMap &draft, const QString &filePath);

signals:
    void uploadStarted(qint64 detailGlobalId);
    void uploadProgress(qint64 detailGlobalId, qint64 sent, qint64 total);
    void uploadFinished(qint64 detailGlobalId, bool success, const QString &errorText);

private:
    QString m_serverBaseUrl;
    QString m_token;
    QString m_createPath = QStringLiteral("/blueprint/details/create-with-file");
    QNetworkAccessManager *m_networkManager = nullptr;
};
