#pragma once

#include <QObject>
#include <QString>
#include <QVector>

#include <shared_mutex>
#include <utility>

#include "Table/DrillDownRequest.h"
#include "Table/TableColumnType.h"

class MainTable;
class TableDataModel;
class TableDataConnector;
class QAbstractItemDelegate;
class QModelIndex;
class TableInteractCellEditingAndContextMenuWorkflowController;

class TableInteractTableStructureAndViewConfigurationController : public QObject
{
    Q_OBJECT
public:
    TableInteractTableStructureAndViewConfigurationController(
        MainTable *tableView,
        TableDataModel *tableModel,
        TableDataConnector *tableDataConnector,
        std::shared_mutex *currentTableMutex,
        std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
        int *currentNodeId,
        quint64 *requestSeq,
        QObject *parent = nullptr
    );

    void applyRowMinHeight();
    void recalculateRowHeights();

    void setCellEditingController(TableInteractCellEditingAndContextMenuWorkflowController *ctrl);

signals:
    void requestResetToFirstPage();
    void blueprintIconClicked(const QModelIndex &index);
    void drillDownRequested(const DrillDownRequest &request);

public slots:
    void handleTableColumnsReceived(int nodeId, const QString &table, const QVector<ColumnDescriptor> &columns, quint64 requestSeq);
    void handleTableColumnsError(const QString &message);
    void handleHeaderAddRequested(int logicalIndex, bool addToRight, TableColumnType columnType, const QString &columnName);
    void handleHeaderDeleteRequested(int logicalIndex);
    void handleHeaderRenameRequested(int logicalIndex, const QString &newName);

private:
    void tableDataInitializer();
    void applyInitialColumnSizing();
    void handleButtonDelegateClick(const QString &tableName, const QString &dbName, const QModelIndex &index);
    void handleBlueprintIconClick(const QString &tableName, const QString &dbName, const QModelIndex &index);
    void handleBlueprintTextClick(const QString &tableName, const QString &dbName, const QModelIndex &index);
    void handleCompatibilityCountClick(const QString &tableName, const QString &dbName, const QModelIndex &index);
    void handleTechProcessClick(const QString &tableName, const QString &dbName, const QModelIndex &index);
    void handleVersionClick(const QString &tableName, const QString &dbName, const QModelIndex &index);

    MainTable *m_tableView = nullptr;
    TableDataModel *m_tableModel = nullptr;
    TableDataConnector *m_tableDataConnector = nullptr;
    std::shared_mutex *m_currentTableMutex = nullptr;
    std::pair<QString, QVector<ColumnDescriptor>> *m_currentTableData = nullptr;
    int *m_currentNodeId = nullptr;
    quint64 *m_requestSeq = nullptr;
    TableInteractCellEditingAndContextMenuWorkflowController *m_cellEditingController = nullptr;
    QVector<QAbstractItemDelegate *> m_columnDelegates;
    int m_delegateColumnCount = 0;
};
