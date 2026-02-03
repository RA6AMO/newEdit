#include "Lan/ImageRecipientConnector.h"

#include "adressConfig.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>
#include <QVariant>
#include <QRegularExpression>
#include <QImage>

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

QString makeKeySingle(int nodeId,
                      bool small,
                      quint64 rowId,
                      const QString &dbName,
                      const QString &reason)
{
    QString key;
    key.reserve(96);
    key += QString::number(nodeId);
    key += QLatin1Char('|');
    key += (small ? QLatin1Char('1') : QLatin1Char('0'));
    key += QLatin1Char('|');
    key += QString::number(rowId);
    key += QLatin1Char('|');
    key += dbName;
    key += QLatin1Char('|');
    key += reason;
    return key;
}

QString reasonToString(ImageRequestReason reason)
{
    switch (reason) {
    case ImageRequestReason::ForDrawingInTable:
        return QStringLiteral("for_drawing_in_a_table");
    case ImageRequestReason::ForDrawForModalWindow:
        return QStringLiteral("for_draw_for_modal_window");
    case ImageRequestReason::ForCopyToClipboard:
        return QStringLiteral("for_copy_to_clipboard");
    }
    return QStringLiteral("unknown");
}

QByteArray extractBoundary(const QByteArray &contentType)
{
    // ожидаем: multipart/mixed; boundary=boundary_xxx
    // boundary может быть в кавычках.
    // Делаем простую, но устойчивую выборку.
    const QByteArray ctLower = contentType.toLower();
    const int bPos = ctLower.indexOf("boundary=");
    if (bPos < 0) {
        return QByteArray();
    }
    QByteArray b = contentType.mid(bPos + 9).trimmed();
    const int semi = b.indexOf(';');
    if (semi >= 0) {
        b = b.left(semi).trimmed();
    }
    if (b.size() >= 2 && ((b.front() == '"' && b.back() == '"') || (b.front() == '\'' && b.back() == '\''))) {
        b = b.mid(1, b.size() - 2);
    }
    return b.trimmed();
}

QHash<QByteArray, QByteArray> parseHeaders(const QByteArray &headerBlock)
{
    QHash<QByteArray, QByteArray> out;
    const QList<QByteArray> lines = headerBlock.split('\n');
    for (QByteArray line : lines) {
        if (!line.isEmpty() && line.endsWith('\r')) {
            line.chop(1);
        }
        const int colon = line.indexOf(':');
        if (colon <= 0) continue;
        QByteArray key = line.left(colon).trimmed().toLower();
        QByteArray val = line.mid(colon + 1).trimmed();
        if (!key.isEmpty()) {
            out.insert(std::move(key), std::move(val));
        }
    }
    return out;
}

