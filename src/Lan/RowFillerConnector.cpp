#include "Lan/RowFillerConnector.h"

#include "adressConfig.h"

#include <QSettings>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QJsonParseError>
#include <QImage>
#include <QBuffer>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QUrl>
#include <QDateTime>
#include <QDate>

#include <stdexcept>

namespace {
QString buildServerBaseUrl()
{
    // SERVER_ADDRESS / SERVER_PORT - строковые литералы из adressConfig.h
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}

QString tableColumnTypeToString(TableColumnType t)
{
    switch (t) {
    case TableColumnType::Integer:        return QStringLiteral("Integer");
    case TableColumnType::String:         return QStringLiteral("String");
    case TableColumnType::Double:         return QStringLiteral("Double");
    case TableColumnType::Date:           return QStringLiteral("Date");
    case TableColumnType::Image:          return QStringLiteral("Image");
    case TableColumnType::ImageWithLink:  return QStringLiteral("ImageWithLink");
    case TableColumnType::File:           return QStringLiteral("File");
    case TableColumnType::FileWithLink:   return QStringLiteral("FileWithLink");
    case TableColumnType::Folder:         return QStringLiteral("Folder");
    case TableColumnType::Link:           return QStringLiteral("Link");
    case TableColumnType::ButtonDelegate: return QStringLiteral("ButtonDelegate");
    case TableColumnType::CustomDelegate: return QStringLiteral("CustomDelegate");
    }
    return QStringLiteral("Unknown");
}

static constexpr int DEMO_IMAGE_MAX_SIDE = 256;

QImage makeSmallImage(const QImage &src)
{
    if (src.isNull()) {
        return QImage();
    }
    const int maxSide = qMax(src.width(), src.height());
    if (maxSide <= DEMO_IMAGE_MAX_SIDE) {
        return src;
    }
    return src.scaled(DEMO_IMAGE_MAX_SIDE,
                      DEMO_IMAGE_MAX_SIDE,
                      Qt::KeepAspectRatio,
                      Qt::SmoothTransformation);
}

QByteArray imageToPngBytes(const QImage &img, bool *ok)
{
    if (ok) *ok = false;
    if (img.isNull()) {
        return QByteArray();
    }
    QByteArray bytes;
    QBuffer buf(&bytes);
    if (!buf.open(QIODevice::WriteOnly)) {
        return QByteArray();
    }
    const bool saved = img.save(&buf, "PNG");
    if (!saved) {
        return QByteArray();
    }
    if (ok) *ok = true;
    return bytes;
}

QJsonValue toJsonIntegerLossy(qint64 v)
{
    // QJsonValue нативно хранит числа как double. Сохраняем int-ы точно пока это безопасно.
    // 2^53 ~= 9e15 — граница точного хранения целых в double.
    static constexpr qint64 kMaxSafe = 9007199254740992LL; // 2^53
    if (v >= -kMaxSafe && v <= kMaxSafe) {
        return QJsonValue(static_cast<double>(v));
    }
    // Если слишком большое — отправим строкой, а типом дадим серверу понять, что это Integer.
    return QJsonValue(QString::number(v));
}

QString joinIssues(const QList<RowFillerConnector::ValidationIssue> &issues)
{
    QStringList lines;
    lines.reserve(issues.size());
    for (const auto &i : issues) {
        if (!i.dbName.isEmpty()) {
            lines.push_back(QStringLiteral("%1: %2").arg(i.dbName, i.message));
        } else {
            lines.push_back(i.message);
        }
    }
    return lines.join(QStringLiteral("\n"));
}
} // namespace

RowFillerConnector::RowFillerConnector(QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(buildServerBaseUrl()),
      m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

RowFillerConnector::RowFillerConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(std::move(serverBaseUrl)),
      m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

RowFillerConnector::~RowFillerConnector() = default;

void RowFillerConnector::setCreateEndpointPath(QString path)
{
    if (path.isEmpty()) return;
    if (!path.startsWith('/')) path.prepend('/');
    m_createPath = std::move(path);
}

void RowFillerConnector::setUploadEndpointPath(QString path)
{
    if (path.isEmpty()) return;
    if (!path.startsWith('/')) path.prepend('/');
    m_uploadPath = std::move(path);
}

void RowFillerConnector::sendNewRow(const NewRowDraft &draft)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        emit rowSendError(QStringLiteral("auth: token is empty"));
        return;
    }

    RowSendPlan plan;
    try {
        plan = buildPlanOrThrow(draft);
    } catch (const std::exception &e) {
        emit rowSendError(QStringLiteral("validation: %1").arg(QString::fromUtf8(e.what())));
        return;
    }

    postCreate(plan);
}

