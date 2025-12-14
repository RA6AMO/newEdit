#include "TableFillerConnector.h"

TableFillerConnector::TableFillerConnector(QString serverBaseUrl,QObject *parent)
    : QObject(parent),
    serverBaseUrl(serverBaseUrl)
{

}

TableFillerConnector::~TableFillerConnector()
{

}
