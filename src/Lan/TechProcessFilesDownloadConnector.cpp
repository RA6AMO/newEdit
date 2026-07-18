#include "Lan/TechProcessFilesDownloadConnector.h"

#include "adressConfig.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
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

TechProcessFilesDownloadConnector::TechProcessFilesDownloadConnector(QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(buildServerBaseUrl())
    , m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

TechProcessFilesDownloadConnector::TechProcessFilesDownloadConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent)
    , m_serverBaseUrl(std::move(serverBaseUrl))
    , m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

TechProcessFilesDownloadConnector::~TechProcessFilesDownloadConnector() = default;

void TechProcessFilesDownloadConnector::setEndpointPath(QString path)
{
    if (path.isEmpty()) {
        return;
    }
    if (!path.startsWith('/')) {
        path.prepend('/');
    }
    m_path = std::move(path);
}

void TechProcessFilesDownloadConnector::setDialogParent(QWidget *parent)
{
    m_dialogParent = parent;
}

void TechProcessFilesDownloadConnector::downloadFiles(const QVector<FileEntry> &files, const QString &saveDir)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        emit downloadError(QStringLiteral("auth: token is empty"));
        return;
    }
    if (saveDir.isEmpty()) {
        emit downloadError(QStringLiteral("Папка для сохранения не указана"));
        return;
    }

    m_pendingFiles.clear();
    for (const FileEntry &entry : files) {
        if (!entry.fileId.trimmed().isEmpty()) {
            m_pendingFiles.append(entry);
        }
    }

    if (m_pendingFiles.isEmpty()) {
        emit downloadError(QStringLiteral("Нет файлов для скачивания"));
        return;
    }

    m_saveDir = saveDir;
    m_currentIndex = 0;
    m_totalBytesReceived = 0;
    m_totalBytesExpected = 0;
    m_successCount = 0;
    m_currentReply = nullptr;

    for (const FileEntry &entry : m_pendingFiles) {
        m_totalBytesExpected += entry.size;
    }

    updateBusyState(true);
    startNextDownload();
}

void TechProcessFilesDownloadConnector::onFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply || reply != m_currentReply) {
        return;
    }

    m_currentReply = nullptr;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus == 404 || reply->error() == QNetworkReply::ContentNotFoundError) {
            emit downloadError(
                QStringLiteral(
                    "Файл не найден на сервере (возможно, был удалён при неудачной замене). "
                    "Добавьте файл заново через «Добавить файлы»."));
        } else {
            emit downloadError(QStringLiteral("Ошибка сети: %1").arg(reply->errorString()));
        }
        m_pendingFiles.clear();
        updateBusyState(false);
        return;
    }

    const QByteArray payload = reply->readAll();
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpStatus != 0 && (httpStatus < 200 || httpStatus >= 300)) {
        const QString apiMessage = extractServerErrorMessage(payload);
        const QString reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
        const QString message = apiMessage.isEmpty() ? reason : apiMessage;
        emit downloadError(QStringLiteral("Ошибка сервера (HTTP %1): %2").arg(httpStatus).arg(message));
        m_pendingFiles.clear();
        updateBusyState(false);
        return;
    }

    if (m_currentIndex >= m_pendingFiles.size()) {
        m_pendingFiles.clear();
        updateBusyState(false);
        return;
    }

    const FileEntry &entry = m_pendingFiles.at(m_currentIndex);

    const QFileInfo fi(m_saveDir, entry.relativePath);
    const QDir targetDir = fi.absoluteDir();
    if (!targetDir.exists() && !targetDir.mkpath(QStringLiteral("."))) {
        emit downloadError(QStringLiteral("Не удалось создать папку: %1").arg(targetDir.absolutePath()));
        m_pendingFiles.clear();
        updateBusyState(false);
        return;
    }

    const QString filePath = fi.absoluteFilePath();
    QFile out(filePath);
    if (!out.open(QIODevice::WriteOnly)) {
        emit downloadError(QStringLiteral("Не удалось открыть файл для записи: %1").arg(filePath));
        m_pendingFiles.clear();
        updateBusyState(false);
        return;
    }
    if (out.write(payload) != payload.size()) {
        out.remove();
        emit downloadError(QStringLiteral("Ошибка записи файла: %1").arg(filePath));
        m_pendingFiles.clear();
        updateBusyState(false);
        return;
    }
    out.close();

    m_totalBytesReceived += (entry.size > 0 ? entry.size : payload.size());
    ++m_successCount;
    ++m_currentIndex;

    emit downloadProgress(m_totalBytesReceived, m_totalBytesExpected > 0 ? m_totalBytesExpected : 0);

    startNextDownload();
}

void TechProcessFilesDownloadConnector::updateBusyState(bool nowBusy)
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

void TechProcessFilesDownloadConnector::startNextDownload()
{
    if (m_currentIndex >= m_pendingFiles.size()) {
        emit downloadFinished(QStringLiteral("Скачано %1 файлов").arg(m_successCount));
        m_pendingFiles.clear();
        updateBusyState(false);
        return;
    }

    const FileEntry &entry = m_pendingFiles.at(m_currentIndex);

    QJsonObject body;
    body.insert(QStringLiteral("file_id"), entry.fileId);

    QNetworkRequest request(QUrl(m_serverBaseUrl + m_path));
    request.setRawHeader("token", m_token.toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));

    m_currentReply = m_networkManager->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));

    connect(m_currentReply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        const qint64 receivedTotal = m_totalBytesReceived + received;
        const qint64 totalTotal = m_totalBytesExpected > 0 ? m_totalBytesExpected : total;
        emit downloadProgress(receivedTotal, totalTotal > 0 ? totalTotal : 0);
    });
    connect(m_currentReply, &QNetworkReply::finished, this, &TechProcessFilesDownloadConnector::onFinished);
}
