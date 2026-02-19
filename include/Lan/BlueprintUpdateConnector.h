#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QtGlobal>

class QNetworkAccessManager;

class BlueprintUpdateConnector : public QObject
{
    Q_OBJECT

public:
    explicit BlueprintUpdateConnector(QObject *parent = nullptr);

    void setEndpointPath(QString path);
    void uploadOne(qint64 globalId, const QVariantMap &draft, const QString &filePath);

signals:
    void uploadStarted(qint64 globalId);
    void uploadProgress(qint64 globalId, qint64 sent, qint64 total);
    void uploadFinished(qint64 globalId, bool success, const QString &errorText);

private:
    QString m_serverBaseUrl;
    QString m_token;
    QString m_updatePath = QStringLiteral("/row/updateBlueprint");
    QNetworkAccessManager *m_networkManager = nullptr;
};
