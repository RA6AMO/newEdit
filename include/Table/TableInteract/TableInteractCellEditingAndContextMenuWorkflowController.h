#pragma once

#include <QObject>
#include <QPoint>
#include <QHash>
#include <QVector>

#include <shared_mutex>
#include <utility>

#include "Table/TableColumnType.h"
#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"

class MainTable;
class TableDataModel;
class CellUpdateConnector;
class RowDeleteConnector;
class BlueprintRecipientConnector;
class BlueprintUpdateConnector;
class ChangeVersionTechProcessFileConnector;
class TechProcessFilesDownloadConnector;
class TableInteractImageRequestAndClipboardIntegrationController;
class QModelIndex;

class TableInteractCellEditingAndContextMenuWorkflowController : public QObject
{
    Q_OBJECT
public:
    TableInteractCellEditingAndContextMenuWorkflowController(
        MainTable *tableView,
        TableDataModel *tableModel,
        CellUpdateConnector *cellUpdateConnector,
        RowDeleteConnector *rowDeleteConnector,
        BlueprintRecipientConnector *blueprintRecipientConnector,
        BlueprintUpdateConnector *blueprintUpdateConnector,
        ChangeVersionTechProcessFileConnector *changeVersionTechProcessFileConnector,
        TechProcessFilesDownloadConnector *techProcessFilesDownloadConnector,
        TableInteractImageRequestAndClipboardIntegrationController *imageRequestController,
        std::shared_mutex *currentTableMutex,
        std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
        int *currentNodeId,
        bool *forceNextDataRequest,
        QObject *parent = nullptr
    );

signals:
    void requestEmitCurrentRange();
    void infoMessageRequested(const QString &message, bool isError);
    void techProcessFilesEditUploadBusyChanged(bool busy);
    void techProcessFilesEditUploadProgress(qint64 sent, qint64 total);

public slots:
    void determineCellType(const QModelIndex &index);
    void handleCellLeftClick(const QModelIndex &index);
    void handleCellLeftDoubleClick(const QModelIndex &index);
    void handleCellRightClick(const QModelIndex &index, const QPoint &globalPos);
    void handleBlueprintIconClicked(const QModelIndex &index);
    void handleTechProcessFileIconClicked(const QModelIndex &index);
    void handleTechProcessFileTextClicked(const QModelIndex &index);
    void handleCellUpdateOk(quint64 rowId, const QString &dbName);
    void handleCellUpdateError(const QString &message);
    void handleRowDeleteRequested(int row);
    void handleRowDeleteOk(quint64 rowId);
    void handleRowDeleteError(const QString &message);
    void handleRowRestoreOk(quint64 rowId);
    void handleRowRestoreError(const QString &message);

private:
    bool getColumnTypeForIndex(const QModelIndex &index, TableColumnType &outType, ColumnDescriptor *outDesc = nullptr);
    bool getColumnValueForIndexByDbName(const QModelIndex &index,
                                        const QString &dbName,
                                        QVariant &outValue,
                                        ColumnDescriptor *outDesc = nullptr);
    bool getRowIdForIndex(const QModelIndex &index, quint64 &outRowId);
    bool getGlobalIdForIndex(const QModelIndex &index, qint64 &outGlobalId);
    bool getBlueprintRequestContextForIndex(const QModelIndex &index,
                                            qint64 &outGlobalId,
                                            qint64 &outBlueprintGlobalId,
                                            bool &outIsSpecificDrawing);
    void openTechProcessFilesEditDialog(quint64 versionId, const QVector<FileEntry> &serverFiles);
    void openTechProcessFilesDownloadDialog(quint64 versionId, const QVector<FileEntry> &serverFiles);
    void submitPendingTechProcessFilesEdit(quint64 versionId);
    void cleanupTechProcessFilesEditStaging(quint64 versionId);

    MainTable *m_tableView = nullptr;
    TableDataModel *m_tableModel = nullptr;
    CellUpdateConnector *m_cellUpdateConnector = nullptr;
    RowDeleteConnector *m_rowDeleteConnector = nullptr;
    BlueprintRecipientConnector *m_blueprintRecipientConnector = nullptr;
    BlueprintUpdateConnector *m_blueprintUpdateConnector = nullptr;
    ChangeVersionTechProcessFileConnector *m_changeVersionTechProcessFileConnector = nullptr;
    TechProcessFilesDownloadConnector *m_techProcessFilesDownloadConnector = nullptr;
    TableInteractImageRequestAndClipboardIntegrationController *m_imageRequestController = nullptr;
    std::shared_mutex *m_currentTableMutex = nullptr;
    std::pair<QString, QVector<ColumnDescriptor>> *m_currentTableData = nullptr;
    int *m_currentNodeId = nullptr;
    bool *m_forceNextDataRequest = nullptr;
    QHash<quint64, FilesDialogResult> m_pendingTechProcessFileEditsByVersionId;
    int m_activeTechProcessFilesEditUploads = 0;
};
