#include "Lan/ChangeVersionTechProcessFileConnector.h"

#include "adressConfig.h"
#include "Lan/LanReplyUtils.h"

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
#include <QSettings>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariant>

namespace {
static constexpr int kUploadTimeoutMs = 90 * 1000;
static constexpr quint64 kMaxSafeJsonInteger = 9007199254740992ULL;

QString buildServerBaseUrl()
{
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}

QJsonValue toJsonIntegerLossy(quint64 value)
{
    if (value <= kMaxSafeJsonInteger) {
        return QJsonValue(static_cast<double>(value));
    }
    return QJsonValue(QString::number(value));
}

QString jsonValueToStringId(const QJsonValue &value)
{
    if (value.isString()) {
        return value.toString().trimmed();
    }
    if (value.isDouble()) {
        return QString::number(static_cast<qint64>(value.toDouble()));
    }
    return QString();
}

bool parseStrictPositiveSafeId(const QString &raw, quint64 &outValue)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty()) {
        return false;
    }
    bool ok = false;
    const quint64 parsed = trimmed.toULongLong(&ok);
    if (!ok || parsed == 0 || parsed > kMaxSafeJsonInteger) {
        return false;
    }
    outValue = parsed;
    return true;
}

bool parseSafePositiveUInt64(const QJsonValue &value, quint64 &outValue)
{
    if (value.isDouble()) {
        const double d = value.toDouble();
        if (d <= 0.0 || d > static_cast<double>(kMaxSafeJsonInteger)) {
            return false;
        }
        const quint64 n = static_cast<quint64>(d);
        if (static_cast<double>(n) != d) {
            return false;
        }
        outValue = n;
        return true;
    }

    if (value.isString()) {
        return parseStrictPositiveSafeId(value.toString(), outValue);
    }

    return false;
}

QString buildWarningsText(const QJsonArray &warningsArray)
{
    QStringList warnings;
    warnings.reserve(warningsArray.size());

    for (const QJsonValue &warningValue : warningsArray) {
        if (!warningValue.isObject()) {
            continue;
        }
        const QJsonObject warningObj = warningValue.toObject();
        QString message = warningObj.value(QStringLiteral("message")).toString().trimmed();
        if (message.isEmpty()) {
            message = warningObj.value(QStringLiteral("code")).toString().trimmed();
        }
        if (message.isEmpty()) {
            continue;
        }
        warnings.push_back(message);
    }

    return warnings.join(QStringLiteral("; "));
}
} // namespace

ChangeVersionTechProcessFileConnector::ChangeVersionTechProcessFileConnector(QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(buildServerBaseUrl())
    , m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

ChangeVersionTechProcessFileConnector::ChangeVersionTechProcessFileConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(std::move(serverBaseUrl))
    , m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

ChangeVersionTechProcessFileConnector::~ChangeVersionTechProcessFileConnector() = default;

void ChangeVersionTechProcessFileConnector::setEndpointPath(QString path)
{
    if (path.isEmpty()) {
        return;
    }
    if (!path.startsWith('/')) {
        path.prepend('/');
    }
    m_endpointPath = std::move(path);
}

void ChangeVersionTechProcessFileConnector::setApplyDeltaEndpointPath(QString path)
{
    if (path.isEmpty()) {
        return;
    }
    if (!path.startsWith('/')) {
        path.prepend('/');
    }
    m_applyDeltaEndpointPath = std::move(path);
}

void ChangeVersionTechProcessFileConnector::requestChangeVersionById(quint64 id, const QString &intent)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        emit changeVersionError(QStringLiteral("auth: token is empty"));
        return;
    }
    if (id == 0) {
        emit changeVersionError(QStringLiteral("validation: id is empty"));
        return;
    }

    QNetworkRequest request(QUrl(m_serverBaseUrl + m_endpointPath));
    request.setRawHeader("token", m_token.toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));

    QJsonObject payload;
    payload.insert(QStringLiteral("id"), toJsonIntegerLossy(id));
    payload.insert(QStringLiteral("intent"), intent.isEmpty() ? QStringLiteral("edit") : intent);

    QNetworkReply *reply = m_networkManager->post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    reply->setProperty("versionId", QVariant::fromValue(id));
    reply->setProperty("intent", intent.isEmpty() ? QStringLiteral("edit") : intent);
    connect(reply, &QNetworkReply::finished, this, &ChangeVersionTechProcessFileConnector::onReplyFinished);
}

