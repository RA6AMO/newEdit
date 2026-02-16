#pragma once

#include <QJsonArray>
#include <QString>
#include <QVector>

#include "Table/FilterDialog.h"

QJsonArray serializeFiltersToJsonArray(const QVector<FilterDialog::FilterSpec> &filters);
QString serializeFiltersToCompactJson(const QVector<FilterDialog::FilterSpec> &filters);
