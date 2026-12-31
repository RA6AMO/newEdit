#include "TableInteract/TableInteractTableStructureAndViewConfigurationController.h"

#include "DelegatsTable.h"
#include "Lan/TableDataConnector.h"
#include "Table/BlueprintCellDelegate.h"
#include "Table/CompatibilityCountCellDelegate.h"
#include "Table/ImageCellDelegate.h"
#include "Table/MainTable.h"
#include "Table/TableCellImage.h"
#include "Table/TableDataModel.h"
#include "Table/TechProcessCellDelegate.h"
#include "Table/TechProcessFileCellDelegate.h"
#include "Table/VersionCellDelegate.h"
#include "TableInteract/TableInteractCellEditingAndContextMenuWorkflowController.h"
#include "Domain/CutterTypeRegistry.h"

#include <QFontMetrics>
#include <QHeaderView>
#include <QMessageBox>
#include <mutex>

#include <mutex>
#include <shared_mutex>

namespace {

constexpr int kToolInsertCompatibilityNodeId = 18;

QString normalizeTableName(QString tableName)
{
    tableName = tableName.trimmed().toLower();
    if (tableName.contains(QStringLiteral("."))) {
        tableName = tableName.section(QStringLiteral("."), -1);
    }
    return tableName;
}

bool isCompatibilityCountColumn(const QString &dbName)
{
    return dbName == QStringLiteral("compatible_insert_total_count")
        || dbName == QStringLiteral("compatible_tool_total_count");
}

QString compatibilityFilterDbName(const QString &dbName)
{
    if (dbName == QStringLiteral("compatible_insert_total_count")) {
        return QStringLiteral("tool_global_id");
    }
    if (dbName == QStringLiteral("compatible_tool_total_count")) {
        return QStringLiteral("insert_global_id");
    }
    return QString();
}

int findColumnIndexByDbName(const QVector<ColumnDescriptor> &columns, const QString &dbName)
{
    for (int i = 0; i < columns.size(); ++i) {
        if (columns[i].dbName == dbName) {
            return i;
        }
    }
    return -1;
}

qint64 readIntegerCellValue(TableDataModel *tableModel, const QModelIndex &index, bool *okOut = nullptr)
{
    if (okOut) {
        *okOut = false;
    }
    if (!tableModel || !index.isValid()) {
        return 0;
    }

    bool ok = false;
    qint64 value = tableModel->data(index, Qt::EditRole).toLongLong(&ok);
    if (!ok) {
        value = tableModel->data(index, Qt::DisplayRole).toLongLong(&ok);
    }
    if (okOut) {
        *okOut = ok;
    }
    return value;
}

} // namespace

TableInteractTableStructureAndViewConfigurationController::TableInteractTableStructureAndViewConfigurationController(
    MainTable *tableView,
    TableDataModel *tableModel,
    TableDataConnector *tableDataConnector,
    std::shared_mutex *currentTableMutex,
    std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
    int *currentNodeId,
    quint64 *requestSeq,
    QObject *parent
)
    : QObject(parent)
    , m_tableView(tableView)
    , m_tableModel(tableModel)
    , m_tableDataConnector(tableDataConnector)
    , m_currentTableMutex(currentTableMutex)
    , m_currentTableData(currentTableData)
    , m_currentNodeId(currentNodeId)
    , m_requestSeq(requestSeq)
{
}

void TableInteractTableStructureAndViewConfigurationController::setCellEditingController(
    TableInteractCellEditingAndContextMenuWorkflowController *ctrl)
{
    m_cellEditingController = ctrl;
}

