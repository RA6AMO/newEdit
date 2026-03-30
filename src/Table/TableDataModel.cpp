#include "TableDataModel.h"

#include "Domain/CutterTypeRegistry.h"

TableDataModel::TableDataModel(QObject *parent)
    : QAbstractTableModel(parent)
{
    m_columns.clear();
    m_columnCount = 0;
    m_rowCount = 0;
    //загрузка данных из db
    //if(Дата есть в db)
    //    загружаем данные из db
    //else
    //    создаем новый столбец
    onHeaderAddRequested(0, false);
}

TableDataModel::~TableDataModel()
{
}


void TableDataModel::clear()
{
    beginResetModel();

    m_data.clear();
    m_columns.clear();
    m_displayNodeId = -1;
    m_displayTableName.clear();
    m_rowCount = 0;
    m_columnCount = 0;

    endResetModel();
}

void TableDataModel::clearRows()
{
    if (m_rowCount <= 0) {
        m_data.clear();
        m_rowCount = 0;
        return;
    }

    beginRemoveRows(QModelIndex(), 0, m_rowCount - 1);
    m_data.clear();
    m_rowCount = 0;
    endRemoveRows();
}

void TableDataModel::setRowsPage(const QVector<QVector<QVariant>> &rows)
{
    // Колонки/заголовки не трогаем — только строки.
    clearRows();

    const int newCount = rows.size();
    if (newCount <= 0) {
        return; // пустая страница -> 0 строк
    }

    beginInsertRows(QModelIndex(), 0, newCount - 1);

    m_data = rows;
    m_rowCount = newCount;

    // Нормализуем ширину строк под текущее число колонок модели
    for (auto &r : m_data) {
        if (r.size() != m_columnCount) {
            r.resize(m_columnCount);
        }
    }

    endInsertRows();
}

void TableDataModel::setDisplayContext(const int nodeId, const QString &tableName)
{
    m_displayNodeId = nodeId;
    m_displayTableName = tableName;
}



bool TableDataModel::removeRows(int row, int count, const QModelIndex &parent)
{
    Q_UNUSED(parent);
    if (row < 0 || row > m_rowCount || count <= 0) return false;

    beginRemoveRows(QModelIndex(), row, row + count - 1);

    // Удаляем строки из массива
    for (int i = 0; i < count; ++i) {
        m_data.removeAt(row);
    }

    m_rowCount -= count;

    endRemoveRows();

    return true;
}

bool TableDataModel::insertColumns(int column, const QVector<ColumnDescriptor> &columns, const QModelIndex &parent)
{
    Q_UNUSED(parent);

    const int count = columns.size();
    if (column < 0 || column > m_columnCount || count <= 0) return false;

    bool hadPlaceholder = (m_columnCount == 1 &&
                           m_columns.size() == 1 &&
                           m_columns[0].title == "Столбец");
    if (hadPlaceholder) {
        if (!removeColumns(0, 1, QModelIndex())) {
            return false;
        }
        if (column > m_columnCount) {
            column = m_columnCount;
        }
    }

    beginInsertColumns(QModelIndex(), column, column + count - 1);

    // По требованиям: работаем только со столбцами. m_data (ячейки) сейчас не трогаем.
    for (int j = 0; j < count; ++j) {
        m_columns.insert(column + j, columns[j]);
    }

    m_columnCount += count;

    endInsertColumns();

    return true;
}

bool TableDataModel::insertColumns(int column, int count, const QModelIndex &parent)
{
    Q_UNUSED(parent);
    if (column < 0 || column > m_columnCount || count <= 0) return false;

    bool hadPlaceholder = (m_columnCount == 1 &&
                           m_columns.size() == 1 &&
                           m_columns[0].title == "Столбец");
    if (hadPlaceholder) {
        if (!removeColumns(0, 1, QModelIndex())) {
            return false;
        }
        if (column > m_columnCount) {
            column = m_columnCount;
        }
    }

    beginInsertColumns(QModelIndex(), column, column + count - 1);

    // Убираем плейсхолдер, если он существует (m_columnCount == 1 и заголовок "Столбец")
    // Добавляем столбцы во все строки
    for (int i = 0; i < m_rowCount; ++i) {
        for (int j = 0; j < count; ++j) {
            m_data[i].insert(column + j, QVariant());
        }
    }
    // Вставляем пустые заголовки для новых столбцов

    for (int j = 0; j < count; ++j) {
        m_columns.insert(column + j, ColumnDescriptor());
    }

    m_columnCount += count;

    endInsertColumns();

    return true;
}

