#pragma once

#include <QObject>
#include <QSet>

#include <shared_mutex>
#include <utility>

#include "Table/TableColumnType.h"

class MainTable;
class TableDataModel;
class ImageRecipientConnector;
class TableInteractTableStructureAndViewConfigurationController;
class QImage;

class TableInteractImageRequestAndClipboardIntegrationController : public QObject
{
    Q_OBJECT
public:
    TableInteractImageRequestAndClipboardIntegrationController(
        MainTable *tableView,
        TableDataModel *tableModel,
        ImageRecipientConnector *imageRecipientConnector,
        TableInteractTableStructureAndViewConfigurationController *structureController,
        std::shared_mutex *currentTableMutex,
        std::pair<QString, QVector<ColumnDescriptor>> *currentTableData,
        int *currentNodeId,
        QObject *parent = nullptr
    );

    void requestImageForModalWindow(quint64 rowId, const QString &dbName);
    void requestImageForCopyToClipboard(quint64 rowId, const QString &dbName);

public slots:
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
    MainTable *m_tableView = nullptr;
    TableDataModel *m_tableModel = nullptr;
    ImageRecipientConnector *m_imageRecipientConnector = nullptr;
    TableInteractTableStructureAndViewConfigurationController *m_structureController = nullptr;
    std::shared_mutex *m_currentTableMutex = nullptr;
    std::pair<QString, QVector<ColumnDescriptor>> *m_currentTableData = nullptr;
    int *m_currentNodeId = nullptr;

    QSet<quint64> m_copyImagePendingRowIds;
};
