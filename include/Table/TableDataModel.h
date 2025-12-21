#pragma once
#include <QAbstractTableModel>
#include <QObject>
#include <QVariant>
#include <QVariantMap>
#include <QList>
#include <QMap>
#include <QVector>
#include <QPair>
#include <QHash>
#include <QSet>
#include <QStack>
#include "HeaderTable.h"

struct ColumnDescriptor
{
    QString title;
    QString dbName;  // Исходное имя столбца из DB/сервера
    TableColumnType type = TableColumnType::String;
    QVariant defaultValue;
};

class TableDataModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    TableDataModel(QObject *parent = nullptr);
    ~TableDataModel();

    void clear();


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

    int m_rowCount = 0;
    int m_columnCount = 0;

signals:
    //void rowsInserted(int start, int end);
};
