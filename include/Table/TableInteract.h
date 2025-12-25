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
#include <mutex>
#include <utility>
#include <QMessageBox>
#include <shared_mutex>
#include <QDebug>
#include "MainTable.h"
#include "Lan/TableFillerConnector.h"
#include "DelegatsTable.h"
#include "Dialogs_for_row_add/ValueDialogFactory.h"
//include "Lan/RowFillerConnector.h"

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
    void handleButtonDelegateClick(const QString &tableName, const QString &dbName, const QModelIndex &index);

private:
    TableDataModel *tableModel;
    MainTable *tableView;
    TableFillerConnector *tableFillerConnector;
    //RowFillerConnector *rowFillerConnector;
    std::shared_mutex mut_for_current_table;

    void setupConnections();
    void createNewRowforCurrentTable();
    void tableDataInitializer();

    std::pair<QString,QVector<ColumnDescriptor>> currentTableData;
    quint64 m_requestSeq = 0;

};