bool TableDataModel::insertRows(int row, int count, const QModelIndex &parent){
    Q_UNUSED(parent);
    if (row < 0 || row > m_rowCount || count <= 0) return false;


    // Уведомляем представление о начале вставки
    beginInsertRows(QModelIndex(), row, row + count - 1);

    // Создаем новые строки с пустыми ячейками
    for (int i = 0; i < count; ++i) {
        QVector<QVariant> newRow(m_columnCount); // Строка с m_columnCount пустыми ячейками
        m_data.insert(row + i, newRow); // Вставляем строку в позицию row + i
    }

    m_rowCount += count; // Увеличиваем счетчик строк

    // Уведомляем представление об окончании вставки
    endInsertRows();

    return true;
}

bool TableDataModel::removeColumns(int column, int count, const QModelIndex &parent)
{
    Q_UNUSED(parent);
    if (column < 0 || column > m_columnCount || count <= 0) return false;

    beginRemoveColumns(QModelIndex(), column, column + count - 1);

    // Удаляем столбцы из всех строк
    for (int i = 0; i < m_rowCount; ++i) {
        for (int j = 0; j < count; ++j) {
            m_data[i].removeAt(column);
        }
    }

    // Удаляем заголовки
    for (int j = 0; j < count; ++j) {
        if (column < m_columns.size()) {
            m_columns.removeAt(column);
        }
    }

    m_columnCount -= count;

    endRemoveColumns();

    return true;
}

bool TableDataModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || role != Qt::EditRole) {
        return false;
    }

    int row = index.row();
    int column = index.column();

    if (row < 0 || row >= m_rowCount ||
        column < 0 || column >= m_columnCount) {
        return false;
    }

    // Устанавливаем новое значение
    m_data[row][column] = value;

    // Уведомляем представление об изменении данных
    emit dataChanged(index, index, {role});

    return true;
}

int TableDataModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return m_rowCount;  // Возвращаем количество строк из m_data
}

int TableDataModel::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return m_columnCount;  // Возвращаем количество столбцов из m_data
}

QVariant TableDataModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return QVariant();

    if (index.row() >= m_rowCount || index.column() >= m_columnCount)
        return QVariant();

    const QVariant v = m_data[index.row()][index.column()];
    if (!v.isValid() || v.isNull()) {
        return QVariant();
    }

    // Для делегатов/редактирования отдаём "сырой" QVariant без форматирования.
    // Это важно, например, чтобы Image-делегат мог прочитать TableCellImage,
    // а логика TableInteract могла находить строку по id.
    if (role == Qt::EditRole) {
        return v;
    }

    if (role != Qt::DisplayRole) {
        return QVariant();
    }

    const TableColumnType t = (index.column() < m_columns.size())
                                  ? m_columns[index.column()].type
                                  : TableColumnType::String;

    switch (t) {
    case TableColumnType::Boolean:
        return v.toBool() ? QStringLiteral("Да") : QStringLiteral("Нет");

    case TableColumnType::Date:
        return QVariant(); // пока не показываем даты

    case TableColumnType::Integer: {
        bool ok = false;
        const qint64 n = v.toLongLong(&ok);
        if (ok) return n;
        return v.toString();
    }

    case TableColumnType::Double: {
        bool ok = false;
        const double d = v.toDouble(&ok);
        if (ok) return d;
        return v.toString();
    }

    case TableColumnType::String: {
        const QString dbName = (index.column() < m_columns.size())
                                   ? m_columns[index.column()].dbName
                                   : QString();
        return displayLabelForChoiceFieldValue(dbName,
                                              v.toString(),
                                              m_displayNodeId,
                                              m_displayTableName);
    }

    case TableColumnType::Blueprint: {
        bool ok = false;
        const qint64 n = v.toLongLong(&ok);
        if (ok) return n;
        return v.toString();
    }

    case TableColumnType::TechProcess: {
        bool ok = false;
        const qint64 n = v.toLongLong(&ok);
        if (ok) return n;
        return v.toString();
    }

    case TableColumnType::Version: {
        bool ok = false;
        const qint64 n = v.toLongLong(&ok);
        if (ok) return n;
        return v.toString();
    }

    case TableColumnType::File:
    case TableColumnType::FileWithLink: {
        bool ok = false;
        const qint64 n = v.toLongLong(&ok);
        if (ok) return n;
        return v.toString();
    }

    default:
        // Все остальные (сложные) типы пока не показываем
        return QVariant();
    }
}

