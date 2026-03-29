#include "Lan/RowAddConnector.h"
#include "Lan/BlueprintUploadConnector.h"
#include "Lan/TechProcessFilesUploadConnector.h"
#include "Lan/LanReplyUtils.h"
#include "Domain/ClientValueValidation.h"
#include "Helps/JsonFileLogger.h"

#include "adressConfig.h"

#include <QBuffer>
#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUuid>
#include <QWidget>

#include <limits>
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
    static constexpr qint64 kMaxSafe = 9007199254740992LL; // 2^53
    if (v >= -kMaxSafe && v <= kMaxSafe) {
        return QJsonValue(static_cast<double>(v));
    }
    return QJsonValue(QString::number(v));
}

QString joinIssues(const QList<RowAddConnector::ValidationIssue> &issues)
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

struct RowAddServerError {
    QString code;
    QString message;
    QJsonValue details = QJsonValue(QJsonValue::Undefined);

    bool isPresent() const
    {
        return !code.trimmed().isEmpty()
            || !message.trimmed().isEmpty()
            || (details.isString() && !details.toString().trimmed().isEmpty())
            || (details.isObject() && !details.toObject().isEmpty())
            || (details.isArray() && !details.toArray().isEmpty())
            || details.isBool()
            || details.isDouble();
    }
};

struct RowAddUiError {
    QString title;
    QString description;
};

QString normalizeTableName(QString tableName)
{
    tableName = tableName.trimmed().toLower();
    if (tableName.contains(QStringLiteral("."))) {
        tableName = tableName.section(QStringLiteral("."), -1);
    }
    return tableName;
}

QString formatJsonValueCompact(const QJsonValue &value)
{
    if (value.isUndefined() || value.isNull()) {
        return QString();
    }
    if (value.isString()) {
        return value.toString().trimmed();
    }
    if (value.isBool()) {
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    }
    if (value.isDouble()) {
        return QString::number(value.toDouble());
    }
    if (value.isObject()) {
        return QString::fromUtf8(
                   QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact))
            .trimmed();
    }
    if (value.isArray()) {
        return QString::fromUtf8(
                   QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact))
            .trimmed();
    }
    return QString();
}

QString formatServerErrorDetailsForUi(const QJsonValue &details)
{
    if (details.isUndefined() || details.isNull()) {
        return QString();
    }

    if (details.isObject()) {
        const QJsonObject detailsObj = details.toObject();
        QStringList parts;
        parts.reserve(detailsObj.size());

        for (auto it = detailsObj.constBegin(); it != detailsObj.constEnd(); ++it) {
            const QString valueText = formatJsonValueCompact(it.value());
            if (valueText.isEmpty()) {
                continue;
            }
            parts.push_back(QStringLiteral("%1: %2").arg(it.key(), valueText));
        }
        return parts.join(QStringLiteral("; "));
    }

    return formatJsonValueCompact(details);
}

RowAddServerError extractRowAddServerError(const QJsonObject &root)
{
    RowAddServerError result;

    const QJsonValue errorValue = root.value(QStringLiteral("error"));
    if (errorValue.isString()) {
        result.message = errorValue.toString().trimmed();
        return result;
    }
    if (errorValue.isObject()) {
        const QJsonObject errorObj = errorValue.toObject();
        result.code = errorObj.value(QStringLiteral("code")).toString().trimmed();
        result.message = errorObj.value(QStringLiteral("message")).toString().trimmed();

        const QJsonValue detailsValue = errorObj.value(QStringLiteral("details"));
        if (!detailsValue.isUndefined()) {
            result.details = detailsValue;
        }
        return result;
    }

    if (root.contains(QStringLiteral("success")) && !root.value(QStringLiteral("success")).toBool(true)) {
        result.message = root.value(QStringLiteral("message")).toString().trimmed();
        if (result.message.isEmpty()) {
            result.message = root.value(QStringLiteral("reason")).toString().trimmed();
        }
        return result;
    }

    if (root.contains(QStringLiteral("ok")) && !root.value(QStringLiteral("ok")).toBool(true)) {
        result.message = root.value(QStringLiteral("message")).toString().trimmed();
        if (result.message.isEmpty()) {
            result.message = root.value(QStringLiteral("reason")).toString().trimmed();
        }
    }

    return result;
}

QString appendDetailsIfPresent(QString description, const RowAddServerError &error)
{
    const QString detailsText = formatServerErrorDetailsForUi(error.details);
    if (detailsText.isEmpty()) {
        return description.trimmed();
    }

    if (!description.trimmed().isEmpty()) {
        description += QStringLiteral("\n\n");
    }
    description += QStringLiteral("Дополнительно: %1").arg(detailsText);
    return description.trimmed();
}

QString buildRowAddServerErrorText(const RowAddServerError &error)
{
    QString text = error.message.trimmed();
    const QString code = error.code.trimmed();
    if (text.isEmpty()) {
        text = code;
    } else if (!code.isEmpty()) {
        text += QStringLiteral(" (%1)").arg(code);
    }

    const QString detailsText = formatServerErrorDetailsForUi(error.details);
    if (!detailsText.isEmpty()) {
        if (!text.isEmpty()) {
            text += QStringLiteral("\n");
        }
        text += QStringLiteral("details: %1").arg(detailsText);
    }

    return text.trimmed();
}

