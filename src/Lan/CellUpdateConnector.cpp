#include "Lan/CellUpdateConnector.h"

#include "Domain/ClientValueValidation.h"
#include "adressConfig.h"

#include <QBuffer>
#include <QDate>
#include <QDateTime>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QMessageBox>

#include <stdexcept>

namespace {
QString buildServerBaseUrl()
{
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}

QString tableColumnTypeToString(TableColumnType t)
{
    switch (t) {
    case TableColumnType::Integer:        return QStringLiteral("Integer");
    case TableColumnType::String:         return QStringLiteral("String");
    case TableColumnType::Double:         return QStringLiteral("Double");
    case TableColumnType::Boolean:        return QStringLiteral("Boolean");
    case TableColumnType::Date:           return QStringLiteral("Date");
    case TableColumnType::Image:          return QStringLiteral("Image");
    case TableColumnType::File:           return QStringLiteral("File");
    case TableColumnType::FileWithLink:   return QStringLiteral("FileWithLink");
    case TableColumnType::Folder:         return QStringLiteral("Folder");
    case TableColumnType::Link:           return QStringLiteral("Link");
    case TableColumnType::ButtonDelegate: return QStringLiteral("ButtonDelegate");
    case TableColumnType::CustomDelegate: return QStringLiteral("CustomDelegate");
    case TableColumnType::Blueprint:      return QStringLiteral("Blueprint");
    case TableColumnType::TechProcess:    return QStringLiteral("TechProcess");
    case TableColumnType::Version:        return QStringLiteral("Version");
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
    static constexpr qint64 kMaxSafe = 9007199254740992LL;
    if (v >= -kMaxSafe && v <= kMaxSafe) {
        return QJsonValue(static_cast<double>(v));
    }
    return QJsonValue(QString::number(v));
}

struct ValidationIssue {
    QString dbName;
    QString message;
};

QString joinIssues(const QList<ValidationIssue> &issues)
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

CellUpdateConnector::CellUpdateConnector(QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(buildServerBaseUrl()),
      m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

CellUpdateConnector::CellUpdateConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(std::move(serverBaseUrl)),
      m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

CellUpdateConnector::~CellUpdateConnector() = default;

void CellUpdateConnector::setUpdateEndpointPath(QString path)
{
    if (path.isEmpty()) return;
    if (!path.startsWith('/')) path.prepend('/');
    m_updateCellPath = std::move(path);
}

void CellUpdateConnector::setDialogParent(QWidget *parent)
{
    m_dialogParent = parent;
}

void CellUpdateConnector::updateCell(const CellUpdateDraft &draft)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        emit cellUpdateError(QStringLiteral("auth: token is empty"));
        return;
    }

    CellUpdatePlan plan;
    try {
        plan = buildCellUpdatePlanOrThrow(draft);
    } catch (const std::exception &e) {
        emit cellUpdateError(QStringLiteral("validation: %1").arg(QString::fromUtf8(e.what())));
        return;
    }

    postUpdateCell(plan);
}

CellUpdateConnector::CellUpdatePlan CellUpdateConnector::buildCellUpdatePlanOrThrow(const CellUpdateDraft &draft)
{
    QList<ValidationIssue> issues;

    const QString table = draft.table.trimmed();
    if (table.isEmpty()) {
        issues.push_back({ QStringLiteral("table"), QStringLiteral("обязательное поле") });
    }
    if (draft.rowId == 0) {
        issues.push_back({ QStringLiteral("rowId"), QStringLiteral("обязательное поле") });
    }
    if (draft.dbName.trimmed().isEmpty()) {
        issues.push_back({ QStringLiteral("dbName"), QStringLiteral("обязательное поле") });
    }
    if (!issues.isEmpty()) {
        throw std::runtime_error(joinIssues(issues).toUtf8().constData());
    }

    CellUpdatePlan plan;
    plan.table = table;
    plan.rowId = draft.rowId;
    plan.dbName = draft.dbName;

    const QString dbName = draft.dbName;
    const TableColumnType type = draft.type;
    plan.types.insert(dbName, tableColumnTypeToString(type));

    auto addNullSimple = [&]() {
        plan.fields.insert(dbName, QJsonValue(QJsonValue::Null));
    };

    const QVariant &rawValue = draft.value;

    ValidationContext validationContext;
    validationContext.table = table;
    validationContext.dbName = dbName;
    validationContext.type = type;
    validationContext.isNullable = draft.isNullable;
    validationContext.stage = ClientValidationStage::ConnectorGuard;

    const bool isNullValue = draft.isNull || !rawValue.isValid() || rawValue.isNull();
    const ValidationResult validation = validateAndNormalize(validationContext, rawValue, isNullValue);
    if (!validation.ok) {
        issues.push_back({ dbName, validation.message.isEmpty()
                                       ? QStringLiteral("значение не прошло клиентскую валидацию")
                                       : validation.message });
    }
    if (!issues.isEmpty()) {
        throw std::runtime_error(joinIssues(issues).toUtf8().constData());
    }

    if (isNullValue) {
        addNullSimple();
        return plan;
    }

    const QVariant v = validation.normalizedValue.has_value() ? *validation.normalizedValue : rawValue;

    switch (type) {
    case TableColumnType::Integer: {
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
        plan.fields.insert(dbName, toJsonIntegerLossy(n));
        break;
    }
    case TableColumnType::Double: {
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
        plan.fields.insert(dbName, QJsonValue(d));
        break;
    }
    case TableColumnType::Boolean: {
        if (!v.isValid() || v.isNull()) {
            addNullSimple();
            break;
        }
        plan.fields.insert(dbName, QJsonValue(v.toBool()));
        break;
    }
    case TableColumnType::String:
    case TableColumnType::Folder:
    case TableColumnType::Link:
    case TableColumnType::File:
    case TableColumnType::FileWithLink: {
        if (!v.isValid() || v.isNull()) {
            addNullSimple();
            break;
        }
        plan.fields.insert(dbName, QJsonValue(v.toString()));
        break;
    }
    case TableColumnType::Date: {
        if (!v.isValid() || v.isNull()) {
            addNullSimple();
            break;
        }
        if (v.canConvert<QDateTime>()) {
            const QDateTime dt = v.toDateTime();
            if (!dt.isValid()) {
                issues.push_back({ dbName, QStringLiteral("ожидалось Date/DateTime (валидное)") });
                break;
            }
            plan.fields.insert(dbName, QJsonValue(dt.toString(Qt::ISODate)));
        } else if (v.canConvert<QDate>()) {
            const QDate d = v.toDate();
            if (!d.isValid()) {
                issues.push_back({ dbName, QStringLiteral("ожидалось Date (валидное)") });
                break;
            }
            plan.fields.insert(dbName, QJsonValue(d.toString(Qt::ISODate)));
        } else {
            issues.push_back({ dbName, QStringLiteral("ожидалось Date/DateTime") });
        }
        break;
    }
    case TableColumnType::Image: {
        if (!v.isValid() || v.isNull()) {
            addNullSimple();
            break;
        }
        if (!v.canConvert<QImage>()) {
            issues.push_back({ dbName, QStringLiteral("ожидалось изображение (QImage)") });
            break;
        }
        const QImage big = qvariant_cast<QImage>(v);
        if (big.isNull()) {
            addNullSimple();
            break;
        }

        QImage small;
        const QVariant av = draft.additionalValue;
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

        break;
    }
    case TableColumnType::ButtonDelegate:
    case TableColumnType::CustomDelegate:
    case TableColumnType::Blueprint:
    case TableColumnType::TechProcess:
    case TableColumnType::Version:
        break;
    }

    if (!issues.isEmpty()) {
        throw std::runtime_error(joinIssues(issues).toUtf8().constData());
    }
    return plan;
}

QNetworkReply* CellUpdateConnector::postUpdateCell(const CellUpdatePlan &plan)
{
    QNetworkRequest request(QUrl(m_serverBaseUrl + m_updateCellPath));
    request.setRawHeader("token", m_token.toUtf8());

    auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);

