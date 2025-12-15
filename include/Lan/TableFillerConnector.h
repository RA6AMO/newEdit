
#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QTimer>
#include <QUrl>
#include <QString>
#include "adressConfig.h"

class TableFillerConnector : public QObject
{
    Q_OBJECT

public:
    TableFillerConnector(QString serverBaseUrl,QObject *parent = nullptr);
    ~TableFillerConnector();

public slots:
    void requestDataAboutTable(QString tableName);

private:
    QString serverBaseUrl;
    QString token;

};
