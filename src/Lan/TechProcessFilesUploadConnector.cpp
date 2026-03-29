#include "Lan/TechProcessFilesUploadConnector.h"

#include "Dialogs_for_row_add/FilesAdd/FilesSelectionStats.h"
#include "Lan/LanReplyUtils.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStringList>
#include <QTimer>
#include <QUrl>

namespace {
static constexpr int kUploadTimeoutMs = 90 * 1000;

QString describeFiles(const QVector<FileEntry> &files)
{
    QStringList parts;
    parts.reserve(files.size());
    for (int i = 0; i < files.size(); ++i) {
        const FileEntry &entry = files[i];
        parts.push_back(
            QStringLiteral("#%1{relativePath=%2, localPath=%3, size=%4, mime=%5}")
                .arg(i)
                .arg(entry.relativePath)
                .arg(entry.localPath)
                .arg(entry.size)
                .arg(entry.mime));
    }
    return parts.join(QStringLiteral("; "));
}

QString describeCorrelationKeys(
    const QHash<QString, TechProcessFilesUploadConnector::PendingUpload> &pendingByCorrelation)
{
    return pendingByCorrelation.keys().join(QStringLiteral(", "));
}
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
        qWarning().noquote()
            << QStringLiteral("[TechProcessFilesUploadConnector] stagePending rejected correlationId=%1 files=%2")
                   .arg(corr)
                   .arg(pending.files.size());
        return false;
    }
    if (!m_pendingByCorrelation.isEmpty() && !m_pendingByCorrelation.contains(corr)) {
        qWarning().noquote()
            << QStringLiteral("[TechProcessFilesUploadConnector] stagePending rejected correlationId=%1 because another pending upload is already staged. pendingKeys=[%2]")
                   .arg(corr, describeCorrelationKeys(m_pendingByCorrelation));
        return false;
    }
    m_pendingByCorrelation.insert(corr, pending);
    qInfo().noquote()
        << QStringLiteral("[TechProcessFilesUploadConnector] stagePending ok correlationId=%1 table=%2 files=%3 totalBytes=%4 pendingCount=%5 fileSummary=%6")
               .arg(corr)
               .arg(pending.table)
               .arg(pending.files.size())
               .arg(pending.totalBytes)
               .arg(m_pendingByCorrelation.size())
               .arg(describeFiles(pending.files));
    return true;
}

