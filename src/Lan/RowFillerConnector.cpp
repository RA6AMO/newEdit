#include "Lan/RowFillerConnector.h"
#include "Lan/BlueprintUploadConnector.h"

#include "adressConfig.h"
#include "Helps/msgDialog.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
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
#include <QUrlQuery>
#include <QDateTime>
#include <QDate>
#include <QDebug>
#include <QMessageBox>
#include <QUuid>
#include <QWidget>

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
    case TableColumnType::Boolean:        return QStringLiteral("Boolean");
    case TableColumnType::Date:           return QStringLiteral("Date");
    case TableColumnType::Image:          return QStringLiteral("Image");
    case TableColumnType::ImageWithLink:  return QStringLiteral("ImageWithLink");
    case TableColumnType::File:           return QStringLiteral("File");
    case TableColumnType::FileWithLink:   return QStringLiteral("FileWithLink");
    case TableColumnType::Folder:         return QStringLiteral("Folder");
    case TableColumnType::Link:           return QStringLiteral("Link");
    case TableColumnType::ButtonDelegate: return QStringLiteral("ButtonDelegate");
    case TableColumnType::CustomDelegate: return QStringLiteral("CustomDelegate");
    case TableColumnType::Blueprint:      return QStringLiteral("Blueprint");
    case TableColumnType::TechProcess:    return QStringLiteral("TechProcess");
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
      m_networkManager(new QNetworkAccessManager(this)),
      m_blueprintUploadConnector(new BlueprintUploadConnector(m_serverBaseUrl, this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
    connect(m_blueprintUploadConnector,
            &BlueprintUploadConnector::uploadFinished,
            this,
            &RowFillerConnector::onBlueprintUploadFinished);
}

RowFillerConnector::RowFillerConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(std::move(serverBaseUrl)),
      m_networkManager(new QNetworkAccessManager(this)),
      m_blueprintUploadConnector(new BlueprintUploadConnector(m_serverBaseUrl, this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
    connect(m_blueprintUploadConnector,
            &BlueprintUploadConnector::uploadFinished,
            this,
            &RowFillerConnector::onBlueprintUploadFinished);
}

RowFillerConnector::~RowFillerConnector() = default;

void RowFillerConnector::setAddEndpointPath(QString path)
{
    if (path.isEmpty()) return;
    if (!path.startsWith('/')) path.prepend('/');
    m_createPath = std::move(path);
}

void RowFillerConnector::setDialogParent(QWidget *parent)
{
    m_dialogParent = parent;
}

void RowFillerConnector::setExpectedColumns(int nodeId, const QVector<ColumnDescriptor> &columns)
{
    m_expectedNodeId = nodeId;
    m_dbNameOrder.clear();
    m_dbNameOrder.reserve(columns.size());
    for (const auto &c : columns) {
        m_dbNameOrder.push_back(c.dbName);
    }

    // Ожидаемое имя таблицы по nodeId (как на сервере)
    const auto it = kTableNames.find(nodeId);
    if (it != kTableNames.end()) {
        m_expectedTableName = QString::fromStdString(it->second);
    } else {
        m_expectedTableName.clear();
    }
}



void RowFillerConnector::sendNewRow(const NewRowDraft &draft)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        emit rowAddError(QStringLiteral("auth: token is empty"));
        return;
    }

    // NULL support: если вызывающая сторона не положила ключи в draft.fields для части колонок,
    // то считаем это "null" (серверный NULL), чтобы buildPlanOrThrow мог корректно сериализовать.
    // Важно: не модифицируем исходный draft (const&), а работаем с копией.
    NewRowDraft normalized = draft;
    QVector<QString> createdBlueprintCorrelationIds;
    for (auto it = normalized.Types.constBegin(); it != normalized.Types.constEnd(); ++it) {
        const QString dbName = it.key();
        const TableColumnType type = it.value();
        if (dbName == QStringLiteral("id")) continue;
        if (type == TableColumnType::ButtonDelegate) continue;
        if (type == TableColumnType::CustomDelegate) continue;
        if (dbName == QStringLiteral("global_id") && normalized.fields.contains(dbName)) {
            QVariant &v = normalized.fields[dbName];
            if (v.isValid() && !v.isNull()) {
                bool ok = false;
                const qint64 gv = v.toLongLong(&ok);
                if (ok && gv == 0) {
                    v = QVariant(); // отправим NULL, чтобы триггер сгенерировал global_id
                }
            }
        }
        if (!normalized.fields.contains(dbName)) {
            normalized.fields.insert(dbName, QVariant());
        }

        if (type == TableColumnType::Blueprint) {
            const QVariant v = normalized.fields.value(dbName);
            if (!v.isValid() || v.isNull() || !v.canConvert<QVariantMap>()) {
                continue;
            }

            const QVariantMap bpDraft = v.toMap();
            if (bpDraft.isEmpty()) {
                continue;
            }

            const QString correlationId = QUuid::createUuid().toString(QUuid::WithoutBraces);
            normalized.blueprintCorrelationIds.insert(dbName, correlationId);

            PendingBlueprintDraft pending;
            pending.table = normalized.table;
            pending.dbName = dbName;
            pending.draft = bpDraft;
            pending.filePath = bpDraft.value(QStringLiteral("filePath")).toString().trimmed();
            m_pendingBlueprintDrafts.insert(correlationId, pending);
            createdBlueprintCorrelationIds.push_back(correlationId);
        }
    }

    RowSendPlan plan;
    try {
        plan = buildPlanOrThrow(normalized);
    } catch (const std::exception &e) {
        for (const QString &correlationId : createdBlueprintCorrelationIds) {
            m_pendingBlueprintDrafts.remove(correlationId);
        }
        emit rowAddError
        (QStringLiteral("validation: %1").arg(QString::fromUtf8(e.what())));
        return;
    }

    QNetworkReply *reply = postWholeRow(plan);
    if (!reply) {
        for (const QString &correlationId : createdBlueprintCorrelationIds) {
            m_pendingBlueprintDrafts.remove(correlationId);
        }
        emit rowAddError(QStringLiteral("network: failed to create addRow request"));
        return;
    }

    m_addRow.insert(reply, QSharedPointer<RowSendPlan>::create(plan));
}