    QJsonObject payload;
    payload.insert(QStringLiteral("table"), plan.table);
    payload.insert(QStringLiteral("rowId"), toJsonIntegerLossy(static_cast<qint64>(plan.rowId)));
    payload.insert(QStringLiteral("dbName"), plan.dbName);
    payload.insert(QStringLiteral("fields"), plan.fields);
    payload.insert(QStringLiteral("types"), plan.types);
    payload.insert(QStringLiteral("meta"), plan.meta);

    QJsonArray attachmentsArray;
    for (int i = 0; i < plan.attachments.size(); ++i) {
        const auto &a = plan.attachments[i];
        const QString fileId = QStringLiteral("file_%1").arg(i);

        QJsonObject attachmentObj;
        attachmentObj.insert(QStringLiteral("id"), fileId);
        attachmentObj.insert(QStringLiteral("dbName"), a.dbName);
        attachmentObj.insert(QStringLiteral("role"), a.role);
        if (!a.filename.isEmpty()) {
            attachmentObj.insert(QStringLiteral("filename"), a.filename);
        }
        if (!a.mimeType.isEmpty()) {
            attachmentObj.insert(QStringLiteral("mimeType"), a.mimeType);
        }
        attachmentsArray.append(attachmentObj);
    }
    payload.insert(QStringLiteral("attachments"), attachmentsArray);

