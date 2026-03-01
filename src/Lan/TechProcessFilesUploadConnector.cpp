#include "Lan/TechProcessFilesUploadConnector.h"

#include "Dialogs_for_row_add/FilesAdd/FilesSelectionStats.h"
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
static constexpr int kUploadTimeoutMs = 90 * 1000;
}

TechProcessFilesUploadConnector::TechProcessFilesUploadConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(std::move(serverBaseUrl))
    , m_networkManager(new QNetworkAccessManager(this))
{
}

void TechProcessFilesUploadConnector::setEndpointPath(QString path)
{
    if (path.isEmpty()) {
        return;
    }
    if (!path.startsWith('/')) {
        path.prepend('/');
    }
    m_uploadPath = std::move(path);
}

bool TechProcessFilesUploadConnector::stagePending(const QString &correlationId, const PendingUpload &pending)
{
    const QString corr = correlationId.trimmed();
    if (corr.isEmpty() || pending.files.isEmpty()) {
        return false;
    }
    if (!m_pendingByCorrelation.isEmpty() && !m_pendingByCorrelation.contains(corr)) {
        return false;
    }
    m_pendingByCorrelation.insert(corr, pending);
    return true;
}

void TechProcessFilesUploadConnector::discardPending(const QString &correlationId)
{
    m_pendingByCorrelation.remove(correlationId.trimmed());
}

void TechProcessFilesUploadConnector::discardMany(const QHash<QString, QString> &correlationByDbName)
{
    for (auto it = correlationByDbName.constBegin(); it != correlationByDbName.constEnd(); ++it) {
        discardPending(it.value());
    }
}

void TechProcessFilesUploadConnector::startUpload(const QString &correlationId, quint64 rowId, const QString &token)
{
    const QString corr = correlationId.trimmed();
    if (corr.isEmpty()) {
        emit uploadFinished(corr, false, QStringLiteral("tech-process files upload: empty correlationId"));
        return;
    }
    const auto pendingIt = m_pendingByCorrelation.constFind(corr);
    if (pendingIt == m_pendingByCorrelation.constEnd()) {
        emit uploadFinished(corr, false, QStringLiteral("tech-process files upload: pending state not found"));
        return;
    }
    startUploadInternal(corr, rowId, token, pendingIt.value());
}