void RowFillerConnector::requestDataAboutData(int nodeId,
                                              const QVector<FilterDialog::FilterSpec> &filters,
                                              int offset,
                                              int limit,
                                              const QString &sortBy,
                                              const QString &sortDir,
                                              quint64 requestSeq)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        emit tableDataError(QStringLiteral("auth: token is empty"));
        return;
    }

    QUrl requestUrl(m_serverBaseUrl + QStringLiteral("/table/data/get"));
    QUrlQuery urlQuery;
    urlQuery.addQueryItem(QStringLiteral("nodeId"), QString::number(nodeId));
    urlQuery.addQueryItem(QStringLiteral("offset"), QString::number(qMax(0, offset)));
    urlQuery.addQueryItem(QStringLiteral("limit"), QString::number(qMax(0, limit)));
    urlQuery.addQueryItem(QStringLiteral("sortBy"), sortBy.isEmpty() ? QStringLiteral("id") : sortBy);

    const QString normalizedSortDir = (sortDir.compare(QStringLiteral("desc"), Qt::CaseInsensitive) == 0)
                                          ? QStringLiteral("desc")
                                          : QStringLiteral("asc");
    urlQuery.addQueryItem(QStringLiteral("sortDir"), normalizedSortDir);

    if (!filters.isEmpty()) {
        QJsonArray filtersArray;
        for (const auto &filterSpec : filters) {
            QJsonObject filterObject;
            filterObject.insert(QStringLiteral("dbName"), filterSpec.dbName);
            filterObject.insert(QStringLiteral("type"), static_cast<int>(filterSpec.type));

            switch (filterSpec.op) {
            case FilterDialog::FilterOp::Equals:
                filterObject.insert(QStringLiteral("op"), QStringLiteral("equals"));
                break;
            case FilterDialog::FilterOp::Range:
                filterObject.insert(QStringLiteral("op"), QStringLiteral("range"));
                break;
            case FilterDialog::FilterOp::In:
                filterObject.insert(QStringLiteral("op"), QStringLiteral("in"));
                break;
            case FilterDialog::FilterOp::TextContains:
                filterObject.insert(QStringLiteral("op"), QStringLiteral("contains"));
                break;
            }

            // nullable-фильтр: any / not_null / null
            switch (filterSpec.nullMode) {
            case FilterDialog::NullMode::Any:
                filterObject.insert(QStringLiteral("nullMode"), QStringLiteral("any"));
                break;
            case FilterDialog::NullMode::NotNull:
                filterObject.insert(QStringLiteral("nullMode"), QStringLiteral("not_null"));
                break;
            case FilterDialog::NullMode::IsNull:
                filterObject.insert(QStringLiteral("nullMode"), QStringLiteral("null"));
                break;
            }

            if (filterSpec.v1.isValid()) {
                filterObject.insert(QStringLiteral("v1"), QJsonValue::fromVariant(filterSpec.v1));
            }
            if (filterSpec.v2.isValid()) {
                filterObject.insert(QStringLiteral("v2"), QJsonValue::fromVariant(filterSpec.v2));
            }
            filtersArray.append(filterObject);
        }

        const QByteArray filtersJsonBytes = QJsonDocument(filtersArray).toJson(QJsonDocument::Compact);
        urlQuery.addQueryItem(QStringLiteral("filters"), QString::fromUtf8(filtersJsonBytes));
    }

    requestUrl.setQuery(urlQuery);

    QNetworkRequest request(requestUrl);
    request.setRawHeader("token", m_token.toUtf8());

    QNetworkReply *reply = m_networkManager->get(request);
    reply->setProperty("requestSeq", QVariant::fromValue(requestSeq));
    reply->setProperty("nodeId", nodeId);

    connect(reply, &QNetworkReply::finished, this, &RowFillerConnector::ReplyAboutData);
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
    QJsonObject blueprintCorrelationsMeta;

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
        case TableColumnType::Boolean: {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
            if (!v.isValid() || v.isNull()) {
                addNullSimple();
                break;
            }
            // QVariant::toBool() допускает конвертацию из int/QString и т.п.
            // Для наших нужд достаточно нормализовать в true/false и отправить как JSON boolean.
            plan.simpleFields.insert(dbName, QJsonValue(v.toBool()));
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

            // Разрешаем пустое изображение: считаем это “null” и не формируем вложения.
            if (!v.isValid() || v.isNull()) {
                plan.simpleFields.insert(dbName, QJsonValue(QJsonValue::Null));
                break;
            }
            if (!v.canConvert<QImage>()) {
                issues.push_back({ dbName, QStringLiteral("ожидалось изображение (QImage) в fields") });
                break;
            }
            const QImage big = qvariant_cast<QImage>(v);
            if (big.isNull()) {
                plan.simpleFields.insert(dbName, QJsonValue(QJsonValue::Null));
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
        case TableColumnType::Blueprint:
        case TableColumnType::TechProcess: {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
            if (type == TableColumnType::Blueprint) {
                const QString correlationId = draft.blueprintCorrelationIds.value(dbName).trimmed();
                if (!correlationId.isEmpty()) {
                    plan.blueprintCorrelationByDbName.insert(dbName, correlationId);
                    blueprintCorrelationsMeta.insert(dbName, correlationId);
                }
            }
            if (v.isValid() && !v.isNull() && type == TableColumnType::TechProcess) {
                qWarning() << "[RowFillerConnector] placeholder payload for unsupported type"
                           << tableColumnTypeToString(type) << "dbName:" << dbName;
            }
            // Для Blueprint payload отправляется отдельным endpoint-ом, здесь сохраняем null.
            plan.simpleFields.insert(dbName, QJsonValue(QJsonValue::Null));
            break;
        }
        }
    }

    if (!imageMeta.isEmpty()) {
        plan.meta.insert(QStringLiteral("imageMeta"), imageMeta);
    }
    if (!blueprintCorrelationsMeta.isEmpty()) {
        plan.meta.insert(QStringLiteral("blueprintCorrelations"), blueprintCorrelationsMeta);
    }

    if (!issues.isEmpty()) {
        throw std::runtime_error(joinIssues(issues).toUtf8().constData());
    }
    return plan;
}

