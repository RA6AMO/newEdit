#include "Lan/FilterSerialization.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace {
QString filterOpToString(FilterDialog::FilterOp op)
{
    switch (op) {
    case FilterDialog::FilterOp::Equals:
        return QStringLiteral("equals");
    case FilterDialog::FilterOp::Range:
        return QStringLiteral("range");
    case FilterDialog::FilterOp::In:
        return QStringLiteral("in");
    case FilterDialog::FilterOp::TextContains:
        return QStringLiteral("contains");
    }
    return QStringLiteral("equals");
}

QString nullModeToString(FilterDialog::NullMode mode)
{
    switch (mode) {
    case FilterDialog::NullMode::Any:
        return QStringLiteral("any");
    case FilterDialog::NullMode::NotNull:
        return QStringLiteral("not_null");
    case FilterDialog::NullMode::IsNull:
        return QStringLiteral("null");
    }
    return QStringLiteral("any");
}
} // namespace

QJsonArray serializeFiltersToJsonArray(const QVector<FilterDialog::FilterSpec> &filters)
{
    QJsonArray filtersArray;
    for (const auto &filterSpec : filters) {
        QJsonObject filterObject;
        filterObject.insert(QStringLiteral("dbName"), filterSpec.dbName);
        filterObject.insert(QStringLiteral("type"), static_cast<int>(filterSpec.type));
        filterObject.insert(QStringLiteral("op"), filterOpToString(filterSpec.op));
        filterObject.insert(QStringLiteral("nullMode"), nullModeToString(filterSpec.nullMode));

        if (filterSpec.v1.isValid()) {
            filterObject.insert(QStringLiteral("v1"), QJsonValue::fromVariant(filterSpec.v1));
        }
        if (filterSpec.v2.isValid()) {
            filterObject.insert(QStringLiteral("v2"), QJsonValue::fromVariant(filterSpec.v2));
        }
        filtersArray.append(filterObject);
    }
    return filtersArray;
}

QString serializeFiltersToCompactJson(const QVector<FilterDialog::FilterSpec> &filters)
{
    if (filters.isEmpty()) {
        return QString();
    }
    return QString::fromUtf8(QJsonDocument(serializeFiltersToJsonArray(filters)).toJson(QJsonDocument::Compact));
}