RowAddUiError mapRowAddServerErrorToUi(const QString &tableName,
                                       const RowAddServerError &error,
                                       int httpStatus)
{
    const QString normalizedTableName = normalizeTableName(tableName);
    const QString errorCode = error.code.trimmed().toLower();
    const QString errorMessage = error.message.trimmed();

    if (errorCode == QStringLiteral("unauthorized") || httpStatus == 401) {
        return {
            QStringLiteral("Ошибка авторизации"),
            QStringLiteral("Сессия истекла или токен недействителен. Войдите снова.")
        };
    }

    if (normalizedTableName == QStringLiteral("tech_process_versions")
        && (errorCode == QStringLiteral("bad_request") || httpStatus == 400)) {
        if (errorMessage == QStringLiteral("Invalid payload: revision is required")) {
            return {
                QStringLiteral("Не удалось создать версию техпроцесса"),
                QStringLiteral("Поле \"Ревизия\" обязательно. Заполните revision в форме и повторите попытку.")
            };
        }
        if (errorMessage == QStringLiteral("Invalid payload: versionname_num is required")) {
            return {
                QStringLiteral("Не удалось создать версию техпроцесса"),
                QStringLiteral("Поле \"Номер версии\" обязательно для заполнения. Укажите versionname_num и повторите сохранение.")
            };
        }
        if (errorMessage == QStringLiteral("Invalid payload: techc_process_id is required")) {
            return {
                QStringLiteral("Не удалось создать версию техпроцесса"),
                QStringLiteral("Не передан идентификатор техпроцесса. Откройте техпроцесс заново и повторите попытку.")
            };
        }

        return {
            QStringLiteral("Ошибка в данных формы"),
            appendDetailsIfPresent(
                errorMessage.isEmpty()
                    ? QStringLiteral("Проверьте обязательные поля формы и повторите попытку.")
                    : errorMessage,
                error)
        };
    }

    if (!errorMessage.isEmpty()) {
        return {
            QStringLiteral("Ошибка сохранения"),
            appendDetailsIfPresent(errorMessage, error)
        };
    }

    if (httpStatus >= 500) {
        return {
            QStringLiteral("Ошибка сохранения"),
            QStringLiteral("На сервере произошла ошибка. Попробуйте еще раз позже.")
        };
    }

    if (httpStatus >= 400) {
        return {
            QStringLiteral("Ошибка сохранения"),
            appendDetailsIfPresent(
                QStringLiteral("Сервер отклонил запрос. Проверьте данные и повторите попытку."),
                error)
        };
    }

    return {
        QStringLiteral("Ошибка сохранения"),
        QStringLiteral("На сервере произошла ошибка. Попробуйте еще раз позже.")
    };
}

bool tryParsePositiveUInt64(const QJsonValue &v, quint64 &out)
{
    if (v.isDouble()) {
        const double d = v.toDouble();
        if (d <= 0.0) {
            return false;
        }
        const auto maxU64AsDouble = static_cast<double>(std::numeric_limits<quint64>::max());
        if (d > maxU64AsDouble) {
            return false;
        }
        const quint64 parsed = static_cast<quint64>(d);
        if (static_cast<double>(parsed) != d) {
            return false;
        }
        out = parsed;
        return true;
    }
    if (v.isString()) {
        bool ok = false;
        const qulonglong parsed = v.toString().toULongLong(&ok);
        if (!ok || parsed == 0) {
            return false;
        }
        out = static_cast<quint64>(parsed);
        return true;
    }
    return false;
}

QVector<QString> extractLegacyBlueprintCorrelations(const QJsonValue &corrV)
{
    QVector<QString> result;
    if (corrV.isObject()) {
        const QJsonObject corrObj = corrV.toObject();
        for (auto it = corrObj.constBegin(); it != corrObj.constEnd(); ++it) {
            const QString corr = it.value().toString().trimmed();
            if (!corr.isEmpty() && !result.contains(corr)) {
                result.push_back(corr);
            }
        }
        return result;
    }
    if (corrV.isArray()) {
        const QJsonArray corrArray = corrV.toArray();
        for (const QJsonValue &v : corrArray) {
            QString corr;
            if (v.isString()) {
                corr = v.toString().trimmed();
            } else if (v.isObject()) {
                corr = v.toObject().value(QStringLiteral("correlationId")).toString().trimmed();
            }
            if (!corr.isEmpty() && !result.contains(corr)) {
                result.push_back(corr);
            }
        }
    }
    return result;
}

struct BlueprintUploadResolution {
    QString dbName;
    QString correlationId;
    quint64 blueprintId = 0;
    bool hasBlueprintId = false;
    bool acceptedByServer = false;
    bool fromLegacy = false;
};

