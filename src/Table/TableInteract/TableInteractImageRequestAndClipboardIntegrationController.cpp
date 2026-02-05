#include "TableInteract/TableInteractImageRequestAndClipboardIntegrationController.h"

#include "ImageView/ImgView.h"
#include "Lan/ImageRecipientConnector.h"
#include "Table/MainTable.h"
#include "Table/TableCellImage.h"
#include "Table/TableDataModel.h"
#include "TableInteract/TableInteractTableStructureAndViewConfigurationController.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMessageBox>

TableInteractImageRequestAndClipboardIntegrationController::TableInteractImageRequestAndClipboardIntegrationController(
    MainTable *tableView,
    TableDataModel *tableModel,
    ImageRecipientConnector *imageRecipientConnector,
    TableInteractTableStructureAndViewConfigurationController *structureController,
    std::shared_mutex *currentTableMutex,
    std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
    int *currentNodeId,
    QObject *parent
)
    : QObject(parent)
    , m_tableView(tableView)
    , m_tableModel(tableModel)
    , m_imageRecipientConnector(imageRecipientConnector)
    , m_structureController(structureController)
    , m_currentTableMutex(currentTableMutex)
    , m_currentTableData(currentTableData)
    , m_currentNodeId(currentNodeId)
{
}

void TableInteractImageRequestAndClipboardIntegrationController::requestImageForModalWindow(
    quint64 rowId,
    const QString &dbName
)
{
    if (!m_imageRecipientConnector || !m_currentNodeId) {
        return;
    }
    if (*m_currentNodeId < 0 || dbName.isEmpty() || rowId == 0) {
        return;
    }

    m_imageRecipientConnector->requestImage(
        *m_currentNodeId,
        rowId,
        dbName,
        ImageRequestReason::ForDrawForModalWindow,
        false
    );
}

void TableInteractImageRequestAndClipboardIntegrationController::requestImageForCopyToClipboard(
    quint64 rowId,
    const QString &dbName
)
{
    if (!m_imageRecipientConnector || !m_tableView || !m_currentNodeId) {
        return;
    }
    if (*m_currentNodeId <= 0 || dbName.isEmpty() || rowId == 0) {
        QMessageBox::warning(m_tableView,
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Не удалось получить изображение с сервера"),
                             QMessageBox::Ok);
        return;
    }

    if (m_copyImagePendingRowIds.isEmpty()) {
        QGuiApplication::setOverrideCursor(Qt::BusyCursor);
    }
    m_copyImagePendingRowIds.insert(rowId);

    m_imageRecipientConnector->requestImage(
        *m_currentNodeId,
        rowId,
        dbName,
        ImageRequestReason::ForCopyToClipboard,
        false
    );
}

void TableInteractImageRequestAndClipboardIntegrationController::onImagePartReceived(
    int nodeId,
    quint64 rowId,
    bool small,
    const QString &dbName,
    const QString &reason,
    const QImage &image,
    const QString &linkName,
    const QString &linkUrl,
    quint64 requestSeq
)
{
    Q_UNUSED(small);
    Q_UNUSED(requestSeq);

    if (!m_tableModel || !m_currentNodeId || !m_currentTableMutex || !m_currentTableData) {
        return;
    }
    if (nodeId != *m_currentNodeId) {
        return;
    }

    // Берём снимок колонок, чтобы сопоставить dbName -> column index
    QVector<ColumnDescriptor> columns;
    {
        std::shared_lock<std::shared_mutex> lock(*m_currentTableMutex);
        columns = m_currentTableData->second;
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
    const int rc = m_tableModel->rowCount();
    for (int r = 0; r < rc; ++r) {
        const QModelIndex idIndex = m_tableModel->index(r, idColIdx);
        const QVariant idV = m_tableModel->data(idIndex, Qt::EditRole);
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
        ImgView::showModal(m_tableView, image, title);
        return;
    }

    if (reason == QStringLiteral("for_copy_to_clipboard")) {
        if (image.isNull()) {
            QMessageBox::warning(m_tableView,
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

    const QModelIndex cellIndex = m_tableModel->index(foundRow, targetColIdx);
    m_tableModel->setData(cellIndex, QVariant::fromValue(cell), Qt::EditRole);

    if (m_structureController) {
        m_structureController->recalculateRowHeights();
    }
}

void TableInteractImageRequestAndClipboardIntegrationController::onImageReceived(
    int nodeId,
    quint64 rowId,
    bool small,
    quint64 requestSeq
)
{
    Q_UNUSED(nodeId);
    Q_UNUSED(requestSeq);

    if (small) {
        return;
    }

    if (m_copyImagePendingRowIds.contains(rowId) && m_tableView) {
        m_copyImagePendingRowIds.remove(rowId);
        QMessageBox::warning(m_tableView,
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Не удалось получить изображение с сервера"),
                             QMessageBox::Ok);
        if (m_copyImagePendingRowIds.isEmpty()) {
            QGuiApplication::restoreOverrideCursor();
        }
    }
}

void TableInteractImageRequestAndClipboardIntegrationController::handleImagesError(const QString &message)
{
    qWarning() << "imagesError:" << message;

    if (m_copyImagePendingRowIds.isEmpty() || !m_tableView) {
        return;
    }

    m_copyImagePendingRowIds.clear();
    QMessageBox::warning(m_tableView,
                         QStringLiteral("Ошибка"),
                         QStringLiteral("Не удалось получить изображение с сервера"),
                         QMessageBox::Ok);
    QGuiApplication::restoreOverrideCursor();
}
