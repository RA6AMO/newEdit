#include "TableInteract/TableInteractPaginationFilteringAndDataRequestController.h"

#include "Lan/FilterSerialization.h"
#include "Lan/ImageRecipientConnector.h"
#include "Lan/TableDataConnector.h"
#include "Table/MainTable.h"
#include "Table/TableCellImage.h"
#include "Table/TableDataModel.h"
#include "TableInteract/TableInteractTableStructureAndViewConfigurationController.h"

#include <algorithm>
#include <utility>
#include <QMessageBox>

TableInteractPaginationFilteringAndDataRequestController::TableInteractPaginationFilteringAndDataRequestController(
    MainTable *tableView,
    TableDataModel *tableModel,
    TableDataConnector *tableDataConnector,
    ImageRecipientConnector *imageRecipientConnector,
    FilterDialog *filterDialog,
    std::shared_mutex *currentTableMutex,
    std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
    int *currentNodeId,
    bool *forceNextDataRequest,
    TableInteractTableStructureAndViewConfigurationController *structureController,
    QObject *parent
)
    : QObject(parent)
    , m_tableView(tableView)
    , m_tableModel(tableModel)
    , m_tableDataConnector(tableDataConnector)
    , m_imageRecipientConnector(imageRecipientConnector)
    , m_filterDialog(filterDialog)
    , m_currentTableMutex(currentTableMutex)
    , m_currentTableData(currentTableData)
    , m_currentNodeId(currentNodeId)
    , m_forceNextDataRequest(forceNextDataRequest)
    , m_structureController(structureController)
{
}

void TableInteractPaginationFilteringAndDataRequestController::resetFiltersForNewTable()
{
    m_lastFilters.clear();
    if (m_forceNextDataRequest) {
        *m_forceNextDataRequest = true;
    }
    ++m_dataRequestSeq;
    if (m_tableDataConnector) {
        m_tableDataConnector->invalidatePendingRequests();
    }
    m_offset = 0;
    m_limit = 0;
    m_lastReqNodeId = -1;
    m_lastReqOffset = -1;
    m_lastReqLimit = -1;
    m_lastReqFiltersKey.clear();
    m_lastReqSortBy.clear();
    m_lastReqSortDir.clear();
    m_hasOneShotEqFilters = false;
    m_oneShotEqFilters.clear();
    m_oneShotRequestSeq = 0;
    m_sortBy = QStringLiteral("id");
    m_sortDir = QStringLiteral("asc");
}

void TableInteractPaginationFilteringAndDataRequestController::applyOneShotFilterByGlobalId(qint64 id)
{
    if (id <= 0) {
        qWarning() << "applyOneShotFilterByGlobalId: invalid id" << id;
        return;
    }

    DrillDownFilterEquals globalIdFilter;
    globalIdFilter.dbName = QStringLiteral("global_id");
    globalIdFilter.type = TableColumnType::Integer;
    globalIdFilter.value = id;
    applyOneShotEqualsFilters({globalIdFilter});
}

void TableInteractPaginationFilteringAndDataRequestController::applyOneShotEqualsFilters(
    const QVector<DrillDownFilterEquals> &filters
)
{
    QVector<FilterDialog::FilterSpec> preparedFilters;
    preparedFilters.reserve(filters.size());
    for (const DrillDownFilterEquals &f : filters) {
        if (f.dbName.trimmed().isEmpty() || !f.value.isValid() || f.value.isNull()) {
            continue;
        }

        FilterDialog::FilterSpec spec;
        spec.dbName = f.dbName;
        spec.type = f.type;
        spec.op = FilterDialog::FilterOp::Equals;
        spec.nullMode = FilterDialog::NullMode::Any;
        spec.v1 = f.value;
        preparedFilters.push_back(spec);
    }
    if (preparedFilters.isEmpty()) {
        return;
    }

    m_hasOneShotEqFilters = true;
    m_oneShotEqFilters = std::move(preparedFilters);
    m_oneShotRequestSeq = 0;
    if (m_forceNextDataRequest) {
        *m_forceNextDataRequest = true;
    }
    emit requestResetToFirstPage();
}

void TableInteractPaginationFilteringAndDataRequestController::showFiltersDlg()
{
    if (!m_tableModel || !m_filterDialog || !m_currentTableMutex || !m_currentTableData) {
        return;
    }
    if (m_currentNodeId) {
        m_filterDialog->setCurrentNodeId(*m_currentNodeId);
    } else {
        m_filterDialog->setCurrentNodeId(-1);
    }

    // Убеждаемся, что колонки установлены
    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        columns = m_currentTableData->second; // копия под lock, без висячих ссылок
    }

    m_filterDialog->setColumns(columns);
    if (m_filterDialog->parentWidget()) {
        m_filterDialog->setWindowModality(Qt::WindowModal);
    }
    m_filterDialog->exec();
}

