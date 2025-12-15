#include "TableFillerConnector.h"
#include <QSettings>

TableFillerConnector::TableFillerConnector(QString serverBaseUrl,QObject *parent)
    : QObject(parent),
    serverBaseUrl(serverBaseUrl)
{
    QSettings settings("App", "Client");
    token = settings.value(TOKEN_KEY).toString();
}

TableFillerConnector::~TableFillerConnector()
{

}

void TableFillerConnector::requestDataAboutTable(QString tableName)
{
    QJsonObject jsonObject;
    jsonObject["token"] = token;
    jsonObject["tableName"] = tableName;
    QJsonDocument jsonDoc(jsonObject);

    QByteArray jsonData = jsonDoc.toJson();

    QNetworkRequest request(QUrl(serverBaseUrl + "/table/get"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkReply *reply = networkManager->post(request, jsonData);

    connect(reply, &QNetworkReply::finished, this, &TableFillerConnector::ReplyAboutTable);
}

void TableFillerConnector::ReplyAboutTable(QNetworkReply *reply)
{

}
