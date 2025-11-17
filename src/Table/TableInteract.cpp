#include "TableInteract.h"


TableInteract::TableInteract(MainTable *tableView,QObject *parent)
    : QObject(parent), tableView(tableView)
{
    tableModel = new TableDataModel();

    tableView->setModel(tableModel);

    setupConnections();

    ForTestCommand();

}

TableInteract::~TableInteract()
{
    delete tableModel;
}

void TableInteract::ForTestCommand()
{
    bool success = true;

    // Добавляем 2 столбца используя onHeaderAddRequested
    int currentColCount = tableModel->columnCount(QModelIndex());
    success &= tableModel->onHeaderAddRequested(currentColCount > 0 ? currentColCount - 1 : 0,
                                               true,
                                               TableColumnType::String,
                                               QStringLiteral("AutoColumnTail"));
    success &= tableModel->onHeaderAddRequested(0,
                                               true,
                                               TableColumnType::String,
                                               QStringLiteral("AutoColumnHeadA"));
    success &= tableModel->onHeaderAddRequested(0,
                                               true,
                                               TableColumnType::String,
                                               QStringLiteral("AutoColumnHeadB"));
    currentColCount = tableModel->columnCount(QModelIndex());

    success &= tableModel->insertRows(tableModel->rowCount(QModelIndex()), 1, QModelIndex());
    success &= tableModel->insertRows(tableModel->rowCount(QModelIndex()), 2, QModelIndex());

    success &= tableModel->setData(tableModel->index(0, 0), "Test1");
    success &= tableModel->setData(tableModel->index(0, 1), "Test2");
    success &= tableModel->setData(tableModel->index(1, 0), "Test3");
    success &= tableModel->setData(tableModel->index(1, 1), "Test4");
    success &= tableModel->setData(tableModel->index(2, 2), "Test5");

    // Переименовываем заголовки столбцов используя onHeaderRenameRequested
    success &= tableModel->onHeaderRenameRequested(0, "Header1");
    success &= tableModel->onHeaderRenameRequested(1, "Header2");
    success &= tableModel->onHeaderRenameRequested(2, "Header3");


    //tableModel->removeRows(0, 1);
    //tableModel->removeColumns(0, 1);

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

void TableInteract::handleRowAddRequested(int logicalIndex)
{
    if (!tableModel) {
        return;
    }
    if (!tableModel->onRowAddRequested(logicalIndex)) {
        qWarning() << "Не удалось добавить строку" << logicalIndex;
    }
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
