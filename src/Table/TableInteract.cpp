#include "TableInteract.h"





TableInteract::TableInteract(MainTable *tableView,QObject *parent)
    : QObject(parent), tableView(tableView)
{

    // tableModel создаётся с parent = this, Qt автоматически удалит его при разрушении TableInteract
    tableModel = new TableDataModel(this);

    tableFillerConnector = new TableFillerConnector(this);
    rowFillerConnector = new RowFillerConnector(this);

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

void TableInteract::tableDataInitializer()
{
    ///ТУТ ЗАПОЛНЯТЬ ТАБЛИЦУ ДАННЫМИ ИЗ currentTableData
    if (!tableView || !tableModel) {
        return;
    }

    // Берём копию данных под shared_lock
    std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
    const QString tableName = currentTableData.first;
    const QVector<ColumnDescriptor> &columns = currentTableData.second;
    lock.unlock();

    // Проходим по всем колонкам и назначаем делегаты для ButtonDelegate
    for (int col = 0; col < columns.size() && col < tableModel->columnCount(); ++col) {
        const ColumnDescriptor &descriptor = columns[col];

        if (descriptor.type == TableColumnType::ButtonDelegate) {
            // Создаём делегат для этой колонки
            ButtonDelegate *delegate = new ButtonDelegate(tableView);

            // Подключаем сигнал clicked к обработчику
            connect(delegate, &ButtonDelegate::clicked, this, [this, tableName, descriptor](const QModelIndex &index) {
                handleButtonDelegateClick(tableName, descriptor.dbName, index);
            });

            // Назначаем делегат для колонки
            tableView->setItemDelegateForColumn(col, delegate);
        }
    }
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

    createNewRowforCurrentTable();

}

void TableInteract::createNewRowforCurrentTable()
{
    if (!tableModel) {
        return;
    }

    QString tableName;
    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
        tableName = currentTableData.first;
        columns = currentTableData.second;
    }

    NewRowDraft row;
    row.table = tableName;

    for (const ColumnDescriptor &c : columns) {

        auto put = [&](QVariant v) {
            row.fields.insert(c.dbName, c.defaultValue.isValid() ? c.defaultValue : v);
            row.Types.insert(c.dbName, c.type);
        };

        /*
        struct NewRowDraft {
            QString table;
            QVariantMap fields;                 // dbName -> QVariant (int/double/string/url/date/...)
            QHash<QString, QString> LinkOpt; // dbName -> url
            QHash<QString, QString> NameOpt;  // dbName -> bytes (png/jpg/...)
            QHash<QString, QString> filesPathOpt;  // dbName -> bytes
        };

        struct ColumnDescriptor
        {
            QString title;
            QString dbName;  // Исходное имя столбца из DB/сервера
            TableColumnType type = TableColumnType::String;
            QVariant defaultValue;
        };
        */

        switch (c.type) {
        case TableColumnType::Integer:        put(QVariant::fromValue<qint64>(0)); break;
        case TableColumnType::Double:         put(0.0); break;
        case TableColumnType::String:         put(QString()); break;
        case TableColumnType::Date:           put(QDateTime::currentDateTime()); break;
        case TableColumnType::Image:          put(QByteArray()); break;         // метаданные/имя файла (опционально)
        case TableColumnType::ImageWithLink:  put(QByteArray()); break;
        case TableColumnType::File:           put(QString()); break;
        case TableColumnType::FileWithLink:   put(QString()); break;
        case TableColumnType::Folder:         put(QString()); break;
        case TableColumnType::Link:           put(QString()); break;
        case TableColumnType::ButtonDelegate: put(QString("ButtonDelegate")); break;
        case TableColumnType::CustomDelegate: put(QString("CustomDelegate")); break;
        }
    }

    int columnsCount = columns.size();
    int currentColumn = 0;

    while (0 <= currentColumn && currentColumn < columnsCount) {
        const auto& col = columns[currentColumn];
        if(col.type == TableColumnType::ButtonDelegate || col.type == TableColumnType::CustomDelegate || col.dbName == "id") {
            currentColumn++;
            continue;
        }
        EditResult initial;
        const QVariant initialValue = row.fields.value(col.dbName);
        if (initialValue.isValid()) {
            initial.value = initialValue;
        }
        initial.Name = row.NameOpt.value(col.dbName);
        initial.Link = row.LinkOpt.value(col.dbName);

        EditResult tempResult = ValueDialogFactory::edit(
            tableView,
            col.type,
            initial,
            currentColumn,
            /*isLast=*/(currentColumn == columnsCount - 1)
        );

        switch (tempResult.nav) {
        case EditNav::Cancel:
            return; // отменить создание строки целиком

        case EditNav::Prev:
            if (currentColumn > 0) currentColumn--;
            break;

        case EditNav::Next:
            if (tempResult.value && tempResult.value->isValid()) {
                row.fields[col.dbName] = *tempResult.value;
                if(col.type == TableColumnType::Image || col.type == TableColumnType::ImageWithLink) {
                    row.additionalFields[col.dbName] = *tempResult.additionalValue;
                }
                if (col.type == TableColumnType::ImageWithLink) {
                    row.NameOpt[col.dbName] = tempResult.Name;
                    row.LinkOpt[col.dbName] = tempResult.Link;
                }
                currentColumn++; // перейти к следующей колонке
            } else {
                // остаться на этой же колонке (пользователь нажал "Далее", но невалидно)
                qWarning() << "Невалидное значение для" << col.dbName;
            }
            break;
        }
    }

   // rowFillerConnector->sendNewRow(row);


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

    std::unique_lock<std::shared_mutex> lock(mut_for_current_table);
    currentTableData = std::make_pair(table, columns);

    lock.unlock();

    if (!tableModel->insertColumns(0, columns)) {
        handleTableColumnsError(QStringLiteral("model: failed to create columns"));
    }
    tableDataInitializer();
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

void TableInteract::handleButtonDelegateClick(const QString &tableName, const QString &dbName, const QModelIndex &index)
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