void TableInteractTableStructureAndViewConfigurationController::handleTableColumnsReceived(
    int nodeId,
    const QString &table,
    const QVector<ColumnDescriptor> &columns,
    quint64 requestSeq
)
{
    if (!m_requestSeq || requestSeq != *m_requestSeq) {
        // Устаревший ответ - игнорируем
        return;
    }

    if (!m_tableModel || !m_currentTableMutex || !m_currentTableData) {
        return;
    }

    // по требованиям: полностью пересоздаём структуру таблицы, работа только со столбцами
    m_tableModel->clear();

    std::unique_lock<std::shared_mutex> lock(*m_currentTableMutex);
    *m_currentTableData = std::make_pair(table, columns);

    if (!m_tableModel->insertColumns(0, columns)) {
        handleTableColumnsError(QStringLiteral("model: failed to create columns"));
    }
    lock.unlock();

    m_tableModel->setDisplayContext(nodeId, table);

    if (m_tableView) {
        QVector<QString> columnsToHide = {
            QStringLiteral("id"),
            QStringLiteral("child_type_id")
        };

        const QString normalizedTableName = table.trimmed().toLower().contains(QStringLiteral("."))
            ? table.trimmed().toLower().section(QStringLiteral("."), -1)
            : table.trimmed().toLower();

        if (normalizedTableName == QStringLiteral("blueprint_details")) {
            columnsToHide += {
                QStringLiteral("detail_id"),
                QStringLiteral("bucket"),
                QStringLiteral("object_key"),
                QStringLiteral("filename_original"),
                QStringLiteral("mime_type"),
                QStringLiteral("size_bytes")
            };
        }
        if (normalizedTableName == QStringLiteral("tech_process_catalog")) {
            columnsToHide += {
                QStringLiteral("detail_id")
            };
        }
        if (normalizedTableName == QStringLiteral("object_interface_binding")) {
            columnsToHide += {
                QStringLiteral("interface_id")
            };
        }
        for (int i = 0; i < columns.size(); ++i) {
            const bool shouldHide = columnsToHide.contains(columns[i].dbName)
                || shouldHideTypeFieldForNode(nodeId, columns[i].dbName);
            m_tableView->setColumnHidden(i, shouldHide);
        }
    }

    applyInitialColumnSizing();

    // Передаём порядок колонок для сборки строк из JSON rows.
    if (m_tableDataConnector && m_currentNodeId) {
        m_tableDataConnector->setExpectedColumns(*m_currentNodeId, columns);
    }

    tableDataInitializer();
}

void TableInteractTableStructureAndViewConfigurationController::handleTableColumnsError(const QString &message)
{
    qWarning() << "tableColumnsError:" << message;

    if (!m_tableView) {
        return;
    }

    QMessageBox::critical(
        m_tableView,
        QStringLiteral("Ошибка"),
        QStringLiteral("Повторите позже, ошибка сервера 666."),
        QMessageBox::Ok
    );
}

void TableInteractTableStructureAndViewConfigurationController::handleHeaderAddRequested(
    int logicalIndex,
    bool addToRight,
    TableColumnType columnType,
    const QString &columnName
)
{
    if (!m_tableModel) {
        return;
    }
    if (!m_tableModel->onHeaderAddRequested(logicalIndex, addToRight, columnType, columnName)) {
        qWarning() << "Не удалось добавить столбец" << logicalIndex
                   << "addToRight:" << addToRight
                   << "type:" << static_cast<int>(columnType)
                   << "name:" << columnName;
    }
}

void TableInteractTableStructureAndViewConfigurationController::handleHeaderDeleteRequested(int logicalIndex)
{
    if (!m_tableModel) {
        return;
    }
    if (!m_tableModel->onHeaderDeleteRequested(logicalIndex)) {
        qWarning() << "Не удалось удалить столбец" << logicalIndex;
    }
}

void TableInteractTableStructureAndViewConfigurationController::handleHeaderRenameRequested(
    int logicalIndex,
    const QString &newName
)
{
    if (!m_tableModel) {
        return;
    }
    if (!m_tableModel->onHeaderRenameRequested(logicalIndex, newName)) {
        qWarning() << "Не удалось переименовать столбец" << logicalIndex << "->" << newName;
    }
}

