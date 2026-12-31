#include "ToolRelations.h"
#include "StockWindow.h"
#include "Domain/CutterTypeRegistry.h"
#include "TableInteract/TableInteractCellEditingAndContextMenuWorkflowController.h"

#include "Dialogs_for_row_add/BlueprintAdd.h"
#include "Dialogs_for_row_add/FilesAdd/FilesTpAddDialog.h"
#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "Lan/BlueprintRecipientConnector.h"
#include "Lan/BlueprintUpdateConnector.h"
#include "Lan/CellUpdateConnector.h"
#include "Lan/ChangeVersionTechProcessFileConnector.h"
#include "Lan/RowDeleteConnector.h"
#include "Lan/TechProcessFilesDownloadConnector.h"
#include "Table/MainTable.h"
#include "Table/TableCellImage.h"
#include "Table/TableDataModel.h"
#include "TableInteract/TableInteractImageRequestAndClipboardIntegrationController.h"

#include <QClipboard>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QGuiApplication>
#include <QMessageBox>
#include <QPushButton>
#include <QMenu>
#include <QStandardPaths>

namespace {

QString normalizeTableName(QString tableName)
{
    tableName = tableName.trimmed().toLower();
    if (tableName.contains(QStringLiteral("."))) {
        tableName = tableName.section(QStringLiteral("."), -1);
    }
    return tableName;
}

bool isServerManagedObjectInterfaceBindingField(const QString &normalizedTableName,
                                                const QString &dbName)
{
    if (normalizedTableName != QStringLiteral("object_interface_binding")) {
        return false;
    }
    return dbName == QStringLiteral("owner_object_type")
        || dbName == QStringLiteral("owner_name")
        || dbName == QStringLiteral("interface_name");
}

bool isEditableViaInterfaceLookup(const QString &normalizedTableName,
                                  const QString &dbName)
{
    return normalizedTableName == QStringLiteral("object_interface_binding")
        && dbName == QStringLiteral("interface_name");
}

} // namespace

TableInteractCellEditingAndContextMenuWorkflowController::TableInteractCellEditingAndContextMenuWorkflowController(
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
    QObject *parent
)
    : QObject(parent)
    , m_tableView(tableView)
    , m_tableModel(tableModel)
    , m_cellUpdateConnector(cellUpdateConnector)
    , m_rowDeleteConnector(rowDeleteConnector)
    , m_blueprintRecipientConnector(blueprintRecipientConnector)
    , m_blueprintUpdateConnector(blueprintUpdateConnector)
    , m_changeVersionTechProcessFileConnector(changeVersionTechProcessFileConnector)
    , m_techProcessFilesDownloadConnector(techProcessFilesDownloadConnector)
    , m_imageRequestController(imageRequestController)
    , m_currentTableMutex(currentTableMutex)
    , m_currentTableData(currentTableData)
    , m_currentNodeId(currentNodeId)
    , m_forceNextDataRequest(forceNextDataRequest)
{
    if (m_changeVersionTechProcessFileConnector) {
        connect(m_changeVersionTechProcessFileConnector,
                &ChangeVersionTechProcessFileConnector::changeVersionFilesLoaded,
                this,
                [this](quint64 versionId, const QVector<FileEntry> &serverFiles, const QString &intent) {
                    if (intent == QStringLiteral("download")) {
                        openTechProcessFilesDownloadDialog(versionId, serverFiles);
                    } else {
                        openTechProcessFilesEditDialog(versionId, serverFiles);
                    }
                });
        connect(m_changeVersionTechProcessFileConnector,
                &ChangeVersionTechProcessFileConnector::changeVersionError,
                this,
                [this](const QString &message) {
                    emit infoMessageRequested(
                        message.trimmed().isEmpty()
                            ? QStringLiteral("Ошибка изменения версии техпроцесса")
                            : message,
                        true);
                });
        connect(m_changeVersionTechProcessFileConnector,
                &ChangeVersionTechProcessFileConnector::versionFilesDeltaUploadStarted,
                this,
                [this](quint64 versionId) {
                    ++m_activeTechProcessFilesEditUploads;
                    if (m_activeTechProcessFilesEditUploads == 1) {
                        emit techProcessFilesEditUploadBusyChanged(true);
                    }
                    emit infoMessageRequested(
                        QStringLiteral("Отправка изменений файлов версии %1...").arg(versionId),
                        false);
                });
        connect(m_changeVersionTechProcessFileConnector,
                &ChangeVersionTechProcessFileConnector::versionFilesDeltaUploadProgress,
                this,
                [this](quint64, qint64 sent, qint64 total) {
                    emit techProcessFilesEditUploadProgress(sent, total);
                });
        connect(m_changeVersionTechProcessFileConnector,
                &ChangeVersionTechProcessFileConnector::versionFilesDeltaUploadFinished,
                this,
                [this](quint64 versionId, bool success, const QString &errorText) {
                    if (m_activeTechProcessFilesEditUploads > 0) {
                        --m_activeTechProcessFilesEditUploads;
                    }
                    if (m_activeTechProcessFilesEditUploads == 0) {
                        emit techProcessFilesEditUploadBusyChanged(false);
                        emit techProcessFilesEditUploadProgress(0, 0);
                    }

                    cleanupTechProcessFilesEditStaging(versionId);
                    m_pendingTechProcessFileEditsByVersionId.remove(versionId);

                    if (success) {
                        const QString warningsText = errorText.trimmed();
                        if (warningsText.isEmpty()) {
                            emit infoMessageRequested(
                                QStringLiteral("Изменения файлов версии %1 успешно отправлены").arg(versionId),
                                false);
                        } else {
                            emit infoMessageRequested(
                                QStringLiteral("Изменения файлов версии %1 успешно отправлены, но есть предупреждения: %2")
                                    .arg(versionId)
                                    .arg(warningsText),
                                false);
                        }
                        return;
                    }

                    const QString text = errorText.trimmed().isEmpty()
                                             ? QStringLiteral("Ошибка изменения файлов версии %1").arg(versionId)
                                             : errorText;
                    emit infoMessageRequested(text, true);
                });
    }
}