QVector<BlueprintUploadResolution> resolveBlueprintUploadQueue(
    const QJsonObject &dataObj,
    const QHash<QString, QString> &correlationByDbName)
{
    QVector<BlueprintUploadResolution> resolved;
    resolved.reserve(correlationByDbName.size());
    for (auto it = correlationByDbName.constBegin(); it != correlationByDbName.constEnd(); ++it) {
        BlueprintUploadResolution item;
        item.dbName = it.key();
        item.correlationId = it.value().trimmed();
        if (item.correlationId.isEmpty()) {
            continue;
        }
        resolved.push_back(std::move(item));
    }

    const QJsonValue byDbNameV = dataObj.value(QStringLiteral("blueprintByDbName"));
    if (byDbNameV.isObject()) {
        const QJsonObject byDbNameObj = byDbNameV.toObject();
        for (auto &item : resolved) {
            const QJsonValue entryV = byDbNameObj.value(item.dbName);
            if (!entryV.isObject()) {
                continue;
            }
            item.acceptedByServer = true;
            const QJsonObject entryObj = entryV.toObject();
            quint64 blueprintId = 0;
            if (tryParsePositiveUInt64(entryObj.value(QStringLiteral("blueprintId")), blueprintId)) {
                item.blueprintId = blueprintId;
                item.hasBlueprintId = true;
            }
        }
        return resolved;
    }

    const QVector<QString> legacyCorrelations = extractLegacyBlueprintCorrelations(
        dataObj.value(QStringLiteral("blueprintCorrelations")));
    const bool hasLegacyList = !legacyCorrelations.isEmpty();

    for (auto &item : resolved) {
        item.fromLegacy = true;
        if (!hasLegacyList || legacyCorrelations.contains(item.correlationId)) {
            item.acceptedByServer = true;
        }
    }
    return resolved;
}
} // namespace

