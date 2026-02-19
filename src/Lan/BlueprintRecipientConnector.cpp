#include "Lan/BlueprintRecipientConnector.h"

#include "adressConfig.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

namespace {
QString buildServerBaseUrl()
{
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}

QString extractServerErrorMessage(const QByteArray &payload)
{
    if (payload.isEmpty()) {
        return {};
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        return {};
    }

    const QJsonObject root = doc.object();
    const QJsonObject errorObj = root.value(QStringLiteral("error")).toObject();
    return errorObj.value(QStringLiteral("message")).toString().trimmed();
}
}

BlueprintRecipientConnector::BlueprintRecipientConnector(QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(buildServerBaseUrl())
    , m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

BlueprintRecipientConnector::BlueprintRecipientConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(std::move(serverBaseUrl))
    , m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

BlueprintRecipientConnector::~BlueprintRecipientConnector() = default;

void BlueprintRecipientConnector::setEndpointPath(QString path)
{
    if (path.isEmpty()) {
        return;
    }
    if (!path.startsWith('/')) {
        path.prepend('/');
    }
    m_path = std::move(path);
}

void BlueprintRecipientConnector::requestMainBlueprint(qint64 globalId, bool detail, const QString &savePath)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        emit downloadError(QStringLiteral("auth: token is empty"), globalId);
        return;
    }
    if (globalId <= 0) {
        emit downloadError(QStringLiteral("validation: global_id must be > 0"), globalId);
        return;
    }

    QJsonObject body;
    body.insert(QStringLiteral("global_id"), globalId);
    body.insert(QStringLiteral("detail"), detail);

    QNetworkRequest request(QUrl(m_serverBaseUrl + m_path));
    request.setRawHeader("token", m_token.toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));

    QNetworkReply *reply = m_networkManager->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    reply->setProperty("globalId", globalId);
    if (!savePath.isEmpty()) {
        reply->setProperty("savePath", savePath);
    }
    m_inFlightReplies.insert(reply, globalId);

    if (m_inFlightReplies.size() == 1) {
        updateBusyState(true);
    }

    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        emit downloadProgress(received, total);
    });
    connect(reply, &QNetworkReply::finished, this, &BlueprintRecipientConnector::onFinished);
}