void TableInteractCellEditingAndContextMenuWorkflowController::determineCellType(const QModelIndex &index)
{
    if (!m_tableModel || !index.isValid()) {
        return;
    }

    const QVariant cellValue = m_tableModel->data(index, Qt::DisplayRole);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const char *typeName = cellValue.isValid() ? cellValue.metaType().name() : "Invalid";
#else
    const char *typeName = cellValue.isValid() ? cellValue.typeName() : "Invalid";
#endif

    qDebug() << "Тип данных ячейки"
             << QStringLiteral("[%1, %2]").arg(index.row()).arg(index.column())
             << ":" << (cellValue.isNull() ? "Null" : typeName);
}

bool TableInteractCellEditingAndContextMenuWorkflowController::getColumnTypeForIndex(
    const QModelIndex &index,
    TableColumnType &outType,
    ColumnDescriptor *outDesc
)
{
    if (!m_tableModel || !index.isValid() || !m_currentTableMutex || !m_currentTableData) {
        return false;
    }

    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        columns = m_currentTableData->second;
    }

    const int col = index.column();
    if (col < 0 || col >= columns.size()) {
        return false;
    }

    const ColumnDescriptor &desc = columns[col];
    outType = desc.type;
    if (outDesc) {
        *outDesc = desc;
    }
    return true;
}

bool TableInteractCellEditingAndContextMenuWorkflowController::getRowIdForIndex(
    const QModelIndex &index,
    quint64 &outRowId
)
{
    if (!m_tableModel || !index.isValid() || !m_currentTableMutex || !m_currentTableData) {
        return false;
    }

    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        columns = m_currentTableData->second;
    }

    int idColIdx = -1;
    for (int i = 0; i < columns.size(); ++i) {
        if (columns[i].dbName == QStringLiteral("id")) {
            idColIdx = i;
            break;
        }
    }
    if (idColIdx < 0) {
        return false;
    }

    const QModelIndex idIndex = m_tableModel->index(index.row(), idColIdx);
    const QVariant idV = m_tableModel->data(idIndex, Qt::EditRole);
    bool ok = false;
    const quint64 rowId = idV.toULongLong(&ok);
    if (!ok || rowId == 0) {
        return false;
    }
    outRowId = rowId;
    return true;
}

bool TableInteractCellEditingAndContextMenuWorkflowController::getColumnValueForIndexByDbName(
    const QModelIndex &index,
    const QString &dbName,
    QVariant &outValue,
    ColumnDescriptor *outDesc)
{
    if (!m_tableModel || !index.isValid() || !m_currentTableMutex || !m_currentTableData) {
        return false;
    }

    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        columns = m_currentTableData->second;
    }

    int targetColIdx = -1;
    for (int i = 0; i < columns.size(); ++i) {
        if (columns[i].dbName == dbName) {
            targetColIdx = i;
            if (outDesc) {
                *outDesc = columns[i];
            }
            break;
        }
    }
    if (targetColIdx < 0) {
        return false;
    }

    outValue = m_tableModel->data(m_tableModel->index(index.row(), targetColIdx), Qt::EditRole);
    return true;
}

