#include "Dialogs_for_row_add/RemoteLookupTableModel.h"

#include <QDate>
#include <QDateTime>

#include <utility>

namespace {

QVariant displayValue(const QVariant &value)
{
    if (!value.isValid() || value.isNull()) {
        return QString();
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const int typeId = value.metaType().id();
#else
    const int typeId = value.userType();
#endif

    // Для lookup-таблицы текстовые поля вроде name/description должны
    // отображаться как есть. QVariant(QString) умеет canConvert<QDateTime>(),
    // но toDateTime() для обычного текста вернет пустое значение.
    if (typeId == QMetaType::QDateTime) {
        return value.toDateTime().toString(Qt::ISODate);
    }
    if (typeId == QMetaType::QDate) {
        return value.toDate().toString(Qt::ISODate);
    }
    return value;
}

} // namespace

RemoteLookupTableModel::RemoteLookupTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

void RemoteLookupTableModel::setColumns(QVector<RemoteLookupColumnSpec> columns)
{
    beginResetModel();
    m_columns = std::move(columns);
    endResetModel();
}

void RemoteLookupTableModel::setRows(QVector<QVariantMap> rows)
{
    beginResetModel();
    m_rows = std::move(rows);
    endResetModel();
}

void RemoteLookupTableModel::clear()
{
    setRows({});
}

QVector<RemoteLookupColumnSpec> RemoteLookupTableModel::columns() const
{
    return m_columns;
}

QVariantMap RemoteLookupTableModel::rowMap(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return {};
    }
    return m_rows[row];
}

QVariant RemoteLookupTableModel::valueAt(int row, const QString &key) const
{
    if (row < 0 || row >= m_rows.size()) {
        return {};
    }
    return m_rows[row].value(key);
}

int RemoteLookupTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int RemoteLookupTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_columns.size();
}

QVariant RemoteLookupTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid()
        || index.row() < 0 || index.row() >= m_rows.size()
        || index.column() < 0 || index.column() >= m_columns.size()) {
        return {};
    }

    const QVariant value = m_rows[index.row()].value(m_columns[index.column()].key);
    switch (role) {
    case Qt::DisplayRole:
    case Qt::EditRole:
        return displayValue(value);
    case Qt::TextAlignmentRole:
        return static_cast<int>(m_columns[index.column()].alignment);
    default:
        return {};
    }
}

QVariant RemoteLookupTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || section < 0 || section >= m_columns.size()) {
        return QAbstractTableModel::headerData(section, orientation, role);
    }

    switch (role) {
    case Qt::DisplayRole:
    case Qt::ToolTipRole:
        return m_columns[section].title;
    case Qt::TextAlignmentRole:
        return static_cast<int>(m_columns[section].alignment);
    default:
        return {};
    }
}