void TableInteractPaginationFilteringAndDataRequestController::handleHeaderSortClicked(int logicalIndex)
{
    if (logicalIndex < 0 || !m_currentTableMutex || !m_currentTableData) {
        return;
    }

    ColumnDescriptor column;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        const QVector<ColumnDescriptor> &columns = m_currentTableData->second;
        if (logicalIndex >= columns.size()) {
            return;
        }
        column = columns[logicalIndex];
    }

    const bool isSortable = (column.type == TableColumnType::Integer || column.type == TableColumnType::Double);
    if (!isSortable || column.dbName.isEmpty()) {
        return;
    }

    if (m_sortBy == column.dbName) {
        m_sortDir = (m_sortDir == QStringLiteral("asc")) ? QStringLiteral("desc") : QStringLiteral("asc");
    } else {
        m_sortBy = column.dbName;
        m_sortDir = QStringLiteral("asc");
    }

    if (m_forceNextDataRequest) {
        *m_forceNextDataRequest = true;
    }
    emit requestResetToFirstPage();
}

void TableInteractPaginationFilteringAndDataRequestController::onRangeChanged(
    int offset,
    int limit,
    int page,
    int rowsPerPage
)
{
    Q_UNUSED(page);
    Q_UNUSED(limit);

    m_offset = qMax(0, offset);
    // Вариант B: limit берём из rowsPerPage (последняя страница может иметь меньше строк,
    // но сервер спокойно вернёт меньше; главное — не провоцировать второй запрос при смене total).
    m_limit = qMax(1, rowsPerPage);

    if (!m_tableDataConnector || !m_currentNodeId) {
        return;
    }
    if (*m_currentNodeId < 0) {
        qWarning() << "onRangeChanged: current nodeId is not set";
        return;
    }
    if (!m_currentTableMutex || !m_currentTableData) {
        return;
    }
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        if (m_currentTableData->second.isEmpty()) {
            // Структура таблицы ещё не загружена (или уже сброшена при переключении).
            return;
        }
    }
    const int currentNodeId = *m_currentNodeId;
    if (currentNodeId < 0) {
        return;
    }

    QVector<FilterDialog::FilterSpec> effectiveFilters = m_lastFilters;
    if (m_hasOneShotEqFilters) {
        for (const FilterDialog::FilterSpec &oneShotFilter : m_oneShotEqFilters) {
            effectiveFilters.erase(
                std::remove_if(
                    effectiveFilters.begin(),
                    effectiveFilters.end(),
                    [&oneShotFilter](const FilterDialog::FilterSpec &existingFilter) {
                        return existingFilter.dbName == oneShotFilter.dbName;
                    }
                ),
                effectiveFilters.end()
            );
            effectiveFilters.push_back(oneShotFilter);
        }
    }

    bool hasIsDeletedAnyMarker = false;
    for (const auto &filterSpec : effectiveFilters) {
        if (filterSpec.dbName == QStringLiteral("is_deleted") && filterSpec.isExplicitAny) {
            hasIsDeletedAnyMarker = true;
            break;
        }
    }
    if (hasIsDeletedAnyMarker) {
        effectiveFilters.erase(
            std::remove_if(
                effectiveFilters.begin(),
                effectiveFilters.end(),
                [](const FilterDialog::FilterSpec &filterSpec) {
                    return filterSpec.dbName == QStringLiteral("is_deleted") && filterSpec.isExplicitAny;
                }
            ),
            effectiveFilters.end()
        );
    }
    bool hasIsDeletedColumn = false;
    if (m_currentTableMutex && m_currentTableData) {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        for (const ColumnDescriptor &col : m_currentTableData->second) {
            if (col.dbName == QStringLiteral("is_deleted")) {
                hasIsDeletedColumn = true;
                break;
            }
        }
    }
    if (hasIsDeletedColumn) {
        bool hasIsDeletedFilter = false;
        for (const auto &filterSpec : effectiveFilters) {
            if (filterSpec.dbName == QStringLiteral("is_deleted")) {
                hasIsDeletedFilter = true;
                break;
            }
        }
        if (!hasIsDeletedFilter && !hasIsDeletedAnyMarker) {
            FilterDialog::FilterSpec s;
            s.dbName = QStringLiteral("is_deleted");
            s.type = TableColumnType::Boolean;
            s.op = FilterDialog::FilterOp::Equals;
            s.nullMode = FilterDialog::NullMode::Any;
            s.v1 = false;
            effectiveFilters.push_back(s);
        }
    }

    const QString filtersKey = serializeFiltersToCompactJson(effectiveFilters);

    const bool shouldForce = (m_forceNextDataRequest && *m_forceNextDataRequest);

    // Дедуп: если PageTable эмитит rangeChanged повторно из-за setTotalCount() — не шлём второй запрос.
    if (!shouldForce &&
        m_lastReqNodeId == currentNodeId &&
        m_lastReqOffset == m_offset &&
        m_lastReqLimit == m_limit &&
        m_lastReqFiltersKey == filtersKey &&
        m_lastReqSortBy == m_sortBy &&
        m_lastReqSortDir == m_sortDir) {
        return;
    }
    m_lastReqNodeId = currentNodeId;
    m_lastReqOffset = m_offset;
    m_lastReqLimit = m_limit;
    m_lastReqFiltersKey = filtersKey;
    m_lastReqSortBy = m_sortBy;
    m_lastReqSortDir = m_sortDir;
    if (m_forceNextDataRequest) {
        *m_forceNextDataRequest = false;
    }

    const auto seq = ++m_dataRequestSeq;
    if (m_hasOneShotEqFilters) {
        m_oneShotRequestSeq = seq;
    }
    m_tableDataConnector->requestDataAboutData(currentNodeId,
                                               effectiveFilters,
                                               m_offset,
                                               m_limit,
                                               m_sortBy,
                                               m_sortDir,
                                               seq);
}

