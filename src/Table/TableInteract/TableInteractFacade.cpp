#include "TableInteract.h"

#include "Lan/CellUpdateConnector.h"
#include "Lan/ImageRecipientConnector.h"
#include "Lan/FindByIdConnector.h"
#include "Lan/RowDeleteConnector.h"
#include "Lan/RowFillerConnector.h"
#include "Lan/TableFillerConnector.h"
#include "Table/HeaderTable.h"
#include "Table/MainTable.h"
#include "Table/TableDataModel.h"
#include "Table/FilterDialog.h"
#include "TableInteract/TableInteractCellEditingAndContextMenuWorkflowController.h"
#include "TableInteract/TableInteractImageRequestAndClipboardIntegrationController.h"
#include "TableInteract/TableInteractNewRowCreationWizardController.h"
#include "TableInteract/TableInteractPaginationFilteringAndDataRequestController.h"
#include "TableInteract/TableInteractTableStructureAndViewConfigurationController.h"

TableInteract::TableInteract(MainTable *tableView, QObject *parent)
    : QObject(parent), tableView(tableView)
{
    // tableModel создаётся с parent = this, Qt автоматически удалит его при разрушении TableInteract
    tableModel = new TableDataModel(this);

    tableFillerConnector = new TableFillerConnector(this);
    rowFillerConnector = new RowFillerConnector(this);
    findByIdConnector = new FindByIdConnector(this);
    cellUpdateConnector = new CellUpdateConnector(this);
    rowDeleteConnector = new RowDeleteConnector(this);
    rowFillerConnector->setDialogParent(tableView);
    cellUpdateConnector->setDialogParent(tableView);
    rowDeleteConnector->setDialogParent(tableView);
    imageRecipientConnector = new ImageRecipientConnector(this);

    filterDialog = new FilterDialog(tableView);

    tableStructureController = new TableInteractTableStructureAndViewConfigurationController(
        tableView,
        tableModel,
        rowFillerConnector,
        &mut_for_current_table,
        &currentTableData,
        &m_currentNodeId,
        &m_requestSeq,
        this
    );

    paginationFilteringController = new TableInteractPaginationFilteringAndDataRequestController(
        tableView,
        tableModel,
        rowFillerConnector,
        imageRecipientConnector,
        filterDialog,
        &mut_for_current_table,
        &currentTableData,
        &m_currentNodeId,
        &m_forceNextDataRequest,
        tableStructureController,
        this
    );

    imageRequestController = new TableInteractImageRequestAndClipboardIntegrationController(
        tableView,
        tableModel,
        imageRecipientConnector,
        tableStructureController,
        &mut_for_current_table,
        &currentTableData,
        &m_currentNodeId,
        this
    );

    cellEditingController = new TableInteractCellEditingAndContextMenuWorkflowController(
        tableView,
        tableModel,
        cellUpdateConnector,
        rowDeleteConnector,
        imageRequestController,
        &mut_for_current_table,
        &currentTableData,
        &m_currentNodeId,
        &m_forceNextDataRequest,
        this
    );

    newRowWizardController = new TableInteractNewRowCreationWizardController(
        tableView,
        tableModel,
        rowFillerConnector,
        &mut_for_current_table,
        &currentTableData,
        this
    );

    tableView->setModel(tableModel);

    tableStructureController->applyRowMinHeight();
    setupConnections();
}

TableInteract::~TableInteract()
{
    // Qt удалит все QObject-потомки автоматически
}

void TableInteract::tableInitializer(int nodeId)
{
    if (!tableModel) {
        return;
    }

    // Если пользователь кликнул ту же таблицу повторно — это "refresh":
    // не трогаем колонки, просто заново запрашиваем текущий диапазон.
    if (nodeId == m_currentNodeId) {
        m_forceNextDataRequest = true;
        emit requestEmitCurrentRange();
        return;
    }

    tableModel->clear();
    m_currentNodeId = nodeId;

    paginationFilteringController->resetFiltersForNewTable();
    m_forceNextDataRequest = true;

    const auto seq = ++m_requestSeq;
    tableFillerConnector->requestDataAboutTable(nodeId, seq);
}

void TableInteract::addRowFromButton()
{
    newRowWizardController->handleRowAddRequested();
}

void TableInteract::showFiltersDlg()
{
    paginationFilteringController->showFiltersDlg();
}

void TableInteract::findByIdRequested(const QString &idText)
{
    if (!findByIdConnector) {
        return;
    }
    const QString trimmed = idText.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    bool ok = false;
    const qint64 id = trimmed.toLongLong(&ok);
    if (!ok) {
        return;
    }
    findByIdConnector->requestFindById(id);
}

