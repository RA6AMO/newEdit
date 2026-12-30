#include "ToolRelations.h"
#include "TableInteract/TableInteractNewRowCreationWizardController.h"

#include "Dialogs_for_row_add/BlueprintAdd.h"
#include "Dialogs_for_row_add/FilesAdd/FilesSelectionStats.h"
#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"
#include "Dialogs_for_row_add/NumAdd.h"
#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "Lan/BlueprintDetailsAddConnector.h"
#include "Lan/RowAddConnector.h"
#include "Table/MainTable.h"
#include "Table/TableDataModel.h"
#include "Domain/CutterTypeRegistry.h"

#include <QDateTime>
#include <QImage>
#include <QMessageBox>
#include <QUuid>

namespace {

QString normalizeTableName(QString tableName)
{
    tableName = tableName.trimmed().toLower();
    if (tableName.contains(QStringLiteral("."))) {
        tableName = tableName.section(QStringLiteral("."), -1);
    }
    return tableName;
}

bool isServerManagedObjectInterfaceBindingField(const QString &normalizedTableName,
                                                const QString &dbName)
{
    if (normalizedTableName != QStringLiteral("object_interface_binding")) {
        return false;
    }
    return dbName == QStringLiteral("owner_object_type")
        || dbName == QStringLiteral("owner_name")
        || dbName == QStringLiteral("interface_name");
}

bool isServerManagedCatalogAuditField(const QString &normalizedTableName,
                                      const QString &dbName)
{
    const bool isCatalogWithServerManagedAuditFields =
        normalizedTableName == QStringLiteral("interface_catalog")
        || normalizedTableName == QStringLiteral("object_interface_binding");
    if (!isCatalogWithServerManagedAuditFields) {
        return false;
    }

    return dbName == QStringLiteral("created_at")
        || dbName == QStringLiteral("updated_at")
        || dbName == QStringLiteral("is_deleted")
        || dbName == QStringLiteral("deleted_at");
}

bool isImageColumn(const TableColumnType type)
{
    return type == TableColumnType::Image;
}

bool isBinaryLikeColumn(const TableColumnType type)
{
    return isImageColumn(type) || type == TableColumnType::Blueprint || type == TableColumnType::TechProcess;
}

bool isEditableColumn(const ColumnDescriptor &c,
                      const int currentNodeId,
                      const QString &normalizedTableName)
{
    if (isServerManagedCatalogAuditField(normalizedTableName, c.dbName)) {
        return false;
    }
    if (c.dbName == QStringLiteral("id")
        || c.dbName == QStringLiteral("global_id")
        || c.dbName == QStringLiteral("child_type_id")
        || c.dbName == QStringLiteral("is_deleted")
        || c.dbName == QStringLiteral("deleted_at")
        || c.dbName == QStringLiteral("detail_id")
        || c.dbName == QStringLiteral("detail_global_id")
    ) {
        return false;
    }
    if (isServerManagedObjectInterfaceBindingField(normalizedTableName, c.dbName)) {
        return false;
    }
    if (shouldHideTypeFieldForNode(currentNodeId, c.dbName)) {
        return false;
    }
    return c.type != TableColumnType::ButtonDelegate && c.type != TableColumnType::CustomDelegate;
}

bool shouldSkipColumnOnRowCreate(
    const QString &normalizedTableName,
    const ColumnDescriptor &c
)
{
    if (isServerManagedCatalogAuditField(normalizedTableName, c.dbName)) {
        return true;
    }
    if (isServerManagedObjectInterfaceBindingField(normalizedTableName, c.dbName)) {
        return true;
    }
    if (normalizedTableName == QStringLiteral("tech_process_catalog")
        && c.dbName == QStringLiteral("version_of_process")) {
        return true;
    }

    return false;
}

std::optional<qint64> requestDetailGlobalIdForTechProcessCatalog(QWidget *parent)
{
    EditResult detailIdResult;
    detailIdResult.itsNullable = false;
    detailIdResult.itsNull = false;
    detailIdResult.setScalarPayload(QVariant::fromValue<qint64>(0));

    while (true) {
        detailIdResult = NumAddDialog::edit(
            parent,
            NumAddDialog::NumberMode::Integer,
            QStringLiteral("Глобальный ID детали"),
            detailIdResult,
            false,
            false
        );

        if (detailIdResult.nav == EditNav::Cancel) {
            return std::nullopt;
        }

        const auto value = detailIdResult.effectiveValue();
        if (!value || !value->isValid()) {
            continue;
        }

        bool ok = false;
        const qint64 detailGlobalId = value->toLongLong(&ok);
        if (!ok || detailGlobalId <= 0) {
            continue;
        }

        return detailGlobalId;
    }
}

QVariant buildDefaultFieldValue(const ColumnDescriptor &c)
{
    if (c.defaultValue.isValid()) {
        return c.defaultValue;
    }

    switch (c.type) {
    case TableColumnType::Integer:        return QVariant::fromValue<qint64>(0);
    case TableColumnType::Double:         return 0.0;
    case TableColumnType::Boolean:        return false;
    case TableColumnType::String:         return QString();
    case TableColumnType::Date:           return QDateTime::currentDateTime();
    case TableColumnType::Image:          return QByteArray();
    case TableColumnType::File:           return QString();
    case TableColumnType::FileWithLink:   return QString();
    case TableColumnType::Folder:         return QString();
    case TableColumnType::Link:           return QString();
    case TableColumnType::ButtonDelegate: return QStringLiteral("ButtonDelegate");
    case TableColumnType::CustomDelegate: return QStringLiteral("CustomDelegate");
    case TableColumnType::Blueprint:      return QByteArray();
    case TableColumnType::TechProcess:    return QByteArray();
    default:                              return QVariant();
    }
}

bool isEmptyBinaryLikeValue(const TableColumnType type, const std::optional<QVariant> &value)
{
    if (!isBinaryLikeColumn(type)) {
        return false;
    }
    if (!value || !value->isValid() || value->isNull()) {
        return true;
    }
    if (isImageColumn(type) && value->canConvert<QImage>()) {
        return qvariant_cast<QImage>(*value).isNull();
    }
    return false;
}

void clearFieldState(NewRowDraft &row, const ColumnDescriptor &col)
{
    row.fields[col.dbName] = QVariant();
    row.additionalFields.remove(col.dbName);
}

EditResult buildInitial(const NewRowDraft &row, const ColumnDescriptor &col)
{
    EditResult initial;
    const QVariant initialValue = row.fields.value(col.dbName);
    if (initialValue.isValid()) {
        initial.setScalarPayload(initialValue);
    }
    if (col.type == TableColumnType::Blueprint && initial.value && initial.value->isValid() && initial.value->canConvert<QVariantMap>()) {
        EditPayload bpPayload;
        bpPayload.kind = EditPayload::Kind::BlueprintDraft;
        bpPayload.meta = initial.value->toMap();
        initial.payload = bpPayload;
    }
    initial.itsNullable = col.isNullable;
    initial.itsNull = col.isNullable && (!initialValue.isValid() || initialValue.isNull());
    return initial;
}

bool commitSimpleOrImageEdit(NewRowDraft &row, const ColumnDescriptor &col, const EditResult &tempResult)
{
    if (col.isNullable && tempResult.itsNull) {
        clearFieldState(row, col);
        return true;
    }

    const auto effectiveValue = tempResult.effectiveValue();
    if (isEmptyBinaryLikeValue(col.type, effectiveValue)) {
        clearFieldState(row, col);
        return true;
    }

    if (!effectiveValue || !effectiveValue->isValid()) {
        qWarning() << "Невалидное значение для" << col.dbName << "type" << static_cast<int>(col.type);
        return false;
    }

    row.fields[col.dbName] = *effectiveValue;

    if (isImageColumn(col.type)) {
        const auto effectiveAdditional = tempResult.effectiveAdditionalValue();
        if (effectiveAdditional && effectiveAdditional->isValid()) {
            row.additionalFields[col.dbName] = *effectiveAdditional;
        }
    }

    return true;
}

QVector<FileEntry> decodeSelectedFiles(const EditResult &result)
{
    QVector<FileEntry> entries;
    if (!result.payload) {
        return entries;
    }
    const QVariant raw = result.payload->meta.value(QStringLiteral("selectedFiles"));
    if (!raw.isValid()) {
        return entries;
    }

    const QVariantList list = raw.toList();
    entries.reserve(list.size());
    for (const QVariant &entryVar : list) {
        const QVariantMap m = entryVar.toMap();
        if (m.isEmpty()) {
            continue;
        }
        FileEntry e;
        e.relativePath = m.value(QStringLiteral("relativePath")).toString();
        e.localPath = m.value(QStringLiteral("localPath")).toString();
        e.fileId = m.value(QStringLiteral("fileId")).toString();
        e.size = m.value(QStringLiteral("size")).toLongLong();
        e.mime = m.value(QStringLiteral("mime")).toString();
        // e.fileRole = m.value(QStringLiteral("fileRole")).toString(); // file_role временно отключен.
        e.source = static_cast<FileSource>(m.value(QStringLiteral("source")).toInt());
        e.checked = m.value(QStringLiteral("checked")).toBool();
        e.isReadOnly = m.value(QStringLiteral("isReadOnly")).toBool();
        entries.push_back(std::move(e));
    }
    return entries;
}

qint64 decodeSelectedFilesTotalBytes(const EditResult &result, const QVector<FileEntry> &selectedFiles)
{
    if (result.payload) {
        const QVariant totalBytesVar = result.payload->meta.value(QStringLiteral("totalBytes"));
        bool ok = false;
        const qint64 totalBytes = totalBytesVar.toLongLong(&ok);
        if (ok && totalBytes >= 0) {
            return totalBytes;
        }
    }
    return FilesSelectionStats::totalBytes(selectedFiles);
}

} // namespace

