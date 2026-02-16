#include "TableInteract/TableInteractNewRowCreationWizardController.h"

#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "Lan/RowFillerConnector.h"
#include "Table/MainTable.h"
#include "Table/TableDataModel.h"

#include <QDateTime>
#include <QImage>

namespace {

bool isImageColumn(const TableColumnType type)
{
    return type == TableColumnType::Image || type == TableColumnType::ImageWithLink;
}

bool isBinaryLikeColumn(const TableColumnType type)
{
    return isImageColumn(type) || type == TableColumnType::Blueprint || type == TableColumnType::TechProcess;
}

bool isEditableColumn(const ColumnDescriptor &c)
{
    if (c.dbName == QStringLiteral("id")
        || c.dbName == QStringLiteral("global_id")
        || c.dbName == QStringLiteral("child_type_id")
        || c.dbName == QStringLiteral("is_deleted")
        || c.dbName == QStringLiteral("deleted_at")) {
        return false;
    }
    return c.type != TableColumnType::ButtonDelegate && c.type != TableColumnType::CustomDelegate;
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
    case TableColumnType::ImageWithLink:  return QByteArray();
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
    if (col.type == TableColumnType::ImageWithLink) {
        row.NameOpt.remove(col.dbName);
        row.LinkOpt.remove(col.dbName);
    }
}

EditResult buildInitial(const NewRowDraft &row, const ColumnDescriptor &col)
{
    EditResult initial;
    const QVariant initialValue = row.fields.value(col.dbName);
    if (initialValue.isValid()) {
        initial.setScalarPayload(initialValue);
    }
    initial.Name = row.NameOpt.value(col.dbName);
    initial.Link = row.LinkOpt.value(col.dbName);
    if (col.type == TableColumnType::ImageWithLink && initial.value && initial.value->isValid()) {
        EditPayload imagePayload;
        imagePayload.kind = EditPayload::Kind::ImageWithMeta;
        imagePayload.primaryValue = *initial.value;
        imagePayload.secondaryValue = row.additionalFields.value(col.dbName);
        if (!initial.Name.isEmpty()) {
            imagePayload.meta.insert(QStringLiteral("name"), initial.Name);
        }
        if (!initial.Link.isEmpty()) {
            imagePayload.meta.insert(QStringLiteral("link"), initial.Link);
        }
        initial.payload = imagePayload;
    } else if (col.type == TableColumnType::Blueprint && initial.value && initial.value->isValid() && initial.value->canConvert<QVariantMap>()) {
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

    if (col.type == TableColumnType::ImageWithLink) {
        row.NameOpt[col.dbName] = tempResult.effectiveName();
        row.LinkOpt[col.dbName] = tempResult.effectiveLink();
    }

    return true;
}

} // namespace

TableInteractNewRowCreationWizardController::TableInteractNewRowCreationWizardController(
    MainTable *tableView,
    TableDataModel *tableModel,
    RowFillerConnector *rowFillerConnector,
    std::shared_mutex *currentTableMutex,
    std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
    QObject *parent
)
    : QObject(parent)
    , m_tableView(tableView)
    , m_tableModel(tableModel)
    , m_rowFillerConnector(rowFillerConnector)
    , m_currentTableMutex(currentTableMutex)
    , m_currentTableData(currentTableData)
{
}

void TableInteractNewRowCreationWizardController::handleRowAddRequested()
{
    if (!m_tableModel) {
        return;
    }

    createNewRowforCurrentTable();
}

void TableInteractNewRowCreationWizardController::createNewRowforCurrentTable()
{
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

    NewRowDraft row;
    row.table = tableName;

    for (const ColumnDescriptor &c : columns) {
        if (c.dbName == QStringLiteral("global_id")) {
            row.fields.insert(c.dbName, QVariant()); // для INSERT отправляем NULL
            row.Types.insert(c.dbName, c.type);
            continue;
        }
        row.fields.insert(c.dbName, buildDefaultFieldValue(c));
        row.Types.insert(c.dbName, c.type);
    }

    // Собираем только те колонки, которые реально редактируются.
    // Это делает Prev/Next предсказуемыми и корректно вычисляет "последний шаг" (isLast).
    QVector<int> editableColumnIdx;
    editableColumnIdx.reserve(columns.size());
    for (int i = 0; i < columns.size(); ++i) {
        if (isEditableColumn(columns[i])) {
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
            col.dbName,
            col.title,
            initial,
            canGoBack,
            isLast
        );

        switch (tempResult.nav) {
        case EditNav::Cancel:
            return; // отменить создание строки целиком

        case EditNav::Prev:
            step--;
            break;

        case EditNav::Next:
            if (commitSimpleOrImageEdit(row, col, tempResult)) {
                step++;
            }
            break;
        }
    }

    if (m_rowFillerConnector) {
        m_rowFillerConnector->sendNewRow(row);
    }
}
