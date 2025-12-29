#pragma once
#include <QObject>
#include <QModelIndex>
#include <QString>
#include <QVector>
#include <QtGlobal>

#include <shared_mutex>
#include <utility>

#include "Table/TableColumnType.h"
#include "Table/FilterDialog.h"

class MainTable;
class TableDataModel;
class TableFillerConnector;
class RowFillerConnector;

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
    void showFiltersDlg();

private slots:
    void determineCellType(const QModelIndex &index);
    void handleHeaderAddRequested(int logicalIndex, bool addToRight, TableColumnType columnType, const QString &columnName);
    void handleHeaderDeleteRequested(int logicalIndex);
    void handleHeaderRenameRequested(int logicalIndex, const QString &newName);
    void handleRowAddRequested();
    void handleRowDeleteRequested(int logicalIndex);

    void handleTableColumnsReceived(int nodeId, const QString &table, const QVector<ColumnDescriptor> &columns, quint64 requestSeq);
    void handleTableColumnsError(const QString &message);
    void handleButtonDelegateClick(const QString &tableName, const QString &dbName, const QModelIndex &index);

private:
    TableDataModel *tableModel;
    MainTable *tableView;
    TableFillerConnector *tableFillerConnector;
    RowFillerConnector *rowFillerConnector;
    FilterDialog *filterDialog;
    std::shared_mutex mut_for_current_table;

    void setupConnections();
    void createNewRowforCurrentTable();
    void tableDataInitializer();

    std::pair<QString,QVector<ColumnDescriptor>> currentTableData;
    quint64 m_requestSeq = 0;

};