void TableInteractTableStructureAndViewConfigurationController::tableDataInitializer()
{
    if (!m_tableView || !m_tableModel || !m_currentTableMutex || !m_currentTableData) {
        return;
    }

    // Берём копию данных под shared_lock
    std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
    const QString tableName = m_currentTableData->first;
    const QVector<ColumnDescriptor> &columns = m_currentTableData->second;
    lock.unlock();

    // Важно: делегаты живут на уровне view/колонок и не сбрасываются reset-ом модели.
    // Перед назначением новых делегатов очищаем привязки для всех прежних колонок,
    // включая скрытые и отсутствующие в новой таблице, и удаляем старые делегаты.
    const int currentColumns = m_tableModel->columnCount();
    const int columnsToReset = qMax(m_delegateColumnCount, currentColumns);
    for (int col = 0; col < columnsToReset; ++col) {
        m_tableView->setItemDelegateForColumn(col, nullptr);
    }
    for (QAbstractItemDelegate *delegate : m_columnDelegates) {
        delete delegate;
    }
    m_columnDelegates.clear();
    m_delegateColumnCount = currentColumns;

    const auto setColumnDelegate = [this](int col, QAbstractItemDelegate *delegate) {
        m_tableView->setItemDelegateForColumn(col, delegate);
        m_columnDelegates.push_back(delegate);
    };

    // Проходим по всем колонкам и назначаем делегаты для ButtonDelegate
    for (int col = 0; col < columns.size() && col < m_tableModel->columnCount(); ++col) {
        const ColumnDescriptor &descriptor = columns[col];

        if (descriptor.type == TableColumnType::ButtonDelegate) {
            // Создаём делегат для этой колонки
            ButtonDelegate *delegate = new ButtonDelegate(m_tableView);

            // Подключаем сигнал clicked к обработчику
            connect(delegate, &ButtonDelegate::clicked, this, [this, tableName, descriptor](const QModelIndex &index) {
                handleButtonDelegateClick(tableName, descriptor.dbName, index);
            });

            // Назначаем делегат для колонки
            setColumnDelegate(col, delegate);
        } else if (descriptor.type == TableColumnType::Blueprint) {
            BlueprintCellDelegate *delegate = new BlueprintCellDelegate(m_tableView);
            connect(delegate, &BlueprintCellDelegate::iconClicked, this, [this, tableName, descriptor](const QModelIndex &index) {
                handleBlueprintIconClick(tableName, descriptor.dbName, index);
            });
            connect(delegate, &BlueprintCellDelegate::textClicked, this, [this, tableName, descriptor](const QModelIndex &index) {
                handleBlueprintTextClick(tableName, descriptor.dbName, index);
            });
            setColumnDelegate(col, delegate);
        } else if (descriptor.type == TableColumnType::TechProcess) {
            TechProcessCellDelegate *delegate = new TechProcessCellDelegate(m_tableView);
            connect(delegate, &TechProcessCellDelegate::iconClicked, this, [this, tableName, descriptor](const QModelIndex &index) {
                handleTechProcessClick(tableName, descriptor.dbName, index);
            });
            connect(delegate, &TechProcessCellDelegate::textClicked, this, [this, tableName, descriptor](const QModelIndex &index) {
                handleTechProcessClick(tableName, descriptor.dbName, index);
            });
            setColumnDelegate(col, delegate);
        } else if (descriptor.type == TableColumnType::Version) {
            VersionCellDelegate *delegate = new VersionCellDelegate(m_tableView);
            connect(delegate, &VersionCellDelegate::iconClicked, this, [this, tableName, descriptor](const QModelIndex &index) {
                handleVersionClick(tableName, descriptor.dbName, index);
            });
            connect(delegate, &VersionCellDelegate::textClicked, this, [this, tableName, descriptor](const QModelIndex &index) {
                handleVersionClick(tableName, descriptor.dbName, index);
            });
            setColumnDelegate(col, delegate);
        } else if (descriptor.type == TableColumnType::CustomDelegate
                   && isCompatibilityCountColumn(descriptor.dbName)) {
            const auto mode = (descriptor.dbName == QStringLiteral("compatible_insert_total_count"))
                ? CompatibilityCountCellDelegate::Mode::Insert
                : CompatibilityCountCellDelegate::Mode::Tool;
            CompatibilityCountCellDelegate *delegate = new CompatibilityCountCellDelegate(mode, m_tableView);
            connect(delegate, &CompatibilityCountCellDelegate::clicked, this, [this, tableName, descriptor](const QModelIndex &index) {
                handleCompatibilityCountClick(tableName, descriptor.dbName, index);
            });
            setColumnDelegate(col, delegate);
        } else if (descriptor.type == TableColumnType::Image) {
            // Делегат для изображения: рисует превью.
            ImageCellDelegate *delegate = new ImageCellDelegate(m_tableView);
            setColumnDelegate(col, delegate);
        } else if (descriptor.type == TableColumnType::File) {
            TechProcessFileCellDelegate *delegate = new TechProcessFileCellDelegate(m_tableView);
            if (m_cellEditingController) {
                connect(delegate, &TechProcessFileCellDelegate::iconClicked,
                        m_cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleTechProcessFileIconClicked);
                connect(delegate, &TechProcessFileCellDelegate::textClicked,
                        m_cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleTechProcessFileTextClicked);
            }
            setColumnDelegate(col, delegate);
        }
    }

    m_tableView->viewport()->update();

    // Вариант B: TableInteract сам данные не запрашивает.
    // Просим пагинацию сброситься на 1 страницу и эмитнуть rangeChanged,
    // а реальный запрос уйдёт из onRangeChanged().
    emit requestResetToFirstPage();
}

