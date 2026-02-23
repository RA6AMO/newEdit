#include "Lan/BlueprintDetailsAddConnector.h"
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

BlueprintDetailsAddConnector::BlueprintDetailsAddConnector(QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(buildServerBaseUrl())
    , m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

void BlueprintDetailsAddConnector::setEndpointPath(QString path)
{
    if (path.isEmpty()) {
        return;
    }
    if (!path.startsWith('/')) {
        path.prepend('/');
    }
    m_createPath = std::move(path);
}

void BlueprintDetailsAddConnector::send(qint64 detailGlobalId, const QVariantMap &draft, const QString &filePath)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (detailGlobalId <= 0) {
        emit uploadFinished(detailGlobalId, false, QStringLiteral("blueprint details add: invalid detail_global_id"));
        return;
    }
    if (m_token.isEmpty()) {
        emit uploadFinished(detailGlobalId, false, QStringLiteral("blueprint details add: auth token is empty"));
        return;
    }

    const QString normalizedPath = filePath.trimmed();
    if (normalizedPath.isEmpty()) {
        emit uploadFinished(detailGlobalId, false, QStringLiteral("blueprint details add: filePath is empty"));
        return;
    }

    auto *file = new QFile(normalizedPath);
    if (!file->exists()) {
        file->deleteLater();
        emit uploadFinished(detailGlobalId, false, QStringLiteral("blueprint details add: file not found"));
        return;
    }
    if (!file->open(QIODevice::ReadOnly)) {
        file->deleteLater();
        emit uploadFinished(detailGlobalId, false, QStringLiteral("blueprint details add: cannot open file"));
        return;
    }

    QNetworkRequest request(QUrl(m_serverBaseUrl + m_createPath));
    request.setRawHeader("token", m_token.toUtf8());

    auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);

    QVariantMap draftWithoutFilePath = draft;
    draftWithoutFilePath.remove(QStringLiteral("filePath"));

    QJsonObject payloadObj;
    payloadObj.insert(QStringLiteral("detail_global_id"), detailGlobalId);
    payloadObj.insert(QStringLiteral("draft"), QJsonObject::fromVariantMap(draftWithoutFilePath));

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
        QStringLiteral("form-data; name=\"file\"; filename=\"%1\"").arg(fi.fileName()));
    filePart.setBodyDevice(file);
    file->setParent(multi);
    multi->append(filePart);

    QNetworkReply *reply = m_networkManager->post(request, multi);
    multi->setParent(reply);
    reply->setProperty("detailGlobalId", detailGlobalId);
    reply->setProperty("timeoutTriggered", false);
    emit uploadStarted(detailGlobalId);

    connect(reply, &QNetworkReply::uploadProgress, this, [this, detailGlobalId](qint64 sent, qint64 total) {
        emit uploadProgress(detailGlobalId, sent, total);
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
        const qint64 id = reply->property("detailGlobalId").toLongLong();
        timer->stop();

        if (reply->property("timeoutTriggered").toBool()) {
            emit uploadFinished(id, false, QStringLiteral("blueprint details add timeout (90s)"));
            reply->deleteLater();
            return;
        }

        if (reply->error() != QNetworkReply::NoError) {
            emit uploadFinished(id, false, QStringLiteral("blueprint details add network error: %1").arg(reply->errorString()));
            reply->deleteLater();
            return;
        }

        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        if (httpStatus < 200 || httpStatus >= 300) {
            const QString reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
            QString serverMessage;
            if (!body.isEmpty()) {
                QJsonParseError pe;
                const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
                if (pe.error == QJsonParseError::NoError && doc.isObject()) {
                    serverMessage = extractCommonServerErrorMessage(doc.object());
                }
                if (serverMessage.isEmpty()) {
                    serverMessage = extractShortBodyText(body, 1024);
                }
            }

            const QString err = serverMessage.isEmpty()
                                    ? QStringLiteral("blueprint details add http error %1: %2").arg(httpStatus).arg(reason)
                                    : QStringLiteral("blueprint details add http error %1: %2\n%3").arg(httpStatus).arg(reason, serverMessage);
            emit uploadFinished(id, false, err);
            reply->deleteLater();
            return;
        }

        if (body.isEmpty()) {
            emit uploadFinished(id, false, QStringLiteral("blueprint details add: empty response body"));
            reply->deleteLater();
            return;
        }

        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
        if (pe.error != QJsonParseError::NoError) {
            emit uploadFinished(id, false, QStringLiteral("blueprint details add invalid json: %1").arg(pe.errorString()));
            reply->deleteLater();
            return;
        }

        if (!doc.isObject()) {
            emit uploadFinished(id, false, QStringLiteral("blueprint details add invalid response shape"));
            reply->deleteLater();
            return;
        }

        const QJsonObject root = doc.object();
        const QString msg = extractCommonServerErrorMessage(root);
        if (!msg.isEmpty()) {
            emit uploadFinished(id, false, msg);
            reply->deleteLater();
            return;
        }

        if (root.contains(QStringLiteral("ok")) && !root.value(QStringLiteral("ok")).toBool(true)) {
            emit uploadFinished(id, false, QStringLiteral("blueprint details add: operation failed"));
            reply->deleteLater();
            return;
        }

        if (!root.contains(QStringLiteral("ok")) || !root.value(QStringLiteral("ok")).toBool(false)) {
            emit uploadFinished(id, false, QStringLiteral("blueprint details add: invalid response (ok required)"));
            reply->deleteLater();
            return;
        }

        const QJsonObject dataObj = root.value(QStringLiteral("data")).toObject();
        bool globalIdOk = false;
        const qint64 globalId = dataObj.value(QStringLiteral("global_id")).toVariant().toLongLong(&globalIdOk);
        if (!globalIdOk || globalId <= 0) {
            emit uploadFinished(id, false, QStringLiteral("blueprint details add: invalid response (data.global_id required)"));
            reply->deleteLater();
            return;
        }

        emit uploadFinished(id, true, QString());
        reply->deleteLater();
    });
}