void BlueprintRecipientConnector::onFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) {
        return;
    }

    const qint64 globalId = m_inFlightReplies.take(reply);

    auto finishAndCleanup = [&]() {
        const bool stillBusy = !m_inFlightReplies.isEmpty();
        updateBusyState(stillBusy);
        reply->deleteLater();
    };

    if (reply->error() != QNetworkReply::NoError) {
        emit downloadError(QStringLiteral("Ошибка сети: %1").arg(reply->errorString()), globalId);
        finishAndCleanup();
        return;
    }

    const QByteArray payload = reply->readAll();
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpStatus != 0 && (httpStatus < 200 || httpStatus >= 300)) {
        const QString apiMessage = extractServerErrorMessage(payload);
        const QString reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
        const QString message = apiMessage.isEmpty() ? reason : apiMessage;
        emit downloadError(QStringLiteral("Ошибка сервера (HTTP %1): %2").arg(httpStatus).arg(message), globalId);
        finishAndCleanup();
        return;
    }

    if (payload.isEmpty()) {
        emit downloadError(QStringLiteral("Сервер вернул пустой файл"), globalId);
        finishAndCleanup();
        return;
    }

    QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    if (tempDir.isEmpty()) {
        tempDir = QDir::tempPath();
    }
    QDir dir(tempDir);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        emit downloadError(QStringLiteral("Не удалось создать временную папку"), globalId);
        finishAndCleanup();
        return;
    }

    QString fileName = extractFilename(reply, globalId);
    QString filePath = dir.filePath(fileName);
    if (QFileInfo::exists(filePath)) {
        const QFileInfo fi(fileName);
        const QString base = fi.completeBaseName();
        const QString ext = fi.completeSuffix();
        fileName = ext.isEmpty()
                       ? QStringLiteral("%1_%2").arg(base).arg(QDateTime::currentMSecsSinceEpoch())
                       : QStringLiteral("%1_%2.%3").arg(base).arg(QDateTime::currentMSecsSinceEpoch()).arg(ext);
        filePath = dir.filePath(fileName);
    }

    QSaveFile out(filePath);
    if (!out.open(QIODevice::WriteOnly)) {
        emit downloadError(QStringLiteral("Не удалось открыть временный файл для записи"), globalId);
        finishAndCleanup();
        return;
    }
    if (out.write(payload) != payload.size()) {
        out.cancelWriting();
        emit downloadError(QStringLiteral("Ошибка записи файла"), globalId);
        finishAndCleanup();
        return;
    }
    if (!out.commit()) {
        emit downloadError(QStringLiteral("Не удалось сохранить файл"), globalId);
        finishAndCleanup();
        return;
    }

    const QString targetSavePath = reply->property("savePath").toString();
    if (!targetSavePath.isEmpty()) {
        const QFileInfo targetInfo(targetSavePath);
        const QDir targetDir = targetInfo.absoluteDir();
        if (!targetDir.exists() && !targetDir.mkpath(QStringLiteral("."))) {
            emit downloadError(QStringLiteral("Не удалось создать папку для сохранения"), globalId);
            QFile::remove(filePath);
            finishAndCleanup();
            return;
        }
        if (!QFile::copy(filePath, targetSavePath)) {
            emit downloadError(QStringLiteral("Не удалось скопировать файл в выбранное место"), globalId);
            QFile::remove(filePath);
            finishAndCleanup();
            return;
        }
        QFile::remove(filePath);
        const bool opened = QDesktopServices::openUrl(QUrl::fromLocalFile(targetSavePath));
        if (!opened) {
            emit downloadError(QStringLiteral("Файл сохранён, но не удалось открыть его приложением по умолчанию"), globalId);
        }
        emit downloadFinished(targetSavePath, globalId);
        finishAndCleanup();
        return;
    }

    const bool opened = QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
    if (!opened) {
        emit downloadError(QStringLiteral("Файл скачан, но не удалось открыть его приложением по умолчанию"), globalId);
        emit downloadFinished(filePath, globalId);
        finishAndCleanup();
        return;
    }

    emit downloadFinished(filePath, globalId);
    finishAndCleanup();
}

void BlueprintRecipientConnector::updateBusyState(bool nowBusy)
{
    if (m_isBusy == nowBusy) {
        return;
    }
    m_isBusy = nowBusy;
    emit downloadBusyChanged(m_isBusy);
    if (!m_isBusy) {
        emit downloadProgress(0, 0);
    }
}

QString BlueprintRecipientConnector::extractFilename(QNetworkReply *reply, qint64 globalId) const
{
    if (!reply) {
        return QStringLiteral("blueprint_%1.bin").arg(globalId);
    }

    const QByteArray cd = reply->rawHeader("Content-Disposition");
    if (!cd.isEmpty()) {
        static const QRegularExpression re(
            QStringLiteral("filename\\*?=(?:UTF-8''|\\\")?([^\\\";]+)"),
            QRegularExpression::CaseInsensitiveOption);
        const QString cdStr = QString::fromUtf8(cd);
        const QRegularExpressionMatch m = re.match(cdStr);
        if (m.hasMatch()) {
            QString fileName = m.captured(1).trimmed();
            fileName.remove(QLatin1Char('"'));
            if (!fileName.isEmpty()) {
                return fileName;
            }
        }
    }

    const QByteArray contentType =
        reply->header(QNetworkRequest::ContentTypeHeader).toByteArray().isEmpty()
            ? reply->rawHeader("Content-Type")
            : reply->header(QNetworkRequest::ContentTypeHeader).toByteArray();
    const QString ext = extensionFromContentType(contentType);
    return QStringLiteral("blueprint_%1.%2").arg(globalId).arg(ext);
}

QString BlueprintRecipientConnector::extensionFromContentType(const QByteArray &contentType) const
{
    const QByteArray ct = contentType.toLower();
    if (ct.contains("application/pdf")) return QStringLiteral("pdf");
    if (ct.contains("application/dwg")) return QStringLiteral("dwg");
    if (ct.contains("application/dxf")) return QStringLiteral("dxf");
    if (ct.contains("application/octet-stream")) return QStringLiteral("bin");
    return QStringLiteral("bin");
}