bool TableInteractCellEditingAndContextMenuWorkflowController::getGlobalIdForIndex(
    const QModelIndex &index,
    qint64 &outGlobalId
)
{
    if (!m_tableModel || !index.isValid() || !m_currentTableMutex || !m_currentTableData) {
        return false;
    }

    QString tableName;
    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        tableName = m_currentTableData->first;
        columns = m_currentTableData->second;
    }

    const QString normalizedTableName = tableName.trimmed().toLower().contains(QStringLiteral("."))
        ? tableName.trimmed().toLower().section(QStringLiteral("."), -1)
        : tableName.trimmed().toLower();
    const QString idColumnName = (normalizedTableName == QStringLiteral("blueprint_details"))
        ? QStringLiteral("detail_global_id")
        : QStringLiteral("global_id");

    int globalIdColIdx = -1;
    for (int i = 0; i < columns.size(); ++i) {
        if (columns[i].dbName == idColumnName) {
            globalIdColIdx = i;
            break;
        }
    }
    if (globalIdColIdx < 0) {
        return false;
    }

    const QModelIndex globalIdIndex = m_tableModel->index(index.row(), globalIdColIdx);
    const QVariant globalIdValue = m_tableModel->data(globalIdIndex, Qt::EditRole);
    bool ok = false;
    const qint64 globalId = globalIdValue.toLongLong(&ok);
    if (!ok || globalId <= 0) {
        return false;
    }

    outGlobalId = globalId;
    return true;
}