void TechProcessFilesUploadConnector::startUploadInternal(
    const QString &correlationId,
    quint64 rowId,
    const QString &token,
    const PendingUpload &pending)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (token.isEmpty()) {
        discardPending(correlationId);
        emit uploadFinished(correlationId, false, QStringLiteral("tech-process files upload: auth token is empty"));
        return;
    }
    if (rowId == 0) {
        discardPending(correlationId);
        emit uploadFinished(correlationId, false, QStringLiteral("tech-process files upload: invalid rowId"));
        return;
    }
    if (pending.files.isEmpty()) {
        discardPending(correlationId);
        emit uploadFinished(correlationId, false, QStringLiteral("tech-process files upload: no files to upload"));
        return;
    }

    QNetworkRequest netRequest(QUrl(m_serverBaseUrl + m_uploadPath));
    netRequest.setRawHeader("token", token.toUtf8());

    auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    const qint64 totalBytes = pending.totalBytes > 0
                                  ? pending.totalBytes
                                  : FilesSelectionStats::totalBytes(pending.files);

    QJsonObject payloadObj;
    payloadObj.insert(QStringLiteral("versionId"), static_cast<qint64>(rowId));
    payloadObj.insert(QStringLiteral("table"), pending.table);
    payloadObj.insert(QStringLiteral("dbName"), pending.dbName);
    payloadObj.insert(QStringLiteral("correlationId"), correlationId);
    payloadObj.insert(QStringLiteral("totalBytes"), totalBytes);
    payloadObj.insert(QStringLiteral("files"), FilesSelectionStats::buildUploadManifest(pending.files));

    QHttpPart payloadPart;
    payloadPart.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));
    payloadPart.setHeader(QNetworkRequest::ContentDispositionHeader, QStringLiteral("form-data; name=\"payload\""));
    payloadPart.setBody(QJsonDocument(payloadObj).toJson(QJsonDocument::Compact));
    multi->append(payloadPart);

    for (int i = 0; i < pending.files.size(); ++i) {
        const FileEntry &entry = pending.files[i];
        auto *file = new QFile(entry.localPath);
        if (!file->exists()) {
            file->deleteLater();
            multi->deleteLater();
            discardPending(correlationId);
            emit uploadFinished(
                correlationId,
                false,
                QStringLiteral("tech-process files upload: file not found (%1)").arg(entry.localPath));
            return;
        }
        if (!file->open(QIODevice::ReadOnly)) {
            file->deleteLater();
            multi->deleteLater();
            discardPending(correlationId);
            emit uploadFinished(
                correlationId,
                false,
                QStringLiteral("tech-process files upload: cannot open file (%1)").arg(entry.localPath));
            return;
        }

        const QFileInfo fi(*file);
        const QString partName = QStringLiteral("file_%1").arg(i);
        QHttpPart filePart;
        filePart.setHeader(
            QNetworkRequest::ContentTypeHeader,
            entry.mime.trimmed().isEmpty() ? QStringLiteral("application/octet-stream") : entry.mime.trimmed());
        filePart.setHeader(
            QNetworkRequest::ContentDispositionHeader,
            QStringLiteral("form-data; name=\"%1\"; filename=\"%2\"").arg(partName, fi.fileName()));
        filePart.setBodyDevice(file);
        file->setParent(multi);
        multi->append(filePart);
    }

    QNetworkReply *reply = m_networkManager->post(netRequest, multi);
    multi->setParent(reply);
    reply->setProperty("correlationId", correlationId);
    reply->setProperty("timeoutTriggered", false);
    emit uploadStarted(correlationId);
    emit uploadProgress(correlationId, 0, totalBytes > 0 ? totalBytes : -1);

    connect(reply, &QNetworkReply::uploadProgress, this, [this, correlationId, totalBytes](qint64 sent, qint64 total) {
        qint64 effectiveTotal = total;
        qint64 effectiveSent = sent;

        if (effectiveTotal <= 0 && totalBytes > 0) {
            effectiveTotal = totalBytes;
            effectiveSent = qMin<qint64>(qMax<qint64>(0, sent), totalBytes);
        } else if (effectiveTotal > 0 && totalBytes > 0) {
            // Progress in QNetworkReply includes multipart overhead; map it to pure files bytes for UI.
            const qint64 safeSent = qMin<qint64>(qMax<qint64>(0, sent), effectiveTotal);
            effectiveTotal = totalBytes;
            effectiveSent = (safeSent * totalBytes) / total;
        }

        emit uploadProgress(correlationId, effectiveSent, effectiveTotal);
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

    connect(reply, &QNetworkReply::finished, this, [this, reply, timer, totalBytes]() {
        const QString corr = reply->property("correlationId").toString();
        timer->stop();

        if (reply->property("timeoutTriggered").toBool()) {
            discardPending(corr);
            emit uploadFinished(corr, false, QStringLiteral("tech-process files upload timeout (90s)"));
            reply->deleteLater();
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            discardPending(corr);
            emit uploadFinished(corr, false, QStringLiteral("tech-process files upload network error: %1").arg(reply->errorString()));
            reply->deleteLater();
            return;
        }

        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        if (httpStatus < 200 || httpStatus >= 300) {
            discardPending(corr);
            const QString bodyText = extractShortBodyText(body, 1024);
            const QString reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
            const QString err = bodyText.isEmpty()
                                    ? QStringLiteral("tech-process files upload http error %1: %2").arg(httpStatus).arg(reason)
                                    : QStringLiteral("tech-process files upload http error %1: %2\n%3").arg(httpStatus).arg(reason, bodyText);
            emit uploadFinished(corr, false, err);
            reply->deleteLater();
            return;
        }

        if (body.isEmpty()) {
            discardPending(corr);
            emit uploadFinished(corr, true, QString());
            reply->deleteLater();
            return;
        }

        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
        if (pe.error != QJsonParseError::NoError) {
            discardPending(corr);
            emit uploadFinished(corr, false, QStringLiteral("tech-process files upload invalid json: %1").arg(pe.errorString()));
            reply->deleteLater();
            return;
        }
        if (!doc.isObject()) {
            discardPending(corr);
            emit uploadFinished(corr, false, QStringLiteral("tech-process files upload invalid response shape"));
            reply->deleteLater();
            return;
        }

        const QJsonObject root = doc.object();
        const QString msg = extractCommonServerErrorMessage(root);
        if (!msg.isEmpty()) {
            discardPending(corr);
            emit uploadFinished(corr, false, msg);
            reply->deleteLater();
            return;
        }

        discardPending(corr);
        emit uploadProgress(corr, totalBytes > 0 ? totalBytes : 0, totalBytes > 0 ? totalBytes : 0);
        emit uploadFinished(corr, true, QString());
        reply->deleteLater();
    });
}
