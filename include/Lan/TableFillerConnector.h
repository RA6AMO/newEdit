
#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QString>
#include "adressConfig.h"

class TableFillerConnector : public QObject
{
    Q_OBJECT

public:
    // Удобный конструктор: сам соберёт serverBaseUrl из SERVER_ADDRESS/SERVER_PORT.
    explicit TableFillerConnector(QObject *parent = nullptr);
    TableFillerConnector(QString serverBaseUrl,QObject *parent = nullptr);
    ~TableFillerConnector();

public slots:
    void requestDataAboutTable(int nodeId);

private:
    QString serverBaseUrl;
    QString token;
    QNetworkAccessManager *networkManager = nullptr;

private slots:
    void ReplyAboutTable();

};