QVariant TableDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole && role != Qt::EditRole)
        return QVariant();

    if (orientation == Qt::Horizontal) {
        // Проверяем границы
        if (section < 0 || section >= m_columnCount)
            return QVariant();

        // Если есть сохраненный заголовок, возвращаем его
        if (section < m_columns.size() && !m_columns[section].title.isEmpty())
            return m_columns[section].title;

        // Иначе возвращаем заголовок по умолчанию
        return QString("Столбец %1").arg(section + 1);
    }

    if (orientation == Qt::Vertical) {
        // Заголовки для строк (опционально)
        return section + 1;
    }

    return QVariant();
}

bool TableDataModel::setHeaderData(int section, Qt::Orientation orientation, const QVariant &value, int role)
{
    if (role != Qt::EditRole)
        return false;

    if (orientation == Qt::Horizontal) {
        if (section < 0 || section >= m_columnCount)
            return false;

        QString newName = value.toString();

        // Проверка на уникальность имени
        // Проверяем все заголовки, кроме текущего столбца
        for (int i = 0; i < m_columns.size(); ++i) {
            if (i != section && m_columns[i].title == newName && !newName.isEmpty()) {
                return false; // Имя уже используется в другом столбце
            }
        }

        // Расширяем вектор заголовков при необходимости
        while (m_columns.size() <= section) {
            m_columns.append(ColumnDescriptor());
        }

        m_columns[section].title = newName;

        // Уведомляем представление об изменении заголовка
        emit headerDataChanged(orientation, section, section);

        return true;
    }

    return false;
}

bool TableDataModel::onHeaderAddRequested(int logicalIndex,
                                          bool addToRight,
                                          TableColumnType columnType,
                                          const QString &columnName)
{
    if (logicalIndex < 0 || logicalIndex > m_columnCount) {
        return false;
    }

    // Определяем позицию вставки
    int insertPosition = addToRight ? logicalIndex + 1 : logicalIndex;

    // Вставляем один столбец
    if (!insertColumns(insertPosition, 1)) {
        return false; // Проверяем успешность вставки
    }

    int actualInsertPosition = insertPosition;
    if (actualInsertPosition < 0) {
        actualInsertPosition = 0;
    } else if (actualInsertPosition >= m_columnCount) {
        actualInsertPosition = m_columnCount - 1;
    }

    ColumnDescriptor descriptor = m_columns.value(actualInsertPosition);
    descriptor.type = columnType;
    /////////// id/defaultValue/attributes: тут дозаполнить при необходимости /////////
    m_columns[actualInsertPosition] = descriptor;

    // Определяем базовое имя для нового заголовка
    QString baseName = columnName;
    if (baseName.isEmpty()) {
        if (m_columns.size() > 0 && m_columnCount == 1 && m_columns[0].title == QString()) {
            baseName = "Столбец";
        } else {
            baseName = QString("Новое имя %1").arg(actualInsertPosition);
        }
    }

    if (baseName.isEmpty()) {
        baseName = QString("Столбец %1").arg(actualInsertPosition + 1);
    }

    // Устанавливаем уникальное имя заголовка
    const int maxAttempts = 1000;
    for (int suffix = 0; suffix < maxAttempts; ++suffix) {
        QString candidate = (suffix == 0)
                                ? baseName
                                : QString("%1 (%2)").arg(baseName).arg(suffix);
        if (setHeaderData(actualInsertPosition, Qt::Horizontal, candidate)) {
            return true;
        }
    }

    return false;
}


bool TableDataModel::onHeaderDeleteRequested(int logicalIndex)
{
    if (logicalIndex < 0 || logicalIndex >= m_columnCount) {
        return false;
    }

    // Удаляем один столбец
    removeColumns(logicalIndex, 1);

    // Если после удаления не осталось столбцов, создаем плейсхолдер
    if (m_columnCount == 0) {
        onHeaderAddRequested(0, false);
    }
    return true;
}

bool TableDataModel::onHeaderRenameRequested(int logicalIndex, const QString &newName)
{
    if (logicalIndex < 0 || logicalIndex >= m_columnCount) {
        return false;
    }

    // Устанавливаем новое имя заголовка
    setHeaderData(logicalIndex, Qt::Horizontal, newName);
    return true;
}

bool TableDataModel::onRowAddRequested()
{
    return insertRows(m_rowCount, 1, QModelIndex());
}

bool TableDataModel::onRowDeleteRequested(int logicalIndex)
{
    if (logicalIndex < 0 || logicalIndex >= m_rowCount) {
        return false;
    }

    bool removed = removeRows(logicalIndex, 1, QModelIndex());

    if (removed && m_rowCount == 0) {
        insertRows(0, 1, QModelIndex());
    }

    return removed;
}