void TableInteractTableStructureAndViewConfigurationController::applyInitialColumnSizing()
{
    if (!m_tableView || !m_tableModel) {
        return;
    }

    QHeaderView *header = m_tableView->horizontalHeader();
    if (!header) {
        return;
    }

    header->setSectionResizeMode(QHeaderView::Interactive);

    const int padding = 24;
    const int minSize = header->minimumSectionSize();
    const int columnCount = m_tableModel->columnCount();
    for (int col = 0; col < columnCount; ++col) {
        const QString title = m_tableModel->headerData(col, Qt::Horizontal, Qt::DisplayRole).toString();
#if QT_VERSION >= QT_VERSION_CHECK(5, 11, 0)
        const int textWidth = header->fontMetrics().horizontalAdvance(title);
#else
        const int textWidth = header->fontMetrics().width(title);
#endif
        const int width = qMax(minSize, textWidth + padding);
        header->resizeSection(col, width);
    }
}

void TableInteractTableStructureAndViewConfigurationController::applyRowMinHeight()
{
    if (!m_tableView) {
        return;
    }

    QHeaderView *header = m_tableView->verticalHeader();
    if (!header) {
        return;
    }

    header->setMinimumSectionSize(24);
    header->setSectionResizeMode(QHeaderView::Interactive);
}

void TableInteractTableStructureAndViewConfigurationController::recalculateRowHeights()
{
    if (!m_tableView || !m_tableModel) {
        return;
    }

    QHeaderView *header = m_tableView->verticalHeader();
    if (!header) {
        return;
    }

    const int minSize = header->minimumSectionSize();
    const QFontMetrics fm = m_tableView->fontMetrics();
    const int columnCount = m_tableModel->columnCount();
    const int rowCount = m_tableModel->rowCount();
    for (int row = 0; row < rowCount; ++row) {
        int maxHeight = minSize;
        for (int col = 0; col < columnCount; ++col) {
            const QModelIndex index = m_tableModel->index(row, col);
            const QVariant value = m_tableModel->data(index, Qt::DisplayRole);
            if (!value.isValid() || value.isNull()) {
                continue;
            }
            if (value.canConvert<TableCellImage>()) {
                continue;
            }
            const QString text = value.toString();
            if (text.isEmpty()) {
                continue;
            }

            const int columnWidth = qMax(1, m_tableView->columnWidth(col) - 8);
            const QRect textRect = fm.boundingRect(QRect(0, 0, columnWidth, 10000),
                                                   Qt::TextWordWrap, text);
            maxHeight = qMax(maxHeight, textRect.height() + 8);
        }

        m_tableView->setRowHeight(row, maxHeight);
    }
}