QNetworkReply* RowFillerConnector::postWholeRow(const RowSendPlan &plan)
{
    // Один запрос: multipart/form-data
    // - payload: JSON (table/fields/types/meta/attachments)
    // - files: attachments с уникальными именами полей (file_0, file_1, ...)

    QNetworkRequest request(QUrl(m_serverBaseUrl + m_createPath));
    request.setRawHeader("token", m_token.toUtf8());

    auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);

    // 1) JSON payload с массивом attachments
    QJsonObject payload;
    payload.insert(QStringLiteral("table"), plan.table);
    payload.insert(QStringLiteral("fields"), plan.simpleFields);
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

    // 2) Attachments с уникальными именами полей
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

    // Важно: multipart должен жить до завершения запроса.
    multi->setParent(reply);

    connect(reply, &QNetworkReply::finished, this, &RowFillerConnector::onAddFinished);
    return reply;
}

void RowFillerConnector::onAddFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) {
        return;
    }
    const auto addPlan = m_addRow.take(reply);

    // Автоматическое освобождение reply при выходе из метода
    reply->deleteLater();

    auto clearPendingForPlan = [&]() {
        if (!addPlan) {
            return;
        }
        for (auto it = addPlan->blueprintCorrelationByDbName.constBegin();
             it != addPlan->blueprintCorrelationByDbName.constEnd();
             ++it) {
            m_pendingBlueprintDrafts.remove(it.value());
        }
    };

    auto showError = [&](const QString &text) {
        clearPendingForPlan();
        emit rowAddError(text);
        qWarning() << "[RowFillerConnector] addRow:" << text;
        QMessageBox::critical(m_dialogParent.data(),
                              QStringLiteral("Ошибка"),
                              text,
                              QMessageBox::Ok);
    };

    // 1) Проверка сетевой ошибки
    if (reply->error() != QNetworkReply::NoError) {
        const QString networkError = reply->errorString();
        showError(QStringLiteral("Ошибка сети: %1").arg(networkError));
        return;
    }

    // 2) Проверка HTTP статус-кода
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpStatus < 200 || httpStatus >= 300) {
        const QString reasonPhrase = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();

        // Пытаемся прочитать тело ответа для дополнительной информации об ошибке
        const QByteArray body = reply->readAll();
        QString serverMessage;

        if (!body.isEmpty()) {
            QJsonParseError parseError;
            const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
            if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
                const QJsonObject obj = doc.object();
                // Пробуем разные варианты поля с ошибкой
                if (obj.contains(QStringLiteral("error"))) {
                    serverMessage = obj.value(QStringLiteral("error")).toString();
                } else if (obj.contains(QStringLiteral("message"))) {
                    serverMessage = obj.value(QStringLiteral("message")).toString();
                }
            }
            // Если JSON не распарсился, берём тело как текст (если не слишком длинное)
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

    // 3) Читаем тело ответа
    const QByteArray responseBody = reply->readAll();
    if (responseBody.isEmpty()) {
        showError(QStringLiteral("Пустой ответ от сервера"));
        return;
    }

    // 4) Парсим JSON
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(responseBody, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        showError(QStringLiteral("Ошибка JSON: %1 (offset %2)")
                      .arg(parseError.errorString())
                      .arg(parseError.offset));
        return;
    }

    if (!doc.isObject()) {
        showError(QStringLiteral("Ошибка JSON: ожидался объект, получен %1")
                      .arg(doc.isArray() ? QStringLiteral("массив") : QStringLiteral("другой тип")));
        return;
    }

    const QJsonObject root = doc.object();

    // 5) Проверяем логическую ошибку от сервера (поле "error" или "success": false)
    if (root.contains(QStringLiteral("error"))) {
        const QString errMsg = root.value(QStringLiteral("error")).toString();
        showError(errMsg.isEmpty() ? QStringLiteral("Неизвестная ошибка сервера") : errMsg);
        return;
    }

    if (root.contains(QStringLiteral("success"))) {
        const bool success = root.value(QStringLiteral("success")).toBool(false);
        if (!success) {
            QString errMsg = root.value(QStringLiteral("message")).toString();
            if (errMsg.isEmpty()) {
                errMsg = root.value(QStringLiteral("reason")).toString();
            }
            showError(errMsg.isEmpty() ? QStringLiteral("Операция не выполнена") : errMsg);
            return;
        }
    }

    // drogon success: { ok: true, data: { id: ... } }
    if (!root.contains(QStringLiteral("ok")) || !root.value(QStringLiteral("ok")).toBool(false)) {
        // На случай нестандартного формата без error/success
        QString msg = root.value(QStringLiteral("message")).toString();
        if (msg.isEmpty()) msg = root.value(QStringLiteral("reason")).toString();
        showError(msg.isEmpty() ? QStringLiteral("Операция не выполнена") : msg);
        return;
    }

    const QJsonObject dataObj = root.value(QStringLiteral("data")).toObject();
    const QJsonValue idVal = dataObj.value(QStringLiteral("id"));
    bool okId = false;
    quint64 rowId = 0;

    if (idVal.isDouble()) {
        const double d = idVal.toDouble();
        if (d >= 0) {
            rowId = static_cast<quint64>(d);
            okId = true;
        }
    } else if (idVal.isString()) {
        bool ok = false;
        const qulonglong v = idVal.toString().toULongLong(&ok);
        if (ok) {
            rowId = static_cast<quint64>(v);
            okId = true;
        }
    }

    if (!okId) {
        showError(QStringLiteral("Успешный ответ, но не найден корректный id в data.id"));
        return;
    }

    if (addPlan && !addPlan->blueprintCorrelationByDbName.isEmpty()) {
        QVector<QString> idsFromServer;
        const QJsonValue corrV = dataObj.value(QStringLiteral("blueprintCorrelations"));
        if (corrV.isObject()) {
            const QJsonObject corrObj = corrV.toObject();
            for (auto it = corrObj.constBegin(); it != corrObj.constEnd(); ++it) {
                const QString corr = it.value().toString().trimmed();
                if (!corr.isEmpty() && !idsFromServer.contains(corr)) {
                    idsFromServer.push_back(corr);
                }
            }
        } else if (corrV.isArray()) {
            const QJsonArray corrArray = corrV.toArray();
            for (const QJsonValue &v : corrArray) {
                QString corr;
                if (v.isString()) {
                    corr = v.toString().trimmed();
                } else if (v.isObject()) {
                    corr = v.toObject().value(QStringLiteral("correlationId")).toString().trimmed();
                }
                if (!corr.isEmpty() && !idsFromServer.contains(corr)) {
                    idsFromServer.push_back(corr);
                }
            }
        }

        if (idsFromServer.isEmpty()) {
            for (auto it = addPlan->blueprintCorrelationByDbName.constBegin();
                 it != addPlan->blueprintCorrelationByDbName.constEnd();
                 ++it) {
                const QString corr = it.value();
                if (!corr.isEmpty() && !idsFromServer.contains(corr)) {
                    idsFromServer.push_back(corr);
                }
            }
        } else {
            for (auto it = addPlan->blueprintCorrelationByDbName.constBegin();
                 it != addPlan->blueprintCorrelationByDbName.constEnd();
                 ++it) {
                const QString corr = it.value();
                if (corr.isEmpty() || idsFromServer.contains(corr)) {
                    continue;
                }
                m_pendingBlueprintDrafts.remove(corr);
                emit rowAddError(QStringLiteral("Сервер не вернул correlationId для blueprint: %1").arg(corr));
            }
        }

        for (const QString &correlationId : idsFromServer) {
            const auto itPending = m_pendingBlueprintDrafts.constFind(correlationId);
            if (itPending == m_pendingBlueprintDrafts.constEnd()) {
                continue;
            }
            const PendingBlueprintDraft pending = itPending.value();

            BlueprintUploadConnector::UploadRequest uploadRequest;
            uploadRequest.rowId = rowId;
            uploadRequest.correlationId = correlationId;
            uploadRequest.table = pending.table;
            uploadRequest.dbName = pending.dbName;
            uploadRequest.draft = pending.draft;
            uploadRequest.filePath = pending.filePath;
            m_blueprintUploadConnector->uploadOne(uploadRequest, m_token);
        }
    }

    emit rowAdd(rowId);
}