TableInteractNewRowCreationWizardController::TableInteractNewRowCreationWizardController(
    MainTable *tableView,
    TableDataModel *tableModel,
    RowAddConnector *rowAddConnector,
    BlueprintDetailsAddConnector *blueprintDetailsAddConnector,
    std::shared_mutex *currentTableMutex,
    std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
    int *currentNodeId,
    QObject *parent
)
    : QObject(parent)
    , m_tableView(tableView)
    , m_tableModel(tableModel)
    , m_rowAddConnector(rowAddConnector)
    , m_blueprintDetailsAddConnector(blueprintDetailsAddConnector)
    , m_currentTableMutex(currentTableMutex)
    , m_currentTableData(currentTableData)
    , m_currentNodeId(currentNodeId)
{
}

void TableInteractNewRowCreationWizardController::handleRowAddRequested()
{
    if (!m_tableModel) {
        return;
    }
    if (m_fileUploadFlowInProgress) {
        QMessageBox::information(
            m_tableView,
            QStringLiteral("Ожидание"),
            QStringLiteral("Завершите текущий сценарий добавления версии с файлами."));
        return;
    }

    m_fileUploadFlowInProgress = true;
    createNewRowforCurrentTable();
    m_fileUploadFlowInProgress = false;
}

void TableInteractNewRowCreationWizardController::createNewRowforCurrentTable()
{
    clearPendingFileUploadState();
    if (!m_tableModel || !m_currentTableMutex || !m_currentTableData) {
        return;
    }

    QString tableName;
    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        tableName = m_currentTableData->first;
        columns = m_currentTableData->second;
    }

    const QString normalizedTableName = normalizeTableName(tableName);
    if (normalizedTableName == QStringLiteral("blueprint_details")) {
        createBlueprintDetailsRow();
        return;
    }
    NewRowDraft row;
    row.table = tableName;
    const int currentNodeId = m_currentNodeId ? *m_currentNodeId : -1;

    if (currentNodeId>=18 && currentNodeId<=20) {
        showToolRelations(m_tableView,{},currentNodeId);
        return;
    }
    for (const ColumnDescriptor &c : columns) {
        if (shouldSkipColumnOnRowCreate(normalizedTableName, c)) {
            continue;
        }
        if (c.dbName == QStringLiteral("global_id")) {
            row.fields.insert(c.dbName, QVariant()); // для INSERT отправляем NULL
            row.Types.insert(c.dbName, c.type);
            row.Nullables.insert(c.dbName, true);
            continue;
        }
        row.fields.insert(c.dbName, buildDefaultFieldValue(c));
        row.Types.insert(c.dbName, c.type);
        row.Nullables.insert(c.dbName, c.isNullable);
    }
    // Для concrete instrument child узлов (milling/drilling/...) type-поле
    // проставляется автоматически canonical значением из реестра.
    const QString typeField = activeTypeFieldForNode(currentNodeId);
    if (!typeField.isEmpty() && row.fields.contains(typeField)) {
        const QString canonicalTypeValue = autoTypeFieldValueForNode(currentNodeId, typeField);
        if (!canonicalTypeValue.isEmpty()) {
            row.fields[typeField] = canonicalTypeValue;
        }
    }

    if (normalizedTableName == QStringLiteral("tech_process_catalog")) {
        const auto detailGlobalId = requestDetailGlobalIdForTechProcessCatalog(m_tableView);
        if (!detailGlobalId) {
            return;
        }
        row.fields[QStringLiteral("detail_global_id")] = QVariant::fromValue(*detailGlobalId);
    }

    // Собираем только те колонки, которые реально редактируются.
    // Это делает Prev/Next предсказуемыми и корректно вычисляет "последний шаг" (isLast).
    QVector<int> editableColumnIdx;
    editableColumnIdx.reserve(columns.size());
    for (int i = 0; i < columns.size(); ++i) {
        if (isEditableColumn(columns[i], currentNodeId, normalizedTableName)
            && !shouldSkipColumnOnRowCreate(normalizedTableName, columns[i])) {
            editableColumnIdx.push_back(i);
        }
    }

    int step = 0;
    while (0 <= step && step < editableColumnIdx.size()) {
        const int colIdx = editableColumnIdx[step];
        const auto &col = columns[colIdx];

        const bool canGoBack = (step > 0);
        const bool isLast = (step == editableColumnIdx.size() - 1);

        const EditResult initial = buildInitial(row, col);
        const EditResult tempResult = ValueDialogFactory::edit(
            m_tableView,
            col.type,
            tableName,
            col.dbName,
            col.title,
            initial,
            currentNodeId,
            canGoBack,
            isLast
        );

        switch (tempResult.nav) {
        case EditNav::Cancel:
            clearPendingFileUploadState();
            return; // отменить создание строки целиком

        case EditNav::Prev:
            step--;
            break;

        case EditNav::Next:
            if (col.type == TableColumnType::File) {
                const QVector<FileEntry> selectedFiles = decodeSelectedFiles(tempResult);
                const qint64 totalBytes = decodeSelectedFilesTotalBytes(tempResult, selectedFiles);

                if (commitSimpleOrImageEdit(row, col, tempResult)) {
                    if (selectedFiles.isEmpty()) {
                        clearPendingFileUploadState();
                        row.fileCorrelationIds.remove(col.dbName);
                    } else {
                        m_pendingSelectedFiles = selectedFiles;
                        m_pendingSelectedFilesBytes = totalBytes;
                        m_pendingFileTable = row.table;
                        m_pendingFileCorrelationId = QUuid::createUuid().toString(QUuid::WithoutBraces);
                        row.fileCorrelationIds.insert(col.dbName, m_pendingFileCorrelationId);
                    }
                    step++;
                }
                break;
            }

            if (commitSimpleOrImageEdit(row, col, tempResult)) {
                step++;
            }
            break;
        }
    }

    if (m_rowAddConnector) {
        if (!m_pendingFileCorrelationId.isEmpty()) {
            const bool staged = m_rowAddConnector->stageTechProcessFilesPending(
                m_pendingFileCorrelationId,
                m_pendingFileTable,
                m_pendingSelectedFiles,
                m_pendingSelectedFilesBytes);
            if (!staged) {
                clearPendingFileUploadState();
                QMessageBox::warning(
                    m_tableView,
                    QStringLiteral("Ошибка"),
                    QStringLiteral("Не удалось подготовить отправку файлов версии."));
                return;
            }
        }
        m_rowAddConnector->sendNewRow(row);
    }
    clearPendingFileUploadState();
}