void TableInteractTableStructureAndViewConfigurationController::handleButtonDelegateClick(
    const QString &tableName,
    const QString &dbName,
    const QModelIndex &index
)
{
    // Точка расширения для дальнейшей обработки клика по кнопке
    // Здесь определяется таблица (tableName) и столбец (dbName)
    // Можно использовать index.row() и index.column() для определения позиции
    qDebug() << "ButtonDelegate clicked:"
             << "tableName:" << tableName
             << "dbName:" << dbName
             << "row:" << index.row()
             << "column:" << index.column();

    // TODO: Здесь будет дальнейшая обработка в зависимости от tableName и dbName
}

void TableInteractTableStructureAndViewConfigurationController::handleBlueprintIconClick(
    const QString &tableName,
    const QString &dbName,
    const QModelIndex &index
)
{
    qDebug() << "Blueprint icon clicked:"
             << "tableName:" << tableName
             << "dbName:" << dbName
             << "row:" << index.row()
             << "column:" << index.column();

    emit blueprintIconClicked(index);
}

void TableInteractTableStructureAndViewConfigurationController::handleBlueprintTextClick(
    const QString &tableName,
    const QString &dbName,
    const QModelIndex &index
)
{
    if (!m_tableModel || !index.isValid() || !m_currentTableMutex || !m_currentTableData) {
        return;
    }

    const QString normalizedTableName = tableName.trimmed().toLower().contains(QStringLiteral("."))
        ? tableName.trimmed().toLower().section(QStringLiteral("."), -1)
        : tableName.trimmed().toLower();
    if (normalizedTableName != QStringLiteral("details_catalog")) {
        return;
    }
    if (dbName != QStringLiteral("blueprint_details_count")) {
        return;
    }

    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        columns = m_currentTableData->second;
    }

    int globalIdColIdx = -1;
    for (int i = 0; i < columns.size(); ++i) {
        if (columns[i].dbName == QStringLiteral("global_id")) {
            globalIdColIdx = i;
            break;
        }
    }
    if (globalIdColIdx < 0) {
        return;
    }

    const QModelIndex globalIdIndex = m_tableModel->index(index.row(), globalIdColIdx);
    const QVariant globalIdValue = m_tableModel->data(globalIdIndex, Qt::EditRole);
    bool ok = false;
    const qint64 globalId = globalIdValue.toLongLong(&ok);
    if (!ok || globalId <= 0) {
        return;
    }

    DrillDownFilterEquals filter;
    filter.dbName = QStringLiteral("detail_global_id");
    filter.type = TableColumnType::Integer;
    filter.value = globalId;

    DrillDownRequest request;
    request.openInNewWindow = true;
    request.targetNodeId = 4;
    request.equalsFilters.push_back(filter);
    emit drillDownRequested(request);
}

void TableInteractTableStructureAndViewConfigurationController::handleCompatibilityCountClick(
    const QString &tableName,
    const QString &dbName,
    const QModelIndex &index
)
{
    if (!m_tableModel || !index.isValid() || !m_currentTableMutex || !m_currentTableData) {
        return;
    }

    if (!isCompatibilityCountColumn(dbName)) {
        return;
    }

    const QString normalizedTableName = normalizeTableName(tableName);
    if (!isKnownInstrumentTableName(normalizedTableName)) {
        return;
    }

    bool countOk = false;
    const qint64 countValue = readIntegerCellValue(m_tableModel, index, &countOk);
    if (!countOk || countValue <= 0) {
        return;
    }

    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        columns = m_currentTableData->second;
    }

    const int globalIdColIdx = findColumnIndexByDbName(columns, QStringLiteral("global_id"));
    if (globalIdColIdx < 0) {
        return;
    }

    const QModelIndex globalIdIndex = m_tableModel->index(index.row(), globalIdColIdx);
    bool globalIdOk = false;
    const qint64 globalId = readIntegerCellValue(m_tableModel, globalIdIndex, &globalIdOk);
    if (!globalIdOk || globalId <= 0) {
        return;
    }

    const QString filterDbName = compatibilityFilterDbName(dbName);
    if (filterDbName.isEmpty()) {
        return;
    }

    DrillDownFilterEquals filter;
    filter.dbName = filterDbName;
    filter.type = TableColumnType::Integer;
    filter.value = globalId;

    DrillDownRequest request;
    request.openInNewWindow = true;
    request.targetNodeId = kToolInsertCompatibilityNodeId;
    request.equalsFilters.push_back(filter);
    emit drillDownRequested(request);
}

