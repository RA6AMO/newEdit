#include "Lan/FindByIdConnector.h"

#include "adressConfig.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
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
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

FindByIdConnector::FindByIdConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(std::move(serverBaseUrl)),
      m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

FindByIdConnector::~FindByIdConnector() = default;

void FindByIdConnector::requestFindById(qint64 id)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }

    const quint64 findSeq = m_nextFindSeq++;

    QUrl url(m_serverBaseUrl + QStringLiteral("/row/findById"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("id"), QString::number(id));
    url.setQuery(query);

    QNetworkRequest request(url);
    if (!m_token.isEmpty()) {
        request.setRawHeader("token", m_token.toUtf8());
    }
    QNetworkReply *reply = m_networkManager->get(request);
    reply->setProperty("findSeq", QVariant::fromValue(findSeq));
    reply->setProperty("requestedId", QVariant::fromValue(id));
    connect(reply, &QNetworkReply::finished, this, &FindByIdConnector::onReplyFinished);
}

void FindByIdConnector::onReplyFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) {
        return;
    }

    const quint64 findSeq = reply->property("findSeq").toULongLong();
    const qint64 requestedId = reply->property("requestedId").toLongLong();
    auto cleanup = [&]() { reply->deleteLater(); };

    if (reply->error() != QNetworkReply::NoError) {
        emit findError(QStringLiteral("network: %1").arg(reply->errorString()), findSeq);
        cleanup();
        return;
    }

    const QByteArray payload = reply->readAll();
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        emit findError(QStringLiteral("json: parse error (%1) at %2")
                           .arg(parseErr.errorString())
                           .arg(parseErr.offset),
                       findSeq);
        cleanup();
        return;
    }

    const QJsonObject root = doc.object();
    const bool ok = root.value(QStringLiteral("ok")).toBool(false);
    if (!ok) {
        const QJsonObject errObj = root.value(QStringLiteral("error")).toObject();
        const QString code = errObj.value(QStringLiteral("code")).toString();
        const QString message = errObj.value(QStringLiteral("message")).toString();

        QString fullMessage = QStringLiteral("server: ok=false");
        if (!code.isEmpty() || !message.isEmpty()) {
            fullMessage = QStringLiteral("server: ");
            if (!code.isEmpty()) {
                fullMessage += code;
            }
            if (!message.isEmpty()) {
                if (!code.isEmpty()) {
                    fullMessage += QStringLiteral(": ");
                }
                fullMessage += message;
            }
        }

        emit findError(fullMessage, findSeq);
        cleanup();
        return;
    }

    const QJsonObject data = root.value(QStringLiteral("data")).toObject();
    if (data.isEmpty()) {
        emit findError(QStringLiteral("json: data is not object"), findSeq);
        cleanup();
        return;
    }

    const bool exists = data.value(QStringLiteral("exists")).toBool(false);
    const qint64 globalId = data.value(QStringLiteral("id")).toVariant().toLongLong();
    if (globalId <= 0) {
        emit findError(QStringLiteral("json: invalid data.id"), findSeq);
        cleanup();
        return;
    }

    int nodeId = 0;
    if (exists) {
        if (!data.contains(QStringLiteral("nodeId"))) {
            emit findError(QStringLiteral("json: missing data.nodeId"), findSeq);
            cleanup();
            return;
        }
        nodeId = data.value(QStringLiteral("nodeId")).toInt(0);
        if (nodeId <= 0) {
            emit findError(QStringLiteral("json: invalid data.nodeId"), findSeq);
            cleanup();
            return;
        }
    }

    // На случай, если сервер по какой-то причине вернул не тот id.
    if (globalId != requestedId) {
        emit findError(QStringLiteral("json: response id mismatch"), findSeq);
        cleanup();
        return;
    }

    emit findResolved(globalId, exists, nodeId, findSeq);
    cleanup();
}