RowFillerConnector::RowSendPlan RowFillerConnector::buildPlanOrThrow(const NewRowDraft &draft)
{
    QList<ValidationIssue> issues;

    const QString table = draft.table.trimmed();
    if (table.isEmpty()) {
        issues.push_back({ QStringLiteral("table"), QStringLiteral("обязательное поле") });
    }
    if (draft.fields.isEmpty()) {
        issues.push_back({ QStringLiteral("fields"), QStringLiteral("обязательное поле (QVariantMap)") });
    }
    if (draft.Types.isEmpty()) {
        issues.push_back({ QStringLiteral("Types"), QStringLiteral("обязательное поле (dbName -> TableColumnType)") });
    }
    if (!issues.isEmpty()) {
        throw std::runtime_error(joinIssues(issues).toUtf8().constData());
    }

    RowSendPlan plan;
    plan.table = table;

    // meta: кладём опциональные метаданные для ImageWithLink (сервер сам решит, что с этим делать).
    QJsonObject imageMeta;

    for (auto it = draft.Types.constBegin(); it != draft.Types.constEnd(); ++it) {
        const QString dbName = it.key();
        const TableColumnType type = it.value();

        // id назначает сервер
        if (dbName == QStringLiteral("id")) {
            continue;
        }

        plan.types.insert(dbName, tableColumnTypeToString(type));

        auto addNullSimple = [&]() {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
            plan.simpleFields.insert(dbName, QJsonValue(QJsonValue::Null));
        };

        const QVariant v = draft.fields.value(dbName);

        switch (type) {
        case TableColumnType::Integer: {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
            if (!v.isValid() || v.isNull()) {
                addNullSimple();
                break;
            }
            bool ok = false;
            const qint64 n = v.toLongLong(&ok);
            if (!ok) {
                issues.push_back({ dbName, QStringLiteral("ожидалось Integer") });
                break;
            }
            plan.simpleFields.insert(dbName, toJsonIntegerLossy(n));
            break;
        }
        case TableColumnType::Double: {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
            if (!v.isValid() || v.isNull()) {
                addNullSimple();
                break;
            }
            bool ok = false;
            const double d = v.toDouble(&ok);
            if (!ok) {
                issues.push_back({ dbName, QStringLiteral("ожидалось Double") });
                break;
            }
            plan.simpleFields.insert(dbName, QJsonValue(d));
            break;
        }
        case TableColumnType::String:
        case TableColumnType::Folder:
        case TableColumnType::Link:
        case TableColumnType::File:
        case TableColumnType::FileWithLink: {
            // Пока File/FileWithLink/Folder/Link ведём как simple string (расширение под файлы будет через attachments позже).
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
            if (!v.isValid() || v.isNull()) {
                addNullSimple();
                break;
            }
            plan.simpleFields.insert(dbName, QJsonValue(v.toString()));
            break;
        }
        case TableColumnType::Date: {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
            if (!v.isValid() || v.isNull()) {
                addNullSimple();
                break;
            }
            // Сериализуем в ISO 8601.
            if (v.canConvert<QDateTime>()) {
                const QDateTime dt = v.toDateTime();
                if (!dt.isValid()) {
                    issues.push_back({ dbName, QStringLiteral("ожидалось Date/DateTime (валидное)") });
                    break;
                }
                plan.simpleFields.insert(dbName, QJsonValue(dt.toString(Qt::ISODate)));
            } else if (v.canConvert<QDate>()) {
                const QDate d = v.toDate();
                if (!d.isValid()) {
                    issues.push_back({ dbName, QStringLiteral("ожидалось Date (валидное)") });
                    break;
                }
                plan.simpleFields.insert(dbName, QJsonValue(d.toString(Qt::ISODate)));
            } else {
                issues.push_back({ dbName, QStringLiteral("ожидалось Date/DateTime") });
            }
            break;
        }
        case TableColumnType::Image:
        case TableColumnType::ImageWithLink: {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Complex);

            if (!v.isValid() || v.isNull() || !v.canConvert<QImage>()) {
                issues.push_back({ dbName, QStringLiteral("ожидалось изображение (QImage) в fields") });
                break;
            }
            const QImage big = qvariant_cast<QImage>(v);
            if (big.isNull()) {
                issues.push_back({ dbName, QStringLiteral("изображение пустое") });
                break;
            }

            // small берём из additionalFields, если нет — генерируем из big.
            QImage small;
            const QVariant av = draft.additionalFields.value(dbName);
            if (av.isValid() && !av.isNull() && av.canConvert<QImage>()) {
                small = qvariant_cast<QImage>(av);
            }
            if (small.isNull()) {
                small = makeSmallImage(big);
            }

            bool okBig = false;
            const QByteArray bigBytes = imageToPngBytes(big, &okBig);
            if (!okBig || bigBytes.isEmpty()) {
                issues.push_back({ dbName, QStringLiteral("не удалось сериализовать image (PNG)") });
                break;
            }

            bool okSmall = false;
            const QByteArray smallBytes = imageToPngBytes(small, &okSmall);
            if (!okSmall || smallBytes.isEmpty()) {
                issues.push_back({ dbName, QStringLiteral("не удалось сериализовать image_small (PNG)") });
                break;
            }

            // Вложения отправляем во 2-й запрос (upload).
            Attachment aBig;
            aBig.dbName = dbName;
            aBig.role = QStringLiteral("image");
            aBig.data = bigBytes;
            aBig.mimeType = QStringLiteral("image/png");
            aBig.filename = QStringLiteral("%1_image.png").arg(dbName);
            plan.attachments.push_back(std::move(aBig));

            Attachment aSmall;
            aSmall.dbName = dbName;
            aSmall.role = QStringLiteral("image_small");
            aSmall.data = smallBytes;
            aSmall.mimeType = QStringLiteral("image/png");
            aSmall.filename = QStringLiteral("%1_image_small.png").arg(dbName);
            plan.attachments.push_back(std::move(aSmall));

            if (type == TableColumnType::ImageWithLink) {
                QJsonObject m;
                const QString name = draft.NameOpt.value(dbName);
                const QString link = draft.LinkOpt.value(dbName);
                if (!name.isEmpty()) m.insert(QStringLiteral("name"), name);
                if (!link.isEmpty()) m.insert(QStringLiteral("link"), link);
                if (!m.isEmpty()) {
                    imageMeta.insert(dbName, m);
                }
            }
            break;
        }
        case TableColumnType::ButtonDelegate:
        case TableColumnType::CustomDelegate:
            // Эти поля не должны улетать на сервер как данные строки.
            break;
        }
    }

    if (!imageMeta.isEmpty()) {
        plan.meta.insert(QStringLiteral("imageMeta"), imageMeta);
    }

    if (!issues.isEmpty()) {
        throw std::runtime_error(joinIssues(issues).toUtf8().constData());
    }
    return plan;
}

