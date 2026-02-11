#pragma once
#include <QVariant>
#include <optional>
#include "Table/TableColumnType.h"      // TableColumnType

enum class EditNav { Prev, Cancel, Next };

struct EditResult {
    EditNav nav = EditNav::Cancel;
    std::optional<QVariant> value; // имеет смысл в основном для Next
    std::optional<QVariant> additionalValue; // имеет смысл в основном для Next
    QString Name;
    QString Link;
    bool itsNullable{false};
    bool itsNull{false};
};

class QWidget;

struct ValueDialogFactory {
    static EditResult edit(QWidget* parent,
                          TableColumnType type,
                          const QString& fieldDbName,
                          const QString& fieldTitle,
                          const EditResult& initial,
                          bool canGoBack,
                          bool isLast);
};