void TableInteractTableStructureAndViewConfigurationController::handleTechProcessClick(
    const QString &tableName,
    const QString &dbName,
    const QModelIndex &index
)
{
    if (!m_tableModel || !index.isValid() || !m_currentTableMutex || !m_currentTableData) {
        return;
    }

    const QString normalizedTableName = tableName.trimmed().toLower().contains(QStringLiteral("."))
        ? tableName.trimmed().toLower().section(QStringLiteral("."), -1)
        : tableName.trimmed().toLower();
    if (normalizedTableName != QStringLiteral("details_catalog")) {
        return;
    }
    if (dbName != QStringLiteral("tech_process_count")) {
        return;
    }

    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        columns = m_currentTableData->second;
    }

    int globalIdColIdx = -1;
    for (int i = 0; i < columns.size(); ++i) {
        if (columns[i].dbName == QStringLiteral("global_id")) {
            globalIdColIdx = i;
            break;
        }
    }
    if (globalIdColIdx < 0) {
        return;
    }

    const QModelIndex globalIdIndex = m_tableModel->index(index.row(), globalIdColIdx);
    const QVariant globalIdValue = m_tableModel->data(globalIdIndex, Qt::EditRole);
    bool ok = false;
    const qint64 globalId = globalIdValue.toLongLong(&ok);
    if (!ok || globalId <= 0) {
        return;
    }

    DrillDownFilterEquals filter;
    filter.dbName = QStringLiteral("detail_global_id");
    filter.type = TableColumnType::Integer;
    filter.value = globalId;

    DrillDownRequest request;
    request.openInNewWindow = true;
    request.targetNodeId = 5;
    request.equalsFilters.push_back(filter);
    emit drillDownRequested(request);
}

void TableInteractTableStructureAndViewConfigurationController::handleVersionClick(
    const QString &tableName,
    const QString &dbName,
    const QModelIndex &index
)
{
    if (!m_tableModel || !index.isValid() || !m_currentTableMutex || !m_currentTableData) {
        return;
    }

    const QString normalizedTableName = tableName.trimmed().toLower().contains(QStringLiteral("."))
        ? tableName.trimmed().toLower().section(QStringLiteral("."), -1)
        : tableName.trimmed().toLower();
    if (normalizedTableName != QStringLiteral("tech_process_catalog")) {
        return;
    }
    if (dbName != QStringLiteral("version_of_process")) {
        return;
    }

    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        columns = m_currentTableData->second;
    }

    int globalIdColIdx = -1;
    for (int i = 0; i < columns.size(); ++i) {
        if (columns[i].dbName == QStringLiteral("global_id")) {
            globalIdColIdx = i;
            break;
        }
    }
    if (globalIdColIdx < 0) {
        return;
    }

    const QModelIndex globalIdIndex = m_tableModel->index(index.row(), globalIdColIdx);
    const QVariant globalIdValue = m_tableModel->data(globalIdIndex, Qt::EditRole);
    bool ok = false;
    const qint64 techProcessGlobalId = globalIdValue.toLongLong(&ok);
    if (!ok || techProcessGlobalId <= 0) {
        return;
    }

    DrillDownFilterEquals filter;
    filter.dbName = QStringLiteral("techc_process_id");
    filter.type = TableColumnType::Integer;
    filter.value = techProcessGlobalId;

    DrillDownRequest request;
    request.openInNewWindow = true;
    request.targetNodeId = 6;
    request.equalsFilters.push_back(filter);
    emit drillDownRequested(request);
}
