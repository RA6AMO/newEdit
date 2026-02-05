#include "TableInteract.h"

#include "DelegatsTable.h"
#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "Lan/CellUpdateConnector.h"
#include "Lan/ImageRecipientConnector.h"
#include "Lan/RowDeleteConnector.h"
#include "Lan/RowFillerConnector.h"
#include "Lan/TableFillerConnector.h"
#include "Table/HeaderTable.h"
#include "Table/ImageCellDelegate.h"
#include "Table/MainTable.h"
#include "Table/TableCellImage.h"
#include "TableDataModel.h"
#include "ImageView/ImgView.h"

#include <QDateTime>
#include <QDate>
#include <QFontMetrics>
#include <QHeaderView>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QGuiApplication>
#include <QClipboard>
#include <QMenu>
#include <QMessageBox>

#include <mutex>




TableInteract::TableInteract(MainTable *tableView,QObject *parent)
    : QObject(parent), tableView(tableView)
{

    // tableModel создаётся с parent = this, Qt автоматически удалит его при разрушении TableInteract
    tableModel = new TableDataModel(this);

    tableFillerConnector = new TableFillerConnector(this);
    rowFillerConnector = new RowFillerConnector(this);
    cellUpdateConnector = new CellUpdateConnector(this);
    rowDeleteConnector = new RowDeleteConnector(this);
    rowFillerConnector->setDialogParent(tableView);
    cellUpdateConnector->setDialogParent(tableView);
    rowDeleteConnector->setDialogParent(tableView);
    imageRecipientConnector = new ImageRecipientConnector(this);

    filterDialog = new FilterDialog(tableView);

    tableView->setModel(tableModel);

    applyRowMinHeight();
    setupConnections();

    //tableInitializer(1);

}

TableInteract::~TableInteract()
{
    // tableModel удаляется автоматически Qt, так как он является ребёнком this
}


/*enum class TableColumnType
{
    Integer,
    String,
    Double,
    Date,
    Image,
    ImageWithLink,
    ButtonDelegate,
    CustomDelegate
};*/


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

    // При смене таблицы сбрасываем фильтры (иначе старые фильтры могут не соответствовать колонкам).
    m_lastFilters.clear();
    m_forceNextDataRequest = true;

    const auto seq = ++m_requestSeq;
    tableFillerConnector->requestDataAboutTable(nodeId, seq);
}

void TableInteract::tableDataInitializer()
{
    ///ТУТ ЗАПОЛНЯТЬ ТАБЛИЦУ ДАННЫМИ ИЗ currentTableData
    if (!tableView || !tableModel) {
        return;
    }

    // Берём копию данных под shared_lock
    std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
    const QString tableName = currentTableData.first;
    const QVector<ColumnDescriptor> &columns = currentTableData.second;
    lock.unlock();

    // Проходим по всем колонкам и назначаем делегаты для ButtonDelegate
    for (int col = 0; col < columns.size() && col < tableModel->columnCount(); ++col) {
        const ColumnDescriptor &descriptor = columns[col];

        if (descriptor.type == TableColumnType::ButtonDelegate) {
            // Создаём делегат для этой колонки
            ButtonDelegate *delegate = new ButtonDelegate(tableView);

            // Подключаем сигнал clicked к обработчику
            connect(delegate, &ButtonDelegate::clicked, this, [this, tableName, descriptor](const QModelIndex &index) {
                handleButtonDelegateClick(tableName, descriptor.dbName, index);
            });

            // Назначаем делегат для колонки
            tableView->setItemDelegateForColumn(col, delegate);
        } else if (descriptor.type == TableColumnType::Image || descriptor.type == TableColumnType::ImageWithLink) {
            // Делегат для изображения: рисует превью.
            ImageCellDelegate *delegate = new ImageCellDelegate(tableView);
            tableView->setItemDelegateForColumn(col, delegate);
        }
    }
    // Вариант B: TableInteract сам данные не запрашивает.
    // Просим пагинацию сброситься на 1 страницу и эмитнуть rangeChanged,
    // а реальный запрос уйдёт из onRangeChanged().
    emit requestResetToFirstPage();
}





void TableInteract::addRowFromButton()
{
    handleRowAddRequested();
}

void TableInteract::determineCellType(const QModelIndex &index)
{
    if (!tableModel || !index.isValid()) {
        return;
    }

    const QVariant cellValue = tableModel->data(index, Qt::DisplayRole);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const char *typeName = cellValue.isValid() ? cellValue.metaType().name() : "Invalid";
#else
    const char *typeName = cellValue.isValid() ? cellValue.typeName() : "Invalid";
#endif

    qDebug() << "Тип данных ячейки"
             << QStringLiteral("[%1, %2]").arg(index.row()).arg(index.column())
             << ":" << (cellValue.isNull() ? "Null" : typeName);
}