QByteArray trimTrailingCrlf(QByteArray b)
{
    while (b.endsWith("\r\n")) {
        b.chop(2);
    }
    while (b.endsWith('\n') || b.endsWith('\r')) {
        b.chop(1);
    }
    return b;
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

void ImageRecipientConnector::requestImage(int nodeId,
                                           quint64 rowId,
                                           const QString &dbName,
                                           ImageRequestReason reason,
                                           bool small)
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
    if (rowId == 0) {
        emit imagesError(QStringLiteral("validation: rowId must be > 0"));
        return;
    }
    if (dbName.isEmpty()) {
        emit imagesError(QStringLiteral("validation: dbName must not be empty"));
        return;
    }

    const QString reasonName = reasonToString(reason);
    const QString key = makeKeySingle(nodeId, small, rowId, dbName, reasonName);
    if (m_inFlightKeys.contains(key)) {
        return; // дедуп: такой запрос уже выполняется
    }

    const quint64 seq = ++m_requestSeq;
    m_latestSeqByKey.insert(key, seq);

    QJsonObject body;
    body.insert(QStringLiteral("nodeId"), nodeId);
    body.insert(QStringLiteral("small"), small);
    body.insert(QStringLiteral("rowId"), toJsonIntegerLossy(rowId));
    body.insert(QStringLiteral("dbName"), dbName);
    body.insert(QStringLiteral("reason"), reasonName);

    QNetworkRequest request(QUrl(m_serverBaseUrl + m_path));
    request.setRawHeader("token", m_token.toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));

    const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
    QNetworkReply *reply = m_networkManager->post(request, payload);
    reply->setProperty("requestSeq", QVariant::fromValue(seq));
    reply->setProperty("nodeId", nodeId);
    reply->setProperty("small", small);
    reply->setProperty("rowId", QVariant::fromValue(static_cast<qulonglong>(rowId)));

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
    const quint64 rowId = reply->property("rowId").toULongLong();

    // Устаревший ответ — игнорируем (защита от быстрой пагинации), но ВАЖНО:
    // т.к. запросы теперь по одному rowId, сравниваем “актуальность” по key, а не по глобальному m_requestSeq.
    if (!key.isEmpty()) {
        const quint64 latestForKey = m_latestSeqByKey.value(key, 0);
        if (latestForKey != 0 && seq != latestForKey) {
            reply->deleteLater();
            return;
        }
    }

    auto fail = [&](const QString &msg) {
        emit imagesError(msg);
    };

    if (reply->error() != QNetworkReply::NoError) {
        // Мы не abort() по дизайну, но на всякий случай не считаем отмену “ошибкой”.
        if (reply->error() == QNetworkReply::OperationCanceledError) {
            reply->deleteLater();
            return;
        }
        fail(QStringLiteral("Ошибка сети: %1").arg(reply->errorString()));
        reply->deleteLater();
        return;
    }

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpStatus != 0 && (httpStatus < 200 || httpStatus >= 300)) {
        const QString reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
        fail(QStringLiteral("Ошибка сервера (HTTP %1): %2").arg(httpStatus).arg(reason));
        reply->deleteLater();
        return;
    }

    // Разбор multipart/mixed ответа:
    // - бинарные части: изображения с заголовками X-Row-Id / X-Db-Name / X-Link-*
    // - финальная JSON часть: { ok:true, errors:[...] }
    const QByteArray contentType =
        reply->header(QNetworkRequest::ContentTypeHeader).toByteArray().isEmpty()
            ? reply->rawHeader("Content-Type")
            : reply->header(QNetworkRequest::ContentTypeHeader).toByteArray();

    const QByteArray boundary = extractBoundary(contentType);
    const QByteArray payload = reply->readAll();

    if (boundary.isEmpty() || payload.isEmpty()) {
        // Сервер может вернуть JSON-ошибку вместо multipart.
        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(payload, &pe);
        if (pe.error == QJsonParseError::NoError && doc.isObject()) {
            const QJsonObject obj = doc.object();
            if (obj.contains(QStringLiteral("ok")) && !obj.value(QStringLiteral("ok")).toBool(true)) {
                const QJsonObject err = obj.value(QStringLiteral("error")).toObject();
                const QString msg = err.value(QStringLiteral("message")).toString();
                fail(msg.isEmpty() ? QStringLiteral("Ошибка сервера") : msg);
            } else {
                fail(QStringLiteral("Ожидался multipart, получен JSON"));
            }
        } else {
            fail(QStringLiteral("Ожидался multipart/mixed, но Content-Type/тело некорректны"));
        }

        reply->deleteLater();
        return;
    }

    const QByteArray delim = QByteArray("--") + boundary;
    const QByteArray delimCrlf = QByteArray("\r\n") + delim;

    int pos = payload.indexOf(delim);
    if (pos < 0) {
        fail(QStringLiteral("multipart: boundary не найден в теле ответа"));
        reply->deleteLater();
        return;
    }

    // Первая граница может быть в начале без \r\n
    pos += delim.size();

    QString aggregatedErrors;

    while (pos >= 0 && pos < payload.size()) {
        // Закрывающая граница
        if (payload.mid(pos, 2) == "--") {
            break;
        }
        // Ожидаемый перенос строки после границы
        if (payload.mid(pos, 2) == "\r\n") {
            pos += 2;
        } else if (payload.mid(pos, 1) == "\n") {
            pos += 1;
        }

        const int headerEnd = payload.indexOf("\r\n\r\n", pos);
        if (headerEnd < 0) {
            break;
        }
        const QByteArray headerBlock = payload.mid(pos, headerEnd - pos);
        const QHash<QByteArray, QByteArray> headers = parseHeaders(headerBlock);
        pos = headerEnd + 4;

        // Ищем следующую границу. У drogon части заканчиваются \r\n перед "--boundary".
        int next = payload.indexOf(delimCrlf, pos);
        if (next < 0) {
            // fallback: на случай нестандартного переноса
            next = payload.indexOf(delim, pos);
        }
        if (next < 0) {
            next = payload.size();
        }

        QByteArray bodyBytes = payload.mid(pos, next - pos);
        bodyBytes = trimTrailingCrlf(std::move(bodyBytes));
        pos = next;

        // Сдвигаем pos на следующую границу, если нашли её в режиме delimCrlf
        if (pos < payload.size() && payload.mid(pos, delimCrlf.size()) == delimCrlf) {
            pos += delimCrlf.size();
        } else if (pos < payload.size() && payload.mid(pos, delim.size()) == delim) {
            pos += delim.size();
        }

        const QByteArray ct = headers.value("content-type").toLower();
        if (ct.contains("application/json")) {
            QJsonParseError pe;
            const QJsonDocument doc = QJsonDocument::fromJson(bodyBytes, &pe);
            if (pe.error == QJsonParseError::NoError && doc.isObject()) {
                const QJsonObject obj = doc.object();
                if (obj.contains(QStringLiteral("ok")) && obj.value(QStringLiteral("ok")).toBool(true)) {
                    const QJsonArray errArr = obj.value(QStringLiteral("errors")).toArray();
                    if (!errArr.isEmpty()) {
                        QStringList lines;
                        lines.reserve(errArr.size());
                        for (const QJsonValue &v : errArr) {
                            const QJsonObject e = v.toObject();
                            const QString rid = e.value(QStringLiteral("rowId")).toVariant().toString();
                            const QString db = e.value(QStringLiteral("dbName")).toString();
                            const QString code = e.value(QStringLiteral("code")).toString();
                            const QString msg = e.value(QStringLiteral("message")).toString();
                            QString line = QStringLiteral("rowId=%1").arg(rid);
                            if (!db.isEmpty()) line += QStringLiteral(" dbName=%1").arg(db);
                            if (!code.isEmpty()) line += QStringLiteral(" code=%1").arg(code);
                            if (!msg.isEmpty()) line += QStringLiteral(" msg=%1").arg(msg);
                            lines.push_back(line);
                        }
                        aggregatedErrors = lines.join(QStringLiteral("\n"));
                    }
                } else if (obj.contains(QStringLiteral("ok")) && !obj.value(QStringLiteral("ok")).toBool(true)) {
                    const QJsonObject err = obj.value(QStringLiteral("error")).toObject();
                    const QString msg = err.value(QStringLiteral("message")).toString();
                    aggregatedErrors = msg.isEmpty() ? QStringLiteral("Ошибка сервера") : msg;
                }
            }
            continue;
        }

        // Бинарная часть (изображение)
        const QByteArray rowIdH = headers.value("x-row-id");
        const QByteArray dbNameH = headers.value("x-db-name");
        if (rowIdH.isEmpty() || dbNameH.isEmpty()) {
            // Это может быть не-изображение или неконсистентная часть — пропускаем.
            continue;
        }

        bool okRid = false;
        const quint64 partRowId = QString::fromUtf8(rowIdH).toULongLong(&okRid);
        if (!okRid || partRowId == 0) {
            continue;
        }

        const QString dbName = QString::fromUtf8(dbNameH);
        const QString reason = QString::fromUtf8(headers.value("x-reason"));
        const QString linkName = QString::fromUtf8(headers.value("x-link-name"));
        const QString linkUrl = QString::fromUtf8(headers.value("x-link-url"));

        QImage img = QImage::fromData(bodyBytes);
        if (img.isNull()) {
            // Не удалось распознать как изображение
            continue;
        }

        if (small) {
            // Нормализация: максимум 256px по большей стороне (если сервер вдруг вернул больше).
            static constexpr int kMaxSide = 256;
            const int maxSide = qMax(img.width(), img.height());
            if (maxSide > kMaxSide) {
                img = img.scaled(kMaxSide, kMaxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            }
        }

        emit imagePartReceived(nodeId, partRowId, small, dbName, reason, img, linkName, linkUrl, seq);
    }

    if (!aggregatedErrors.isEmpty()) {
        fail(aggregatedErrors);
    }

    emit imageReceived(nodeId, rowId, small, seq);
    //emit imagesReceived(nodeId, small, seq);

    reply->deleteLater();
}