RowAddConnector::RowAddConnector(QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(buildServerBaseUrl()),
      m_networkManager(new QNetworkAccessManager(this)),
      m_blueprintUploadConnector(new BlueprintUploadConnector(m_serverBaseUrl, this)),
      m_techProcessFilesUploadConnector(new TechProcessFilesUploadConnector(m_serverBaseUrl, this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
    connect(m_blueprintUploadConnector,
            &BlueprintUploadConnector::uploadStarted,
            this,
            &RowAddConnector::onBlueprintUploadStarted);
    connect(m_blueprintUploadConnector,
            &BlueprintUploadConnector::uploadProgress,
            this,
            &RowAddConnector::onBlueprintUploadProgress);
    connect(m_blueprintUploadConnector,
            &BlueprintUploadConnector::uploadFinished,
            this,
            &RowAddConnector::onBlueprintUploadFinished);
    connect(m_techProcessFilesUploadConnector,
            &TechProcessFilesUploadConnector::uploadStarted,
            this,
            &RowAddConnector::onTechProcessFilesUploadStarted);
    connect(m_techProcessFilesUploadConnector,
            &TechProcessFilesUploadConnector::uploadProgress,
            this,
            &RowAddConnector::onTechProcessFilesUploadProgress);
    connect(m_techProcessFilesUploadConnector,
            &TechProcessFilesUploadConnector::uploadFinished,
            this,
            &RowAddConnector::onTechProcessFilesUploadFinished);
}

RowAddConnector::RowAddConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(std::move(serverBaseUrl)),
      m_networkManager(new QNetworkAccessManager(this)),
      m_blueprintUploadConnector(new BlueprintUploadConnector(m_serverBaseUrl, this)),
      m_techProcessFilesUploadConnector(new TechProcessFilesUploadConnector(m_serverBaseUrl, this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
    connect(m_blueprintUploadConnector,
            &BlueprintUploadConnector::uploadStarted,
            this,
            &RowAddConnector::onBlueprintUploadStarted);
    connect(m_blueprintUploadConnector,
            &BlueprintUploadConnector::uploadProgress,
            this,
            &RowAddConnector::onBlueprintUploadProgress);
    connect(m_blueprintUploadConnector,
            &BlueprintUploadConnector::uploadFinished,
            this,
            &RowAddConnector::onBlueprintUploadFinished);
    connect(m_techProcessFilesUploadConnector,
            &TechProcessFilesUploadConnector::uploadStarted,
            this,
            &RowAddConnector::onTechProcessFilesUploadStarted);
    connect(m_techProcessFilesUploadConnector,
            &TechProcessFilesUploadConnector::uploadProgress,
            this,
            &RowAddConnector::onTechProcessFilesUploadProgress);
    connect(m_techProcessFilesUploadConnector,
            &TechProcessFilesUploadConnector::uploadFinished,
            this,
            &RowAddConnector::onTechProcessFilesUploadFinished);
}

RowAddConnector::~RowAddConnector() = default;

void RowAddConnector::setAddEndpointPath(QString path)
{
    if (path.isEmpty()) return;
    if (!path.startsWith('/')) path.prepend('/');
    m_createPath = std::move(path);
}

void RowAddConnector::setDialogParent(QWidget *parent)
{
    m_dialogParent = parent;
}

bool RowAddConnector::stageTechProcessFilesPending(
    const QString &correlationId,
    const QString &table,
    const QVector<FileEntry> &files,
    qint64 totalBytes)
{
    if (!m_techProcessFilesUploadConnector) {
        return false;
    }
    TechProcessFilesUploadConnector::PendingUpload pending;
    pending.table = table;
    pending.files = files;
    pending.totalBytes = totalBytes;
    return m_techProcessFilesUploadConnector->stagePending(correlationId, pending);
}

void RowAddConnector::discardTechProcessFilesPending(const QString &correlationId)
{
    if (m_techProcessFilesUploadConnector) {
        m_techProcessFilesUploadConnector->discardPending(correlationId);
    }
}

void RowAddConnector::sendNewRow(const NewRowDraft &draft)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    if (m_token.isEmpty()) {
        if (m_techProcessFilesUploadConnector) {
            m_techProcessFilesUploadConnector->discardMany(draft.fileCorrelationIds);
        }
        emit rowAddError(QStringLiteral("auth: token is empty"));
        return;
    }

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
                    v = QVariant();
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
        if (m_techProcessFilesUploadConnector) {
            m_techProcessFilesUploadConnector->discardMany(normalized.fileCorrelationIds);
        }
        emit rowAddError(QStringLiteral("validation: %1").arg(QString::fromUtf8(e.what())));
        return;
    }

    QNetworkReply *reply = postWholeRow(plan);
    if (!reply) {
        for (const QString &correlationId : createdBlueprintCorrelationIds) {
            m_pendingBlueprintDrafts.remove(correlationId);
        }
        if (m_techProcessFilesUploadConnector) {
            m_techProcessFilesUploadConnector->discardMany(normalized.fileCorrelationIds);
        }
        emit rowAddError(QStringLiteral("network: failed to create addRow request"));
        return;
    }

    m_addRow.insert(reply, QSharedPointer<RowSendPlan>::create(plan));
}

RowAddConnector::RowSendPlan RowAddConnector::buildPlanOrThrow(const NewRowDraft &draft)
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

    QJsonObject blueprintCorrelationsMeta;
    QJsonObject techProcessFilesCorrelationsMeta;

    for (auto it = draft.Types.constBegin(); it != draft.Types.constEnd(); ++it) {
        const QString dbName = it.key();
        const TableColumnType type = it.value();

        if (dbName == QStringLiteral("id")) {
            continue;
        }

        plan.types.insert(dbName, tableColumnTypeToString(type));

        auto addNullSimple = [&]() {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
            plan.simpleFields.insert(dbName, QJsonValue(QJsonValue::Null));
        };

        const QVariant rawValue = draft.fields.value(dbName);

        ValidationContext validationContext;
        validationContext.table = table;
        validationContext.dbName = dbName;
        validationContext.type = type;
        validationContext.isNullable = draft.Nullables.value(dbName, true);
        validationContext.stage = ClientValidationStage::ConnectorGuard;

        const bool isNullValue = !rawValue.isValid() || rawValue.isNull();
        const ValidationResult validation = validateAndNormalize(validationContext, rawValue, isNullValue);
        if (!validation.ok) {
            issues.push_back({ dbName, validation.message.isEmpty()
                                           ? QStringLiteral("значение не прошло клиентскую валидацию")
                                           : validation.message });
            continue;
        }

        const QVariant v = validation.normalizedValue.has_value() ? *validation.normalizedValue : rawValue;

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
            plan.simpleFields.insert(dbName, QJsonValue(v.toBool()));
            break;
        }
        case TableColumnType::String:
        case TableColumnType::Folder:
        case TableColumnType::Link:
        case TableColumnType::FileWithLink: {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
            if (!v.isValid() || v.isNull()) {
                addNullSimple();
                break;
            }
            plan.simpleFields.insert(dbName, QJsonValue(v.toString()));
            break;
        }
        case TableColumnType::File: {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
            if (!v.isValid() || v.isNull()) {
                addNullSimple();
                break;
            }
            bool ok = false;
            const qint64 n = v.toLongLong(&ok);
            if (!ok || n < 0) {
                issues.push_back({ dbName, QStringLiteral("ожидалось неотрицательное количество файлов (Integer)") });
                break;
            }
            plan.simpleFields.insert(dbName, toJsonIntegerLossy(n));

            const QString correlationId = draft.fileCorrelationIds.value(dbName).trimmed();
            if (!correlationId.isEmpty()) {
                plan.techProcessFilesCorrelationByDbName.insert(dbName, correlationId);
                techProcessFilesCorrelationsMeta.insert(dbName, correlationId);
            }
            break;
        }
        case TableColumnType::Date: {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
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
        case TableColumnType::Image: {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Complex);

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

            break;
        }
        case TableColumnType::ButtonDelegate:
        case TableColumnType::CustomDelegate:
            break;

        case TableColumnType::TechProcess:
        case TableColumnType::Version:
        case TableColumnType::Blueprint: {
            plan.kindByDbName.insert(dbName, FieldPayloadKind::Simple);
            if (type == TableColumnType::Blueprint) {
                const QString correlationId = draft.blueprintCorrelationIds.value(dbName).trimmed();
                if (!correlationId.isEmpty()) {
                    plan.blueprintCorrelationByDbName.insert(dbName, correlationId);
                    blueprintCorrelationsMeta.insert(dbName, correlationId);
                }
            }
            if (v.isValid() && !v.isNull()
                && (type == TableColumnType::TechProcess || type == TableColumnType::Version)) {
                qWarning() << "[RowAddConnector] placeholder payload for unsupported type"
                           << tableColumnTypeToString(type) << "dbName:" << dbName;
            }
            plan.simpleFields.insert(dbName, QJsonValue(QJsonValue::Null));
            break;
        }
        }
    }

    if (!blueprintCorrelationsMeta.isEmpty()) {
        plan.meta.insert(QStringLiteral("blueprintCorrelations"), blueprintCorrelationsMeta);
    }
    if (!techProcessFilesCorrelationsMeta.isEmpty()) {
        if (techProcessFilesCorrelationsMeta.size() == 1) {
            plan.meta.insert(
                QStringLiteral("techProcessFilesCorrelationId"),
                techProcessFilesCorrelationsMeta.constBegin().value().toString());
        } else {
            plan.meta.insert(QStringLiteral("techProcessFilesCorrelations"), techProcessFilesCorrelationsMeta);
        }
    }

    if (!issues.isEmpty()) {
        throw std::runtime_error(joinIssues(issues).toUtf8().constData());
    }
    return plan;
}

