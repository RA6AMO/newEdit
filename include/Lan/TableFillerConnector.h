
#pragma once
#include <QObject>
#include <QtGlobal>
#include <QString>
#include <QVector>

#include "Table/TableColumnType.h"

class QNetworkAccessManager;

class TableFillerConnector : public QObject
{
    Q_OBJECT

public:
    // Удобный конструктор: сам соберёт serverBaseUrl из SERVER_ADDRESS/SERVER_PORT.
    explicit TableFillerConnector(QObject *parent = nullptr);
    TableFillerConnector(QString serverBaseUrl,QObject *parent = nullptr);
    ~TableFillerConnector();

public slots:
    void requestDataAboutTable(int nodeId, quint64 requestSeq);

signals:
    void tableColumnsReceived(int nodeId, const QString &table, const QVector<ColumnDescriptor> &columns, quint64 requestSeq);
    void tableColumnsError(const QString &message);

private:
    QString serverBaseUrl;
    QString token;
    QNetworkAccessManager *networkManager = nullptr;
    quint64 m_requestGeneration = 0;

private slots:
    void ReplyAboutTable();

};