void TableInteractNewRowCreationWizardController::clearPendingFileUploadState()
{
    m_pendingFileCorrelationId.clear();
    m_pendingFileTable.clear();
    m_pendingSelectedFiles.clear();
    m_pendingSelectedFilesBytes = 0;
}

void TableInteractNewRowCreationWizardController::createBlueprintDetailsRow()
{
    if (!m_blueprintDetailsAddConnector) {
        return;
    }

    EditResult detailIdResult;
    detailIdResult.itsNullable = false;
    detailIdResult.itsNull = false;
    detailIdResult.setScalarPayload(QVariant::fromValue<qint64>(0));

    EditResult blueprintResult;
    blueprintResult.itsNullable = false;
    blueprintResult.itsNull = false;

    int step = 0;
    while (step >= 0 && step < 2) {
        if (step == 0) {
            detailIdResult = NumAddDialog::edit(
                m_tableView,
                NumAddDialog::NumberMode::Integer,
                QStringLiteral("Глобальный ID детали"),
                detailIdResult,
                false,
                false
            );
            if (detailIdResult.nav == EditNav::Cancel) {
                return;
            }
            if (detailIdResult.nav == EditNav::Next) {
                const auto value = detailIdResult.effectiveValue();
                if (!value || !value->isValid()) {
                    continue;
                }
                bool ok = false;
                const qint64 detailGlobalId = value->toLongLong(&ok);
                if (!ok || detailGlobalId <= 0) {
                    continue;
                }
                step = 1;
            }
            continue;
        }

        blueprintResult = BlueprintAddDialog::edit(
            m_tableView,
            QStringLiteral("Данные чертежа"),
            blueprintResult,
            true,
            true
        );

        if (blueprintResult.nav == EditNav::Cancel) {
            return;
        }
        if (blueprintResult.nav == EditNav::Prev) {
            step = 0;
            continue;
        }
        if (blueprintResult.nav == EditNav::Next) {
            const auto idValue = detailIdResult.effectiveValue();
            if (!idValue || !idValue->isValid()) {
                step = 0;
                continue;
            }

            bool ok = false;
            const qint64 detailGlobalId = idValue->toLongLong(&ok);
            if (!ok || detailGlobalId <= 0) {
                step = 0;
                continue;
            }

            QVariantMap draft;
            if (blueprintResult.payload
                && blueprintResult.payload->kind == EditPayload::Kind::BlueprintDraft) {
                draft = blueprintResult.payload->meta;
            } else if (blueprintResult.value
                       && blueprintResult.value->isValid()
                       && blueprintResult.value->canConvert<QVariantMap>()) {
                draft = blueprintResult.value->toMap();
            }

            if (draft.isEmpty()) {
                continue;
            }

            const QString filePath = draft.value(QStringLiteral("filePath")).toString().trimmed();
            if (filePath.isEmpty()) {
                continue;
            }

            m_blueprintDetailsAddConnector->send(detailGlobalId, draft, filePath);
            return;
        }
    }
}