void ChangeVersionTechProcessFileConnector::applyVersionFilesDelta(
    quint64 versionId,
    const QVector<QString> &deleteFileIds,
    const QVector<FileEntry> &addFiles)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        emit versionFilesDeltaUploadFinished(versionId, false, QStringLiteral("auth: token is empty"));
        return;
    }
    if (versionId == 0 || versionId > kMaxSafeJsonInteger) {
        emit versionFilesDeltaUploadFinished(versionId, false, QStringLiteral("validation: invalid versionId"));
        return;
    }
    if (deleteFileIds.isEmpty() && addFiles.isEmpty()) {
        emit versionFilesDeltaUploadFinished(versionId, false, QStringLiteral("нет изменений"));
        return;
    }

    QJsonArray deleteIdsJson;
    for (const QString &rawId : deleteFileIds) {
        quint64 id = 0;
        if (!parseStrictPositiveSafeId(rawId, id)) {
            emit versionFilesDeltaUploadFinished(
                versionId,
                false,
                QStringLiteral("validation: invalid deleteFileId (%1)").arg(rawId));
            return;
        }
        deleteIdsJson.append(QJsonValue(static_cast<double>(id)));
    }

    QNetworkRequest request(QUrl(m_serverBaseUrl + m_applyDeltaEndpointPath));
    request.setRawHeader("token", m_token.toUtf8());

    auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QJsonArray addFilesJson;

    for (int i = 0; i < addFiles.size(); ++i) {
        const FileEntry &entry = addFiles[i];
        const QString localPath = entry.localPath.trimmed();
        if (localPath.isEmpty()) {
            multi->deleteLater();
            emit versionFilesDeltaUploadFinished(versionId, false, QStringLiteral("validation: empty localPath"));
            return;
        }

        auto *file = new QFile(localPath);
        if (!file->exists()) {
            file->deleteLater();
            multi->deleteLater();
            emit versionFilesDeltaUploadFinished(
                versionId,
                false,
                QStringLiteral("validation: file not found (%1)").arg(localPath));
            return;
        }
        if (!file->open(QIODevice::ReadOnly)) {
            file->deleteLater();
            multi->deleteLater();
            emit versionFilesDeltaUploadFinished(
                versionId,
                false,
                QStringLiteral("validation: cannot open file (%1)").arg(localPath));
            return;
        }

        const QFileInfo fi(*file);
        const QString partName = QStringLiteral("file_%1").arg(i);
        const QString mimeType = entry.mime.trimmed().isEmpty()
                                     ? QStringLiteral("application/octet-stream")
                                     : entry.mime.trimmed();

        QJsonObject fileJson;
        fileJson.insert(QStringLiteral("partName"), partName);
        fileJson.insert(QStringLiteral("relativePath"), entry.relativePath);
        fileJson.insert(QStringLiteral("filenameOriginal"), fi.fileName());
        const qint64 fileSize = qMax<qint64>(0, fi.size());
        if (static_cast<quint64>(fileSize) > kMaxSafeJsonInteger) {
            file->deleteLater();
            multi->deleteLater();
            emit versionFilesDeltaUploadFinished(
                versionId,
                false,
                QStringLiteral("validation: file too large for json numeric payload (%1)").arg(localPath));
            return;
        }
        fileJson.insert(QStringLiteral("sizeBytes"), QJsonValue(static_cast<double>(fileSize)));
        fileJson.insert(QStringLiteral("mimeType"), mimeType);
        addFilesJson.append(fileJson);

        QHttpPart filePart;
        filePart.setHeader(QNetworkRequest::ContentTypeHeader, mimeType);
        filePart.setHeader(
            QNetworkRequest::ContentDispositionHeader,
            QStringLiteral("form-data; name=\"%1\"; filename=\"%2\"").arg(partName, fi.fileName()));
        filePart.setBodyDevice(file);
        file->setParent(multi);
        multi->append(filePart);
    }

    QJsonObject payloadObj;
    payloadObj.insert(QStringLiteral("versionId"), QJsonValue(static_cast<double>(versionId)));
    payloadObj.insert(QStringLiteral("deleteFileIds"), deleteIdsJson);
    payloadObj.insert(QStringLiteral("addFiles"), addFilesJson);

    QHttpPart payloadPart;
    payloadPart.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));
    payloadPart.setHeader(QNetworkRequest::ContentDispositionHeader, QStringLiteral("form-data; name=\"payload\""));
    payloadPart.setBody(QJsonDocument(payloadObj).toJson(QJsonDocument::Compact));
    multi->append(payloadPart);

    QNetworkReply *reply = m_networkManager->post(request, multi);
    multi->setParent(reply);

    emit versionFilesDeltaUploadStarted(versionId);
    connect(reply, &QNetworkReply::uploadProgress, this, [this, versionId](qint64 sent, qint64 total) {
        emit versionFilesDeltaUploadProgress(versionId, sent, total);
    });

    auto *timer = new QTimer(reply);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [reply]() {
        if (!reply || !reply->isRunning()) {
            return;
        }
        reply->setProperty("timeoutTriggered", true);
        reply->abort();
    });
    timer->start(kUploadTimeoutMs);

    connect(reply, &QNetworkReply::finished, this, [this, reply, timer, versionId]() {
        timer->stop();

        if (reply->property("timeoutTriggered").toBool()) {
            emit versionFilesDeltaUploadFinished(
                versionId,
                false,
                QStringLiteral("change-version files delta timeout (90s)"));
            reply->deleteLater();
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            emit versionFilesDeltaUploadFinished(
                versionId,
                false,
                QStringLiteral("change-version files delta network error: %1").arg(reply->errorString()));
            reply->deleteLater();
            return;
        }

        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        if (httpStatus < 200 || httpStatus >= 300) {
            const QJsonDocument bodyDoc = QJsonDocument::fromJson(body);
            const QString jsonError = bodyDoc.isObject() ? extractCommonServerErrorMessage(bodyDoc.object()) : QString();
            if (!jsonError.isEmpty()) {
                emit versionFilesDeltaUploadFinished(versionId, false, jsonError);
                reply->deleteLater();
                return;
            }

            const QString bodyText = extractShortBodyText(body, 1024);
            const QString reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
            const QString err = bodyText.isEmpty()
                                    ? QStringLiteral("change-version files delta http error %1: %2").arg(httpStatus).arg(reason)
                                    : QStringLiteral("change-version files delta http error %1: %2\n%3").arg(httpStatus).arg(reason, bodyText);
            emit versionFilesDeltaUploadFinished(versionId, false, err);
            reply->deleteLater();
            return;
        }

        if (body.isEmpty()) {
            emit versionFilesDeltaUploadFinished(versionId, true, QString());
            reply->deleteLater();
            return;
        }

        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
        if (pe.error != QJsonParseError::NoError) {
            emit versionFilesDeltaUploadFinished(
                versionId,
                false,
                QStringLiteral("change-version files delta invalid json: %1").arg(pe.errorString()));
            reply->deleteLater();
            return;
        }
        if (!doc.isObject()) {
            emit versionFilesDeltaUploadFinished(versionId, false, QStringLiteral("change-version files delta invalid response shape"));
            reply->deleteLater();
            return;
        }

        const QJsonObject root = doc.object();
        const QString msg = extractCommonServerErrorMessage(root);
        if (!msg.isEmpty()) {
            emit versionFilesDeltaUploadFinished(versionId, false, msg);
            reply->deleteLater();
            return;
        }

        if (!root.contains(QStringLiteral("ok")) || !root.value(QStringLiteral("ok")).isBool()) {
            emit versionFilesDeltaUploadFinished(
                versionId,
                false,
                QStringLiteral("change-version files delta invalid response: missing boolean ok"));
            reply->deleteLater();
            return;
        }
        if (!root.value(QStringLiteral("ok")).toBool()) {
            emit versionFilesDeltaUploadFinished(versionId, false, QStringLiteral("change-version files delta operation failed"));
            reply->deleteLater();
            return;
        }

        const QJsonValue dataValue = root.value(QStringLiteral("data"));
        if (!dataValue.isObject()) {
            emit versionFilesDeltaUploadFinished(
                versionId,
                false,
                QStringLiteral("change-version files delta invalid response: missing data object"));
            reply->deleteLater();
            return;
        }

        const QJsonObject dataObj = dataValue.toObject();
        quint64 responseVersionId = 0;
        if (!parseSafePositiveUInt64(dataObj.value(QStringLiteral("versionId")), responseVersionId)) {
            emit versionFilesDeltaUploadFinished(
                versionId,
                false,
                QStringLiteral("change-version files delta invalid response: data.versionId is missing or invalid"));
            reply->deleteLater();
            return;
        }
        if (responseVersionId != versionId) {
            emit versionFilesDeltaUploadFinished(
                versionId,
                false,
                QStringLiteral("change-version files delta invalid response: data.versionId mismatch"));
            reply->deleteLater();
            return;
        }

        const QString warningsText = buildWarningsText(dataObj.value(QStringLiteral("warnings")).toArray());
        emit versionFilesDeltaUploadFinished(versionId, true, warningsText);
        reply->deleteLater();
    });
}

