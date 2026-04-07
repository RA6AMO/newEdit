#include "Lan/InterfaceCatalogLookupConnector.h"

#include "Helps/JsonFileLogger.h"
#include "Lan/LanReplyUtils.h"
#include "adressConfig.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>
#include <QUrlQuery>

#include <utility>

namespace {

QString buildServerBaseUrl()
{
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}

QString composeHttpErrorMessage(QNetworkReply *reply, const QByteArray &body)
{
    const int httpStatus = reply ? reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() : 0;
    const QString reason = reply ? reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString() : QString();

    QString serverMessage;
    if (!body.isEmpty()) {
        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
        if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
            serverMessage = extractCommonServerErrorMessage(doc.object());
        }
        if (serverMessage.isEmpty()) {
            serverMessage = extractShortBodyText(body, 1024);
        }
    }

    if (serverMessage.isEmpty()) {
        return QStringLiteral("HTTP %1: %2").arg(httpStatus).arg(reason);
    }
    return QStringLiteral("HTTP %1: %2\n%3").arg(httpStatus).arg(reason, serverMessage);
}

void logServerReply(QNetworkReply *reply,
                    const QByteArray &body,
                    quint64 requestSeq,
                    int httpStatus,
                    const QJsonParseError &parseError,
                    const QJsonDocument &doc)
{
    QJsonObject logObject;
    logObject.insert(QStringLiteral("requestSeq"), QString::number(requestSeq));
    logObject.insert(QStringLiteral("httpStatus"), httpStatus);
    logObject.insert(QStringLiteral("networkErrorCode"),
                     reply ? static_cast<int>(reply->error()) : static_cast<int>(QNetworkReply::UnknownNetworkError));
    logObject.insert(QStringLiteral("networkErrorString"), reply ? reply->errorString() : QString());
    logObject.insert(QStringLiteral("url"), reply ? reply->url().toString() : QString());

    if (parseError.error == QJsonParseError::NoError && !doc.isNull()) {
        if (doc.isObject()) {
            logObject.insert(QStringLiteral("responseJson"), doc.object());
        } else if (doc.isArray()) {
            logObject.insert(QStringLiteral("responseJson"), doc.array());
        }
    } else {
        logObject.insert(QStringLiteral("responseBody"), QString::fromUtf8(body));
        if (!body.isEmpty()) {
            logObject.insert(QStringLiteral("responseParseError"), parseError.errorString());
        }
    }

    JsonFileLogger::write(QJsonDocument(logObject), QStringLiteral("InterfaceCatalogLookupConnector_reply"));
}

} // namespace

InterfaceCatalogLookupConnector::InterfaceCatalogLookupConnector(QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(buildServerBaseUrl())
    , m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

InterfaceCatalogLookupConnector::InterfaceCatalogLookupConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(std::move(serverBaseUrl))
    , m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

InterfaceCatalogLookupConnector::~InterfaceCatalogLookupConnector() = default;

void InterfaceCatalogLookupConnector::setEndpointPath(QString path)
{
    if (path.isEmpty()) {
        return;
    }
    if (!path.startsWith('/')) {
        path.prepend('/');
    }
    m_path = std::move(path);
}

void InterfaceCatalogLookupConnector::requestLookup(const QString &query,
                                                    int offset,
                                                    int limit,
                                                    quint64 requestSeq)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }

    const quint64 seq = (requestSeq == 0) ? m_nextRequestSeq++ : requestSeq;
    const int normalizedOffset = qMax(0, offset);
    const int normalizedLimit = qMax(1, limit);

    if (m_token.isEmpty()) {
        emit lookupError(QStringLiteral("auth: token is empty"), seq);
        return;
    }

    QUrl url(m_serverBaseUrl + m_path);
    QUrlQuery urlQuery;
    urlQuery.addQueryItem(QStringLiteral("query"), query.trimmed());
    urlQuery.addQueryItem(QStringLiteral("offset"), QString::number(normalizedOffset));
    urlQuery.addQueryItem(QStringLiteral("limit"), QString::number(normalizedLimit));
    url.setQuery(urlQuery);

    QNetworkRequest request(url);
    request.setRawHeader("token", m_token.toUtf8());

    QNetworkReply *reply = m_networkManager->get(request);
    reply->setProperty("requestSeq", QVariant::fromValue(seq));
    reply->setProperty("offset", normalizedOffset);
    reply->setProperty("limit", normalizedLimit);

    connect(reply, &QNetworkReply::finished, this, &InterfaceCatalogLookupConnector::onReplyFinished);
}

