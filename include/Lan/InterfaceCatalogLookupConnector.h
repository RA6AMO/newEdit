#pragma once

#include <QObject>
#include <QVariantMap>
#include <QVector>
#include <QString>
#include <QtGlobal>

class QNetworkAccessManager;
class QNetworkReply;

class InterfaceCatalogLookupConnector : public QObject
{
    Q_OBJECT

public:
    explicit InterfaceCatalogLookupConnector(QObject *parent = nullptr);
    InterfaceCatalogLookupConnector(QString serverBaseUrl, QObject *parent = nullptr);
    ~InterfaceCatalogLookupConnector() override;

    void setEndpointPath(QString path);

public slots:
    void requestLookup(const QString &query,
                       int offset = 0,
                       int limit = 50,
                       quint64 requestSeq = 0);

signals:
    void lookupReceived(const QVector<QVariantMap> &rows,
                        qint64 total,
                        int offset,
                        int limit,
                        quint64 requestSeq);
    void lookupError(const QString &message, quint64 requestSeq);

private slots:
    void onReplyFinished();

private:
    QString m_serverBaseUrl;
    QString m_token;
    QString m_path = QStringLiteral("/interfaceCatalog/lookup");
    QNetworkAccessManager *m_networkManager = nullptr;
    quint64 m_nextRequestSeq = 1;
};