void TableInteractPaginationFilteringAndDataRequestController::handleDataRequest(QVector<FilterDialog::FilterSpec> filters)
{
    // Вариант B: этот слот больше не отправляет запрос напрямую.
    // Он только сохраняет фильтры и просит пагинацию пересчитать диапазон (обычно сброс на page=1),
    // после чего onRangeChanged() сделает реальный запрос.
    m_lastFilters = std::move(filters);
    if (m_forceNextDataRequest) {
        *m_forceNextDataRequest = true;
    }
    emit requestResetToFirstPage();
}

void TableInteractPaginationFilteringAndDataRequestController::handleTableDataReceived(
    int nodeId,
    const QVector<QVector<QVariant>> &rows,
    qint64 total,
    int offset,
    int limit,
    quint64 requestSeq
)
{
    if (requestSeq != m_dataRequestSeq) {
        // Устаревший ответ - игнорируем
        return;
    }
    if (!m_currentNodeId || nodeId != *m_currentNodeId) {
        // Ответ для другой таблицы.
        return;
    }
    if (!m_currentTableMutex || !m_currentTableData) {
        return;
    }
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        if (m_currentTableData->second.isEmpty()) {
            return;
        }
    }

    emit totalCountChanged(total);

    if (m_hasOneShotEqFilters && m_oneShotRequestSeq == requestSeq) {
        // Сбрасываем one-shot после totalCountChanged:
        // PageTable может синхронно эмитнуть rangeChanged на тот же диапазон,
        // и дедуп корректно отфильтрует дубль, пока one-shot ещё активен.
        m_hasOneShotEqFilters = false;
        m_oneShotEqFilters.clear();
        m_oneShotRequestSeq = 0;
    }
    if (requestSeq != m_dataRequestSeq) {
        // Пока обрабатывался totalCountChanged, синхронно ушёл новый запрос строк.
        return;
    }

    Q_UNUSED(offset);
    Q_UNUSED(limit);

    if (!m_tableModel) {
        return;
    }

    // Заполняем ТОЛЬКО строки (колонки не пересоздаём).
    m_tableModel->setRowsPage(rows);

    if (m_structureController) {
        m_structureController->recalculateRowHeights();
    }

    // Если в текущей таблице есть Image колонки и значение в строке не null,
    // отправляем на сервер ids этих строк + nodeId + small=true.
    if (!m_imageRecipientConnector || nodeId <= 0 || !m_currentTableMutex || !m_currentTableData) {
        return;
    }

    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        columns = m_currentTableData->second;
    }

    int idColIdx = -1;
    QVector<int> imageColIdx;
    imageColIdx.reserve(columns.size());

    for (int i = 0; i < columns.size(); ++i) {
        const auto &c = columns[i];
        if (idColIdx < 0 && c.dbName == QStringLiteral("id")) {
            idColIdx = i;
        }
        if (c.type == TableColumnType::Image) {
            imageColIdx.push_back(i);
        }
    }

    if (idColIdx < 0 || imageColIdx.isEmpty()) {
        return;
    }

    for (const auto &row : rows) {
        if (idColIdx >= row.size()) continue;

        const QVariant &idV = row[idColIdx];
        if (!idV.isValid() || idV.isNull()) continue;

        bool ok = false;
        const quint64 id = idV.toULongLong(&ok);
        if (!ok || id == 0) continue;

        for (const int ci : imageColIdx) {
            if (ci >= row.size()) continue;
            const ColumnDescriptor &colDesc = columns[ci];
            if (colDesc.dbName.isEmpty()) continue;

            const QVariant &v = row[ci];
            if (!v.isValid() || v.isNull()) continue;

            // Если уже лежит готовое изображение (TableCellImage), повторно не запрашиваем.
            if (v.canConvert<TableCellImage>()) {
                const TableCellImage cell = qvariant_cast<TableCellImage>(v);
                if (!cell.image.isNull()) {
                    continue;
                }
            }

            m_imageRecipientConnector->requestImage(nodeId,
                                                    id,
                                                    colDesc.dbName,
                                                    ImageRequestReason::ForDrawingInTable,
                                                    /*small=*/true);
        }
    }
}

void TableInteractPaginationFilteringAndDataRequestController::handleTableDataError(const QString &message)
{
    m_hasOneShotEqFilters = false;
    m_oneShotEqFilters.clear();
    m_oneShotRequestSeq = 0;

    qWarning() << "tableDataError:" << message;

    if (!m_tableView) {
        return;
    }

    QMessageBox::critical(
        m_tableView,
        QStringLiteral("Ошибка"),
        QStringLiteral("Повторите позже, ошибка сервера 999."),
        QMessageBox::Ok
    );
}
