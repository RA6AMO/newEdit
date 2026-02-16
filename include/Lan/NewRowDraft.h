#pragma once

#include <QHash>
#include <QString>
#include <QVariantMap>

#include "Table/TableColumnType.h"

struct NewRowDraft {
    QString table;
    QVariantMap fields; // dbName -> QVariant (int/double/string/url/date/...)
    QVariantMap additionalFields;
    QHash<QString, TableColumnType> Types; // dbName -> type
    QHash<QString, QString> LinkOpt; // dbName -> url
    QHash<QString, QString> NameOpt; // dbName -> name
    QHash<QString, QString> filesPathOpt; // dbName -> file path
    QHash<QString, QString> blueprintCorrelationIds; // dbName -> correlationId
};
