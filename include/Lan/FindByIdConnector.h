#pragma once
#include <QObject>
#include <QString>
#include <QtGlobal>

class QNetworkAccessManager;

class FindByIdConnector : public QObject
{
    Q_OBJECT

public:
    explicit FindByIdConnector(QObject *parent = nullptr);
    FindByIdConnector(QString serverBaseUrl, QObject *parent = nullptr);
    ~FindByIdConnector() override;

public slots:
    void requestFindById(qint64 id);

signals:
    void findResolved(qint64 globalId, bool exists, int nodeId, quint64 findSeq);
    void findError(QString message, quint64 findSeq);

private:
    QString m_serverBaseUrl;
    QString m_token;
    QNetworkAccessManager *m_networkManager = nullptr;
    quint64 m_nextFindSeq = 1;

private slots:
    void onReplyFinished();
};