void TableInteract::onRangeChanged(int offset, int limit, int page, int rowsPerPage)
{
    paginationFilteringController->onRangeChanged(offset, limit, page, rowsPerPage);
}

void TableInteract::setupConnections()
{
    if (!tableView) {
        return;
    }

    if (CustomHeaderView *header = tableView->getCustomHeader()) {
        connect(header, &CustomHeaderView::headerAddRequested,
                tableStructureController, &TableInteractTableStructureAndViewConfigurationController::handleHeaderAddRequested);
        connect(header, &CustomHeaderView::headerDeleteRequested,
                tableStructureController, &TableInteractTableStructureAndViewConfigurationController::handleHeaderDeleteRequested);
        connect(header, &CustomHeaderView::headerRenameRequested,
                tableStructureController, &TableInteractTableStructureAndViewConfigurationController::handleHeaderRenameRequested);
    }

    if (RowHeaderView *rowHeader = tableView->getRowHeader()) {
        connect(rowHeader, &RowHeaderView::rowAddRequested,
                newRowWizardController, &TableInteractNewRowCreationWizardController::handleRowAddRequested);
        connect(rowHeader, &RowHeaderView::rowDeleteRequested,
                tableStructureController, &TableInteractTableStructureAndViewConfigurationController::handleRowDeleteRequested);
    }

    connect(tableView, &MainTable::editCellRequested,
            cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::determineCellType);
    connect(tableView, &MainTable::cellLeftClicked,
            cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleCellLeftClick);
    connect(tableView, &MainTable::cellLeftDoubleClicked,
            cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleCellLeftDoubleClick);
    connect(tableView, &MainTable::cellRightClicked,
            cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleCellRightClick);

    if (tableFillerConnector) {
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsReceived,
                tableStructureController, &TableInteractTableStructureAndViewConfigurationController::handleTableColumnsReceived);
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsError,
                tableStructureController, &TableInteractTableStructureAndViewConfigurationController::handleTableColumnsError);
    }

    if (rowFillerConnector) {
        connect(rowFillerConnector, &RowFillerConnector::tableDataReceived,
                paginationFilteringController, &TableInteractPaginationFilteringAndDataRequestController::handleTableDataReceived);
        connect(rowFillerConnector, &RowFillerConnector::tableDataError,
                paginationFilteringController, &TableInteractPaginationFilteringAndDataRequestController::handleTableDataError);
    }

    if (cellUpdateConnector) {
        connect(cellUpdateConnector, &CellUpdateConnector::cellUpdateOk,
                cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleCellUpdateOk);
        connect(cellUpdateConnector, &CellUpdateConnector::cellUpdateError,
                cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleCellUpdateError);
    }

    if (rowDeleteConnector) {
        connect(rowDeleteConnector, &RowDeleteConnector::rowDeleteOk,
                cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleRowDeleteOk);
        connect(rowDeleteConnector, &RowDeleteConnector::rowDeleteError,
                cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleRowDeleteError);
        connect(rowDeleteConnector, &RowDeleteConnector::rowRestoreOk,
                cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleRowRestoreOk);
        connect(rowDeleteConnector, &RowDeleteConnector::rowRestoreError,
                cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleRowRestoreError);
    }

    if (imageRecipientConnector) {
        connect(imageRecipientConnector, &ImageRecipientConnector::imagesError,
                imageRequestController, &TableInteractImageRequestAndClipboardIntegrationController::handleImagesError);
        connect(imageRecipientConnector, &ImageRecipientConnector::imagePartReceived,
                imageRequestController, &TableInteractImageRequestAndClipboardIntegrationController::onImagePartReceived);
        connect(imageRecipientConnector, &ImageRecipientConnector::imageReceived,
                imageRequestController, &TableInteractImageRequestAndClipboardIntegrationController::onImageReceived);
    }

    if (filterDialog) {
        connect(filterDialog, &FilterDialog::filtersAccepted,
                paginationFilteringController, &TableInteractPaginationFilteringAndDataRequestController::handleDataRequest);
    }

    connect(paginationFilteringController, &TableInteractPaginationFilteringAndDataRequestController::totalCountChanged,
            this, &TableInteract::totalCountChanged);
    connect(paginationFilteringController, &TableInteractPaginationFilteringAndDataRequestController::requestResetToFirstPage,
            this, &TableInteract::requestResetToFirstPage);
    connect(tableStructureController, &TableInteractTableStructureAndViewConfigurationController::requestResetToFirstPage,
            this, &TableInteract::requestResetToFirstPage);
    connect(cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::requestEmitCurrentRange,
            this, &TableInteract::requestEmitCurrentRange);
}
