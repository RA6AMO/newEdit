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

void TableFillerConnector::requestDataAboutTable(int nodeId)
{
    QNetworkRequest request(QUrl(serverBaseUrl + "/table/get"));
    request.setRawHeader("token", token.toUtf8());
    request.setRawHeader("nodeId", QByteArray::number(nodeId));

    QNetworkReply *reply = networkManager->get(request);

    connect(reply, &QNetworkReply::finished, this, &TableFillerConnector::ReplyAboutTable);
}

void TableFillerConnector::ReplyAboutTable()
{

}