void InterfaceCatalogLookupConnector::onReplyFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) {
        return;
    }

    const quint64 requestSeq = reply->property("requestSeq").toULongLong();
    const int requestedOffset = reply->property("offset").toInt();
    const int requestedLimit = reply->property("limit").toInt();

    auto cleanup = [&]() {
        reply->deleteLater();
    };

    if (reply->error() != QNetworkReply::NoError) {
        emit lookupError(QStringLiteral("Ошибка сети: %1").arg(reply->errorString()), requestSeq);
        cleanup();
        return;
    }

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);

    //logServerReply(reply, body, requestSeq, httpStatus, parseError, doc);

    if (httpStatus != 0 && (httpStatus < 200 || httpStatus >= 300)) {
        emit lookupError(composeHttpErrorMessage(reply, body), requestSeq);
        cleanup();
        return;
    }

    if (body.isEmpty()) {
        emit lookupError(QStringLiteral("Пустой ответ сервера"), requestSeq);
        cleanup();
        return;
    }

    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        emit lookupError(QStringLiteral("Некорректный JSON: %1").arg(parseError.errorString()), requestSeq);
        cleanup();
        return;
    }

    const QJsonObject root = doc.object();
    const QString commonError = extractCommonServerErrorMessage(root);
    if (!commonError.isEmpty()) {
        emit lookupError(commonError, requestSeq);
        cleanup();
        return;
    }

    if (!root.contains(QStringLiteral("ok")) || !root.value(QStringLiteral("ok")).toBool(false)) {
        emit lookupError(QStringLiteral("Некорректный ответ сервера: ok=true обязателен"), requestSeq);
        cleanup();
        return;
    }

    const QJsonValue dataValue = root.value(QStringLiteral("data"));
    if (!dataValue.isObject()) {
        emit lookupError(QStringLiteral("Некорректный ответ сервера: data должен быть объектом"), requestSeq);
        cleanup();
        return;
    }

    const QJsonObject dataObject = dataValue.toObject();
    const QJsonValue itemsValue = dataObject.value(QStringLiteral("items"));
    if (!itemsValue.isArray()) {
        emit lookupError(QStringLiteral("Некорректный ответ сервера: data.items должен быть массивом"), requestSeq);
        cleanup();
        return;
    }

    QVector<QVariantMap> rows;
    const QJsonArray itemsArray = itemsValue.toArray();
    rows.reserve(itemsArray.size());
    for (const QJsonValue &itemValue : itemsArray) {
        if (!itemValue.isObject()) {
            emit lookupError(QStringLiteral("Некорректный ответ сервера: элемент items должен быть объектом"), requestSeq);
            cleanup();
            return;
        }
        rows.push_back(itemValue.toObject().toVariantMap());
    }

    const qint64 total = dataObject.value(QStringLiteral("total")).toVariant().toLongLong();
    const int responseOffset = dataObject.contains(QStringLiteral("offset"))
        ? dataObject.value(QStringLiteral("offset")).toInt(requestedOffset)
        : requestedOffset;
    const int responseLimit = dataObject.contains(QStringLiteral("limit"))
        ? dataObject.value(QStringLiteral("limit")).toInt(requestedLimit)
        : requestedLimit;

    emit lookupReceived(rows,
                        total >= 0 ? total : static_cast<qint64>(rows.size()),
                        qMax(0, responseOffset),
                        qMax(1, responseLimit),
                        requestSeq);
    cleanup();
}