QNetworkReply *RowAddConnector::postWholeRow(const RowSendPlan &plan)
{
    QNetworkRequest request(QUrl(m_serverBaseUrl + m_createPath));
    request.setRawHeader("token", m_token.toUtf8());

    auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);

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
    const QByteArray payloadJson = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    qInfo().noquote()
        << QStringLiteral("[RowAddConnector] POST %1 payload=%2")
               .arg(request.url().toString())
               .arg(QString::fromUtf8(payloadJson));

    QHttpPart payloadPart;
    payloadPart.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));
    payloadPart.setHeader(QNetworkRequest::ContentDispositionHeader,
                          QStringLiteral("form-data; name=\"payload\""));
    payloadPart.setBody(payloadJson);
    multi->append(payloadPart);

    for (int i = 0; i < plan.attachments.size(); ++i) {
        const auto &a = plan.attachments[i];
        const QString fileId = QStringLiteral("file_%1").arg(i);

        QHttpPart filePart;
        if (!a.mimeType.isEmpty()) {
            filePart.setHeader(QNetworkRequest::ContentTypeHeader, a.mimeType);
        }
        const QString filename = a.filename.isEmpty() ? QStringLiteral("blob.bin") : a.filename;
        filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                           QStringLiteral("form-data; name=\"%1\"; filename=\"%2\"").arg(fileId, filename));
        filePart.setBody(a.data);
        multi->append(filePart);
    }

    QNetworkReply *reply = m_networkManager->post(request, multi);
    multi->setParent(reply);
    qInfo().noquote()
        << QStringLiteral("[RowAddConnector] addRow request started reply=%1")
               .arg(reinterpret_cast<quintptr>(reply), 0, 16);

    connect(reply, &QNetworkReply::finished, this, &RowAddConnector::onAddFinished);
    return reply;
}

void RowAddConnector::emitAggregatedBlueprintUploadProgress()
{
    if (m_activeBlueprintUploads <= 0) {
        emit blueprintUploadProgress(0, 0);
        return;
    }

    qint64 totalSent = 0;
    qint64 totalBytes = 0;
    bool allTotalsKnown = true;

    for (auto it = m_uploadSentByCorrelation.constBegin(); it != m_uploadSentByCorrelation.constEnd(); ++it) {
        totalSent += qMax<qint64>(0, it.value());
    }
    for (auto it = m_uploadTotalByCorrelation.constBegin(); it != m_uploadTotalByCorrelation.constEnd(); ++it) {
        const qint64 value = it.value();
        if (value <= 0) {
            allTotalsKnown = false;
            break;
        }
        totalBytes += value;
    }

    emit blueprintUploadProgress(totalSent, allTotalsKnown ? totalBytes : -1);
}

void RowAddConnector::emitAggregatedTechProcessFilesUploadProgress()
{
    if (m_activeTechProcessFileUploads <= 0) {
        emit techProcessFilesUploadProgress(0, 0);
        return;
    }

    qint64 totalSent = 0;
    qint64 totalBytes = 0;
    bool allTotalsKnown = true;

    for (auto it = m_tpUploadSentByCorrelation.constBegin(); it != m_tpUploadSentByCorrelation.constEnd(); ++it) {
        totalSent += qMax<qint64>(0, it.value());
    }
    for (auto it = m_tpUploadTotalByCorrelation.constBegin(); it != m_tpUploadTotalByCorrelation.constEnd(); ++it) {
        const qint64 value = it.value();
        if (value <= 0) {
            allTotalsKnown = false;
            break;
        }
        totalBytes += value;
    }

    emit techProcessFilesUploadProgress(totalSent, allTotalsKnown ? totalBytes : -1);
}

void RowAddConnector::onBlueprintUploadStarted(const QString &correlationId)
{
    const QString corr = correlationId.trimmed();
    if (corr.isEmpty() || m_uploadSentByCorrelation.contains(corr)) {
        return;
    }

    const bool wasBusy = (m_activeBlueprintUploads > 0);
    ++m_activeBlueprintUploads;
    m_uploadSentByCorrelation.insert(corr, 0);
    m_uploadTotalByCorrelation.insert(corr, -1);

    if (!wasBusy) {
        emit blueprintUploadBusyChanged(true);
    }
    emitAggregatedBlueprintUploadProgress();
}

void RowAddConnector::onBlueprintUploadProgress(const QString &correlationId, qint64 sent, qint64 total)
{
    const QString corr = correlationId.trimmed();
    if (corr.isEmpty() || !m_uploadSentByCorrelation.contains(corr)) {
        return;
    }

    m_uploadSentByCorrelation[corr] = qMax<qint64>(0, sent);
    m_uploadTotalByCorrelation[corr] = total;
    emitAggregatedBlueprintUploadProgress();
}

