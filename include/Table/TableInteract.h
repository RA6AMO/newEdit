#pragma once
#include <QDebug>
#include <QtGlobal>
#include <QObject>
#include <QVariant>
#include <QString>
#include <QList>
#include <QMap>
#include <QVector>
#include <QPair>
#include <QHash>
#include <QSet>
#include <QStack>
#include <QModelIndex>
#include "MainTable.h"

class TableInteract : public QObject
{
    Q_OBJECT
public:

    TableInteract(MainTable *tableView,QObject *parent = nullptr);
    ~TableInteract();


    void itialTableLoad();

public slots:
    void tableInitializer();

private slots:
    void determineCellType(const QModelIndex &index);
    void handleHeaderAddRequested(int logicalIndex, bool addToRight, TableColumnType columnType, const QString &columnName);
    void handleHeaderDeleteRequested(int logicalIndex);
    void handleHeaderRenameRequested(int logicalIndex, const QString &newName);
    void handleRowAddRequested(int logicalIndex);
    void handleRowDeleteRequested(int logicalIndex);

private:
    TableDataModel *tableModel;
    MainTable *tableView;

    void setupConnections();



};
