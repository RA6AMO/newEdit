
#pragma once
#include <QObject>
#include <QtGlobal>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QString>
#include "adressConfig.h"
#include <QSettings>
#include "TableDataModel.h"
#include <QVector>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <utility>

class TableFillerConnector : public QObject
{
    Q_OBJECT

public:
    // Удобный конструктор: сам соберёт serverBaseUrl из SERVER_ADDRESS/SERVER_PORT.
    explicit TableFillerConnector(QObject *parent = nullptr);
    TableFillerConnector(QString serverBaseUrl,QObject *parent = nullptr);
    ~TableFillerConnector();

public slots:
    void requestDataAboutTable(int nodeId, quint64 requestSeq);

signals:
    void tableColumnsReceived(int nodeId, const QString &table, const QVector<ColumnDescriptor> &columns, quint64 requestSeq);
    void tableColumnsError(const QString &message);

private:
    QString serverBaseUrl;
    QString token;
    QNetworkAccessManager *networkManager = nullptr;

private slots:
    void ReplyAboutTable();

};
