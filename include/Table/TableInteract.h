#pragma once
#include <QObject>
#include <QModelIndex>
#include <QByteArray>
#include <QString>
#include <QVector>
#include <QPoint>
#include <QtGlobal>

#include <shared_mutex>
#include <utility>

#include "Table/DrillDownRequest.h"
#include "Table/TableColumnType.h"

class MainTable;
class TableDataModel;
class TableFillerConnector;
class RowAddConnector;
class TableDataConnector;
class FindByIdConnector;
class CellUpdateConnector;
class RowDeleteConnector;
class ImageRecipientConnector;
class BlueprintRecipientConnector;
class BlueprintUpdateConnector;
class BlueprintDetailsAddConnector;
class ChangeVersionTechProcessFileConnector;
class TechProcessFilesDownloadConnector;
class FilterDialog;
class TableInteractTableStructureAndViewConfigurationController;
class TableInteractPaginationFilteringAndDataRequestController;
class TableInteractCellEditingAndContextMenuWorkflowController;
class TableInteractImageRequestAndClipboardIntegrationController;
class TableInteractNewRowCreationWizardController;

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
    void findByIdRequested(const QString &idText);
    void executeDrillDown(const DrillDownRequest &request);

    // Приходит из PageTable: уже готовые offset/limit для запроса.
    void onRangeChanged(int offset, int limit, int page, int rowsPerPage);

signals:
    void tableActivated(int nodeId);
    // Передаём в PageTable количество подходящих строк (totalCount), пришедшее с сервера.
    void totalCountChanged(qint64 totalCount);

    // Управление пагинацией (PageTable живёт в MainWindow, поэтому общаемся сигналами).
    // Просим сброситься на 1 страницу и эмитнуть rangeChanged.
    void requestResetToFirstPage();
    // Просим просто эмитнуть текущий rangeChanged без изменения состояния.
    void requestEmitCurrentRange();
    void infoMessageChanged(const QString &message, bool isError);
    void requestOpenDrillDownWindow(const DrillDownRequest &request);
    void blueprintUploadBusyChanged(bool busy);
    void blueprintUploadProgress(qint64 sent, qint64 total);
    void blueprintDownloadBusyChanged(bool busy);
    void blueprintDownloadProgress(qint64 sent, qint64 total);
    void blueprintUpdateUploadBusyChanged(bool busy);
    void blueprintUpdateUploadProgress(qint64 sent, qint64 total);
    void techProcessFilesUploadBusyChanged(bool busy);
    void techProcessFilesUploadProgress(qint64 sent, qint64 total);
    void techProcessFilesEditUploadBusyChanged(bool busy);
    void techProcessFilesEditUploadProgress(qint64 sent, qint64 total);
    void techProcessFilesDownloadBusyChanged(bool busy);
    void techProcessFilesDownloadProgress(qint64 received, qint64 total);

private:
    TableDataModel *tableModel;
    MainTable *tableView;
    TableFillerConnector *tableFillerConnector;
    RowAddConnector *rowAddConnector;
    TableDataConnector *tableDataConnector;
    FindByIdConnector *findByIdConnector;
    CellUpdateConnector *cellUpdateConnector;
    RowDeleteConnector *rowDeleteConnector;
    ImageRecipientConnector *imageRecipientConnector;
    BlueprintRecipientConnector *blueprintRecipientConnector;
    BlueprintUpdateConnector *blueprintUpdateConnector;
    BlueprintDetailsAddConnector *blueprintDetailsAddConnector;
    ChangeVersionTechProcessFileConnector *changeVersionTechProcessFileConnector;
    TechProcessFilesDownloadConnector *techProcessFilesDownloadConnector;
    FilterDialog *filterDialog;
    TableInteractTableStructureAndViewConfigurationController *tableStructureController;
    TableInteractPaginationFilteringAndDataRequestController *paginationFilteringController;
    TableInteractCellEditingAndContextMenuWorkflowController *cellEditingController;
    TableInteractImageRequestAndClipboardIntegrationController *imageRequestController;
    TableInteractNewRowCreationWizardController *newRowWizardController;
    std::shared_mutex mut_for_current_table;

    void setupConnections();

    std::pair<QString,QVector<ColumnDescriptor>> currentTableData;


    quint64 m_requestSeq = 0;
    int m_currentNodeId = -1;
    quint64 m_findSeq = 0;
    bool m_pendingFindActive = false;
    qint64 m_pendingFindId = 0;
    int m_pendingFindNodeId = 0;
    quint64 m_pendingFindSeq = 0;
    quint64 m_pendingFindTableRequestSeq = 0;
    bool m_pendingDrillDownActive = false;
    DrillDownRequest m_pendingDrillDownRequest;
    quint64 m_pendingDrillDownTableRequestSeq = 0;

    // Если true — следующий rangeChanged обязан отправить запрос, даже если дедуп совпал.
    bool m_forceNextDataRequest = false;
    bool m_tableStructureLoading = false;
    bool m_tableStructureReady = false;
    bool m_skipFindSeqBumpOnTableInit = false;

private:
    void clearPendingFindContext();
    void clearPendingDrillDownContext();
    bool isCurrentTableStructureReady();

private slots:
    void onBlueprintUpdateFinished(qint64 globalId, bool success, const QString &errorText);
    void onBlueprintDetailsAddFinished(qint64 detailGlobalId, bool success, const QString &errorText);
    void onFindResolved(qint64 globalId, bool exists, int nodeId, quint64 findSeq);
    void onFindError(QString message, quint64 findSeq);
    void onTableColumnsReceivedState(int nodeId,
                                     const QString &table,
                                     const QVector<ColumnDescriptor> &columns,
                                     quint64 requestSeq);
    void onTableColumnsErrorState(const QString &message);
    void onTableColumnsErrorForFind(const QString &message);
    void onTableColumnsErrorForDrillDown(const QString &message);
};
