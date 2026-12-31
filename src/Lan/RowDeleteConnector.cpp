#include "Lan/RowDeleteConnector.h"

#include "adressConfig.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonParseError>
#include <QSettings>
#include <QMessageBox>

namespace {
QString buildServerBaseUrl()
{
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}

QJsonValue toJsonIntegerLossy(qint64 v)
{
    static constexpr qint64 kMaxSafe = 9007199254740992LL;
    if (v >= -kMaxSafe && v <= kMaxSafe) {
        return QJsonValue(static_cast<double>(v));
    }
    return QJsonValue(QString::number(v));
}

QString formatServerError(const QJsonObject &errObj)
{
    const QString code = errObj.value(QStringLiteral("code")).toString();
    const QString msg = errObj.value(QStringLiteral("message")).toString();
    if (code.isEmpty()) {
        return msg;
    }
    if (msg.isEmpty()) {
        return code;
    }
    return QStringLiteral("%1 (%2)").arg(msg, code);
}
} // namespace

RowDeleteConnector::RowDeleteConnector(QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(buildServerBaseUrl()),
      m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

RowDeleteConnector::RowDeleteConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(std::move(serverBaseUrl)),
      m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

RowDeleteConnector::~RowDeleteConnector() = default;

void RowDeleteConnector::setDeleteEndpointPath(QString path)
{
    if (path.isEmpty()) return;
    if (!path.startsWith('/')) path.prepend('/');
    m_deletePath = std::move(path);
}

void RowDeleteConnector::setRestoreEndpointPath(QString path)
{
    if (path.isEmpty()) return;
    if (!path.startsWith('/')) path.prepend('/');
    m_restorePath = std::move(path);
}

void RowDeleteConnector::setDialogParent(QWidget *parent)
{
    m_dialogParent = parent;
}

void RowDeleteConnector::deleteRow(const QString &table, quint64 rowId)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        emit rowDeleteError(QStringLiteral("auth: token is empty"));
        return;
    }
    const QString t = table.trimmed();
    if (t.isEmpty()) {
        emit rowDeleteError(QStringLiteral("validation: table is empty"));
        return;
    }
    if (rowId == 0) {
        emit rowDeleteError(QStringLiteral("validation: rowId is empty"));
        return;
    }

    QNetworkRequest request(QUrl(m_serverBaseUrl + m_deletePath));
    request.setRawHeader("token", m_token.toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));

    QJsonObject payload;
    payload.insert(QStringLiteral("table"), t);
    payload.insert(QStringLiteral("rowId"), toJsonIntegerLossy(static_cast<qint64>(rowId)));

    QNetworkReply *reply = m_networkManager->post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    reply->setProperty("rowId", QVariant::fromValue(rowId));
    connect(reply, &QNetworkReply::finished, this, &RowDeleteConnector::onDeleteFinished);
}

void RowDeleteConnector::restoreRow(const QString &table, quint64 rowId)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        emit rowRestoreError(QStringLiteral("auth: token is empty"));
        return;
    }
    const QString t = table.trimmed();
    if (t.isEmpty()) {
        emit rowRestoreError(QStringLiteral("validation: table is empty"));
        return;
    }
    if (rowId == 0) {
        emit rowRestoreError(QStringLiteral("validation: rowId is empty"));
        return;
    }

    QNetworkRequest request(QUrl(m_serverBaseUrl + m_restorePath));
    request.setRawHeader("token", m_token.toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));

    QJsonObject payload;
    payload.insert(QStringLiteral("table"), t);
    payload.insert(QStringLiteral("rowId"), toJsonIntegerLossy(static_cast<qint64>(rowId)));

    QNetworkReply *reply = m_networkManager->post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    reply->setProperty("rowId", QVariant::fromValue(rowId));
    connect(reply, &QNetworkReply::finished, this, &RowDeleteConnector::onRestoreFinished);
}