void RowAddConnector::onTechProcessFilesUploadStarted(const QString &correlationId)
{
    const QString corr = correlationId.trimmed();
    if (corr.isEmpty() || m_tpUploadSentByCorrelation.contains(corr)) {
        return;
    }

    const bool wasBusy = (m_activeTechProcessFileUploads > 0);
    ++m_activeTechProcessFileUploads;
    m_tpUploadSentByCorrelation.insert(corr, 0);
    m_tpUploadTotalByCorrelation.insert(corr, -1);

    if (!wasBusy) {
        emit techProcessFilesUploadBusyChanged(true);
    }
    emitAggregatedTechProcessFilesUploadProgress();
}

void RowAddConnector::onTechProcessFilesUploadProgress(const QString &correlationId, qint64 sent, qint64 total)
{
    const QString corr = correlationId.trimmed();
    if (corr.isEmpty() || !m_tpUploadSentByCorrelation.contains(corr)) {
        return;
    }

    m_tpUploadSentByCorrelation[corr] = qMax<qint64>(0, sent);
    m_tpUploadTotalByCorrelation[corr] = total;
    emitAggregatedTechProcessFilesUploadProgress();
}

void RowAddConnector::onAddFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) {
        return;
    }
    const auto addPlan = m_addRow.take(reply);
    if (!addPlan) {
        qWarning() << "[RowAddConnector] addRow finished without tracked plan";
    }
    reply->deleteLater();

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QString reasonPhrase = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
    qInfo().noquote()
        << QStringLiteral("[RowAddConnector] onAddFinished begin reply=%1 networkError=%2 httpStatus=%3 reason=%4")
               .arg(reinterpret_cast<quintptr>(reply), 0, 16)
               .arg(static_cast<int>(reply->error()))
               .arg(httpStatus)
               .arg(reasonPhrase);

    auto clearPendingForPlan = [&]() {
        if (!addPlan) {
            return;
        }
        for (auto it = addPlan->blueprintCorrelationByDbName.constBegin();
             it != addPlan->blueprintCorrelationByDbName.constEnd();
             ++it) {
            m_pendingBlueprintDrafts.remove(it.value());
        }
        if (m_techProcessFilesUploadConnector) {
            m_techProcessFilesUploadConnector->discardMany(addPlan->techProcessFilesCorrelationByDbName);
        }
    };

    auto showError = [&](const QString &technicalText,
                         const QString &title = QStringLiteral("Ошибка"),
                         const QString &description = QString()) {
        qWarning().noquote()
            << QStringLiteral("[RowAddConnector] showError title=%1 technical=%2 description=%3")
                   .arg(title)
                   .arg(technicalText)
                   .arg(description);
        clearPendingForPlan();
        const QString effectiveTechnicalText = technicalText.trimmed();
        const QString effectiveTitle = title.trimmed().isEmpty()
                                           ? QStringLiteral("Ошибка")
                                           : title.trimmed();
        const QString effectiveDescription = description.trimmed();

        emit rowAddError(effectiveTechnicalText.isEmpty() ? effectiveTitle : effectiveTechnicalText);
        qWarning() << "[RowAddConnector] addRow:"
                   << (effectiveTechnicalText.isEmpty() ? effectiveTitle : effectiveTechnicalText);

        QMessageBox box(m_dialogParent.data());
        box.setIcon(QMessageBox::Critical);
        box.setWindowTitle(QStringLiteral("Ошибка"));
        box.setText(effectiveTitle);
        if (!effectiveDescription.isEmpty()) {
            box.setInformativeText(effectiveDescription);
        } else if (!effectiveTechnicalText.isEmpty() && effectiveTechnicalText != effectiveTitle) {
            box.setInformativeText(effectiveTechnicalText);
        }
        box.setStandardButtons(QMessageBox::Ok);
        box.exec();
    };

    auto showServerError = [&](const RowAddServerError &error,
                               const int status = 0,
                               const QString &reasonPhraseText = QString()) {
        qWarning().noquote()
            << QStringLiteral("[RowAddConnector] showServerError status=%1 reason=%2 code=%3 message=%4 details=%5")
                   .arg(status)
                   .arg(reasonPhraseText)
                   .arg(error.code)
                   .arg(error.message)
                   .arg(formatJsonValueCompact(error.details));
        const RowAddUiError uiError = mapRowAddServerErrorToUi(
            addPlan ? addPlan->table : QString(),
            error,
            status);

        QString technicalText = buildRowAddServerErrorText(error);
        if (status != 0) {
            const QString httpText = QStringLiteral("Ошибка сервера (HTTP %1): %2")
                                         .arg(status)
                                         .arg(reasonPhraseText.isEmpty()
                                                  ? QStringLiteral("unknown")
                                                  : reasonPhraseText);
            technicalText = technicalText.isEmpty()
                                ? httpText
                                : QStringLiteral("%1\n%2").arg(httpText, technicalText);
        }

        showError(technicalText, uiError.title, uiError.description);
    };

    if (reply->error() != QNetworkReply::NoError) {
        const QString networkError = reply->errorString();
        showError(
            QStringLiteral("Ошибка сети: %1").arg(networkError),
            QStringLiteral("Ошибка сети"),
            QStringLiteral("Не удалось связаться с сервером. Проверьте подключение и повторите попытку."));
        return;
    }

    if (httpStatus < 200 || httpStatus >= 300) {
        const QByteArray body = reply->readAll();
        RowAddServerError serverError;
        QString bodyText;
        qWarning().noquote()
            << QStringLiteral("[RowAddConnector] addRow http error body=%1")
                   .arg(extractShortBodyText(body, 2048));

        if (!body.isEmpty()) {
            QJsonParseError parseError;
            const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
            if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
                serverError = extractRowAddServerError(doc.object());
            }
            if (!serverError.isPresent()) {
                bodyText = extractShortBodyText(body, 512);
            }
        }

        if (serverError.isPresent()) {
            showServerError(serverError, httpStatus, reasonPhrase);
            return;
        }

        const QString technicalText = bodyText.isEmpty()
                                          ? QStringLiteral("Ошибка сервера (HTTP %1): %2")
                                                .arg(httpStatus)
                                                .arg(reasonPhrase.isEmpty()
                                                         ? QStringLiteral("unknown")
                                                         : reasonPhrase)
                                          : QStringLiteral("Ошибка сервера (HTTP %1): %2\n%3")
                                                .arg(httpStatus)
                                                .arg(reasonPhrase.isEmpty()
                                                         ? QStringLiteral("unknown")
                                                         : reasonPhrase)
                                                .arg(bodyText);
        showError(
            technicalText,
            QStringLiteral("Ошибка сервера"),
            bodyText.isEmpty()
                ? QStringLiteral("Сервер отклонил запрос. Повторите попытку позже.")
                : bodyText);
        return;
    }

    const QByteArray responseBody = reply->readAll();
    qInfo().noquote()
        << QStringLiteral("[RowAddConnector] addRow response body=%1")
               .arg(extractShortBodyText(responseBody, 2048));
    if (responseBody.isEmpty()) {
        showError(
            QStringLiteral("Пустой ответ от сервера"),
            QStringLiteral("Некорректный ответ сервера"),
            QStringLiteral("Сервер вернул пустой ответ. Повторите попытку позже."));
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(responseBody, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        showError(
            QStringLiteral("Ошибка JSON: %1 (offset %2)")
                .arg(parseError.errorString())
                .arg(parseError.offset),
            QStringLiteral("Некорректный ответ сервера"),
            QStringLiteral("Сервер вернул ответ в неожиданном формате."));
        return;
    }
    //JsonFileLogger::write(doc, QStringLiteral("RowAddConnector_onAddFinished"));

    if (!doc.isObject()) {
        showError(
            QStringLiteral("Ошибка JSON: ожидался объект, получен %1")
                .arg(doc.isArray() ? QStringLiteral("массив") : QStringLiteral("другой тип")),
            QStringLiteral("Некорректный ответ сервера"),
            QStringLiteral("Сервер вернул ответ в неожиданной структуре."));
        return;
    }

    const QJsonObject root = doc.object();
    qInfo().noquote()
        << QStringLiteral("[RowAddConnector] addRow parsed root okFieldPresent=%1 okValue=%2 keys=%3")
               .arg(root.contains(QStringLiteral("ok")) ? QStringLiteral("true") : QStringLiteral("false"))
               .arg(root.value(QStringLiteral("ok")).toBool(false) ? QStringLiteral("true") : QStringLiteral("false"))
               .arg(root.keys().join(QStringLiteral(",")));
    const RowAddServerError rootError = extractRowAddServerError(root);
    qInfo().noquote()
        << QStringLiteral("[RowAddConnector] addRow extracted error present=%1 code=%2 message=%3 details=%4")
               .arg(rootError.isPresent() ? QStringLiteral("true") : QStringLiteral("false"))
               .arg(rootError.code)
               .arg(rootError.message)
               .arg(formatJsonValueCompact(rootError.details));
    if (rootError.isPresent()) {
        showServerError(rootError);
        return;
    }

    if (!root.contains(QStringLiteral("ok")) || !root.value(QStringLiteral("ok")).toBool(false)) {
        showError(
            QStringLiteral("Операция не выполнена"),
            QStringLiteral("Ошибка сохранения"),
            QStringLiteral("Сервер не выполнил операцию. Проверьте данные и повторите попытку."));
        return;
    }

    const QJsonObject dataObj = root.value(QStringLiteral("data")).toObject();
    quint64 rowId = 0;
    if (!tryParsePositiveUInt64(dataObj.value(QStringLiteral("id")), rowId)) {
        if (!tryParsePositiveUInt64(dataObj.value(QStringLiteral("rowId")), rowId)) {
            showError(QStringLiteral("Успешный ответ, но не найден корректный id в data.id (или data.rowId)"));
            return;
        }
    }

    if (addPlan) {
        qInfo().noquote()
            << QStringLiteral("[RowAddConnector] addRow success table=%1 rowId=%2 blueprintUploads=%3 techProcessUploads=%4")
                   .arg(addPlan->table)
                   .arg(rowId)
                   .arg(addPlan->blueprintCorrelationByDbName.size())
                   .arg(addPlan->techProcessFilesCorrelationByDbName.size());
        if (!addPlan->techProcessFilesCorrelationByDbName.isEmpty()) {
            qInfo().noquote()
                << QStringLiteral("[RowAddConnector] addRow response data=%1")
                       .arg(QString::fromUtf8(QJsonDocument(dataObj).toJson(QJsonDocument::Compact)));
            qInfo() << "[RowAddConnector] tech-process file correlations:"
                    << addPlan->techProcessFilesCorrelationByDbName;
        }
    }

    if (addPlan && !addPlan->blueprintCorrelationByDbName.isEmpty()) {
        const QVector<BlueprintUploadResolution> resolvedQueue = resolveBlueprintUploadQueue(
            dataObj,
            addPlan->blueprintCorrelationByDbName);

        for (const auto &item : resolvedQueue) {
            const auto itPending = m_pendingBlueprintDrafts.constFind(item.correlationId);
            if (itPending == m_pendingBlueprintDrafts.constEnd()) {
                continue;
            }
            const PendingBlueprintDraft pending = itPending.value();

            if (!item.acceptedByServer) {
                m_pendingBlueprintDrafts.remove(item.correlationId);
                emit rowAddError(QStringLiteral("Предупреждение: сервер не вернул binding для blueprint dbName=%1, correlationId=%2. Загрузка пропущена.")
                                     .arg(item.dbName, item.correlationId));
                continue;
            }

            if (!item.hasBlueprintId) {
                m_pendingBlueprintDrafts.remove(item.correlationId);
                const QString source = item.fromLegacy
                                           ? QStringLiteral("legacy blueprintCorrelations")
                                           : QStringLiteral("blueprintByDbName");
                emit rowAddError(QStringLiteral("Предупреждение: для blueprint dbName=%1 отсутствует blueprintId (%2). Загрузка пропущена.")
                                     .arg(item.dbName, source));
                continue;
            }

            BlueprintUploadConnector::UploadRequest uploadRequest;
            uploadRequest.rowId = rowId;
            uploadRequest.blueprintId = item.blueprintId;
            uploadRequest.correlationId = item.correlationId;
            uploadRequest.table = pending.table;
            uploadRequest.dbName = pending.dbName;
            uploadRequest.draft = pending.draft;
            uploadRequest.filePath = pending.filePath;
            m_blueprintUploadConnector->uploadOne(uploadRequest, m_token);
        }
    }

    if (addPlan && !addPlan->techProcessFilesCorrelationByDbName.isEmpty()) {
        for (auto it = addPlan->techProcessFilesCorrelationByDbName.constBegin();
             it != addPlan->techProcessFilesCorrelationByDbName.constEnd();
             ++it) {
            const QString correlationId = it.value().trimmed();
            if (correlationId.isEmpty()) {
                continue;
            }

            if (m_techProcessFilesUploadConnector) {
                qInfo().noquote()
                    << QStringLiteral("[RowAddConnector] starting tech-process files upload dbName=%1 correlationId=%2 rowId=%3")
                           .arg(it.key())
                           .arg(correlationId)
                           .arg(rowId);
                m_techProcessFilesUploadConnector->startUpload(correlationId, rowId, m_token);
            }
        }
    } else if (addPlan) {
        qInfo().noquote()
            << QStringLiteral("[RowAddConnector] addRow completed without staged tech-process file uploads for table=%1 rowId=%2")
                   .arg(addPlan->table)
                   .arg(rowId);
    }

    emit rowAdd(rowId);
}