QNetworkReply* RowFillerConnector::postCreate(const RowSendPlan &plan)
{
    QNetworkRequest request(QUrl(m_serverBaseUrl + m_createPath));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("token", m_token.toUtf8());

    QJsonObject root;
    root.insert(QStringLiteral("table"), plan.table);
    root.insert(QStringLiteral("fields"), plan.simpleFields);
    root.insert(QStringLiteral("types"), plan.types);
    if (!plan.meta.isEmpty()) {
        root.insert(QStringLiteral("meta"), plan.meta);
    }

    const QByteArray body = QJsonDocument(root).toJson(QJsonDocument::Compact);
    QNetworkReply *reply = m_networkManager->post(request, body);

    auto planPtr = QSharedPointer<RowSendPlan>::create(plan);
    m_createPlans.insert(reply, planPtr);

    connect(reply, &QNetworkReply::finished, this, &RowFillerConnector::onCreateFinished);
    return reply;
}

QNetworkReply* RowFillerConnector::postUpload(quint64 rowId, const RowSendPlan &plan)
{
    QNetworkRequest request(QUrl(m_serverBaseUrl + m_uploadPath));
    request.setRawHeader("token", m_token.toUtf8());

    // multipart/form-data:
    // - rowId
    // - для каждого вложения i: field_i, role_i, file_i
    auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);

    {
        QHttpPart p;
        p.setHeader(QNetworkRequest::ContentDispositionHeader, QVariant("form-data; name=\"rowId\""));
        p.setBody(QByteArray::number(rowId));
        multi->append(p);
    }

    for (int i = 0; i < plan.attachments.size(); ++i) {
        const Attachment &a = plan.attachments[i];

        {
            QHttpPart p;
            p.setHeader(QNetworkRequest::ContentDispositionHeader,
                        QVariant(QStringLiteral("form-data; name=\"field_%1\"").arg(i)));
            p.setBody(a.dbName.toUtf8());
            multi->append(p);
        }
        {
            QHttpPart p;
            p.setHeader(QNetworkRequest::ContentDispositionHeader,
                        QVariant(QStringLiteral("form-data; name=\"role_%1\"").arg(i)));
            p.setBody(a.role.toUtf8());
            multi->append(p);
        }
        {
            QHttpPart p;
            p.setHeader(QNetworkRequest::ContentTypeHeader, QVariant(a.mimeType));
            p.setHeader(QNetworkRequest::ContentDispositionHeader,
                        QVariant(QStringLiteral("form-data; name=\"file_%1\"; filename=\"%2\"")
                                    .arg(i)
                                    .arg(a.filename)));
            p.setBody(a.data);
            multi->append(p);
        }
    }

    QNetworkReply *reply = m_networkManager->post(request, multi);
    reply->setProperty("rowId", QVariant::fromValue<qulonglong>(rowId));
    multi->setParent(reply); // удалится вместе с reply

    auto planPtr = QSharedPointer<RowSendPlan>::create(plan);
    m_uploadPlans.insert(reply, planPtr);

    connect(reply, &QNetworkReply::finished, this, &RowFillerConnector::onUploadFinished);
    return reply;
}

