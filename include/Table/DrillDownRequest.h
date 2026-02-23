#pragma once

#include <QMetaType>
#include <QString>
#include <QVariant>
#include <QVector>

#include "Table/TableColumnType.h"

struct DrillDownFilterEquals
{
    QString dbName;
    TableColumnType type = TableColumnType::String;
    QVariant value;
};

struct DrillDownRequest
{
    bool openInNewWindow = true;
    int targetNodeId = -1;
    QVector<DrillDownFilterEquals> equalsFilters;
};

Q_DECLARE_METATYPE(DrillDownRequest)