void ChangeVersionTechProcessFileConnector::onReplyFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) {
        return;
    }
    reply->deleteLater();

    const quint64 versionId = reply->property("versionId").toULongLong();
    if (reply->error() != QNetworkReply::NoError) {
        emit changeVersionError(QStringLiteral("Ошибка сети: %1").arg(reply->errorString()));
        return;
    }

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
    const bool hasJsonObject = (parseError.error == QJsonParseError::NoError) && doc.isObject();
    const QJsonObject root = hasJsonObject ? doc.object() : QJsonObject{};

    if (httpStatus < 200 || httpStatus >= 300) {
        const QString jsonMessage = hasJsonObject ? extractCommonServerErrorMessage(root) : QString();
        if (!jsonMessage.isEmpty()) {
            emit changeVersionError(jsonMessage);
            return;
        }

        const QString reasonPhrase = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
        const QString bodyText = extractShortBodyText(body, 1024);
        if (bodyText.isEmpty()) {
            emit changeVersionError(
                QStringLiteral("Ошибка сервера (HTTP %1): %2")
                    .arg(httpStatus)
                    .arg(reasonPhrase.isEmpty() ? QStringLiteral("unknown") : reasonPhrase));
        } else {
            emit changeVersionError(
                QStringLiteral("Ошибка сервера (HTTP %1): %2\n%3")
                    .arg(httpStatus)
                    .arg(reasonPhrase.isEmpty() ? QStringLiteral("unknown") : reasonPhrase)
                    .arg(bodyText));
        }
        return;
    }

    if (!hasJsonObject) {
        emit changeVersionError(
            QStringLiteral("Некорректный ответ сервера: %1").arg(parseError.errorString()));
        return;
    }

    const QString serverError = extractCommonServerErrorMessage(root);
    if (!serverError.isEmpty()) {
        emit changeVersionError(serverError);
        return;
    }

    const QJsonObject dataObj = root.value(QStringLiteral("data")).toObject();
    const QJsonArray filesArr = dataObj.value(QStringLiteral("files")).toArray();
    QVector<FileEntry> files;
    files.reserve(filesArr.size());

    for (const QJsonValue &itemValue : filesArr) {
        if (!itemValue.isObject()) {
            continue;
        }
        const QJsonObject itemObj = itemValue.toObject();
        const QString relativePath = itemObj.value(QStringLiteral("relativePath")).toString().trimmed();
        if (relativePath.isEmpty()) {
            continue;
        }

        FileEntry entry;
        entry.fileId = jsonValueToStringId(itemObj.value(QStringLiteral("fileId")));
        entry.relativePath = relativePath;
        entry.size = itemObj.value(QStringLiteral("size")).isDouble()
                         ? static_cast<qint64>(itemObj.value(QStringLiteral("size")).toDouble())
                         : 0;
        entry.source = FileSource::Server;
        entry.checked = true;
        files.push_back(std::move(entry));
    }

    QString intent = dataObj.value(QStringLiteral("intent")).toString().trimmed();
    if (intent.isEmpty()) {
        intent = reply->property("intent").toString();
    }
    if (intent.isEmpty()) {
        intent = QStringLiteral("edit");
    }

    emit changeVersionFilesLoaded(versionId, files, intent);
    emit changeVersionOk(versionId);
}