bool TableInteract::getColumnTypeForIndex(const QModelIndex &index,
                                          TableColumnType &outType,
                                          ColumnDescriptor *outDesc)
{
    if (!tableModel || !index.isValid()) {
        return false;
    }

    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
        columns = currentTableData.second;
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

bool TableInteract::getRowIdForIndex(const QModelIndex &index, quint64 &outRowId)
{
    if (!tableModel || !index.isValid()) {
        return false;
    }

    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
        columns = currentTableData.second;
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

    const QModelIndex idIndex = tableModel->index(index.row(), idColIdx);
    const QVariant idV = tableModel->data(idIndex, Qt::EditRole);
    bool ok = false;
    const quint64 rowId = idV.toULongLong(&ok);
    if (!ok || rowId == 0) {
        return false;
    }
    outRowId = rowId;
    return true;
}

void TableInteract::handleCellLeftClick(const QModelIndex &index)
{
    TableColumnType type{};
    ColumnDescriptor desc;
    if (!getColumnTypeForIndex(index, type, &desc)) {
        return;
    }

    switch (type) {
    case TableColumnType::Image:
        break;
    case TableColumnType::ImageWithLink:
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

void TableInteract::handleCellLeftDoubleClick(const QModelIndex &index)
{
    TableColumnType type{};
    ColumnDescriptor desc;
    if (!getColumnTypeForIndex(index, type, &desc)) {
        return;
    }

    switch (type) {
    case TableColumnType::Image:
    case TableColumnType::ImageWithLink:
        if (!imageRecipientConnector || !tableModel) {
            break;
        }
        if (m_currentNodeId < 0) {
            break;
        }
        if (desc.dbName.isEmpty()) {
            break;
        }
        {
            QVector<ColumnDescriptor> columns;
            {
                std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
                columns = currentTableData.second;
            }

            int idColIdx = -1;
            for (int i = 0; i < columns.size(); ++i) {
                if (columns[i].dbName == QStringLiteral("id")) {
                    idColIdx = i;
                    break;
                }
            }
            if (idColIdx < 0) {
                break;
            }

            const QModelIndex idIndex = tableModel->index(index.row(), idColIdx);
            const QVariant idV = tableModel->data(idIndex, Qt::EditRole);
            bool ok = false;
            const quint64 rowId = idV.toULongLong(&ok);
            if (!ok || rowId == 0) {
                break;
            }

            imageRecipientConnector->requestImage(
                m_currentNodeId,
                rowId,
                desc.dbName,
                ImageRequestReason::ForDrawForModalWindow,
                false
            );
        }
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

    qDebug() << "LMB double click on cell"
             << "row:" << index.row()
             << "col:" << index.column()
             << "dbName:" << desc.dbName
             << "type:" << static_cast<int>(type);
}

void TableInteract::handleCellRightClick(const QModelIndex &index, const QPoint &globalPos)
{
    TableColumnType type{};
    ColumnDescriptor desc;
    if (!getColumnTypeForIndex(index, type, &desc)) {
        return;
    }

    switch (type) {
    case TableColumnType::Image:
    case TableColumnType::ImageWithLink:
    case TableColumnType::Integer:
    case TableColumnType::Double:
    case TableColumnType::Boolean:
    case TableColumnType::Date:
    case TableColumnType::String:
    {
        bool rowIsDeleted = false;
        if (tableModel) {
            int isDeletedCol = -1;
            {
                std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
                const auto &columns = currentTableData.second;
                for (int i = 0; i < columns.size(); ++i) {
                    if (columns[i].dbName == QStringLiteral("is_deleted")) {
                        isDeletedCol = i;
                        break;
                    }
                }
            }
            if (isDeletedCol >= 0) {
                const QModelIndex isDeletedIndex = tableModel->index(index.row(), isDeletedCol);
                const QVariant isDeletedValue = tableModel->data(isDeletedIndex, Qt::EditRole);
                if (isDeletedValue.isValid() && !isDeletedValue.isNull()) {
                    rowIsDeleted = isDeletedValue.toBool();
                }
            }
        }

        QMenu menu(tableView);
        QAction *copyAction = menu.addAction(QStringLiteral("Копировать"));
        QAction *editAction = menu.addAction(QStringLiteral("Изменить"));
        QAction *deleteAction = nullptr;
        QAction *restoreAction = nullptr;
        if (rowIsDeleted) {
            restoreAction = menu.addAction(QStringLiteral("Восстановить"));
        } else {
            deleteAction = menu.addAction(QStringLiteral("Удалить"));
        }

        QAction *picked = menu.exec(globalPos);
        if (!picked) {
            break;
        }

        if (picked == copyAction) {
            if (type == TableColumnType::Image || type == TableColumnType::ImageWithLink) {
                if (!imageRecipientConnector) {
                    QMessageBox::warning(tableView,
                                         QStringLiteral("Ошибка"),
                                         QStringLiteral("Не удалось получить изображение с сервера"),
                                         QMessageBox::Ok);
                    break;
                }
                if (m_currentNodeId <= 0) {
                    QMessageBox::warning(tableView,
                                         QStringLiteral("Ошибка"),
                                         QStringLiteral("Не удалось получить изображение с сервера"),
                                         QMessageBox::Ok);
                    break;
                }
                if (desc.dbName.isEmpty()) {
                    QMessageBox::warning(tableView,
                                         QStringLiteral("Ошибка"),
                                         QStringLiteral("Не удалось получить изображение с сервера"),
                                         QMessageBox::Ok);
                    break;
                }
                quint64 rowId = 0;
                if (!getRowIdForIndex(index, rowId)) {
                    QMessageBox::warning(tableView,
                                         QStringLiteral("Ошибка"),
                                         QStringLiteral("Не удалось получить изображение с сервера"),
                                         QMessageBox::Ok);
                    break;
                }

                if (m_copyImagePendingRowIds.isEmpty()) {
                    QGuiApplication::setOverrideCursor(Qt::BusyCursor);
                }
                m_copyImagePendingRowIds.insert(rowId);

                imageRecipientConnector->requestImage(
                    m_currentNodeId,
                    rowId,
                    desc.dbName,
                    ImageRequestReason::ForCopyToClipboard,
                    false
                );
                break;
            }

            if (!tableModel) {
                break;
            }
            const QVariant v = tableModel->data(index, Qt::EditRole);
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
        } else if (picked == editAction) {
            if (!tableModel) {
                break;
            }
            EditResult initial;
            const QVariant v = tableModel->data(index, Qt::EditRole);
            initial.itsNullable = desc.isNullable;
            initial.itsNull = desc.isNullable && (!v.isValid() || v.isNull());

            if (type == TableColumnType::Image || type == TableColumnType::ImageWithLink) {
                if (v.canConvert<TableCellImage>()) {
                    const TableCellImage cell = qvariant_cast<TableCellImage>(v);
                    if (!cell.image.isNull()) {
                        initial.value = QVariant::fromValue(cell.image);
                    }
                    initial.Name = cell.linkName;
                    initial.Link = cell.linkUrl;
                } else if (v.canConvert<QImage>()) {
                    const QImage img = qvariant_cast<QImage>(v);
                    if (!img.isNull()) {
                        initial.value = QVariant::fromValue(img);
                    }
                }
            } else if (v.isValid()) {
                initial.value = v;
            }

            const QString title = desc.title.isEmpty() ? desc.dbName : desc.title;
            const EditResult result = ValueDialogFactory::edit(
                tableView,
                type,
                title,
                initial,
                false,
                true
            );
            if (result.nav != EditNav::Next) {
                break;
            }
            if (!cellUpdateConnector) {
                break;
            }

            QString tableName;
            {
                std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
                tableName = currentTableData.first;
            }
            if (tableName.isEmpty()) {
                QMessageBox::warning(tableView,
                                     QStringLiteral("Ошибка"),
                                     QStringLiteral("Не удалось определить таблицу"),
                                     QMessageBox::Ok);
                break;
            }

            quint64 rowId = 0;
            if (!getRowIdForIndex(index, rowId)) {
                QMessageBox::warning(tableView,
                                     QStringLiteral("Ошибка"),
                                     QStringLiteral("Не удалось определить строку"),
                                     QMessageBox::Ok);
                break;
            }

            CellUpdateDraft draft;
            draft.table = tableName;
            draft.rowId = rowId;
            draft.dbName = desc.dbName;
            draft.type = type;
            draft.isNullable = desc.isNullable;
            draft.isNull = desc.isNullable && result.itsNull;

            if (!draft.isNull) {
                if (type == TableColumnType::Image || type == TableColumnType::ImageWithLink) {
                    if (result.value && result.value->isValid()) {
                        draft.value = *result.value;
                    } else {
                        draft.value = QVariant();
                    }
                    if (result.additionalValue && result.additionalValue->isValid()) {
                        draft.additionalValue = *result.additionalValue;
                    }
                    if (type == TableColumnType::ImageWithLink) {
                        draft.Name = result.Name;
                        draft.Link = result.Link;
                    }
                } else {
                    if (!result.value || !result.value->isValid()) {
                        QMessageBox::warning(tableView,
                                             QStringLiteral("Ошибка"),
                                             QStringLiteral("Невалидное значение"),
                                             QMessageBox::Ok);
                        break;
                    }
                    draft.value = *result.value;
                }
            }

            cellUpdateConnector->updateCell(draft);
        } else if (picked == deleteAction) {
            QMessageBox mb(QMessageBox::Question,
                           QStringLiteral("Подтверждение"),
                           QStringLiteral("Удалить?"),
                           QMessageBox::Yes | QMessageBox::No,
                           tableView);
            mb.setButtonText(QMessageBox::Yes, QStringLiteral("Да"));
            mb.setButtonText(QMessageBox::No, QStringLiteral("Нет"));
            if (mb.exec() != QMessageBox::Yes) {
                break;
            }
            if (!rowDeleteConnector) {
                break;
            }

            QString tableName;
            {
                std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
                tableName = currentTableData.first;
            }
            if (tableName.isEmpty()) {
                QMessageBox::warning(tableView,
                                     QStringLiteral("Ошибка"),
                                     QStringLiteral("Не удалось определить таблицу"),
                                     QMessageBox::Ok);
                break;
            }

            quint64 rowId = 0;
            if (!getRowIdForIndex(index, rowId)) {
                QMessageBox::warning(tableView,
                                     QStringLiteral("Ошибка"),
                                     QStringLiteral("Не удалось определить строку"),
                                     QMessageBox::Ok);
                break;
            }

            rowDeleteConnector->deleteRow(tableName, rowId);
        } else if (picked == restoreAction) {
            if (!rowDeleteConnector) {
                break;
            }

            QString tableName;
            {
                std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
                tableName = currentTableData.first;
            }
            if (tableName.isEmpty()) {
                QMessageBox::warning(tableView,
                                     QStringLiteral("Ошибка"),
                                     QStringLiteral("Не удалось определить таблицу"),
                                     QMessageBox::Ok);
                break;
            }

            quint64 rowId = 0;
            if (!getRowIdForIndex(index, rowId)) {
                QMessageBox::warning(tableView,
                                     QStringLiteral("Ошибка"),
                                     QStringLiteral("Не удалось определить строку"),
                                     QMessageBox::Ok);
                break;
            }

            rowDeleteConnector->restoreRow(tableName, rowId);
        }
        break;
    }
    case TableColumnType::ButtonDelegate:
    case TableColumnType::CustomDelegate:
    case TableColumnType::File:
    case TableColumnType::FileWithLink:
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

void TableInteract::setupConnections()
{
    if (!tableView) {
        return;
    }

    if (CustomHeaderView *header = tableView->getCustomHeader()) {
        connect(header, &CustomHeaderView::headerAddRequested,
                this, &TableInteract::handleHeaderAddRequested);
        connect(header, &CustomHeaderView::headerDeleteRequested,
                this, &TableInteract::handleHeaderDeleteRequested);
        connect(header, &CustomHeaderView::headerRenameRequested,
                this, &TableInteract::handleHeaderRenameRequested);
    }

    if (RowHeaderView *rowHeader = tableView->getRowHeader()) {
        connect(rowHeader, &RowHeaderView::rowAddRequested,
                this, &TableInteract::handleRowAddRequested);
        connect(rowHeader, &RowHeaderView::rowDeleteRequested,
                this, &TableInteract::handleRowDeleteRequested);
    }

    connect(tableView, &MainTable::editCellRequested,
            this, &TableInteract::determineCellType);
    connect(tableView, &MainTable::cellLeftClicked,
            this, &TableInteract::handleCellLeftClick);
    connect(tableView, &MainTable::cellLeftDoubleClicked,
            this, &TableInteract::handleCellLeftDoubleClick);
    connect(tableView, &MainTable::cellRightClicked,
            this, &TableInteract::handleCellRightClick);

    if (tableFillerConnector) {
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsReceived,
                this, &TableInteract::handleTableColumnsReceived);
        connect(tableFillerConnector, &TableFillerConnector::tableColumnsError,
                this, &TableInteract::handleTableColumnsError);
    }

    if (rowFillerConnector) {
        connect(rowFillerConnector, &RowFillerConnector::tableDataReceived,
                this, &TableInteract::handleTableDataReceived);
        connect(rowFillerConnector, &RowFillerConnector::tableDataError,
                this, &TableInteract::handleTableDataError);
    }
    if (cellUpdateConnector) {
        connect(cellUpdateConnector, &CellUpdateConnector::cellUpdateOk,
                this, &TableInteract::handleCellUpdateOk);
        connect(cellUpdateConnector, &CellUpdateConnector::cellUpdateError,
                this, &TableInteract::handleCellUpdateError);
    }
    if (rowDeleteConnector) {
        connect(rowDeleteConnector, &RowDeleteConnector::rowDeleteOk,
                this, &TableInteract::handleRowDeleteOk);
        connect(rowDeleteConnector, &RowDeleteConnector::rowDeleteError,
                this, &TableInteract::handleRowDeleteError);
        connect(rowDeleteConnector, &RowDeleteConnector::rowRestoreOk,
                this, &TableInteract::handleRowRestoreOk);
        connect(rowDeleteConnector, &RowDeleteConnector::rowRestoreError,
                this, &TableInteract::handleRowRestoreError);
    }

    if (imageRecipientConnector) {
        connect(imageRecipientConnector, &ImageRecipientConnector::imagesError,
                this, &TableInteract::handleImagesError);

        connect(imageRecipientConnector,
                &ImageRecipientConnector::imagePartReceived,
                this,
                &TableInteract::onImagePartReceived);

        connect(imageRecipientConnector,
                &ImageRecipientConnector::imageReceived,
                this,
                &TableInteract::onImageReceived);
    }

    if (filterDialog) {
        connect(filterDialog, &FilterDialog::filtersAccepted,
                this, &TableInteract::handleDataRequest);
    }
}

void TableInteract::applyInitialColumnSizing()
{
    if (!tableView || !tableModel) {
        return;
    }

    QHeaderView *header = tableView->horizontalHeader();
    if (!header) {
        return;
    }

    header->setSectionResizeMode(QHeaderView::Interactive);

    const int padding = 24;
    const int minSize = header->minimumSectionSize();
    const int columnCount = tableModel->columnCount();
    for (int col = 0; col < columnCount; ++col) {
        const QString title = tableModel->headerData(col, Qt::Horizontal, Qt::DisplayRole).toString();
#if QT_VERSION >= QT_VERSION_CHECK(5, 11, 0)
        const int textWidth = header->fontMetrics().horizontalAdvance(title);
#else
        const int textWidth = header->fontMetrics().width(title);
#endif
        const int width = qMax(minSize, textWidth + padding);
        header->resizeSection(col, width);
    }
}

void TableInteract::applyRowMinHeight()
{
    if (!tableView) {
        return;
    }

    QHeaderView *header = tableView->verticalHeader();
    if (!header) {
        return;
    }

    header->setMinimumSectionSize(24);
    header->setSectionResizeMode(QHeaderView::Interactive);
}

void TableInteract::recalculateRowHeights()
{
    if (!tableView || !tableModel) {
        return;
    }

    QHeaderView *header = tableView->verticalHeader();
    if (!header) {
        return;
    }

    const int minSize = header->minimumSectionSize();
    const QFontMetrics fm = tableView->fontMetrics();
    const int columnCount = tableModel->columnCount();
    const int rowCount = tableModel->rowCount();
    for (int row = 0; row < rowCount; ++row) {
        int maxHeight = minSize;
        for (int col = 0; col < columnCount; ++col) {
            const QModelIndex index = tableModel->index(row, col);
            const QVariant value = tableModel->data(index, Qt::DisplayRole);
            if (!value.isValid() || value.isNull()) {
                continue;
            }
            if (value.canConvert<TableCellImage>()) {
                continue;
            }
            const QString text = value.toString();
            if (text.isEmpty()) {
                continue;
            }

            const int columnWidth = qMax(1, tableView->columnWidth(col) - 8);
            const QRect textRect = fm.boundingRect(QRect(0, 0, columnWidth, 10000),
                                                   Qt::TextWordWrap, text);
            maxHeight = qMax(maxHeight, textRect.height() + 8);
        }

        tableView->setRowHeight(row, maxHeight);
    }
}

void TableInteract::onImagePartReceived(int nodeId,
                                        quint64 rowId,
                                        bool small,
                                        const QString &dbName,
                                        const QString &reason,
                                        const QImage &image,
                                        const QString &linkName,
                                        const QString &linkUrl,
                                        quint64 requestSeq)
{
    Q_UNUSED(small);
    Q_UNUSED(requestSeq);

    if (!tableModel || nodeId != m_currentNodeId) {
        return;
    }

    // Берём снимок колонок, чтобы сопоставить dbName -> column index
    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
        columns = currentTableData.second;
    }

    int idColIdx = -1;
    int targetColIdx = -1;
    for (int i = 0; i < columns.size(); ++i) {
        const auto &c = columns[i];
        if (idColIdx < 0 && c.dbName == QStringLiteral("id")) {
            idColIdx = i;
        }
        if (targetColIdx < 0 && c.dbName == dbName) {
            targetColIdx = i;
        }
        if (idColIdx >= 0 && targetColIdx >= 0) {
            break;
        }
    }
    if (idColIdx < 0 || targetColIdx < 0) {
        return;
    }

    // Находим строку текущей страницы по rowId (значение в колонке id)
    int foundRow = -1;
    const int rc = tableModel->rowCount();
    for (int r = 0; r < rc; ++r) {
        const QModelIndex idIndex = tableModel->index(r, idColIdx);
        const QVariant idV = tableModel->data(idIndex, Qt::EditRole);
        bool ok = false;
        const quint64 rid = idV.toULongLong(&ok);
        if (ok && rid == rowId) {
            foundRow = r;
            break;
        }
    }

    if (foundRow < 0) {
        // Ответ пришёл для строки вне текущей страницы (например, пагинация) — игнорируем.
        return;
    }

    if (reason == QStringLiteral("for_draw_for_modal_window")) {
        const QString title = columns[targetColIdx].title.isEmpty()
                                  ? dbName
                                  : columns[targetColIdx].title;
        ImgView::showModal(tableView, image, title);
        return;
    }

    if (reason == QStringLiteral("for_copy_to_clipboard")) {
        if (image.isNull()) {
            QMessageBox::warning(tableView,
                                 QStringLiteral("Ошибка"),
                                 QStringLiteral("Не удалось получить изображение с сервера"),
                                 QMessageBox::Ok);
        } else {
            QGuiApplication::clipboard()->setImage(image);
        }

        m_copyImagePendingRowIds.remove(rowId);
        if (m_copyImagePendingRowIds.isEmpty()) {
            QGuiApplication::restoreOverrideCursor();
        }
        return;
    }

    TableCellImage cell;
    cell.image = image;
    cell.linkName = linkName;
    cell.linkUrl = linkUrl;

    const QModelIndex cellIndex = tableModel->index(foundRow, targetColIdx);
    tableModel->setData(cellIndex, QVariant::fromValue(cell), Qt::EditRole);

    recalculateRowHeights();

}

void TableInteract::onImageReceived(int nodeId, quint64 rowId, bool small, quint64 requestSeq)
{
    Q_UNUSED(nodeId);
    Q_UNUSED(requestSeq);

    if (small) {
        return;
    }

    if (m_copyImagePendingRowIds.contains(rowId)) {
        m_copyImagePendingRowIds.remove(rowId);
        QMessageBox::warning(tableView,
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Не удалось получить изображение с сервера"),
                             QMessageBox::Ok);
        if (m_copyImagePendingRowIds.isEmpty()) {
            QGuiApplication::restoreOverrideCursor();
        }
    }
}

void TableInteract::handleImagesError(const QString &message)
{
    qWarning() << "imagesError:" << message;

    if (m_copyImagePendingRowIds.isEmpty()) {
        return;
    }

    m_copyImagePendingRowIds.clear();
    QMessageBox::warning(tableView,
                         QStringLiteral("Ошибка"),
                         QStringLiteral("Не удалось получить изображение с сервера"),
                         QMessageBox::Ok);
    QGuiApplication::restoreOverrideCursor();
}

void TableInteract::handleHeaderAddRequested(int logicalIndex, bool addToRight,
                                             TableColumnType columnType,
                                             const QString &columnName)
{
    if (!tableModel) {
        return;
    }
    if (!tableModel->onHeaderAddRequested(logicalIndex, addToRight, columnType, columnName)) {
        qWarning() << "Не удалось добавить столбец" << logicalIndex
                   << "addToRight:" << addToRight
                   << "type:" << static_cast<int>(columnType)
                   << "name:" << columnName;
    }
}

void TableInteract::handleHeaderDeleteRequested(int logicalIndex)
{
    if (!tableModel) {
        return;
    }
    if (!tableModel->onHeaderDeleteRequested(logicalIndex)) {
        qWarning() << "Не удалось удалить столбец" << logicalIndex;
    }
}

void TableInteract::handleHeaderRenameRequested(int logicalIndex, const QString &newName)
{
    if (!tableModel) {
        return;
    }
    if (!tableModel->onHeaderRenameRequested(logicalIndex, newName)) {
        qWarning() << "Не удалось переименовать столбец" << logicalIndex << "->" << newName;
    }
}

void TableInteract::handleRowAddRequested()
{
    if (!tableModel) {
        return;
    }

    createNewRowforCurrentTable();

}

void TableInteract::showFiltersDlg()
{
    if (!tableModel || !filterDialog) {
        return;
    }

    // Убеждаемся, что колонки установлены
    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
        columns = currentTableData.second; // копия под lock, без висячих ссылок
    }

    filterDialog->setColumns(columns);
    filterDialog->exec();
}

void TableInteract::onRangeChanged(int offset, int limit, int page, int rowsPerPage)
{
    Q_UNUSED(page);
    Q_UNUSED(limit);

    m_offset = qMax(0, offset);
    // Вариант B: limit берём из rowsPerPage (последняя страница может иметь меньше строк,
    // но сервер спокойно вернёт меньше; главное — не провоцировать второй запрос при смене total).
    m_limit = qMax(1, rowsPerPage);

    if (!rowFillerConnector) {
        return;
    }
    if (m_currentNodeId < 0) {
        qWarning() << "onRangeChanged: current nodeId is not set";
        return;
    }

    QVector<FilterDialog::FilterSpec> effectiveFilters = m_lastFilters;
    bool hasIsDeletedColumn = false;
    {
        std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
        for (const ColumnDescriptor &col : currentTableData.second) {
            if (col.dbName == QStringLiteral("is_deleted")) {
                hasIsDeletedColumn = true;
                break;
            }
        }
    }
    if (hasIsDeletedColumn) {
        bool hasIsDeletedFilter = false;
        for (const auto &filterSpec : effectiveFilters) {
            if (filterSpec.dbName == QStringLiteral("is_deleted")) {
                hasIsDeletedFilter = true;
                break;
            }
        }
        if (!hasIsDeletedFilter) {
            FilterDialog::FilterSpec s;
            s.dbName = QStringLiteral("is_deleted");
            s.type = TableColumnType::Boolean;
            s.op = FilterDialog::FilterOp::Equals;
            s.nullMode = FilterDialog::NullMode::Any;
            s.v1 = false;
            effectiveFilters.push_back(s);
        }
    }

    // Стабильный ключ фильтров (как сериализация в RowFillerConnector::requestDataAboutData).
    QString filtersKey;
    if (!effectiveFilters.isEmpty()) {
        QJsonArray filtersArray;
        for (const auto &filterSpec : effectiveFilters) {
            QJsonObject filterObject;
            filterObject.insert(QStringLiteral("dbName"), filterSpec.dbName);
            filterObject.insert(QStringLiteral("type"), static_cast<int>(filterSpec.type));

            switch (filterSpec.op) {
            case FilterDialog::FilterOp::Equals:
                filterObject.insert(QStringLiteral("op"), QStringLiteral("equals"));
                break;
            case FilterDialog::FilterOp::Range:
                filterObject.insert(QStringLiteral("op"), QStringLiteral("range"));
                break;
            }

            switch (filterSpec.nullMode) {
            case FilterDialog::NullMode::Any:
                filterObject.insert(QStringLiteral("nullMode"), QStringLiteral("any"));
                break;
            case FilterDialog::NullMode::NotNull:
                filterObject.insert(QStringLiteral("nullMode"), QStringLiteral("not_null"));
                break;
            case FilterDialog::NullMode::IsNull:
                filterObject.insert(QStringLiteral("nullMode"), QStringLiteral("null"));
                break;
            }

            if (filterSpec.v1.isValid()) {
                filterObject.insert(QStringLiteral("v1"), QJsonValue::fromVariant(filterSpec.v1));
            }
            if (filterSpec.v2.isValid()) {
                filterObject.insert(QStringLiteral("v2"), QJsonValue::fromVariant(filterSpec.v2));
            }
            filtersArray.append(filterObject);
        }
        filtersKey = QString::fromUtf8(QJsonDocument(filtersArray).toJson(QJsonDocument::Compact));
    }

    // Дедуп: если PageTable эмитит rangeChanged повторно из-за setTotalCount() — не шлём второй запрос.
    if (!m_forceNextDataRequest &&
        m_lastReqNodeId == m_currentNodeId &&
        m_lastReqOffset == m_offset &&
        m_lastReqLimit == m_limit &&
        m_lastReqFiltersKey == filtersKey) {
        return;
    }
    m_lastReqNodeId = m_currentNodeId;
    m_lastReqOffset = m_offset;
    m_lastReqLimit = m_limit;
    m_lastReqFiltersKey = filtersKey;
    m_forceNextDataRequest = false;

    const auto seq = ++m_dataRequestSeq;
    rowFillerConnector->requestDataAboutData(m_currentNodeId, effectiveFilters, m_offset, m_limit, seq);
}

void TableInteract::createNewRowforCurrentTable()
{
    if (!tableModel) {
        return;
    }

    QString tableName;
    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
        tableName = currentTableData.first;
        columns = currentTableData.second;
    }

    NewRowDraft row;
    row.table = tableName;

    for (const ColumnDescriptor &c : columns) {

        auto put = [&](QVariant v) {
            row.fields.insert(c.dbName, c.defaultValue.isValid() ? c.defaultValue : v);
            row.Types.insert(c.dbName, c.type);
        };

        /*
        struct NewRowDraft {
            QString table;
            QVariantMap fields;                 // dbName -> QVariant (int/double/string/url/date/...)
            QHash<QString, QString> LinkOpt; // dbName -> url
            QHash<QString, QString> NameOpt;  // dbName -> bytes (png/jpg/...)
            QHash<QString, QString> filesPathOpt;  // dbName -> bytes
        };

        struct ColumnDescriptor
        {
            QString title;
            QString dbName;  // Исходное имя столбца из DB/сервера
            TableColumnType type = TableColumnType::String;
            QVariant defaultValue;
        };
        */

        switch (c.type) {
        case TableColumnType::Integer:        put(QVariant::fromValue<qint64>(0)); break;
        case TableColumnType::Double:         put(0.0); break;
        case TableColumnType::Boolean:        put(false); break;
        case TableColumnType::String:         put(QString()); break;
        case TableColumnType::Date:           put(QDateTime::currentDateTime()); break;
        case TableColumnType::Image:          put(QByteArray()); break;         // метаданные/имя файла (опционально)
        case TableColumnType::ImageWithLink:  put(QByteArray()); break;
        case TableColumnType::File:           put(QString()); break;
        case TableColumnType::FileWithLink:   put(QString()); break;
        case TableColumnType::Folder:         put(QString()); break;
        case TableColumnType::Link:           put(QString()); break;
        case TableColumnType::ButtonDelegate: put(QString("ButtonDelegate")); break;
        case TableColumnType::CustomDelegate: put(QString("CustomDelegate")); break;
        default:                              put(QVariant()); break;
        }
    }

    // Собираем только те колонки, которые реально редактируются.
    // Это делает Prev/Next предсказуемыми и корректно вычисляет "последний шаг" (isLast).
    QVector<int> editableColumnIdx;
    editableColumnIdx.reserve(columns.size());
    for (int i = 0; i < columns.size(); ++i) {
        const auto &c = columns[i];
        if (c.dbName == QStringLiteral("id")||c.dbName == QStringLiteral("child_type_id") ||c.dbName == QStringLiteral("is_deleted")||c.dbName == QStringLiteral("deleted_at")) continue;
        if (c.type == TableColumnType::ButtonDelegate) continue;
        if (c.type == TableColumnType::CustomDelegate) continue;
        editableColumnIdx.push_back(i);
    }

    auto buildInitial = [&](const ColumnDescriptor& col) {
        EditResult initial;
        const QVariant initialValue = row.fields.value(col.dbName);
        if (initialValue.isValid()) {
            initial.value = initialValue;
        }
        initial.Name = row.NameOpt.value(col.dbName);
        initial.Link = row.LinkOpt.value(col.dbName);
        initial.itsNullable = col.isNullable;
        initial.itsNull = col.isNullable && (!initialValue.isValid() || initialValue.isNull());
        return initial;
    };

    auto commitEdit = [&](const ColumnDescriptor& col, const EditResult& tempResult) -> bool {
        const bool isImageCol = (col.type == TableColumnType::Image || col.type == TableColumnType::ImageWithLink);

        // NULL (для nullable-полей): отправляем QVariant() => JSON null на сервер.
        if (col.isNullable && tempResult.itsNull) {
            row.fields[col.dbName] = QVariant(); // ключ оставляем, чтобы draft.fields не стал пустым
            row.additionalFields.remove(col.dbName);
            if (col.type == TableColumnType::ImageWithLink) {
                row.NameOpt.remove(col.dbName);
                row.LinkOpt.remove(col.dbName);
            }
            return true;
        }

        // Для изображений разрешаем “пустое значение” (это значит: не добавлять/очистить изображение).
        if (isImageCol && (!tempResult.value || !tempResult.value->isValid() || tempResult.value->isNull())) {
            row.fields[col.dbName] = QVariant(); // ключ оставляем, чтобы draft.fields не стал пустым
            row.additionalFields.remove(col.dbName);
            if (col.type == TableColumnType::ImageWithLink) {
                row.NameOpt.remove(col.dbName);
                row.LinkOpt.remove(col.dbName);
            }
            return true;
        }

        if (!tempResult.value || !tempResult.value->isValid()) {
            qWarning() << "Невалидное значение для" << col.dbName;
            return false;
        }

        // Доп. защита: если пришёл QImage(), считаем это “пустым изображением”.
        if (isImageCol && tempResult.value->canConvert<QImage>()) {
            const QImage img = qvariant_cast<QImage>(*tempResult.value);
            if (img.isNull()) {
                row.fields[col.dbName] = QVariant();
                row.additionalFields.remove(col.dbName);
                if (col.type == TableColumnType::ImageWithLink) {
                    row.NameOpt.remove(col.dbName);
                    row.LinkOpt.remove(col.dbName);
                }
                return true;
            }
        }

        row.fields[col.dbName] = *tempResult.value;

        if (col.type == TableColumnType::Image || col.type == TableColumnType::ImageWithLink) {
            // additionalValue опционален: не разыменовываем, если его нет
            if (tempResult.additionalValue && tempResult.additionalValue->isValid()) {
                row.additionalFields[col.dbName] = *tempResult.additionalValue;
            }
        }

        if (col.type == TableColumnType::ImageWithLink) {
            row.NameOpt[col.dbName] = tempResult.Name;
            row.LinkOpt[col.dbName] = tempResult.Link;
        }
        return true;
    };

    int step = 0;
    while (0 <= step && step < editableColumnIdx.size()) {
        const int colIdx = editableColumnIdx[step];
        const auto& col = columns[colIdx];

        const bool canGoBack = (step > 0);
        const bool isLast = (step == editableColumnIdx.size() - 1);

        const EditResult initial = buildInitial(col);
        const EditResult tempResult = ValueDialogFactory::edit(
            tableView,
            col.type,
            col.title,
            initial,
            canGoBack,
            isLast
        );

        switch (tempResult.nav) {
        case EditNav::Cancel:
            return; // отменить создание строки целиком

        case EditNav::Prev:
            step--;
            break;

        case EditNav::Next:
            if (commitEdit(col, tempResult)) {
                step++;
            }
            break;
        }
    }

   rowFillerConnector->sendNewRow(row);

}

void TableInteract::handleRowDeleteRequested(int logicalIndex)
{
    if (!tableModel) {
        return;
    }
    if (!tableModel->onRowDeleteRequested(logicalIndex)) {
        qWarning() << "Не удалось удалить строку" << logicalIndex;
    }
}

void TableInteract::handleTableColumnsReceived(int nodeId, const QString &table, const QVector<ColumnDescriptor> &columns, quint64 requestSeq)
{
    Q_UNUSED(nodeId);
    Q_UNUSED(table);

    if (requestSeq != m_requestSeq) {
        // Устаревший ответ - игнорируем
        return;
    }

    if (!tableModel) {
        return;
    }

    // по требованиям: полностью пересоздаём структуру таблицы, работа только со столбцами
    tableModel->clear();

    std::unique_lock<std::shared_mutex> lock(mut_for_current_table);
    currentTableData = std::make_pair(table, columns);



    if (!tableModel->insertColumns(0, columns)) {
        handleTableColumnsError(QStringLiteral("model: failed to create columns"));
    }
    lock.unlock();

    applyInitialColumnSizing();

    // Передаём порядок колонок для сборки строк из JSON rows (в RowFillerConnector).
    if (rowFillerConnector) {
        rowFillerConnector->setExpectedColumns(m_currentNodeId, columns);
    }

    tableDataInitializer();
}

void TableInteract::handleTableColumnsError(const QString &message)
{
    qWarning() << "tableColumnsError:" << message;

    QMessageBox::critical(
        tableView,
        QStringLiteral("Ошибка"),
        QStringLiteral("Повторите позже, ошибка сервера."),
        QMessageBox::Ok
    );
}

void TableInteract::handleButtonDelegateClick(const QString &tableName, const QString &dbName, const QModelIndex &index)
{
    // Точка расширения для дальнейшей обработки клика по кнопке
    // Здесь определяется таблица (tableName) и столбец (dbName)
    // Можно использовать index.row() и index.column() для определения позиции

    qDebug() << "ButtonDelegate clicked:"
             << "tableName:" << tableName
             << "dbName:" << dbName
             << "row:" << index.row()
             << "column:" << index.column();

    // TODO: Здесь будет дальнейшая обработка в зависимости от tableName и dbName
}

void TableInteract::handleDataRequest(QVector<FilterDialog::FilterSpec> filters)
{
    // Вариант B: этот слот больше не отправляет запрос напрямую.
    // Он только сохраняет фильтры и просит пагинацию пересчитать диапазон (обычно сброс на page=1),
    // после чего onRangeChanged() сделает реальный запрос.
    m_lastFilters = std::move(filters);
    m_forceNextDataRequest = true;
    emit requestResetToFirstPage();

}

void TableInteract::handleTableDataReceived(int nodeId,
                                            const QVector<QVector<QVariant>> &rows,
                                            qint64 total,
                                            int offset,
                                            int limit,
                                            quint64 requestSeq)
{
    if (requestSeq != m_dataRequestSeq) {
        // Устаревший ответ - игнорируем
        return;
    }

    emit totalCountChanged(total);

    Q_UNUSED(offset);
    Q_UNUSED(limit);

    if (!tableModel) {
        return;
    }

    // Заполняем ТОЛЬКО строки (колонки не пересоздаём).
    tableModel->setRowsPage(rows);

    recalculateRowHeights();

    // Если в текущей таблице есть Image/ImageWithLink колонки и значение в строке не null,
    // отправляем на сервер ids этих строк + nodeId + small=true.
    if (!imageRecipientConnector || nodeId <= 0) {
        return;
    }

    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(mut_for_current_table);
        columns = currentTableData.second;
    }

    int idColIdx = -1;
    QVector<int> imageColIdx;
    imageColIdx.reserve(columns.size());

    for (int i = 0; i < columns.size(); ++i) {
        const auto &c = columns[i];
        if (idColIdx < 0 && c.dbName == QStringLiteral("id")) {
            idColIdx = i;
        }
        if (c.type == TableColumnType::Image || c.type == TableColumnType::ImageWithLink) {
            imageColIdx.push_back(i);
        }
    }

    if (idColIdx < 0 || imageColIdx.isEmpty()) {
        return;
    }

    for (const auto &row : rows) {
        if (idColIdx >= row.size()) continue;

        const QVariant &idV = row[idColIdx];
        if (!idV.isValid() || idV.isNull()) continue;

        bool ok = false;
        const quint64 id = idV.toULongLong(&ok);
        if (!ok || id == 0) continue;

        for (const int ci : imageColIdx) {
            if (ci >= row.size()) continue;
            const ColumnDescriptor &colDesc = columns[ci];
            if (colDesc.dbName.isEmpty()) continue;

            const QVariant &v = row[ci];
            if (!v.isValid() || v.isNull()) continue;

            // Если уже лежит готовое изображение (TableCellImage), повторно не запрашиваем.
            if (v.canConvert<TableCellImage>()) {
                const TableCellImage cell = qvariant_cast<TableCellImage>(v);
                if (!cell.image.isNull()) {
                    continue;
                }
            }

            imageRecipientConnector->requestImage(nodeId,
                                                  id,
                                                  colDesc.dbName,
                                                  ImageRequestReason::ForDrawingInTable,
                                                  /*small=*/true);
        }
    }
}

void TableInteract::handleTableDataError(const QString &message)
{
    qWarning() << "tableDataError:" << message;

    QMessageBox::critical(
        tableView,
        QStringLiteral("Ошибка"),
        QStringLiteral("Повторите позже, ошибка сервера."),
        QMessageBox::Ok
    );
}

void TableInteract::handleCellUpdateOk(quint64 rowId, const QString &dbName)
{
    Q_UNUSED(rowId);
    Q_UNUSED(dbName);

    if (m_currentNodeId < 0) {
        qWarning() << "handleCellUpdateOk: current nodeId is not set";
        return;
    }

    m_forceNextDataRequest = true;
    emit requestEmitCurrentRange();
}

void TableInteract::handleCellUpdateError(const QString &message)
{
    qWarning() << "cellUpdateError:" << message;
}

void TableInteract::handleRowDeleteOk(quint64 rowId)
{
    Q_UNUSED(rowId);

    if (m_currentNodeId < 0) {
        qWarning() << "handleRowDeleteOk: current nodeId is not set";
        return;
    }

    m_forceNextDataRequest = true;
    emit requestEmitCurrentRange();
}

void TableInteract::handleRowDeleteError(const QString &message)
{
    qWarning() << "rowDeleteError:" << message;
}

void TableInteract::handleRowRestoreOk(quint64 rowId)
{
    Q_UNUSED(rowId);

    if (m_currentNodeId < 0) {
        qWarning() << "handleRowRestoreOk: current nodeId is not set";
        return;
    }

    m_forceNextDataRequest = true;
    emit requestEmitCurrentRange();
}

void TableInteract::handleRowRestoreError(const QString &message)
{
    qWarning() << "rowRestoreError:" << message;
}
