#pragma once
#include <QAbstractTableModel>
#include <QModelIndex>
#include <QVariant>
#include <QString>
#include <QVector>

#include "Table/TableColumnType.h"



class TableDataModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    TableDataModel(QObject *parent = nullptr);
    ~TableDataModel();

    void clear();

    // Очищает ТОЛЬКО строки (m_data/m_rowCount). Структуру колонок (m_columns/m_columnCount) не трогает.
    void clearRows();

    // Заменяет текущие строки на пришедшую страницу данных. Колонки не трогаем.
    void setRowsPage(const QVector<QVector<QVariant>> &rows);
    void setDisplayContext(int nodeId, const QString &tableName);


    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    bool setHeaderData(int section, Qt::Orientation orientation, const QVariant &value, int role = Qt::EditRole);



public slots:
    // Слоты для обработки сигналов из CustomHeaderView
    bool onHeaderAddRequested(int logicalIndex,
                              bool addToRight,
                              TableColumnType columnType = TableColumnType::String,
                              const QString &columnName = QString());
    bool onHeaderDeleteRequested(int logicalIndex);
    bool onHeaderRenameRequested(int logicalIndex, const QString &newName);
    bool onRowAddRequested();
    bool onRowDeleteRequested(int logicalIndex);

    bool removeRows(int row, int count, const QModelIndex &parent = QModelIndex());
    bool insertRows(int row, int count, const QModelIndex &parent = QModelIndex());

    // Перегрузка: вставка столбцов сразу по дескрипторам (title/type/defaultValue).
    // Сейчас по требованиям работаем только со столбцами, строки/ячейки не заполняем.
    bool insertColumns(int column, const QVector<ColumnDescriptor> &columns, const QModelIndex &parent = QModelIndex());

private:


    bool insertColumns(int column, int count, const QModelIndex &parent = QModelIndex());
    bool removeColumns(int column, int count, const QModelIndex &parent = QModelIndex());


    QVector<QVector<QVariant>> m_data;
    QVector<ColumnDescriptor> m_columns;
    int m_displayNodeId = -1;
    QString m_displayTableName;

    int m_rowCount = 0;
    int m_columnCount = 0;

signals:
    //void rowsInserted(int start, int end);
};
