#pragma once

#include <QObject>
#include <QString>
#include <QVector>

#include <shared_mutex>
#include <utility>

#include "Table/TableColumnType.h"

class MainTable;
class TableDataModel;
class RowFillerConnector;

class TableInteractNewRowCreationWizardController : public QObject
{
    Q_OBJECT
public:
    TableInteractNewRowCreationWizardController(
        MainTable *tableView,
        TableDataModel *tableModel,
        RowFillerConnector *rowFillerConnector,
        std::shared_mutex *currentTableMutex,
        std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
        QObject *parent = nullptr
    );

public slots:
    void handleRowAddRequested();

private:
    void createNewRowforCurrentTable();

    MainTable *m_tableView = nullptr;
    TableDataModel *m_tableModel = nullptr;
    RowFillerConnector *m_rowFillerConnector = nullptr;
    std::shared_mutex *m_currentTableMutex = nullptr;
    std::pair<QString, QVector<ColumnDescriptor>> *m_currentTableData = nullptr;
};
