#include "TableInteract.h"

#include "Lan/CellUpdateConnector.h"
#include "Lan/BlueprintRecipientConnector.h"
#include "Lan/BlueprintDetailsAddConnector.h"
#include "Lan/BlueprintUpdateConnector.h"
#include "Lan/ChangeVersionTechProcessFileConnector.h"
#include "Lan/ImageRecipientConnector.h"
#include "Lan/TechProcessFilesDownloadConnector.h"
#include "Lan/FindByIdConnector.h"
#include "Lan/RowAddConnector.h"
#include "Lan/RowDeleteConnector.h"
#include "Lan/TableFillerConnector.h"
#include "Lan/TableDataConnector.h"
#include "Table/HeaderTable.h"
#include "Table/MainTable.h"
#include "Table/TableDataModel.h"
#include "Table/FilterDialog.h"
#include "TableInteract/TableInteractCellEditingAndContextMenuWorkflowController.h"
#include "TableInteract/TableInteractImageRequestAndClipboardIntegrationController.h"
#include "TableInteract/TableInteractNewRowCreationWizardController.h"
#include "TableInteract/TableInteractPaginationFilteringAndDataRequestController.h"
#include "TableInteract/TableInteractTableStructureAndViewConfigurationController.h"

#include <mutex>

TableInteract::TableInteract(MainTable *tableView, QObject *parent)
    : QObject(parent), tableView(tableView)
{
    // tableModel создаётся с parent = this, Qt автоматически удалит его при разрушении TableInteract
    tableModel = new TableDataModel(this);

    tableFillerConnector = new TableFillerConnector(this);
    rowAddConnector = new RowAddConnector(this);
    tableDataConnector = new TableDataConnector(this);
    findByIdConnector = new FindByIdConnector(this);
    cellUpdateConnector = new CellUpdateConnector(this);
    rowDeleteConnector = new RowDeleteConnector(this);
    rowAddConnector->setDialogParent(tableView);
    cellUpdateConnector->setDialogParent(tableView);
    rowDeleteConnector->setDialogParent(tableView);
    imageRecipientConnector = new ImageRecipientConnector(this);
    blueprintRecipientConnector = new BlueprintRecipientConnector(this);
    blueprintRecipientConnector->setDialogParent(tableView);
    blueprintUpdateConnector = new BlueprintUpdateConnector(this);
    blueprintDetailsAddConnector = new BlueprintDetailsAddConnector(this);
    changeVersionTechProcessFileConnector = new ChangeVersionTechProcessFileConnector(this);
    techProcessFilesDownloadConnector = new TechProcessFilesDownloadConnector(this);
    techProcessFilesDownloadConnector->setDialogParent(tableView);

    filterDialog = new FilterDialog(tableView);

    tableStructureController = new TableInteractTableStructureAndViewConfigurationController(
        tableView,
        tableModel,
        tableDataConnector,
        &mut_for_current_table,
        &currentTableData,
        &m_currentNodeId,
        &m_requestSeq,
        this
    );

    paginationFilteringController = new TableInteractPaginationFilteringAndDataRequestController(
        tableView,
        tableModel,
        tableDataConnector,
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
        blueprintRecipientConnector,
        blueprintUpdateConnector,
        changeVersionTechProcessFileConnector,
        techProcessFilesDownloadConnector,
        imageRequestController,
        &mut_for_current_table,
        &currentTableData,
        &m_currentNodeId,
        &m_forceNextDataRequest,
        this
    );
    tableStructureController->setCellEditingController(cellEditingController);

    newRowWizardController = new TableInteractNewRowCreationWizardController(
        tableView,
        tableModel,
        rowAddConnector,
        blueprintDetailsAddConnector,
        &mut_for_current_table,
        &currentTableData,
        &m_currentNodeId,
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

    if (nodeId == 10000) return;
    emit tableActivated(nodeId);

    if (nodeId == m_currentNodeId && m_tableStructureLoading) {
        // Повторный клик во время загрузки структуры не должен отправлять
        // запрос строк по старой/пустой структуре и не отменяет текущий переход.
        return;
    }

    if (!m_skipFindSeqBumpOnTableInit) {
        // Внешнее переключение/обновление таблицы отменяет ещё не завершившийся поиск.
        ++m_findSeq;
    }

    if (m_pendingFindActive && m_pendingFindNodeId != nodeId) {
        clearPendingFindContext();
    }
    if (m_pendingDrillDownActive && m_pendingDrillDownRequest.targetNodeId != nodeId) {
        clearPendingDrillDownContext();
    }

    // Если пользователь кликнул ту же таблицу повторно — это "refresh":
    // не трогаем колонки, просто заново запрашиваем текущий диапазон.
    if (nodeId == m_currentNodeId) {
        if (m_tableStructureReady && isCurrentTableStructureReady()) {
            m_forceNextDataRequest = true;
            emit requestEmitCurrentRange();
            return;
        }
        // Загрузка структуры завершилась ошибкой — пробуем загрузить её заново.
    }

    tableModel->clear();
    {
        std::unique_lock<std::shared_mutex> lock(mut_for_current_table);
        currentTableData = std::make_pair(QString(), QVector<ColumnDescriptor>());
    }
    m_tableStructureReady = false;
    m_tableStructureLoading = true;
    m_currentNodeId = nodeId;

    paginationFilteringController->resetFiltersForNewTable();
    m_forceNextDataRequest = true;

    const auto seq = ++m_requestSeq;
    if (m_pendingFindActive && m_pendingFindNodeId == nodeId) {
        m_pendingFindTableRequestSeq = seq;
    }
    if (m_pendingDrillDownActive && m_pendingDrillDownRequest.targetNodeId == nodeId) {
        m_pendingDrillDownTableRequestSeq = seq;
    }
    tableFillerConnector->requestDataAboutTable(nodeId, seq);
}

void TableInteract::addRowFromButton()
{
    if (!isCurrentTableStructureReady()) {
        return;
    }
    newRowWizardController->handleRowAddRequested();
}

void TableInteract::showFiltersDlg()
{
    if (!isCurrentTableStructureReady()) {
        return;
    }
    paginationFilteringController->showFiltersDlg();
}

void TableInteract::findByIdRequested(const QString &idText)
{
    if (!findByIdConnector) {
        return;
    }

    clearPendingFindContext();
    clearPendingDrillDownContext();
    const quint64 findSeq = ++m_findSeq;

    const QString trimmed = idText.trimmed();
    if (trimmed.isEmpty()) {
        emit infoMessageChanged(QStringLiteral("Введите ID для поиска"), true);
        return;
    }
    bool ok = false;
    const qint64 id = trimmed.toLongLong(&ok);
    if (!ok || id <= 0) {
        emit infoMessageChanged(QStringLiteral("Некорректный ID"), true);
        return;
    }
    emit infoMessageChanged(QStringLiteral("Поиск ID %1...").arg(id), false);
    findByIdConnector->requestFindById(id, findSeq);
}

void TableInteract::executeDrillDown(const DrillDownRequest &request)
{
    if (request.targetNodeId <= 0 || !paginationFilteringController) {
        return;
    }

    clearPendingFindContext();
    // Переход по drill-down отменяет ещё не завершившийся поиск.
    ++m_findSeq;

    if (request.targetNodeId != m_currentNodeId) {
        m_pendingDrillDownActive = true;
        m_pendingDrillDownRequest = request;
        m_pendingDrillDownTableRequestSeq = 0;
        tableInitializer(request.targetNodeId);
        return;
    }

    if (!isCurrentTableStructureReady()) {
        m_pendingDrillDownActive = true;
        m_pendingDrillDownRequest = request;
        if (m_tableStructureLoading) {
            m_pendingDrillDownTableRequestSeq = m_requestSeq;
            return;
        }
        m_pendingDrillDownTableRequestSeq = 0;
        tableInitializer(request.targetNodeId);
        return;
    }

    paginationFilteringController->applyOneShotEqualsFilters(request.equalsFilters);
    clearPendingDrillDownContext();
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
                this, [this](int logicalIndex, bool addToRight, TableColumnType columnType, const QString &columnName) {
                    if (!isCurrentTableStructureReady()) {
                        return;
                    }
                    tableStructureController->handleHeaderAddRequested(logicalIndex, addToRight, columnType, columnName);
                });
        connect(header, &CustomHeaderView::headerDeleteRequested,
                tableStructureController, &TableInteractTableStructureAndViewConfigurationController::handleHeaderDeleteRequested);
        connect(header, &CustomHeaderView::headerRenameRequested,
                this, [this](int logicalIndex, const QString &newName) {
                    if (!isCurrentTableStructureReady()) {
                        return;
                    }
                    tableStructureController->handleHeaderRenameRequested(logicalIndex, newName);
                });
        connect(header, &CustomHeaderView::headerColumnClicked,
                paginationFilteringController, &TableInteractPaginationFilteringAndDataRequestController::handleHeaderSortClicked);
    }

    if (RowHeaderView *rowHeader = tableView->getRowHeader()) {
        connect(rowHeader, &RowHeaderView::rowAddRequested,
                this, [this]() {
                    if (!isCurrentTableStructureReady()) {
                        return;
                    }
                    newRowWizardController->handleRowAddRequested();
                });
        connect(rowHeader, &RowHeaderView::rowDeleteRequested,
                this, [this](int logicalIndex) {
                    if (!isCurrentTableStructureReady()) {
                        return;
                    }
                    cellEditingController->handleRowDeleteRequested(logicalIndex);
                });
    }

    connect(tableView, &MainTable::editCellRequested,
            this, [this](const QModelIndex &index) {
                if (!isCurrentTableStructureReady()) {
                    return;
                }
                cellEditingController->determineCellType(index);
            });
    connect(tableView, &MainTable::cellLeftClicked,
            this, [this](const QModelIndex &index) {
                if (!isCurrentTableStructureReady()) {
                    return;
                }
                cellEditingController->handleCellLeftClick(index);
            });
    connect(tableView, &MainTable::cellLeftDoubleClicked,
            this, [this](const QModelIndex &index) {
                if (!isCurrentTableStructureReady()) {
                    return;
                }
                cellEditingController->handleCellLeftDoubleClick(index);
            });
    connect(tableView, &MainTable::cellRightClicked,
            this, [this](const QModelIndex &index, const QPoint &globalPos) {
                if (!isCurrentTableStructureReady()) {
                    return;
                }
                cellEditingController->handleCellRightClick(index, globalPos);
            });

    if (tableFillerConnector) {
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsReceived,
                this, &TableInteract::onTableColumnsReceivedState);
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsReceived,
                tableStructureController, &TableInteractTableStructureAndViewConfigurationController::handleTableColumnsReceived);
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsError,
                this, &TableInteract::onTableColumnsErrorState);
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsError,
                this, &TableInteract::onTableColumnsErrorForFind);
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsError,
                this, &TableInteract::onTableColumnsErrorForDrillDown);
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsError,
                tableStructureController, &TableInteractTableStructureAndViewConfigurationController::handleTableColumnsError);
    }

    if (tableDataConnector) {
        connect(tableDataConnector, &TableDataConnector::tableDataReceived,
                paginationFilteringController, &TableInteractPaginationFilteringAndDataRequestController::handleTableDataReceived);
        connect(tableDataConnector, &TableDataConnector::tableDataError,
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

    if (findByIdConnector) {
        connect(findByIdConnector, &FindByIdConnector::findResolved,
                this, &TableInteract::onFindResolved);
        connect(findByIdConnector, &FindByIdConnector::findError,
                this, &TableInteract::onFindError);
    }

    if (rowAddConnector) {
        connect(rowAddConnector, &RowAddConnector::blueprintUploadBusyChanged,
                this, &TableInteract::blueprintUploadBusyChanged);
        connect(rowAddConnector, &RowAddConnector::blueprintUploadProgress,
                this, &TableInteract::blueprintUploadProgress);
        connect(rowAddConnector, &RowAddConnector::rowAddError,
                this, [this](const QString &message) {
                    emit infoMessageChanged(
                        message.trimmed().isEmpty()
                            ? QStringLiteral("Ошибка добавления строки")
                            : message.trimmed(),
                        true
                    );
                });
        connect(rowAddConnector, &RowAddConnector::techProcessFilesUploadBusyChanged,
                this, &TableInteract::techProcessFilesUploadBusyChanged);
        connect(rowAddConnector, &RowAddConnector::techProcessFilesUploadProgress,
                this, &TableInteract::techProcessFilesUploadProgress);
    }
    if (blueprintRecipientConnector) {
        connect(blueprintRecipientConnector, &BlueprintRecipientConnector::downloadBusyChanged,
                this, &TableInteract::blueprintDownloadBusyChanged);
        connect(blueprintRecipientConnector, &BlueprintRecipientConnector::downloadProgress,
                this, &TableInteract::blueprintDownloadProgress);
        connect(blueprintRecipientConnector, &BlueprintRecipientConnector::downloadError,
                this, [this](const QString &message, qint64 globalId) {
                    emit infoMessageChanged(
                        QStringLiteral("Ошибка скачивания чертежа для global_id %1: %2").arg(globalId).arg(message),
                        true
                    );
                });
    }
    if (techProcessFilesDownloadConnector) {
        connect(techProcessFilesDownloadConnector, &TechProcessFilesDownloadConnector::downloadBusyChanged,
                this, &TableInteract::techProcessFilesDownloadBusyChanged);
        connect(techProcessFilesDownloadConnector, &TechProcessFilesDownloadConnector::downloadProgress,
                this, &TableInteract::techProcessFilesDownloadProgress);
        connect(techProcessFilesDownloadConnector, &TechProcessFilesDownloadConnector::downloadError,
                this, [this](const QString &message) {
                    emit infoMessageChanged(
                        message.isEmpty() ? QStringLiteral("Ошибка скачивания файлов техпроцесса") : message,
                        true
                    );
                });
        connect(techProcessFilesDownloadConnector, &TechProcessFilesDownloadConnector::downloadFinished,
                this, [this](const QString &summary) {
                    emit infoMessageChanged(summary, false);
                });
    }
    if (blueprintUpdateConnector) {
        connect(blueprintUpdateConnector, &BlueprintUpdateConnector::uploadStarted,
                this, [this](qint64) { emit blueprintUpdateUploadBusyChanged(true); });
        connect(blueprintUpdateConnector, &BlueprintUpdateConnector::uploadProgress,
                this, [this](qint64, qint64 sent, qint64 total) { emit blueprintUpdateUploadProgress(sent, total); });
        connect(blueprintUpdateConnector, &BlueprintUpdateConnector::uploadFinished,
                this, &TableInteract::onBlueprintUpdateFinished);
        connect(blueprintUpdateConnector, &BlueprintUpdateConnector::uploadFinished,
                this, [this](qint64, bool, const QString &) {
                    emit blueprintUpdateUploadBusyChanged(false);
                    emit blueprintUpdateUploadProgress(0, 0);
                });
    }
    if (blueprintDetailsAddConnector) {
        connect(blueprintDetailsAddConnector, &BlueprintDetailsAddConnector::uploadStarted,
                this, [this](qint64) { emit blueprintUploadBusyChanged(true); });
        connect(blueprintDetailsAddConnector, &BlueprintDetailsAddConnector::uploadProgress,
                this, [this](qint64, qint64 sent, qint64 total) { emit blueprintUploadProgress(sent, total); });
        connect(blueprintDetailsAddConnector, &BlueprintDetailsAddConnector::uploadFinished,
                this, &TableInteract::onBlueprintDetailsAddFinished);
        connect(blueprintDetailsAddConnector, &BlueprintDetailsAddConnector::uploadFinished,
                this, [this](qint64, bool, const QString &) {
                    emit blueprintUploadBusyChanged(false);
                    emit blueprintUploadProgress(0, 0);
                });
    }

    connect(paginationFilteringController, &TableInteractPaginationFilteringAndDataRequestController::totalCountChanged,
            this, &TableInteract::totalCountChanged);
    connect(paginationFilteringController, &TableInteractPaginationFilteringAndDataRequestController::requestResetToFirstPage,
            this, &TableInteract::requestResetToFirstPage);
    connect(tableStructureController, &TableInteractTableStructureAndViewConfigurationController::requestResetToFirstPage,
            this, &TableInteract::requestResetToFirstPage);
    connect(cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::requestEmitCurrentRange,
            this, &TableInteract::requestEmitCurrentRange);
    connect(cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::infoMessageRequested,
            this, &TableInteract::infoMessageChanged);
    connect(cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::techProcessFilesEditUploadBusyChanged,
            this, &TableInteract::techProcessFilesEditUploadBusyChanged);
    connect(cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::techProcessFilesEditUploadProgress,
            this, &TableInteract::techProcessFilesEditUploadProgress);
    connect(tableStructureController, &TableInteractTableStructureAndViewConfigurationController::blueprintIconClicked,
            cellEditingController, &TableInteractCellEditingAndContextMenuWorkflowController::handleBlueprintIconClicked);
    connect(tableStructureController, &TableInteractTableStructureAndViewConfigurationController::drillDownRequested,
            this, &TableInteract::requestOpenDrillDownWindow);
}

void TableInteract::onBlueprintUpdateFinished(qint64 globalId, bool success, const QString &errorText)
{
    Q_UNUSED(globalId);
    if (success) {
        m_forceNextDataRequest = true;
        emit requestEmitCurrentRange();
    } else {
        emit infoMessageChanged(
            errorText.isEmpty() ? QStringLiteral("Ошибка обновления чертежа") : errorText,
            true
        );
    }
}

void TableInteract::onBlueprintDetailsAddFinished(qint64 detailGlobalId, bool success, const QString &errorText)
{
    Q_UNUSED(detailGlobalId);
    if (success) {
        m_forceNextDataRequest = true;
        emit requestEmitCurrentRange();
    } else {
        emit infoMessageChanged(
            errorText.isEmpty() ? QStringLiteral("Ошибка добавления чертежа") : errorText,
            true
        );
    }
}

void TableInteract::clearPendingFindContext()
{
    m_pendingFindActive = false;
    m_pendingFindId = 0;
    m_pendingFindNodeId = 0;
    m_pendingFindSeq = 0;
    m_pendingFindTableRequestSeq = 0;
}

void TableInteract::clearPendingDrillDownContext()
{
    m_pendingDrillDownActive = false;
    m_pendingDrillDownRequest = DrillDownRequest{};
    m_pendingDrillDownTableRequestSeq = 0;
}

bool TableInteract::isCurrentTableStructureReady()
{
    if (!m_tableStructureReady || m_tableStructureLoading) {
        return false;
    }
    std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
    return !currentTableData.second.isEmpty();
}

void TableInteract::onTableColumnsReceivedState(
    int nodeId,
    const QString &table,
    const QVector<ColumnDescriptor> &columns,
    quint64 requestSeq
)
{
    Q_UNUSED(table);
    Q_UNUSED(columns);

    if (requestSeq != m_requestSeq || nodeId != m_currentNodeId) {
        // Устаревший ответ по структуре таблицы.
        return;
    }

    {
        std::unique_lock<std::shared_mutex> lock(mut_for_current_table);
        currentTableData = std::make_pair(QString(), QVector<ColumnDescriptor>());
    }
    m_tableStructureLoading = false;
    m_tableStructureReady = true;

    // Фильтры перехода (поиск/drill-down) применяем до того, как контроллер
    // структуры попросит пагинацию запросить строки. Тогда первый же запрос
    // строк нового перехода уйдёт уже с нужным one-shot фильтром.
    if (m_pendingFindActive) {
        if (m_pendingFindNodeId != nodeId || m_pendingFindSeq < m_findSeq) {
            clearPendingFindContext();
        } else if (m_pendingFindTableRequestSeq == 0 || m_pendingFindTableRequestSeq == requestSeq) {
            const qint64 id = m_pendingFindId;
            if (paginationFilteringController) {
                paginationFilteringController->applyOneShotFilterByGlobalId(id);
                clearPendingFindContext();
                emit infoMessageChanged(
                    QStringLiteral("ID %1 найден, применён фильтр по global_id").arg(id),
                    false
                );
            } else {
                clearPendingFindContext();
                emit infoMessageChanged(
                    QStringLiteral("Ошибка поиска: контроллер фильтрации недоступен"),
                    true
                );
            }
        }
    }

    if (m_pendingDrillDownActive) {
        if (m_pendingDrillDownRequest.targetNodeId != nodeId) {
            clearPendingDrillDownContext();
        } else if (m_pendingDrillDownTableRequestSeq == 0
                   || m_pendingDrillDownTableRequestSeq == requestSeq) {
            if (paginationFilteringController) {
                paginationFilteringController->applyOneShotEqualsFilters(
                    m_pendingDrillDownRequest.equalsFilters
                );
            }
            clearPendingDrillDownContext();
        }
    }
}

void TableInteract::onTableColumnsErrorState(const QString &message)
{
    Q_UNUSED(message);

    if (!m_tableStructureLoading) {
        return;
    }
    m_tableStructureLoading = false;
    m_tableStructureReady = false;
    std::unique_lock<std::shared_mutex> lock(mut_for_current_table);
    currentTableData = std::make_pair(QString(), QVector<ColumnDescriptor>());
}

void TableInteract::onFindResolved(qint64 globalId, bool exists, int nodeId, quint64 findSeq)
{
    if (findSeq != m_findSeq) {
        return;
    }

    if (!exists) {
        clearPendingFindContext();
        emit infoMessageChanged(QStringLiteral("ID %1 не найден").arg(globalId), true);
        return;
    }

    if (nodeId <= 0) {
        clearPendingFindContext();
        emit infoMessageChanged(QStringLiteral("Ошибка поиска: сервер вернул некорректный nodeId"), true);
        return;
    }

    if (nodeId != m_currentNodeId) {
        m_pendingFindActive = true;
        m_pendingFindId = globalId;
        m_pendingFindNodeId = nodeId;
        m_pendingFindSeq = findSeq;
        m_pendingFindTableRequestSeq = 0;

        emit infoMessageChanged(
            QStringLiteral("ID %1 найден, переключаемся на таблицу %2").arg(globalId).arg(nodeId),
            false
        );
        const bool prevSkip = m_skipFindSeqBumpOnTableInit;
        m_skipFindSeqBumpOnTableInit = true;
        tableInitializer(nodeId);
        m_skipFindSeqBumpOnTableInit = prevSkip;
        return;
    }

    if (!isCurrentTableStructureReady()) {
        m_pendingFindActive = true;
        m_pendingFindId = globalId;
        m_pendingFindNodeId = nodeId;
        m_pendingFindSeq = findSeq;
        if (m_tableStructureLoading) {
            m_pendingFindTableRequestSeq = m_requestSeq;
            return;
        }
        m_pendingFindTableRequestSeq = 0;
        const bool prevSkip = m_skipFindSeqBumpOnTableInit;
        m_skipFindSeqBumpOnTableInit = true;
        tableInitializer(nodeId);
        m_skipFindSeqBumpOnTableInit = prevSkip;
        return;
    }

    if (paginationFilteringController) {
        paginationFilteringController->applyOneShotFilterByGlobalId(globalId);
    }
    clearPendingFindContext();
    emit infoMessageChanged(
        QStringLiteral("ID %1 найден, применён фильтр по global_id").arg(globalId),
        false
    );
}

void TableInteract::onFindError(QString message, quint64 findSeq)
{
    if (findSeq != m_findSeq) {
        return;
    }
    clearPendingFindContext();
    if (message.trimmed().isEmpty()) {
        message = QStringLiteral("Неизвестная ошибка поиска");
    }
    emit infoMessageChanged(QStringLiteral("Ошибка поиска: %1").arg(message), true);
}

void TableInteract::onTableColumnsErrorForFind(const QString &message)
{
    if (!m_pendingFindActive) {
        return;
    }
    if (m_pendingFindSeq < m_findSeq) {
        clearPendingFindContext();
        return;
    }
    clearPendingFindContext();
    QString txt = message.trimmed();
    if (txt.isEmpty()) {
        txt = QStringLiteral("не удалось загрузить структуру таблицы");
    }
    emit infoMessageChanged(QStringLiteral("Ошибка загрузки таблицы для поиска: %1").arg(txt), true);
}

void TableInteract::onTableColumnsErrorForDrillDown(const QString &message)
{
    Q_UNUSED(message);

    if (!m_pendingDrillDownActive) {
        return;
    }
    clearPendingDrillDownContext();
}
