#pragma once

#include <QObject>
#include <QString>
#include <QVector>

#include <shared_mutex>
#include <utility>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"
#include "Table/TableColumnType.h"

class MainTable;
class TableDataModel;
class RowAddConnector;
class BlueprintDetailsAddConnector;

class TableInteractNewRowCreationWizardController : public QObject
{
    Q_OBJECT
public:
    TableInteractNewRowCreationWizardController(
        MainTable *tableView,
        TableDataModel *tableModel,
        RowAddConnector *rowAddConnector,
        BlueprintDetailsAddConnector *blueprintDetailsAddConnector,
        std::shared_mutex *currentTableMutex,
        std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
        int *currentNodeId,
        QObject *parent = nullptr
    );

public slots:
    void handleRowAddRequested();

private:
    void createNewRowforCurrentTable();
    void createBlueprintDetailsRow();
    void clearPendingFileUploadState();

    MainTable *m_tableView = nullptr;
    TableDataModel *m_tableModel = nullptr;
    RowAddConnector *m_rowAddConnector = nullptr;
    BlueprintDetailsAddConnector *m_blueprintDetailsAddConnector = nullptr;
    std::shared_mutex *m_currentTableMutex = nullptr;
    std::pair<QString, QVector<ColumnDescriptor>> *m_currentTableData = nullptr;
    int *m_currentNodeId = nullptr;
    bool m_fileUploadFlowInProgress = false;
    QString m_pendingFileCorrelationId;
    QString m_pendingFileTable;
    QVector<FileEntry> m_pendingSelectedFiles;
    qint64 m_pendingSelectedFilesBytes = 0;
};
