#pragma once

#include <QObject>
#include <QString>
#include <QVector>
#include <QVariant>
#include <QtGlobal>

#include "Table/FilterDialog.h"
#include "Table/TableColumnType.h"

class QNetworkAccessManager;
class QNetworkReply;

class TableDataConnector : public QObject
{
    Q_OBJECT

public:
    explicit TableDataConnector(QObject *parent = nullptr);
    TableDataConnector(QString serverBaseUrl, QObject *parent = nullptr);
    ~TableDataConnector() override;

    void setExpectedColumns(int nodeId, const QVector<ColumnDescriptor> &columns);
    void invalidatePendingRequests();

public slots:
    void requestDataAboutData(int nodeId,
                              const QVector<FilterDialog::FilterSpec> &filters,
                              int offset,
                              int limit,
                              const QString &sortBy,
                              const QString &sortDir,
                              quint64 requestSeq);

signals:
    void tableDataReceived(int nodeId,
                           const QVector<QVector<QVariant>> &rows,
                           qint64 total,
                           int offset,
                           int limit,
                           quint64 requestSeq);
    void tableDataError(const QString &message);

private slots:
    void onReplyAboutData();

private:
    QString m_serverBaseUrl;
    QString m_token;
    QNetworkAccessManager *m_networkManager = nullptr;

    int m_expectedNodeId = -1;
    QString m_expectedTableName;
    QVector<QString> m_dbNameOrder;
    quint64 m_requestGeneration = 0;
    quint64 m_structureGeneration = 0;
};