void RowAddConnector::onBlueprintUploadFinished(const QString &correlationId, bool success, const QString &errorText)
{
    const QString corr = correlationId.trimmed();
    if (corr.isEmpty()) {
        return;
    }

    const bool hadTracking = m_uploadSentByCorrelation.contains(corr);
    m_uploadSentByCorrelation.remove(corr);
    m_uploadTotalByCorrelation.remove(corr);
    if (hadTracking && m_activeBlueprintUploads > 0) {
        --m_activeBlueprintUploads;
    }
    emitAggregatedBlueprintUploadProgress();
    if (m_activeBlueprintUploads == 0) {
        emit blueprintUploadBusyChanged(false);
    }

    m_pendingBlueprintDrafts.remove(corr);

    if (!success) {
        const QString msg = errorText.trimmed().isEmpty()
                                ? QStringLiteral("Ошибка загрузки blueprint для correlationId=%1").arg(corr)
                                : QStringLiteral("Ошибка загрузки blueprint для correlationId=%1: %2")
                                      .arg(corr, errorText);
        emit rowAddError(msg);
        qWarning() << "[RowAddConnector] blueprint upload failed:" << msg;
    }
}

void RowAddConnector::onTechProcessFilesUploadFinished(const QString &correlationId, bool success, const QString &errorText)
{
    const QString corr = correlationId.trimmed();
    if (corr.isEmpty()) {
        return;
    }

    const bool hadTracking = m_tpUploadSentByCorrelation.contains(corr);
    m_tpUploadSentByCorrelation.remove(corr);
    m_tpUploadTotalByCorrelation.remove(corr);
    if (hadTracking && m_activeTechProcessFileUploads > 0) {
        --m_activeTechProcessFileUploads;
    }
    emitAggregatedTechProcessFilesUploadProgress();
    if (m_activeTechProcessFileUploads == 0) {
        emit techProcessFilesUploadBusyChanged(false);
    }

    if (success) {
        qInfo().noquote()
            << QStringLiteral("[RowAddConnector] tech-process files upload finished successfully correlationId=%1")
                   .arg(corr);
        return;
    }

    if (!success) {
        const QString msg = errorText.trimmed().isEmpty()
                                ? QStringLiteral("Ошибка загрузки файлов версии для correlationId=%1").arg(corr)
                                : QStringLiteral("Ошибка загрузки файлов версии для correlationId=%1: %2")
                                      .arg(corr, errorText);
        emit rowAddError(msg);
        qWarning() << "[RowAddConnector] tech-process files upload failed:" << msg;
    }
}
