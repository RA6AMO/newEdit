#include "Lan/BlueprintUpdateConnector.h"
#include "Lan/LanReplyUtils.h"

#include "adressConfig.h"

#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QTimer>
#include <QUrl>

namespace {
QString buildServerBaseUrl()
{
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}
static constexpr int kUploadTimeoutMs = 90 * 1000;
}

BlueprintUpdateConnector::BlueprintUpdateConnector(QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(buildServerBaseUrl())
    , m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

void BlueprintUpdateConnector::setEndpointPath(QString path)
{
    // Нормализует и сохраняет путь API обновления, чтобы uploadOne работал с нужным endpoint.
    if (path.isEmpty()) {
        return;
    }
    if (!path.startsWith('/')) {
        path.prepend('/');
    }
    m_updatePath = std::move(path);
}

void BlueprintUpdateConnector::uploadOne(qint64 globalId, const QVariantMap &draft, const QString &filePath)
{
    // Главная точка обновления чертежа: проверяет входные данные, формирует multipart-запрос
    // и централизованно обрабатывает таймаут, ошибки сети/HTTP и корректность ответа сервера.
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }

    if (globalId <= 0) {
        emit uploadFinished(globalId, false, QStringLiteral("blueprint update: invalid globalId"));
        return;
    }
    if (m_token.isEmpty()) {
        emit uploadFinished(globalId, false, QStringLiteral("blueprint update: auth token is empty"));
        return;
    }
    const QString path = filePath.trimmed();
    if (path.isEmpty()) {
        emit uploadFinished(globalId, false, QStringLiteral("blueprint update: filePath is empty"));
        return;
    }

    auto *file = new QFile(path);
    if (!file->exists()) {
        file->deleteLater();
        emit uploadFinished(globalId, false, QStringLiteral("blueprint update: file not found"));
        return;
    }
    if (!file->open(QIODevice::ReadOnly)) {
        file->deleteLater();
        emit uploadFinished(globalId, false, QStringLiteral("blueprint update: cannot open file"));
        return;
    }

    QNetworkRequest netRequest(QUrl(m_serverBaseUrl + m_updatePath));
    netRequest.setRawHeader("token", m_token.toUtf8());

    auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);

    QJsonObject payloadObj;
    payloadObj.insert(QStringLiteral("global_id"), globalId);
    payloadObj.insert(QStringLiteral("draft"), QJsonObject::fromVariantMap(draft));

    QHttpPart payloadPart;
    payloadPart.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));
    payloadPart.setHeader(QNetworkRequest::ContentDispositionHeader, QStringLiteral("form-data; name=\"payload\""));
    payloadPart.setBody(QJsonDocument(payloadObj).toJson(QJsonDocument::Compact));
    multi->append(payloadPart);

    const QFileInfo fi(*file);
    QHttpPart filePart;
    filePart.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
    filePart.setHeader(
        QNetworkRequest::ContentDispositionHeader,
        QStringLiteral("form-data; name=\"file\"; filename=\"%1\"").arg(fi.fileName())
    );
    filePart.setBodyDevice(file);
    file->setParent(multi);
    multi->append(filePart);

    QNetworkReply *reply = m_networkManager->post(netRequest, multi);
    multi->setParent(reply);
    reply->setProperty("globalId", globalId);
    reply->setProperty("timeoutTriggered", false);
    emit uploadStarted(globalId);

    connect(reply, &QNetworkReply::uploadProgress, this, [this, globalId](qint64 sent, qint64 total) {
        emit uploadProgress(globalId, sent, total);
    });

    auto *timer = new QTimer(reply);
    timer->setSingleShot(true);
    QObject::connect(timer, &QTimer::timeout, this, [reply]() {
        if (!reply || !reply->isRunning()) {
            return;
        }
        reply->setProperty("timeoutTriggered", true);
        reply->abort();
    });
    timer->start(kUploadTimeoutMs);

    connect(reply, &QNetworkReply::finished, this, [this, reply, timer]() {
        const qint64 globalId = reply->property("globalId").toLongLong();
        timer->stop();

        if (reply->property("timeoutTriggered").toBool()) {
            emit uploadFinished(globalId, false, QStringLiteral("blueprint update timeout (30s)"));
            reply->deleteLater();
            return;
        }

        if (reply->error() != QNetworkReply::NoError) {
            emit uploadFinished(globalId, false, QStringLiteral("blueprint update network error: %1").arg(reply->errorString()));
            reply->deleteLater();
            return;
        }

        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        if (httpStatus < 200 || httpStatus >= 300) {
            const QString bodyText = extractShortBodyText(body, 1024);
            const QString reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
            const QString err = bodyText.isEmpty()
                                    ? QStringLiteral("blueprint update http error %1: %2").arg(httpStatus).arg(reason)
                                    : QStringLiteral("blueprint update http error %1: %2\n%3").arg(httpStatus).arg(reason, bodyText);
            emit uploadFinished(globalId, false, err);
            reply->deleteLater();
            return;
        }

        if (body.isEmpty()) {
            emit uploadFinished(globalId, false, QStringLiteral("blueprint update: empty response body"));
            reply->deleteLater();
            return;
        }

        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
        if (pe.error != QJsonParseError::NoError) {
            emit uploadFinished(globalId, false, QStringLiteral("blueprint update invalid json: %1").arg(pe.errorString()));
            reply->deleteLater();
            return;
        }

        if (!doc.isObject()) {
            emit uploadFinished(globalId, false, QStringLiteral("blueprint update invalid response shape"));
            reply->deleteLater();
            return;
        }

        const QJsonObject root = doc.object();
        const QString msg = extractCommonServerErrorMessage(root);
        if (!msg.isEmpty()) {
            emit uploadFinished(globalId, false, msg);
            reply->deleteLater();
            return;
        }

        if (!root.contains(QStringLiteral("ok")) || !root.value(QStringLiteral("ok")).toBool(false)) {
            emit uploadFinished(globalId, false, QStringLiteral("blueprint update: invalid response (ok required)"));
            reply->deleteLater();
            return;
        }

        emit uploadFinished(globalId, true, QString());
        reply->deleteLater();
    });
}