void TechProcessFilesUploadConnector::discardPending(const QString &correlationId)
{
    const QString corr = correlationId.trimmed();
    const int removed = m_pendingByCorrelation.remove(corr);
    if (removed > 0) {
        qInfo().noquote()
            << QStringLiteral("[TechProcessFilesUploadConnector] discardPending correlationId=%1 pendingCount=%2")
                   .arg(corr)
                   .arg(m_pendingByCorrelation.size());
    }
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
    qInfo().noquote()
        << QStringLiteral("[TechProcessFilesUploadConnector] startUpload requested correlationId=%1 rowId=%2 tokenPresent=%3 pendingCount=%4")
               .arg(corr)
               .arg(rowId)
               .arg(token.isEmpty() ? QStringLiteral("false") : QStringLiteral("true"))
               .arg(m_pendingByCorrelation.size());
    if (corr.isEmpty()) {
        qWarning() << "[TechProcessFilesUploadConnector] startUpload aborted: empty correlationId";
        emit uploadFinished(corr, false, QStringLiteral("tech-process files upload: empty correlationId"));
        return;
    }
    const auto pendingIt = m_pendingByCorrelation.constFind(corr);
    if (pendingIt == m_pendingByCorrelation.constEnd()) {
        qWarning().noquote()
            << QStringLiteral("[TechProcessFilesUploadConnector] startUpload aborted: pending state not found for correlationId=%1. pendingKeys=[%2]")
                   .arg(corr, describeCorrelationKeys(m_pendingByCorrelation));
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
        qWarning().noquote()
            << QStringLiteral("[TechProcessFilesUploadConnector] startUploadInternal aborted: empty token for correlationId=%1")
                   .arg(correlationId);
        discardPending(correlationId);
        emit uploadFinished(correlationId, false, QStringLiteral("tech-process files upload: auth token is empty"));
        return;
    }
    if (rowId == 0) {
        qWarning().noquote()
            << QStringLiteral("[TechProcessFilesUploadConnector] startUploadInternal aborted: invalid rowId for correlationId=%1")
                   .arg(correlationId);
        discardPending(correlationId);
        emit uploadFinished(correlationId, false, QStringLiteral("tech-process files upload: invalid rowId"));
        return;
    }
    if (pending.files.isEmpty()) {
        qWarning().noquote()
            << QStringLiteral("[TechProcessFilesUploadConnector] startUploadInternal aborted: no files for correlationId=%1")
                   .arg(correlationId);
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
    const QJsonArray manifest = FilesSelectionStats::buildUploadManifest(pending.files);

    QJsonObject payloadObj;
    payloadObj.insert(QStringLiteral("versionId"), static_cast<qint64>(rowId));
    payloadObj.insert(QStringLiteral("table"), pending.table);
    payloadObj.insert(QStringLiteral("correlationId"), correlationId);
    payloadObj.insert(QStringLiteral("totalBytes"), totalBytes);
    payloadObj.insert(QStringLiteral("files"), manifest);
    const QByteArray payloadJson = QJsonDocument(payloadObj).toJson(QJsonDocument::Compact);
    qInfo().noquote()
        << QStringLiteral("[TechProcessFilesUploadConnector] POST %1 correlationId=%2 rowId=%3 files=%4 totalBytes=%5 payload=%6")
               .arg(netRequest.url().toString())
               .arg(correlationId)
               .arg(rowId)
               .arg(pending.files.size())
               .arg(totalBytes)
               .arg(QString::fromUtf8(payloadJson));

    QHttpPart payloadPart;
    payloadPart.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));
    payloadPart.setHeader(QNetworkRequest::ContentDispositionHeader, QStringLiteral("form-data; name=\"payload\""));
    payloadPart.setBody(payloadJson);
    multi->append(payloadPart);

    for (int i = 0; i < pending.files.size(); ++i) {
        const FileEntry &entry = pending.files[i];
        auto *file = new QFile(entry.localPath);
        qInfo().noquote()
            << QStringLiteral("[TechProcessFilesUploadConnector] preparing file[%1] correlationId=%2 localPath=%3 relativePath=%4 declaredSize=%5")
                   .arg(i)
                   .arg(correlationId)
                   .arg(entry.localPath)
                   .arg(entry.relativePath)
                   .arg(entry.size);
        if (!file->exists()) {
            file->deleteLater();
            multi->deleteLater();
            discardPending(correlationId);
            qWarning().noquote()
                << QStringLiteral("[TechProcessFilesUploadConnector] file missing correlationId=%1 localPath=%2")
                       .arg(correlationId, entry.localPath);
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
            qWarning().noquote()
                << QStringLiteral("[TechProcessFilesUploadConnector] file open failed correlationId=%1 localPath=%2")
                       .arg(correlationId, entry.localPath);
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
    qInfo().noquote()
        << QStringLiteral("[TechProcessFilesUploadConnector] request started correlationId=%1 reply=%2")
               .arg(correlationId)
               .arg(reinterpret_cast<quintptr>(reply), 0, 16);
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
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QString reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
        const QByteArray body = reply->readAll();
        qInfo().noquote()
            << QStringLiteral("[TechProcessFilesUploadConnector] reply finished correlationId=%1 httpStatus=%2 networkError=%3 reason=%4 body=%5")
                   .arg(corr)
                   .arg(httpStatus)
                   .arg(static_cast<int>(reply->error()))
                   .arg(reason)
                   .arg(extractShortBodyText(body, 2048));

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

        if (httpStatus < 200 || httpStatus >= 300) {
            discardPending(corr);
            const QString bodyText = extractShortBodyText(body, 1024);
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