    QHttpPart payloadPart;
    payloadPart.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));
    payloadPart.setHeader(QNetworkRequest::ContentDispositionHeader,
                          QStringLiteral("form-data; name=\"payload\""));
    payloadPart.setBody(QJsonDocument(payload).toJson(QJsonDocument::Compact));
    multi->append(payloadPart);

    for (int i = 0; i < plan.attachments.size(); ++i) {
        const auto &a = plan.attachments[i];
        const QString fileId = QStringLiteral("file_%1").arg(i);

        QHttpPart filePart;
        if (!a.mimeType.isEmpty()) {
            filePart.setHeader(QNetworkRequest::ContentTypeHeader, a.mimeType);
        }
        const QString filename = a.filename.isEmpty()
                                     ? QStringLiteral("blob.bin")
                                     : a.filename;
        filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                           QStringLiteral("form-data; name=\"%1\"; filename=\"%2\"").arg(fileId, filename));
        filePart.setBody(a.data);
        multi->append(filePart);
    }

    QNetworkReply *reply = m_networkManager->post(request, multi);
    multi->setParent(reply);

    reply->setProperty("rowId", QVariant::fromValue(plan.rowId));
    reply->setProperty("dbName", plan.dbName);

    connect(reply, &QNetworkReply::finished, this, &CellUpdateConnector::onUpdateCellFinished);
    return reply;
}

void CellUpdateConnector::onUpdateCellFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) {
        return;
    }
    reply->deleteLater();

    const quint64 rowId = reply->property("rowId").toULongLong();
    const QString dbName = reply->property("dbName").toString();

    auto showError = [&](const QString &text) {
        emit cellUpdateError(text);
        qWarning() << "[CellUpdateConnector] updateCell:" << text;
        QMessageBox::critical(m_dialogParent.data(),
                              QStringLiteral("Ошибка"),
                              text,
                              QMessageBox::Ok);
    };

    if (reply->error() != QNetworkReply::NoError) {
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
                const QString msg = errObj.value(QStringLiteral("message")).toString();
                if (!msg.isEmpty()) {
                    serverMessage = msg;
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
    QString responseDbName = dbName;
    if (!body.isEmpty()) {
        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
        if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
            const QJsonObject root = doc.object();
            const bool ok = root.value(QStringLiteral("ok")).toBool(false);
            if (!ok) {
                const QJsonObject errObj = root.value(QStringLiteral("error")).toObject();
                const QString msg = errObj.value(QStringLiteral("message")).toString();
                if (!msg.isEmpty()) {
                    showError(msg);
                } else {
                    showError(QStringLiteral("Ошибка сервера: неизвестная ошибка"));
                }
                return;
            }
            const QJsonObject dataObj = root.value(QStringLiteral("data")).toObject();
            const QJsonValue rowIdValue = dataObj.value(QStringLiteral("rowId"));
            if (rowIdValue.isString()) {
                bool okNum = false;
                const quint64 parsed = rowIdValue.toString().toULongLong(&okNum);
                if (okNum) {
                    responseRowId = parsed;
                }
            } else if (rowIdValue.isDouble()) {
                responseRowId = static_cast<quint64>(rowIdValue.toDouble());
            }
            const QString parsedDbName = dataObj.value(QStringLiteral("dbName")).toString();
            if (!parsedDbName.isEmpty()) {
                responseDbName = parsedDbName;
            }
        }
    }

    emit cellUpdateOk(responseRowId, responseDbName);
}