void RowDeleteConnector::onDeleteFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) {
        return;
    }
    reply->deleteLater();

    const quint64 rowId = reply->property("rowId").toULongLong();

    auto showError = [&](const QString &text) {
        emit rowDeleteError(text);
        qWarning() << "[RowDeleteConnector] deleteRow:" << text;
        QMessageBox::critical(m_dialogParent.data(),
                              QStringLiteral("Ошибка"),
                              text,
                              QMessageBox::Ok);
    };

    if (reply->error() != QNetworkReply::NoError
        && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() < 400) {
        showError(QStringLiteral("Ошибка сети: %1").arg(reply->errorString()));
        return;
    }

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    if (httpStatus < 200 || httpStatus >= 300) {
        const QString reasonPhrase = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
        QString serverMessage;
        if (!body.isEmpty()) {
            QJsonParseError parseError;
            const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
            if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
                const QJsonObject root = doc.object();
                const QJsonObject errObj = root.value(QStringLiteral("error")).toObject();
                const QString formatted = formatServerError(errObj);
                if (!formatted.isEmpty()) {
                    serverMessage = formatted;
                }
            }
            if (serverMessage.isEmpty() && body.size() < 512) {
                serverMessage = QString::fromUtf8(body).trimmed();
            }
        }
        if (serverMessage.isEmpty()) {
            showError(QStringLiteral("Ошибка сервера (HTTP %1): %2")
                          .arg(httpStatus)
                          .arg(reasonPhrase.isEmpty() ? QStringLiteral("unknown") : reasonPhrase));
        } else {
            showError(QStringLiteral("Ошибка сервера (HTTP %1): %2\n%3")
                          .arg(httpStatus)
                          .arg(reasonPhrase.isEmpty() ? QStringLiteral("unknown") : reasonPhrase)
                          .arg(serverMessage));
        }
        return;
    }

    quint64 responseRowId = rowId;
    if (!body.isEmpty()) {
        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
        if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
            const QJsonObject root = doc.object();
            const bool ok = root.value(QStringLiteral("ok")).toBool(false);
            if (!ok) {
                const QJsonObject errObj = root.value(QStringLiteral("error")).toObject();
                const QString formatted = formatServerError(errObj);
                if (!formatted.isEmpty()) {
                    showError(formatted);
                } else {
                    showError(QStringLiteral("Ошибка сервера: неизвестная ошибка"));
                }
                return;
            }
            const QJsonObject dataObj = root.value(QStringLiteral("data")).toObject();
            const QJsonValue idValue = dataObj.value(QStringLiteral("id"));
            if (idValue.isString()) {
                bool okNum = false;
                const quint64 parsed = idValue.toString().toULongLong(&okNum);
                if (okNum) {
                    responseRowId = parsed;
                }
            } else if (idValue.isDouble()) {
                responseRowId = static_cast<quint64>(idValue.toDouble());
            }
        }
    }

    emit rowDeleteOk(responseRowId);
}

void RowDeleteConnector::onRestoreFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) {
        return;
    }
    reply->deleteLater();

    const quint64 rowId = reply->property("rowId").toULongLong();

    auto showError = [&](const QString &text) {
        emit rowRestoreError(text);
        qWarning() << "[RowDeleteConnector] restoreRow:" << text;
        QMessageBox::critical(m_dialogParent.data(),
                              QStringLiteral("Ошибка"),
                              text,
                              QMessageBox::Ok);
    };

    if (reply->error() != QNetworkReply::NoError
        && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() < 400) {
        showError(QStringLiteral("Ошибка сети: %1").arg(reply->errorString()));
        return;
    }

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    if (httpStatus < 200 || httpStatus >= 300) {
        const QString reasonPhrase = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
        QString serverMessage;
        if (!body.isEmpty()) {
            QJsonParseError parseError;
            const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
            if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
                const QJsonObject root = doc.object();
                const QJsonObject errObj = root.value(QStringLiteral("error")).toObject();
                const QString formatted = formatServerError(errObj);
                if (!formatted.isEmpty()) {
                    serverMessage = formatted;
                }
            }
            if (serverMessage.isEmpty() && body.size() < 512) {
                serverMessage = QString::fromUtf8(body).trimmed();
            }
        }
        if (serverMessage.isEmpty()) {
            showError(QStringLiteral("Ошибка сервера (HTTP %1): %2")
                          .arg(httpStatus)
                          .arg(reasonPhrase.isEmpty() ? QStringLiteral("unknown") : reasonPhrase));
        } else {
            showError(QStringLiteral("Ошибка сервера (HTTP %1): %2\n%3")
                          .arg(httpStatus)
                          .arg(reasonPhrase.isEmpty() ? QStringLiteral("unknown") : reasonPhrase)
                          .arg(serverMessage));
        }
        return;
    }

    quint64 responseRowId = rowId;
    if (!body.isEmpty()) {
        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
        if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
            const QJsonObject root = doc.object();
            const bool ok = root.value(QStringLiteral("ok")).toBool(false);
            if (!ok) {
                const QJsonObject errObj = root.value(QStringLiteral("error")).toObject();
                const QString formatted = formatServerError(errObj);
                if (!formatted.isEmpty()) {
                    showError(formatted);
                } else {
                    showError(QStringLiteral("Ошибка сервера: неизвестная ошибка"));
                }
                return;
            }
            const QJsonObject dataObj = root.value(QStringLiteral("data")).toObject();
            const QJsonValue idValue = dataObj.value(QStringLiteral("id"));
            if (idValue.isString()) {
                bool okNum = false;
                const quint64 parsed = idValue.toString().toULongLong(&okNum);
                if (okNum) {
                    responseRowId = parsed;
                }
            } else if (idValue.isDouble()) {
                responseRowId = static_cast<quint64>(idValue.toDouble());
            }
        }
    }

    emit rowRestoreOk(responseRowId);
}
