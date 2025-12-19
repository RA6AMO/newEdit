#include "TableInteract.h"

#include <QMessageBox>
#include <shared_mutex>


TableInteract::TableInteract(MainTable *tableView,QObject *parent)
    : QObject(parent), tableView(tableView)
{

    // tableModel создаётся с parent = this, Qt автоматически удалит его при разрушении TableInteract
    tableModel = new TableDataModel(this);

    tableFillerConnector = new TableFillerConnector(this);

    tableView->setModel(tableModel);

    setupConnections();

    tableInitializer(1);

}

TableInteract::~TableInteract()
{
    // tableModel удаляется автоматически Qt, так как он является ребёнком this
}


/*enum class TableColumnType
{
    Integer,
    String,
    Double,
    Date,
    Image,
    ImageWithLink,
    ButtonDelegate,
    CustomDelegate
};*/


void TableInteract::tableInitializer(int nodeId)
{
    tableModel->clear();
    const auto seq = ++m_requestSeq;
    tableFillerConnector->requestDataAboutTable(nodeId, seq);
}

void TableInteract::addRowFromButton()
{
    handleRowAddRequested();
}

void TableInteract::determineCellType(const QModelIndex &index)
{
    if (!tableModel || !index.isValid()) {
        return;
    }

    const QVariant cellValue = tableModel->data(index, Qt::DisplayRole);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const char *typeName = cellValue.isValid() ? cellValue.metaType().name() : "Invalid";
#else
    const char *typeName = cellValue.isValid() ? cellValue.typeName() : "Invalid";
#endif

    qDebug() << "Тип данных ячейки"
             << QStringLiteral("[%1, %2]").arg(index.row()).arg(index.column())
             << ":" << (cellValue.isNull() ? "Null" : typeName);
}

void TableInteract::setupConnections()
{
    if (!tableView) {
        return;
    }

    if (CustomHeaderView *header = tableView->getCustomHeader()) {
        connect(header, &CustomHeaderView::headerAddRequested,
                this, &TableInteract::handleHeaderAddRequested);
        connect(header, &CustomHeaderView::headerDeleteRequested,
                this, &TableInteract::handleHeaderDeleteRequested);
        connect(header, &CustomHeaderView::headerRenameRequested,
                this, &TableInteract::handleHeaderRenameRequested);
    }

    if (RowHeaderView *rowHeader = tableView->getRowHeader()) {
        connect(rowHeader, &RowHeaderView::rowAddRequested,
                this, &TableInteract::handleRowAddRequested);
        connect(rowHeader, &RowHeaderView::rowDeleteRequested,
                this, &TableInteract::handleRowDeleteRequested);
    }

    connect(tableView, &MainTable::editCellRequested,
            this, &TableInteract::determineCellType);

    if (tableFillerConnector) {
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsReceived,
                this, &TableInteract::handleTableColumnsReceived);
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsError,
                this, &TableInteract::handleTableColumnsError);
    }
}

void TableInteract::handleHeaderAddRequested(int logicalIndex, bool addToRight,
                                             TableColumnType columnType,
                                             const QString &columnName)
{
    if (!tableModel) {
        return;
    }
    if (!tableModel->onHeaderAddRequested(logicalIndex, addToRight, columnType, columnName)) {
        qWarning() << "Не удалось добавить столбец" << logicalIndex
                   << "addToRight:" << addToRight
                   << "type:" << static_cast<int>(columnType)
                   << "name:" << columnName;
    }
}

void TableInteract::handleHeaderDeleteRequested(int logicalIndex)
{
    if (!tableModel) {
        return;
    }
    if (!tableModel->onHeaderDeleteRequested(logicalIndex)) {
        qWarning() << "Не удалось удалить столбец" << logicalIndex;
    }
}

void TableInteract::handleHeaderRenameRequested(int logicalIndex, const QString &newName)
{
    if (!tableModel) {
        return;
    }
    if (!tableModel->onHeaderRenameRequested(logicalIndex, newName)) {
        qWarning() << "Не удалось переименовать столбец" << logicalIndex << "->" << newName;
    }
}

void TableInteract::handleRowAddRequested()
{
    if (!tableModel) {
        return;
    }
////////////////////////////////////
    createNewRowforCurrentTable();

}

void TableInteract::handleRowDeleteRequested(int logicalIndex)
{
    if (!tableModel) {
        return;
    }
    if (!tableModel->onRowDeleteRequested(logicalIndex)) {
        qWarning() << "Не удалось удалить строку" << logicalIndex;
    }
}

void TableInteract::handleTableColumnsReceived(int nodeId, const QString &table, const QVector<ColumnDescriptor> &columns, quint64 requestSeq)
{
    Q_UNUSED(nodeId);
    Q_UNUSED(table);

    if (requestSeq != m_requestSeq) {
        // Устаревший ответ - игнорируем
        return;
    }

    if (!tableModel) {
        return;
    }

    // по требованиям: полностью пересоздаём структуру таблицы, работа только со столбцами
    tableModel->clear();

    currentTableData = std::make_pair(table, columns);

    if (!tableModel->insertColumns(0, columns)) {
        handleTableColumnsError(QStringLiteral("model: failed to create columns"));
    }
}

void TableInteract::handleTableColumnsError(const QString &message)
{
    qWarning() << "tableColumnsError:" << message;

    QMessageBox::critical(
        tableView,
        QStringLiteral("Ошибка"),
        QStringLiteral("Повторите позже, ошибка сервера."),
        QMessageBox::Ok
    );
}

void TableInteract::createNewRowforCurrentTable()
{

}
