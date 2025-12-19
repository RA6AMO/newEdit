#pragma once
#include <QDebug>
#include <QtGlobal>
#include <QObject>
#include <QVariant>
#include <QString>
#include <QList>
#include <QMap>
#include <QVector>
#include <QPair>
#include <QHash>
#include <QSet>
#include <QStack>
#include <QModelIndex>
#include <shared_mutex>
#include <utility>
#include "MainTable.h"
#include "Lan/TableFillerConnector.h"

/*
QVector<QString> tableNames = {
    "milling_tool_catalog"
};
*/

class TableInteract : public QObject
{
    Q_OBJECT
public:

    TableInteract(MainTable *tableView,QObject *parent = nullptr);
    ~TableInteract();




public slots:
    void tableInitializer(int nodeId);
    void addRowFromButton();

private slots:
    void determineCellType(const QModelIndex &index);
    void handleHeaderAddRequested(int logicalIndex, bool addToRight, TableColumnType columnType, const QString &columnName);
    void handleHeaderDeleteRequested(int logicalIndex);
    void handleHeaderRenameRequested(int logicalIndex, const QString &newName);
    void handleRowAddRequested();
    void handleRowDeleteRequested(int logicalIndex);

    void handleTableColumnsReceived(int nodeId, const QString &table, const QVector<ColumnDescriptor> &columns, quint64 requestSeq);
    void handleTableColumnsError(const QString &message);

private:
    TableDataModel *tableModel;
    MainTable *tableView;
    TableFillerConnector *tableFillerConnector;
    std::shared_mutex mut_for_current_table;

    void setupConnections();
    void createNewRowforCurrentTable();

    std::pair<QString,QVector<ColumnDescriptor>> currentTableData;
    quint64 m_requestSeq = 0;

};
