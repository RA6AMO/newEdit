#pragma once
#include <QObject>
#include <QModelIndex>
#include <QByteArray>
#include <QString>
#include <QVector>
#include <QPoint>
#include <QSet>
#include <QtGlobal>

#include <shared_mutex>
#include <utility>

#include "Table/TableColumnType.h"
#include "Table/FilterDialog.h"

class MainTable;
class TableDataModel;
class TableFillerConnector;
class RowFillerConnector;
class CellUpdateConnector;
class RowDeleteConnector;
class ImageRecipientConnector;
class QImage;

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

    // Приходит из PageTable: уже готовые offset/limit для запроса.
    void onRangeChanged(int offset, int limit, int page, int rowsPerPage);

signals:
    // Передаём в PageTable количество подходящих строк (totalCount), пришедшее с сервера.
    void totalCountChanged(qint64 totalCount);

    // Управление пагинацией (PageTable живёт в MainWindow, поэтому общаемся сигналами).
    // Просим сброситься на 1 страницу и эмитнуть rangeChanged.
    void requestResetToFirstPage();
    // Просим просто эмитнуть текущий rangeChanged без изменения состояния.
    void requestEmitCurrentRange();

private slots:
    void determineCellType(const QModelIndex &index);
    void handleCellLeftClick(const QModelIndex &index);
    void handleCellLeftDoubleClick(const QModelIndex &index);
    void handleCellRightClick(const QModelIndex &index, const QPoint &globalPos);
    void handleHeaderAddRequested(int logicalIndex, bool addToRight, TableColumnType columnType, const QString &columnName);
    void handleHeaderDeleteRequested(int logicalIndex);
    void handleHeaderRenameRequested(int logicalIndex, const QString &newName);
    void handleRowAddRequested();
    void handleRowDeleteRequested(int logicalIndex);

    void handleTableColumnsReceived(int nodeId, const QString &table, const QVector<ColumnDescriptor> &columns, quint64 requestSeq);
    void handleTableColumnsError(const QString &message);
    void handleButtonDelegateClick(const QString &tableName, const QString &dbName, const QModelIndex &index);

    void handleDataRequest(QVector<FilterDialog::FilterSpec> filters);
    void handleTableDataReceived(int nodeId,
                                 const QVector<QVector<QVariant>> &rows,
                                 qint64 total,
                                 int offset,
                                 int limit,
                                 quint64 requestSeq);
    void handleTableDataError(const QString &message);
    void handleCellUpdateOk(quint64 rowId, const QString &dbName);
    void handleCellUpdateError(const QString &message);
    void handleRowDeleteOk(quint64 rowId);
    void handleRowDeleteError(const QString &message);
    void handleRowRestoreOk(quint64 rowId);
    void handleRowRestoreError(const QString &message);

    void onImagePartReceived(int nodeId,
                             quint64 rowId,
                             bool small,
                             const QString &dbName,
                             const QString &reason,
                             const QImage &image,
                             const QString &linkName,
                             const QString &linkUrl,
                             quint64 requestSeq);
    void onImageReceived(int nodeId, quint64 rowId, bool small, quint64 requestSeq);
    void handleImagesError(const QString &message);

private:
    TableDataModel *tableModel;
    MainTable *tableView;
    TableFillerConnector *tableFillerConnector;
    RowFillerConnector *rowFillerConnector;
    CellUpdateConnector *cellUpdateConnector;
    RowDeleteConnector *rowDeleteConnector;
    ImageRecipientConnector *imageRecipientConnector;
    FilterDialog *filterDialog;
    std::shared_mutex mut_for_current_table;

    void setupConnections();
    void createNewRowforCurrentTable();
    void tableDataInitializer();
    void applyInitialColumnSizing();
    void applyRowMinHeight();
    void recalculateRowHeights();
    bool getColumnTypeForIndex(const QModelIndex &index, TableColumnType &outType, ColumnDescriptor *outDesc = nullptr);
    bool getRowIdForIndex(const QModelIndex &index, quint64 &outRowId);

    std::pair<QString,QVector<ColumnDescriptor>> currentTableData;


    quint64 m_requestSeq = 0;
    quint64 m_dataRequestSeq = 0;
    int m_currentNodeId = -1;

    // Последние параметры выборки (для повторного запроса при смене фильтров).
    int m_offset = 0;
    int m_limit = 0;

    // Последние применённые фильтры (для повторного запроса при смене страницы/лимита).
    QVector<FilterDialog::FilterSpec> m_lastFilters;

    // Если true — следующий rangeChanged обязан отправить запрос, даже если дедуп совпал.
    bool m_forceNextDataRequest = false;

    // Дедуп последнего фактически отправленного запроса /table/data/get.
    int m_lastReqNodeId = -1;
    int m_lastReqOffset = -1;
    int m_lastReqLimit = -1;
    QString m_lastReqFiltersKey;

    QSet<quint64> m_copyImagePendingRowIds;
};
