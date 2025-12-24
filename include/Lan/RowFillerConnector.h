#pragma once
#include "Table/TableColumnType.h"

struct NewRowDraft {
    QString table;
    QVariantMap fields;                 // dbName -> QVariant (int/double/string/url/date/...)
    QVariantMap additionalFields;       // dbName -> QVariant (int/double/string/url/date/...)
    QHash<QString,TableColumnType> Types; // dbName -> type
    QHash<QString, QString> LinkOpt; // dbName -> url
    QHash<QString, QString> NameOpt;  // dbName -> bytes (png/jpg/...)
    QHash<QString, QString> filesPathOpt;  // dbName -> bytes

};
