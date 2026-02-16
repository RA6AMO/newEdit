#pragma once
#include <QVariant>
#include <optional>
#include "Table/TableColumnType.h"      // TableColumnType

enum class EditNav { Prev, Cancel, Next };

struct EditPayload {
    enum class Kind {
        None,
        Scalar,
        ImageWithMeta,
        BlueprintDraft
    };

    Kind kind = Kind::None;
    QVariant primaryValue;
    QVariant secondaryValue;
    QVariantMap meta;
};

struct EditResult {
    EditNav nav = EditNav::Cancel;
    std::optional<EditPayload> payload; // универсальный формат для сложных структур
    // Legacy-поля оставлены для плавной миграции существующего кода/диалогов.
    std::optional<QVariant> value;
    std::optional<QVariant> additionalValue;
    QString Name;
    QString Link;
    bool itsNullable{false};
    bool itsNull{false};

    void setScalarPayload(const QVariant &v)
    {
        EditPayload p;
        p.kind = EditPayload::Kind::Scalar;
        p.primaryValue = v;
        payload = p;
        value = v;
    }

    void setImagePayload(const QVariant &image, const QVariant &preview, const QString &name = QString(), const QString &link = QString())
    {
        EditPayload p;
        p.kind = EditPayload::Kind::ImageWithMeta;
        p.primaryValue = image;
        p.secondaryValue = preview;
        if (!name.isEmpty()) {
            p.meta.insert(QStringLiteral("name"), name);
        }
        if (!link.isEmpty()) {
            p.meta.insert(QStringLiteral("link"), link);
        }
        payload = p;
        value = image;
        additionalValue = preview;
        Name = name;
        Link = link;
    }

    void setBlueprintPayload(const QVariantMap &draft)
    {
        EditPayload p;
        p.kind = EditPayload::Kind::BlueprintDraft;
        p.meta = draft;
        payload = p;
        // Для совместимости: дублируем в value, чтобы старый код не терял данные.
        value = draft;
    }

    std::optional<QVariant> effectiveValue() const
    {
        if (payload && payload->kind != EditPayload::Kind::None && payload->primaryValue.isValid()) {
            return payload->primaryValue;
        }
        return value;
    }

    std::optional<QVariant> effectiveAdditionalValue() const
    {
        if (payload && payload->kind != EditPayload::Kind::None && payload->secondaryValue.isValid()) {
            return payload->secondaryValue;
        }
        return additionalValue;
    }

    QString effectiveName() const
    {
        if (payload && payload->meta.contains(QStringLiteral("name"))) {
            return payload->meta.value(QStringLiteral("name")).toString();
        }
        return Name;
    }

    QString effectiveLink() const
    {
        if (payload && payload->meta.contains(QStringLiteral("link"))) {
            return payload->meta.value(QStringLiteral("link")).toString();
        }
        return Link;
    }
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
