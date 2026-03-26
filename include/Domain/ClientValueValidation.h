#pragma once

#include <QString>
#include <QVariant>

#include <optional>

#include "Table/TableColumnType.h"

enum class ClientValidationStage
{
    DialogNext,
    ConnectorGuard
};

struct ValidationContext
{
    QString table;
    QString dbName;
    TableColumnType type = TableColumnType::String;
    bool isNullable = false;
    int currentNodeId = -1;
    ClientValidationStage stage = ClientValidationStage::DialogNext;
};

struct ValidationResult
{
    bool ok = true;
    QString message;
    std::optional<QVariant> normalizedValue;
};

ValidationResult validateAndNormalize(const ValidationContext &context, const QVariant &value, bool isNull);