void RowFillerConnector::onCreateFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) {
        emit rowSendError(QStringLiteral("internal: sender is not QNetworkReply"));
        return;
    }

    const auto planPtr = m_createPlans.take(reply);
    auto cleanup = [&]() { reply->deleteLater(); };

    if (reply->error() != QNetworkReply::NoError) {
        emit rowSendError(QStringLiteral("network(create): %1").arg(reply->errorString()));
        cleanup();
        return;
    }

    const QByteArray payload = reply->readAll();
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        emit rowSendError(QStringLiteral("json(create): parse error (%1) at %2")
                              .arg(parseErr.errorString())
                              .arg(parseErr.offset));
        cleanup();
        return;
    }

    const QJsonObject root = doc.object();
    const bool ok = root.value(QStringLiteral("ok")).toBool(false);
    if (!ok) {
        emit rowSendError(QStringLiteral("server(create): ok=false"));
        cleanup();
        return;
    }

    const QJsonObject data = root.value(QStringLiteral("data")).toObject();
    const quint64 rowId = static_cast<quint64>(data.value(QStringLiteral("rowId")).toVariant().toULongLong());
    if (rowId == 0) {
        emit rowSendError(QStringLiteral("server(create): missing/invalid rowId"));
        cleanup();
        return;
    }

    emit rowCreated(rowId);

    if (!planPtr || planPtr->attachments.isEmpty()) {
        emit rowSent(rowId);
        cleanup();
        return;
    }

    // Запускаем upload.
    postUpload(rowId, *planPtr);
    cleanup();
}

void RowFillerConnector::onUploadFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) {
        emit rowSendError(QStringLiteral("internal: sender is not QNetworkReply"));
        return;
    }

    m_uploadPlans.take(reply);
    auto cleanup = [&]() { reply->deleteLater(); };

    const quint64 rowId = reply->property("rowId").toULongLong();

    if (reply->error() != QNetworkReply::NoError) {
        emit rowSendError(QStringLiteral("network(upload,rowId=%1): %2").arg(rowId).arg(reply->errorString()));
        cleanup();
        return;
    }

    // Сервер может отвечать JSON'ом, а может пустым телом при 200.
    const QByteArray payload = reply->readAll();
    if (!payload.trimmed().isEmpty()) {
        QJsonParseError parseErr;
        const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseErr);
        if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
            emit rowSendError(QStringLiteral("json(upload,rowId=%1): parse error (%2) at %3")
                                  .arg(rowId)
                                  .arg(parseErr.errorString())
                                  .arg(parseErr.offset));
            cleanup();
            return;
        }
        const QJsonObject root = doc.object();
        const bool ok = root.value(QStringLiteral("ok")).toBool(true);
        if (!ok) {
            emit rowSendError(QStringLiteral("server(upload,rowId=%1): ok=false").arg(rowId));
            cleanup();
            return;
        }
    }

    emit rowSent(rowId);
    cleanup();
}
