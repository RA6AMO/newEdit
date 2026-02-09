#include "Lan/FindByIdConnector.h"

#include "adressConfig.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

namespace {
QString buildServerBaseUrl()
{
    // SERVER_ADDRESS / SERVER_PORT - строковые литералы из adressConfig.h
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}
} // namespace

FindByIdConnector::FindByIdConnector(QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(buildServerBaseUrl()),
      m_networkManager(new QNetworkAccessManager(this))
{
}

FindByIdConnector::FindByIdConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(std::move(serverBaseUrl)),
      m_networkManager(new QNetworkAccessManager(this))
{
}

FindByIdConnector::~FindByIdConnector() = default;

void FindByIdConnector::requestFindById(qint64 id)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }

    QUrl url(m_serverBaseUrl + QStringLiteral("/row/findById"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("id"), QString::number(id));
    url.setQuery(query);

    QNetworkRequest request(url);
    QNetworkReply *reply = m_networkManager->get(request);
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
}