void RowFillerConnector::onBlueprintUploadFinished(const QString &correlationId, bool success, const QString &errorText)
{
    if (correlationId.isEmpty()) {
        return;
    }

    m_pendingBlueprintDrafts.remove(correlationId);

    if (!success) {
        const QString msg = errorText.trimmed().isEmpty()
                                ? QStringLiteral("Ошибка загрузки blueprint для correlationId=%1").arg(correlationId)
                                : QStringLiteral("Ошибка загрузки blueprint для correlationId=%1: %2")
                                      .arg(correlationId, errorText);
        emit rowAddError(msg);
        qWarning() << "[RowFillerConnector] blueprint upload failed:" << msg;
    }
}

void RowFillerConnector::ReplyAboutData()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) {
        emit tableDataError(QStringLiteral("internal: sender is not QNetworkReply"));
        return;
    }
    reply->deleteLater();

    const int nodeId = reply->property("nodeId").toInt();
    const quint64 requestSeq = reply->property("requestSeq").toULongLong();

    auto fail = [&](const QString &debugText, const QString &releaseText = QString()) {
        const QString msg = releaseText.isEmpty() ? debugText : releaseText;
        emit tableDataError(msg);
        qWarning() << "[RowFillerConnector] tableData:" << debugText;
        MsgDialog::show(debugText, releaseText, MsgDialog::Type::Error);
    };

    // 1) Сетевая ошибка
    if (reply->error() != QNetworkReply::NoError) {
        fail(QStringLiteral("Ошибка сети: %1").arg(reply->errorString()),
             QStringLiteral("Ошибка сети"));
        return;
    }

    // 2) HTTP код (если есть)
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpStatus != 0 && (httpStatus < 200 || httpStatus >= 300)) {
        const QString reasonPhrase = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
        const QByteArray body = reply->readAll();
        QString bodyText;
        if (!body.isEmpty() && body.size() < 1024) {
            bodyText = QString::fromUtf8(body).trimmed();
        }
        const QString dbg = bodyText.isEmpty()
                                ? QStringLiteral("HTTP %1: %2").arg(httpStatus).arg(reasonPhrase)
                                : QStringLiteral("HTTP %1: %2\n%3").arg(httpStatus).arg(reasonPhrase, bodyText);
        fail(dbg, QStringLiteral("Ошибка сервера"));
        return;
    }

    // 3) Читаем payload
    const QByteArray payload = reply->readAll();
    if (payload.isEmpty()) {
        fail(QStringLiteral("Пустой ответ от сервера"), QStringLiteral("Пустой ответ от сервера"));
        return;
    }

    // 4) Парсим JSON
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        fail(QStringLiteral("Ошибка JSON: %1 (offset %2)")
                 .arg(parseError.errorString())
                 .arg(parseError.offset),
             QStringLiteral("Некорректный ответ сервера"));
        return;
    }
    if (!doc.isObject()) {
        fail(QStringLiteral("Ошибка JSON: ожидался объект"), QStringLiteral("Некорректный ответ сервера"));
        return;
    }

    //JsonFileLogger::write(doc, QStringLiteral("ReplyAboutData"));

    const QJsonObject root = doc.object();

    // 5) Единый формат ошибок LAN: { ok:false, error:{code,message,details?} }
    if (root.contains(QStringLiteral("ok")) && !root.value(QStringLiteral("ok")).toBool(true)) {
        const QJsonObject errObj = root.value(QStringLiteral("error")).toObject();
        const QString code = errObj.value(QStringLiteral("code")).toString();
        const QString message = errObj.value(QStringLiteral("message")).toString();
        const QJsonValue detailsV = errObj.value(QStringLiteral("details"));
        QString details;
        if (!detailsV.isUndefined() && !detailsV.isNull()) {
            if (detailsV.isObject() || detailsV.isArray()) {
                details = QString::fromUtf8(QJsonDocument(detailsV.toObject()).toJson(QJsonDocument::Compact));
                if (details.isEmpty() && detailsV.isArray()) {
                    details = QString::fromUtf8(QJsonDocument(detailsV.toArray()).toJson(QJsonDocument::Compact));
                }
            } else {
                details = detailsV.toVariant().toString();
            }
        }

        QString dbg = QStringLiteral("server error");
        if (!code.isEmpty()) dbg += QStringLiteral(" [%1]").arg(code);
        if (!message.isEmpty()) dbg += QStringLiteral(": %1").arg(message);
        if (!details.isEmpty()) dbg += QStringLiteral("\n%1").arg(details);
        fail(dbg, QStringLiteral("Ошибка сервера"));
        return;
    }

    if (!root.contains(QStringLiteral("ok"))) {
        fail(QStringLiteral("Ответ сервера без поля ok"), QStringLiteral("Некорректный ответ сервера"));
        return;
    }

    const QJsonObject dataObj = root.value(QStringLiteral("data")).toObject();
    if (dataObj.isEmpty()) {
        fail(QStringLiteral("Ответ сервера: отсутствует объект data"), QStringLiteral("Некорректный ответ сервера"));
        return;
    }

    const int dataNodeId = dataObj.value(QStringLiteral("nodeId")).toInt(0);
    const QString dataTable = dataObj.value(QStringLiteral("table")).toString();

    // expectedTable по nodeId (как в include/Table/TableColumnType.h::kTableNames)
    QString expectedTable;
    const auto it = kTableNames.find(nodeId);
    if (it != kTableNames.end()) {
        expectedTable = QString::fromStdString(it->second);
    }

    // 6) Проверка совместимости nodeId/table
    if (dataNodeId != 0 && dataNodeId != nodeId) {
        fail(QStringLiteral("Несовпадение nodeId: запрос=%1, ответ=%2").arg(nodeId).arg(dataNodeId),
             QStringLiteral("Ошибка сервера"));
        return;
    }
    if (!expectedTable.isEmpty() && !dataTable.isEmpty() && dataTable != expectedTable) {
        fail(QStringLiteral("Несовпадение table: ожидалось=%1, пришло=%2").arg(expectedTable, dataTable),
             QStringLiteral("Ошибка сервера"));
        return;
    }
    if (!m_expectedTableName.isEmpty() && !dataTable.isEmpty() && dataTable != m_expectedTableName) {
        fail(QStringLiteral("Несовпадение table (клиентский контекст): ожидалось=%1, пришло=%2")
                 .arg(m_expectedTableName, dataTable),
             QStringLiteral("Ошибка сервера"));
        return;
    }

    // 7) Метаданные страницы
    const qint64 total = static_cast<qint64>(dataObj.value(QStringLiteral("total")).toDouble(0.0));
    const int offset = dataObj.value(QStringLiteral("offset")).toInt(0);
    const int limit = dataObj.value(QStringLiteral("limit")).toInt(0);

    // 8) rows -> QVector<QVector<QVariant>>
    if (m_dbNameOrder.isEmpty()) {
        fail(QStringLiteral("RowFillerConnector: порядок колонок не задан (setExpectedColumns)"),
             QStringLiteral("Ошибка клиента: не заданы колонки"));
        return;
    }

    const QJsonValue rowsV = dataObj.value(QStringLiteral("rows"));
    if (!rowsV.isArray()) {
        fail(QStringLiteral("Ответ сервера: data.rows не массив"), QStringLiteral("Некорректный ответ сервера"));
        return;
    }

    const QJsonArray rowsA = rowsV.toArray();
    QVector<QVector<QVariant>> rows;
    rows.reserve(rowsA.size());

    for (const QJsonValue &rv : rowsA) {
        if (!rv.isObject()) {
            fail(QStringLiteral("Ответ сервера: элемент rows не объект"), QStringLiteral("Некорректный ответ сервера"));
            return;
        }
        const QJsonObject rowObj = rv.toObject();

        QVector<QVariant> row;
        row.reserve(m_dbNameOrder.size());
        for (const QString &dbName : m_dbNameOrder) {
            const QJsonValue v = rowObj.value(dbName);
            row.push_back(v.isUndefined() ? QVariant() : v.toVariant());
        }
        rows.push_back(std::move(row));
    }

    emit tableDataReceived(nodeId, rows, total, offset, limit, requestSeq);
}
