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
    QHash<QString, bool> Nullables; // dbName -> nullable from server schema
    QHash<QString, QString> filesPathOpt; // dbName -> file path
    QHash<QString, QString> blueprintCorrelationIds; // dbName -> correlationId
    QHash<QString, QString> fileCorrelationIds; // dbName -> correlationId for follow-up file upload
};
