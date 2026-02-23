#pragma once

#include <QObject>
#include <QString>
#include <QVector>

#include <shared_mutex>
#include <utility>

#include "Table/DrillDownRequest.h"
#include "Table/FilterDialog.h"
#include "Table/TableColumnType.h"

class MainTable;
class TableDataModel;
class TableDataConnector;
class ImageRecipientConnector;
class TableInteractTableStructureAndViewConfigurationController;

class TableInteractPaginationFilteringAndDataRequestController : public QObject
{
    Q_OBJECT
public:
    TableInteractPaginationFilteringAndDataRequestController(
        MainTable *tableView,
        TableDataModel *tableModel,
        TableDataConnector *tableDataConnector,
        ImageRecipientConnector *imageRecipientConnector,
        FilterDialog *filterDialog,
        std::shared_mutex *currentTableMutex,
        std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
        int *currentNodeId,
        bool *forceNextDataRequest,
        TableInteractTableStructureAndViewConfigurationController *structureController,
        QObject *parent = nullptr
    );

    void resetFiltersForNewTable();
    void applyOneShotFilterByGlobalId(qint64 id);
    void applyOneShotEqualsFilters(const QVector<DrillDownFilterEquals> &filters);

signals:
    void totalCountChanged(qint64 totalCount);
    void requestResetToFirstPage();

public slots:
    void showFiltersDlg();
    void handleHeaderSortClicked(int logicalIndex);
    void onRangeChanged(int offset, int limit, int page, int rowsPerPage);
    void handleDataRequest(QVector<FilterDialog::FilterSpec> filters);
    void handleTableDataReceived(int nodeId,
                                 const QVector<QVector<QVariant>> &rows,
                                 qint64 total,
                                 int offset,
                                 int limit,
                                 quint64 requestSeq);
    void handleTableDataError(const QString &message);

private:
    MainTable *m_tableView = nullptr;
    TableDataModel *m_tableModel = nullptr;
    TableDataConnector *m_tableDataConnector = nullptr;
    ImageRecipientConnector *m_imageRecipientConnector = nullptr;
    FilterDialog *m_filterDialog = nullptr;
    std::shared_mutex *m_currentTableMutex = nullptr;
    std::pair<QString, QVector<ColumnDescriptor>> *m_currentTableData = nullptr;
    int *m_currentNodeId = nullptr;
    bool *m_forceNextDataRequest = nullptr;
    TableInteractTableStructureAndViewConfigurationController *m_structureController = nullptr;

    quint64 m_dataRequestSeq = 0;
    int m_offset = 0;
    int m_limit = 0;
    QVector<FilterDialog::FilterSpec> m_lastFilters;

    int m_lastReqNodeId = -1;
    int m_lastReqOffset = -1;
    int m_lastReqLimit = -1;
    QString m_lastReqFiltersKey;
    QString m_lastReqSortBy;
    QString m_lastReqSortDir;

    bool m_hasOneShotEqFilters = false;
    QVector<FilterDialog::FilterSpec> m_oneShotEqFilters;
    quint64 m_oneShotRequestSeq = 0;

    QString m_sortBy = QStringLiteral("id");
    QString m_sortDir = QStringLiteral("asc");
};
