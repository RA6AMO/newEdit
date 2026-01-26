#include "Lan/ImageRecipientConnector.h"

#include "adressConfig.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>

#include <algorithm>

namespace {
QString buildServerBaseUrl()
{
    // SERVER_ADDRESS / SERVER_PORT - строковые литералы из adressConfig.h
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}

QJsonValue toJsonIntegerLossy(quint64 v)
{
    // QJsonValue нативно хранит числа как double. Сохраняем int-ы точно пока это безопасно.
    // 2^53 ~= 9e15 — граница точного хранения целых в double.
    static constexpr quint64 kMaxSafe = 9007199254740992ULL; // 2^53
    if (v <= kMaxSafe) {
        return QJsonValue(static_cast<double>(v));
    }
    // Если слишком большое — отправим строкой.
    return QJsonValue(QString::number(v));
}

QString makeKey(int nodeId, bool small, const QVector<quint64> &idsSortedUnique)
{
    QString key;
    key.reserve(32 + idsSortedUnique.size() * 12);
    key += QString::number(nodeId);
    key += QLatin1Char('|');
    key += (small ? QLatin1Char('1') : QLatin1Char('0'));
    key += QLatin1Char('|');

    for (int i = 0; i < idsSortedUnique.size(); ++i) {
        if (i) key += QLatin1Char(',');
        key += QString::number(idsSortedUnique[i]);
    }
    return key;
}
} // namespace

ImageRecipientConnector::ImageRecipientConnector(QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(buildServerBaseUrl()),
      m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

ImageRecipientConnector::ImageRecipientConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(std::move(serverBaseUrl)),
      m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

ImageRecipientConnector::~ImageRecipientConnector() = default;

void ImageRecipientConnector::setEndpointPath(QString path)
{
    if (path.isEmpty()) return;
    if (!path.startsWith('/')) path.prepend('/');
    m_path = std::move(path);
}

void ImageRecipientConnector::requestImages(int nodeId, const QVector<quint64> &ids, bool small)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        emit imagesError(QStringLiteral("auth: token is empty"));
        return;
    }
    if (nodeId <= 0) {
        emit imagesError(QStringLiteral("validation: nodeId must be > 0"));
        return;
    }
    if (ids.isEmpty()) {
        return; // нечего запрашивать
    }

    QVector<quint64> normalized = ids;
    std::sort(normalized.begin(), normalized.end());
    normalized.erase(std::unique(normalized.begin(), normalized.end()), normalized.end());

    const QString key = makeKey(nodeId, small, normalized);
    if (m_inFlightKeys.contains(key)) {
        return; // дедуп: такой запрос уже выполняется
    }

    const quint64 seq = ++m_requestSeq;

    QJsonObject body;
    // TODO: если на сервере другие названия ключей (rowIds вместо ids и т.п.) — поменять здесь.
    body.insert(QStringLiteral("nodeId"), nodeId);
    body.insert(QStringLiteral("small"), small);
    QJsonArray idsA;
    for (const quint64 id : normalized) {
        idsA.append(toJsonIntegerLossy(id));
    }
    body.insert(QStringLiteral("ids"), idsA);

    QNetworkRequest request(QUrl(m_serverBaseUrl + m_path));
    request.setRawHeader("token", m_token.toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));

    const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
    QNetworkReply *reply = m_networkManager->post(request, payload);
    reply->setProperty("requestSeq", QVariant::fromValue(seq));
    reply->setProperty("nodeId", nodeId);
    reply->setProperty("small", small);

    m_inFlightKeys.insert(key);
    m_keyByReply.insert(reply, key);

    connect(reply, &QNetworkReply::finished, this, &ImageRecipientConnector::onFinished);
}

void ImageRecipientConnector::onFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) {
        return;
    }

    const QString key = m_keyByReply.take(reply);
    if (!key.isEmpty()) {
        m_inFlightKeys.remove(key);
    }

    const quint64 seq = reply->property("requestSeq").toULongLong();
    const int nodeId = reply->property("nodeId").toInt();
    const bool small = reply->property("small").toBool();

    reply->deleteLater();

    // Устаревший ответ — игнорируем (защита от быстрой пагинации).
    if (seq != m_requestSeq) {
        return;
    }

    auto fail = [&](const QString &msg) {
        emit imagesError(msg);
    };

    if (reply->error() != QNetworkReply::NoError) {
        // Мы не abort() по дизайну, но на всякий случай не считаем отмену “ошибкой”.
        if (reply->error() == QNetworkReply::OperationCanceledError) {
            return;
        }
        fail(QStringLiteral("Ошибка сети: %1").arg(reply->errorString()));
        return;
    }

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpStatus != 0 && (httpStatus < 200 || httpStatus >= 300)) {
        const QString reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
        fail(QStringLiteral("Ошибка сервера (HTTP %1): %2").arg(httpStatus).arg(reason));
        return;
    }

    // TODO: тут должен быть разбор multipart-ответа /table/images/get и сопоставление:
    // - rowId
    // - dbName (image-поле)
    // - bytes/mime/filename
    // После этого можно обновлять кэш или модель.
    //
    // Сейчас по требованиям результат никуда не кладём.

    emit imagesReceived(nodeId, small, seq);
}