bool TableInteractCellEditingAndContextMenuWorkflowController::getBlueprintRequestContextForIndex(
    const QModelIndex &index,
    qint64 &outGlobalId,
    qint64 &outBlueprintGlobalId,
    bool &outIsSpecificDrawing
)
{
    outBlueprintGlobalId = 0;
    outIsSpecificDrawing = false;

    if (!getGlobalIdForIndex(index, outGlobalId)) {
        return false;
    }
    if (!m_tableModel || !index.isValid() || !m_currentTableMutex || !m_currentTableData) {
        return false;
    }

    QString tableName;
    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        tableName = m_currentTableData->first;
        columns = m_currentTableData->second;
    }

    const QString normalizedTableName = tableName.trimmed().toLower().contains(QStringLiteral("."))
        ? tableName.trimmed().toLower().section(QStringLiteral("."), -1)
        : tableName.trimmed().toLower();
    if (normalizedTableName != QStringLiteral("blueprint_details")) {
        return true;
    }

    int blueprintGlobalIdColIdx = -1;
    for (int i = 0; i < columns.size(); ++i) {
        if (columns[i].dbName == QStringLiteral("global_id")) {
            blueprintGlobalIdColIdx = i;
            break;
        }
    }
    if (blueprintGlobalIdColIdx < 0) {
        return false;
    }

    const QModelIndex blueprintGlobalIdIndex = m_tableModel->index(index.row(), blueprintGlobalIdColIdx);
    const QVariant blueprintGlobalIdValue = m_tableModel->data(blueprintGlobalIdIndex, Qt::EditRole);
    bool ok = false;
    const qint64 blueprintGlobalId = blueprintGlobalIdValue.toLongLong(&ok);
    if (!ok || blueprintGlobalId <= 0) {
        return false;
    }

    outBlueprintGlobalId = blueprintGlobalId;
    outIsSpecificDrawing = true;
    return true;
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleCellLeftClick(const QModelIndex &index)
{
    TableColumnType type{};
    ColumnDescriptor desc;
    if (!getColumnTypeForIndex(index, type, &desc)) {
        return;
    }

    switch (type) {
    case TableColumnType::Image:
        break;
    case TableColumnType::ButtonDelegate:
    case TableColumnType::CustomDelegate:
    case TableColumnType::Integer:
    case TableColumnType::Double:
    case TableColumnType::Boolean:
    case TableColumnType::Date:
    case TableColumnType::String:
    case TableColumnType::File:
    case TableColumnType::FileWithLink:
    case TableColumnType::Folder:
    case TableColumnType::Link:
    default:
        break;
    }

    qDebug() << "LMB click on cell"
             << "row:" << index.row()
             << "col:" << index.column()
             << "dbName:" << desc.dbName
             << "type:" << static_cast<int>(type);
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleCellLeftDoubleClick(const QModelIndex &index)
{
    TableColumnType type{};
    ColumnDescriptor desc;
    if (!getColumnTypeForIndex(index, type, &desc)) {
        return;
    }

    switch (type) {
    case TableColumnType::Image: {
        if (!m_imageRequestController || !m_tableModel || !m_currentNodeId) {
            break;
        }
        if (*m_currentNodeId < 0 || desc.dbName.isEmpty()) {
            break;
        }

        quint64 rowId = 0;
        if (!getRowIdForIndex(index, rowId)) {
            break;
        }

        m_imageRequestController->requestImageForModalWindow(rowId, desc.dbName);
        break;
    }
    case TableColumnType::ButtonDelegate:
    case TableColumnType::CustomDelegate:
    case TableColumnType::Integer:
    case TableColumnType::Double:
    case TableColumnType::Boolean:
    case TableColumnType::Date:
    case TableColumnType::String:
    case TableColumnType::File:
    case TableColumnType::FileWithLink:
    case TableColumnType::Folder:
    case TableColumnType::Link:
    default:
        break;
    }

    qDebug() << "LMB double click on cell"
             << "row:" << index.row()
             << "col:" << index.column()
             << "dbName:" << desc.dbName
             << "type:" << static_cast<int>(type);
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleCellRightClick(
    const QModelIndex &index,
    const QPoint &globalPos
)
{
    TableColumnType type{};
    ColumnDescriptor desc;
    if (!getColumnTypeForIndex(index, type, &desc)) {
        return;
    }

    QString tableName;
    if (m_currentTableMutex && m_currentTableData) {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        tableName = m_currentTableData->first;
    }
    const QString normalizedTableName = normalizeTableName(tableName);

    if (type == TableColumnType::File) {
        QMenu menu(m_tableView);
        QAction *downloadAction = menu.addAction(QStringLiteral("Скачать"));
        QAction *editAction = menu.addAction(QStringLiteral("Изменить"));
        const QPersistentModelIndex target(index);
        QAction *picked = menu.exec(globalPos);
        if (!picked || !target.isValid()) {
            return;
        }
        if (picked == downloadAction) {
            quint64 versionId = 0;
            if (!getRowIdForIndex(index, versionId)) {
                emit infoMessageRequested(
                    QStringLiteral("Не удалось определить id для запроса списка файлов"),
                    true);
                return;
            }
            if (!m_changeVersionTechProcessFileConnector) {
                emit infoMessageRequested(
                    QStringLiteral("Коннектор недоступен"),
                    true);
                return;
            }
            m_changeVersionTechProcessFileConnector->requestChangeVersionById(versionId, QStringLiteral("download"));
            return;
        }
        if (picked == editAction) {
            if (normalizedTableName != QStringLiteral("tech_process_versions")) {
                emit infoMessageRequested(
                    QStringLiteral("Изменение версии доступно только в таблице tech_process_versions"),
                    true);
                return;
            }
            quint64 versionId = 0;
            if (!getRowIdForIndex(index, versionId)) {
                emit infoMessageRequested(
                    QStringLiteral("Не удалось определить id версии техпроцесса"),
                    true);
                return;
            }
            if (!m_changeVersionTechProcessFileConnector) {
                emit infoMessageRequested(
                    QStringLiteral("Коннектор изменения версии недоступен"),
                    true);
                return;
            }
            m_changeVersionTechProcessFileConnector->requestChangeVersionById(versionId, QStringLiteral("edit"));
        }
        return;
    }

    switch (type) {
    case TableColumnType::Image:
    case TableColumnType::Blueprint:
    case TableColumnType::Integer:
    case TableColumnType::Double:
    case TableColumnType::Boolean:
    case TableColumnType::Date:
    case TableColumnType::String:
    case TableColumnType::FileWithLink: {
        bool rowIsDeleted = false;
        if (m_tableModel && m_currentTableMutex && m_currentTableData) {
            int isDeletedCol = -1;
            {
                std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
                const auto &columns = m_currentTableData->second;
                for (int i = 0; i < columns.size(); ++i) {
                    if (columns[i].dbName == QStringLiteral("is_deleted")) {
                        isDeletedCol = i;
                        break;
                    }
                }
            }
            if (isDeletedCol >= 0) {
                const QModelIndex isDeletedIndex = m_tableModel->index(index.row(), isDeletedCol);
                const QVariant isDeletedValue = m_tableModel->data(isDeletedIndex, Qt::EditRole);
                if (isDeletedValue.isValid() && !isDeletedValue.isNull()) {
                    rowIsDeleted = isDeletedValue.toBool();
                }
            }
        }

        QMenu menu(m_tableView);
        QAction *copyAction = menu.addAction(QStringLiteral("Копировать"));
        quint64 stockId = 0;
        QAction *stockAction = nullptr;
        QString catalog = normalizedTableName;
        for (const auto &entry : cutterTypeRegistryEntries())
            if (catalog == entry.tableName) catalog = entry.baseTableName;
        const bool detail = catalog == "details_catalog";
        if (!rowIsDeleted && getRowIdForIndex(index,stockId)) {
            if (detail) stockAction = menu.addAction(QStringLiteral("Оснастка для этой детали"));
            else if (isKnownInstrumentTableName(catalog) && catalog != "tool_insert_compatibility_catalog")
                stockAction = menu.addAction(QStringLiteral("Склад • выдача, возврат и история"));
        }
        QAction *relationsAction = nullptr;
        if (stockAction && !detail)
            relationsAction = menu.addAction(QStringLiteral("Интерфейсы и совместимость…"));
        QAction *editAction = nullptr;
        const bool allowEdit = !isServerManagedObjectInterfaceBindingField(normalizedTableName, desc.dbName)
            || isEditableViaInterfaceLookup(normalizedTableName, desc.dbName);
        if (allowEdit && desc.dbName!="qty_in_use" && desc.dbName!="qty_on_stock") {
            editAction = menu.addAction(QStringLiteral("Изменить"));
        }
        QAction *deleteAction = nullptr;
        QAction *restoreAction = nullptr;
        if (rowIsDeleted) {
            restoreAction = menu.addAction(QStringLiteral("Восстановить"));
        } else {
            deleteAction = menu.addAction(QStringLiteral("Удалить"));
        }

        const QPersistentModelIndex target(index);
        QAction *picked = menu.exec(globalPos);
        if (!picked || !target.isValid()) {
            break;
        }

        if (picked == relationsAction) {
            showToolRelations(m_tableView,catalog+":"+QString::number(stockId));
            break;
        }
        if (picked == stockAction) {
            if (detail) StockWindow::openFor(m_tableView,{},int(stockId));
            else StockWindow::openFor(m_tableView,catalog+":"+QString::number(stockId));
            break;
        }
        if (picked == copyAction) {
            if (type == TableColumnType::Image) {
                if (!m_imageRequestController || !m_tableModel || !m_tableView) {
                    QMessageBox::warning(m_tableView,
                                         QStringLiteral("Ошибка"),
                                         QStringLiteral("Не удалось получить изображение с сервера"),
                                         QMessageBox::Ok);
                    break;
                }

                quint64 rowId = 0;
                if (!getRowIdForIndex(index, rowId)) {
                    QMessageBox::warning(m_tableView,
                                         QStringLiteral("Ошибка"),
                                         QStringLiteral("Не удалось получить изображение с сервера"),
                                         QMessageBox::Ok);
                    break;
                }

                m_imageRequestController->requestImageForCopyToClipboard(rowId, desc.dbName);
                break;
            }

            if (type == TableColumnType::Blueprint) {
                if (!m_blueprintRecipientConnector) {
                    break;
                }
                qint64 globalId = 0;
                qint64 blueprintGlobalId = 0;
                bool isSpecificDrawing = false;
                if (!getBlueprintRequestContextForIndex(index, globalId, blueprintGlobalId, isSpecificDrawing)) {
                    QMessageBox::warning(m_tableView,
                                         QStringLiteral("Ошибка"),
                                         QStringLiteral("Не удалось определить global_id детали"),
                                         QMessageBox::Ok);
                    break;
                }
                m_blueprintRecipientConnector->requestMainBlueprint(globalId,
                                                                    true,
                                                                    QString(),
                                                                    true,
                                                                    blueprintGlobalId,
                                                                    isSpecificDrawing);
                break;
            }

            if (!m_tableModel) {
                break;
            }
            const QVariant v = m_tableModel->data(index, Qt::EditRole);
            QString text;
            switch (type) {
            case TableColumnType::Boolean:
                text = v.toBool() ? QStringLiteral("Да") : QStringLiteral("Нет");
                break;
            case TableColumnType::Date:
                if (v.canConvert<QDateTime>()) {
                    text = v.toDateTime().toString(Qt::ISODate);
                } else if (v.canConvert<QDate>()) {
                    text = v.toDate().toString(Qt::ISODate);
                } else {
                    text = v.toString();
                }
                break;
            default:
                text = v.toString();
                break;
            }
            QGuiApplication::clipboard()->setText(text);
        } else if (editAction && picked == editAction) {
            if (!m_tableModel) {
                break;
            }

            if (type == TableColumnType::Blueprint) {
                qint64 globalId = 0;
                if (!getGlobalIdForIndex(index, globalId)) {
                    QMessageBox::warning(m_tableView,
                                         QStringLiteral("Ошибка"),
                                         QStringLiteral("Не удалось определить global_id детали"),
                                         QMessageBox::Ok);
                    break;
                }
                const QString title = desc.title.isEmpty() ? desc.dbName : desc.title;
                const EditResult result = BlueprintAddDialog::editForUpdate(m_tableView, title);
                if (result.nav != EditNav::Next) {
                    break;
                }
                if (!m_blueprintUpdateConnector) {
                    break;
                }
                if (!result.payload || result.payload->kind != EditPayload::Kind::BlueprintDraft) {
                    break;
                }
                const QVariantMap draft = result.payload->meta;
                const QString filePath = draft.value(QStringLiteral("filePath")).toString().trimmed();
                if (filePath.isEmpty()) {
                    QMessageBox::warning(m_tableView,
                                         QStringLiteral("Ошибка"),
                                         QStringLiteral("Не указан файл чертежа"),
                                         QMessageBox::Ok);
                    break;
                }
                m_blueprintUpdateConnector->uploadOne(globalId, draft, filePath);
                break;
            }

            const bool editViaInterfaceLookup = isEditableViaInterfaceLookup(normalizedTableName, desc.dbName);
            ColumnDescriptor effectiveDesc = desc;
            TableColumnType effectiveType = type;
            EditResult initial;
            QVariant initialValue;

            if (editViaInterfaceLookup) {
                if (!getColumnValueForIndexByDbName(index,
                                                    QStringLiteral("interface_id"),
                                                    initialValue,
                                                    &effectiveDesc)) {
                    QMessageBox::warning(m_tableView,
                                         QStringLiteral("Ошибка"),
                                         QStringLiteral("Не удалось определить interface_id"),
                                         QMessageBox::Ok);
                    break;
                }
                effectiveType = effectiveDesc.type;
                initial.itsNullable = effectiveDesc.isNullable;
                initial.itsNull = effectiveDesc.isNullable && (!initialValue.isValid() || initialValue.isNull());
                if (initialValue.isValid()) {
                    initial.setScalarPayload(initialValue);
                }
                initial.Name = m_tableModel->data(index, Qt::DisplayRole).toString().trimmed();
            } else {
                initialValue = m_tableModel->data(index, Qt::EditRole);
                initial.itsNullable = desc.isNullable;
                initial.itsNull = desc.isNullable && (!initialValue.isValid() || initialValue.isNull());

                if (type == TableColumnType::Image) {
                    if (initialValue.canConvert<TableCellImage>()) {
                        const TableCellImage cell = qvariant_cast<TableCellImage>(initialValue);
                        if (!cell.image.isNull()) {
                            initial.setScalarPayload(QVariant::fromValue(cell.image));
                        }
                    } else if (initialValue.canConvert<QImage>()) {
                        const QImage img = qvariant_cast<QImage>(initialValue);
                        if (!img.isNull()) {
                            initial.setScalarPayload(QVariant::fromValue(img));
                        }
                    }
                } else if (initialValue.isValid()) {
                    initial.setScalarPayload(initialValue);
                }
            }

            const QString title = desc.title.isEmpty() ? desc.dbName : desc.title;
            const int currentNodeId = (m_currentNodeId != nullptr) ? *m_currentNodeId : -1;

            if (tableName.isEmpty()) {
                QMessageBox::warning(m_tableView,
                                     QStringLiteral("Ошибка"),
                                     QStringLiteral("Не удалось определить таблицу"),
                                     QMessageBox::Ok);
                break;
            }

            const EditResult result = ValueDialogFactory::edit(
                m_tableView,
                effectiveType,
                tableName,
                effectiveDesc.dbName,
                title,
                initial,
                currentNodeId,
                false,
                true
            );
            if (result.nav != EditNav::Next) {
                break;
            }

            if (!m_cellUpdateConnector) {
                break;
            }

            quint64 rowId = 0;
            if (!getRowIdForIndex(index, rowId)) {
                QMessageBox::warning(m_tableView,
                                     QStringLiteral("Ошибка"),
                                     QStringLiteral("Не удалось определить строку"),
                                     QMessageBox::Ok);
                break;
            }

            CellUpdateDraft draft;
            draft.table = tableName;
            draft.rowId = rowId;
            draft.dbName = effectiveDesc.dbName;
            draft.type = effectiveType;
            draft.isNullable = effectiveDesc.isNullable;
            draft.isNull = effectiveDesc.isNullable && result.itsNull;

            if (!draft.isNull) {
                const auto effectiveValue = result.effectiveValue();
                const auto effectiveAdditionalValue = result.effectiveAdditionalValue();
                if (effectiveType == TableColumnType::Image) {
                    if (effectiveValue && effectiveValue->isValid()) {
                        draft.value = *effectiveValue;
                    } else {
                        draft.value = QVariant();
                    }
                    if (effectiveAdditionalValue && effectiveAdditionalValue->isValid()) {
                        draft.additionalValue = *effectiveAdditionalValue;
                    }
                } else {
                    if (!effectiveValue || !effectiveValue->isValid()) {
                        QMessageBox::warning(m_tableView,
                                             QStringLiteral("Ошибка"),
                                             QStringLiteral("Невалидное значение"),
                                             QMessageBox::Ok);
                        break;
                    }
                    draft.value = *effectiveValue;
                }
            }

            m_cellUpdateConnector->updateCell(draft);
        } else if (picked == deleteAction) {
            handleRowDeleteRequested(target.row());
        } else if (picked == restoreAction) {
            if (!m_rowDeleteConnector) {
                break;
            }

            if (tableName.isEmpty()) {
                QMessageBox::warning(m_tableView,
                                     QStringLiteral("Ошибка"),
                                     QStringLiteral("Не удалось определить таблицу"),
                                     QMessageBox::Ok);
                break;
            }

            quint64 rowId = 0;
            if (!getRowIdForIndex(index, rowId)) {
                QMessageBox::warning(m_tableView,
                                     QStringLiteral("Ошибка"),
                                     QStringLiteral("Не удалось определить строку"),
                                     QMessageBox::Ok);
                break;
            }

            m_rowDeleteConnector->restoreRow(tableName, rowId);
        }
        break;
    }
    case TableColumnType::ButtonDelegate:
    case TableColumnType::CustomDelegate:
    case TableColumnType::Folder:
    case TableColumnType::Link:
    default:
        break;
    }

    qDebug() << "RMB click on cell"
             << "row:" << index.row()
             << "col:" << index.column()
             << "dbName:" << desc.dbName
             << "type:" << static_cast<int>(type)
             << "pos:" << globalPos;
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleBlueprintIconClicked(const QModelIndex &index)
{
    if (!m_blueprintRecipientConnector || !index.isValid()) {
        return;
    }

    TableColumnType type{};
    ColumnDescriptor desc;
    if (!getColumnTypeForIndex(index, type, &desc)) {
        return;
    }
    if (type != TableColumnType::Blueprint) {
        return;
    }

    qint64 globalId = 0;
    qint64 blueprintGlobalId = 0;
    bool isSpecificDrawing = false;
    if (!getBlueprintRequestContextForIndex(index, globalId, blueprintGlobalId, isSpecificDrawing)) {
        if (m_tableView) {
            QMessageBox::warning(m_tableView,
                                 QStringLiteral("Ошибка"),
                                 QStringLiteral("Не удалось определить global_id детали"),
                                 QMessageBox::Ok);
        }
        return;
    }

    m_blueprintRecipientConnector->requestMainBlueprint(globalId,
                                                        /*detail=*/true,
                                                        QString(),
                                                        false,
                                                        blueprintGlobalId,
                                                        isSpecificDrawing);
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleTechProcessFileIconClicked(const QModelIndex &index)
{
    if (!m_tableView || !index.isValid()) {
        return;
    }
    const QRect cellRect = m_tableView->visualRect(index);
    const QPoint globalPos = m_tableView->viewport()->mapToGlobal(cellRect.center());
    handleCellRightClick(index, globalPos);
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleTechProcessFileTextClicked(const QModelIndex &index)
{
    if (!m_tableView || !index.isValid()) {
        return;
    }
    const QRect cellRect = m_tableView->visualRect(index);
    const QPoint globalPos = m_tableView->viewport()->mapToGlobal(cellRect.center());
    handleCellRightClick(index, globalPos);
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleCellUpdateOk(quint64 rowId, const QString &dbName)
{
    Q_UNUSED(rowId);
    Q_UNUSED(dbName);

    if (!m_currentNodeId) {
        return;
    }
    if (*m_currentNodeId < 0) {
        qWarning() << "handleCellUpdateOk: current nodeId is not set";
        return;
    }

    if (m_forceNextDataRequest) {
        *m_forceNextDataRequest = true;
    }
    emit requestEmitCurrentRange();
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleCellUpdateError(const QString &message)
{
    qWarning() << "cellUpdateError:" << message;
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleRowDeleteOk(quint64 rowId)
{
    Q_UNUSED(rowId);

    if (!m_currentNodeId) {
        return;
    }
    if (*m_currentNodeId < 0) {
        qWarning() << "handleRowDeleteOk: current nodeId is not set";
        return;
    }

    if (m_forceNextDataRequest) {
        *m_forceNextDataRequest = true;
    }
    emit requestEmitCurrentRange();
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleRowDeleteError(const QString &message)
{
    qWarning() << "rowDeleteError:" << message;
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleRowRestoreOk(quint64 rowId)
{
    Q_UNUSED(rowId);

    if (!m_currentNodeId) {
        return;
    }
    if (*m_currentNodeId < 0) {
        qWarning() << "handleRowRestoreOk: current nodeId is not set";
        return;
    }

    if (m_forceNextDataRequest) {
        *m_forceNextDataRequest = true;
    }
    emit requestEmitCurrentRange();
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleRowRestoreError(const QString &message)
{
    qWarning() << "rowRestoreError:" << message;
}

void TableInteractCellEditingAndContextMenuWorkflowController::openTechProcessFilesEditDialog(
    quint64 versionId,
    const QVector<FileEntry> &serverFiles)
{
    if (!m_tableView) {
        return;
    }

    FilesTpAddDialog dlg(m_tableView);
    dlg.setEditMode(serverFiles);
    const int resultCode = dlg.exec();
    if (resultCode != FilesTpAddDialog::ResultNext) {
        return;
    }

    const FilesDialogResult result = dlg.result();
    if (!result.accepted) {
        return;
    }

    m_pendingTechProcessFileEditsByVersionId.insert(versionId, result);
    submitPendingTechProcessFilesEdit(versionId);
}

void TableInteractCellEditingAndContextMenuWorkflowController::openTechProcessFilesDownloadDialog(
    quint64 versionId,
    const QVector<FileEntry> &serverFiles)
{
    Q_UNUSED(versionId);

    if (!m_tableView) {
        return;
    }

    if (!m_techProcessFilesDownloadConnector) {
        emit infoMessageRequested(QStringLiteral("Коннектор скачивания файлов недоступен"), true);
        return;
    }

    FilesTpAddDialog dlg(m_tableView);
    dlg.setDownloadMode(serverFiles);
    const int resultCode = dlg.exec();
    if (resultCode != FilesTpAddDialog::ResultNext) {
        return;
    }

    const FilesDialogResult result = dlg.result();
    if (!result.accepted) {
        return;
    }

    if (result.selectedFiles.isEmpty()) {
        emit infoMessageRequested(QStringLiteral("Не выбрано ни одного файла для скачивания"), false);
        return;
    }

    QVector<FileEntry> filteredFiles;
    for (const FileEntry &entry : result.selectedFiles) {
        if (!entry.fileId.trimmed().isEmpty()) {
            filteredFiles.append(entry);
        }
    }

    if (filteredFiles.isEmpty()) {
        emit infoMessageRequested(QStringLiteral("Нет файлов с идентификатором для скачивания"), false);
        return;
    }

    const QString saveDir = QFileDialog::getExistingDirectory(
        m_tableView,
        QStringLiteral("Выберите папку для сохранения"));
    if (saveDir.isEmpty()) {
        return;
    }

    m_techProcessFilesDownloadConnector->downloadFiles(filteredFiles, saveDir);
}

void TableInteractCellEditingAndContextMenuWorkflowController::submitPendingTechProcessFilesEdit(quint64 versionId)
{
    const auto it = m_pendingTechProcessFileEditsByVersionId.constFind(versionId);
    if (it == m_pendingTechProcessFileEditsByVersionId.constEnd()) {
        emit infoMessageRequested(
            QStringLiteral("Не найдены сохранённые изменения файлов версии %1").arg(versionId),
            true);
        return;
    }
    if (!m_changeVersionTechProcessFileConnector) {
        cleanupTechProcessFilesEditStaging(versionId);
        m_pendingTechProcessFileEditsByVersionId.remove(versionId);
        emit infoMessageRequested(
            QStringLiteral("Коннектор изменения версии недоступен"),
            true);
        return;
    }

    const FilesDialogResult pending = it.value();
    if (pending.serverFileIdsToDelete.isEmpty() && pending.selectedFiles.isEmpty()) {
        cleanupTechProcessFilesEditStaging(versionId);
        m_pendingTechProcessFileEditsByVersionId.remove(versionId);
        emit infoMessageRequested(
            QStringLiteral("Нет изменений"),
            false);
        return;
    }

    m_changeVersionTechProcessFileConnector->applyVersionFilesDelta(
        versionId,
        pending.serverFileIdsToDelete,
        pending.selectedFiles);
}

void TableInteractCellEditingAndContextMenuWorkflowController::cleanupTechProcessFilesEditStaging(quint64 versionId)
{
    const auto it = m_pendingTechProcessFileEditsByVersionId.find(versionId);
    if (it == m_pendingTechProcessFileEditsByVersionId.end()) {
        return;
    }

    const QString stagingDir = it.value().uploadStagingDir.trimmed();
    if (!stagingDir.isEmpty()) {
        QDir(stagingDir).removeRecursively();
        it.value().uploadStagingDir.clear();
    }
}

void TableInteractCellEditingAndContextMenuWorkflowController::handleRowDeleteRequested(int row)
{
    if (!m_tableModel || !m_rowDeleteConnector || !m_currentTableMutex || !m_currentTableData) return;
    const QPersistentModelIndex target(m_tableModel->index(row, 0));
    quint64 id = 0;
    if (!target.isValid() || !getRowIdForIndex(target, id)) {
        emit infoMessageRequested(tr("Не удалось определить запись. Обновите таблицу."), true);
        return;
    }
    QVariant deleted;
    if (getColumnValueForIndexByDbName(target, "is_deleted", deleted) && deleted.toBool()) {
        emit infoMessageRequested(tr("Запись уже удалена."), true);
        return;
    }
    QString table;
    {
        std::shared_lock lock(*m_currentTableMutex);
        table = m_currentTableData->first;
    }
    if (table.isEmpty()) return;
    QMessageBox confirm(QMessageBox::Question, tr("Удаление записи"),
                        tr("Удалить выбранную запись?"), QMessageBox::NoButton, m_tableView);
    auto *remove = confirm.addButton(tr("Удалить"), QMessageBox::AcceptRole);
    confirm.setDefaultButton(confirm.addButton(tr("Отмена"), QMessageBox::RejectRole));
    confirm.exec();
    if (confirm.clickedButton() != remove) return;
    quint64 currentId = 0;
    if (!target.isValid() || !getRowIdForIndex(target, currentId) || currentId != id) {
        emit infoMessageRequested(tr("Таблица обновилась. Выберите запись заново."), true);
        return;
    }
    m_rowDeleteConnector->deleteRow(table, id);
}
