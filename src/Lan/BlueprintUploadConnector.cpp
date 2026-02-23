#include "Lan/BlueprintUploadConnector.h"
#include "Lan/LanReplyUtils.h"

#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

namespace {
static constexpr int kUploadTimeoutMs = 30 * 1000;
}

BlueprintUploadConnector::BlueprintUploadConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(std::move(serverBaseUrl))
    , m_networkManager(new QNetworkAccessManager(this))
{
}

void BlueprintUploadConnector::setEndpointPath(QString path)
{
    // Нормализует и сохраняет путь API, чтобы uploadOne отправлял запрос в корректный endpoint.
    if (path.isEmpty()) {
        return;
    }
    if (!path.startsWith('/')) {
        path.prepend('/');
    }
    m_uploadPath = std::move(path);
}

void BlueprintUploadConnector::uploadOne(const UploadRequest &request, const QString &token)
{
    // Главная точка загрузки чертежа: валидирует вход, собирает multipart-запрос
    // и завершает операцию единым результатом через сигналы прогресса/успеха/ошибки.
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }

    const QString correlationId = request.correlationId.trimmed();
    if (correlationId.isEmpty()) {
        emit uploadFinished(correlationId, false, QStringLiteral("blueprint upload: empty correlationId"));
        return;
    }
    if (token.isEmpty()) {
        emit uploadFinished(correlationId, false, QStringLiteral("blueprint upload: auth token is empty"));
        return;
    }
    if (request.rowId == 0) {
        emit uploadFinished(correlationId, false, QStringLiteral("blueprint upload: invalid rowId"));
        return;
    }
    if (request.blueprintId == 0) {
        emit uploadFinished(correlationId, false, QStringLiteral("blueprint upload: invalid blueprintId"));
        return;
    }
    if (request.filePath.trimmed().isEmpty()) {
        emit uploadFinished(correlationId, false, QStringLiteral("blueprint upload: filePath is empty"));
        return;
    }

    auto *file = new QFile(request.filePath);
    if (!file->exists()) {
        file->deleteLater();
        emit uploadFinished(correlationId, false, QStringLiteral("blueprint upload: file not found"));
        return;
    }
    if (!file->open(QIODevice::ReadOnly)) {
        file->deleteLater();
        emit uploadFinished(correlationId, false, QStringLiteral("blueprint upload: cannot open file"));
        return;
    }

    QNetworkRequest netRequest(QUrl(m_serverBaseUrl + m_uploadPath));
    netRequest.setRawHeader("token", token.toUtf8());

    auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);

    QJsonObject payloadObj;
    payloadObj.insert(QStringLiteral("rowId"), static_cast<qint64>(request.rowId));
    payloadObj.insert(QStringLiteral("blueprintId"), static_cast<qint64>(request.blueprintId));
    payloadObj.insert(QStringLiteral("correlationId"), correlationId);
    payloadObj.insert(QStringLiteral("table"), request.table);
    payloadObj.insert(QStringLiteral("dbName"), request.dbName);
    payloadObj.insert(QStringLiteral("draft"), QJsonObject::fromVariantMap(request.draft));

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
    reply->setProperty("correlationId", correlationId);
    reply->setProperty("timeoutTriggered", false);
    emit uploadStarted(correlationId);

    connect(reply, &QNetworkReply::uploadProgress, this, [this, correlationId](qint64 sent, qint64 total) {
        emit uploadProgress(correlationId, sent, total);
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
        const QString corr = reply->property("correlationId").toString();
        timer->stop();

        if (reply->property("timeoutTriggered").toBool()) {
            emit uploadFinished(corr, false, QStringLiteral("blueprint upload timeout (30s)"));
            reply->deleteLater();
            return;
        }

        if (reply->error() != QNetworkReply::NoError) {
            emit uploadFinished(corr, false, QStringLiteral("blueprint upload network error: %1").arg(reply->errorString()));
            reply->deleteLater();
            return;
        }

        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        if (httpStatus < 200 || httpStatus >= 300) {
            const QString bodyText = extractShortBodyText(body, 1024);
            const QString reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
            const QString err = bodyText.isEmpty()
                                    ? QStringLiteral("blueprint upload http error %1: %2").arg(httpStatus).arg(reason)
                                    : QStringLiteral("blueprint upload http error %1: %2\n%3").arg(httpStatus).arg(reason, bodyText);
            emit uploadFinished(corr, false, err);
            reply->deleteLater();
            return;
        }

        if (body.isEmpty()) {
            emit uploadFinished(corr, true, QString());
            reply->deleteLater();
            return;
        }

        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
        if (pe.error != QJsonParseError::NoError) {
            emit uploadFinished(corr, false, QStringLiteral("blueprint upload invalid json: %1").arg(pe.errorString()));
            reply->deleteLater();
            return;
        }

        if (!doc.isObject()) {
            emit uploadFinished(corr, false, QStringLiteral("blueprint upload invalid response shape"));
            reply->deleteLater();
            return;
        }

        const QJsonObject root = doc.object();
        const QString msg = extractCommonServerErrorMessage(root);
        if (!msg.isEmpty()) {
            emit uploadFinished(corr, false, msg);
            reply->deleteLater();
            return;
        }

        emit uploadFinished(corr, true, QString());
        reply->deleteLater();
    });
}
