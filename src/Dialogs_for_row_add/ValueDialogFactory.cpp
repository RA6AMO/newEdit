// ValueDialogFactory.cpp
#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "Dialogs_for_row_add/NumAdd.h"  // NumAddDialog
#include "Dialogs_for_row_add/TextAdd.h" // TextAddDialog
#include "Dialogs_for_row_add/DateAdd.h"  // DateAddDialog
#include "Dialogs_for_row_add/ImageWithLinkAdd.h" // ImageWithLinkAddDialog
#include "Dialogs_for_row_add/BoolAdd.h" // BoolAddDialog
#include "Dialogs_for_row_add/ChoiceAdd.h" // ChoiceAddDialog
#include "Dialogs_for_row_add/ChoiceOnlyOneAdd.h" // ChoiceOnlyOneAddDialog
#include "Dialogs_for_row_add/InterfaceCatalogLookupDialog.h"
#include "Dialogs_for_row_add/BlueprintAdd.h" // BlueprintAddDialog
#include "Dialogs_for_row_add/FilesAdd/FilesTpAddDialog.h"
#include "Dialogs_for_row_add/FilesAdd/FilesSelectionStats.h"
#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"
#include "Domain/ClientValueValidation.h"
#include <QMessageBox>
#include <QDebug>

namespace {
QVector<FileEntry> decodeSelectedFiles(const EditResult &result)
{
    QVector<FileEntry> entries;
    if (!result.payload) {
        return entries;
    }

    const QVariant raw = result.payload->meta.value(QStringLiteral("selectedFiles"));
    if (!raw.isValid()) {
        return entries;
    }

    const QVariantList list = raw.toList();
    entries.reserve(list.size());
    for (const QVariant &entryVar : list) {
        const QVariantMap m = entryVar.toMap();
        if (m.isEmpty()) {
            continue;
        }
        FileEntry e;
        e.relativePath = m.value(QStringLiteral("relativePath")).toString();
        e.localPath = m.value(QStringLiteral("localPath")).toString();
        e.fileId = m.value(QStringLiteral("fileId")).toString();
        e.size = m.value(QStringLiteral("size")).toLongLong();
        e.mime = m.value(QStringLiteral("mime")).toString();
        e.source = static_cast<FileSource>(m.value(QStringLiteral("source")).toInt());
        e.checked = m.value(QStringLiteral("checked")).toBool();
        e.isReadOnly = m.value(QStringLiteral("isReadOnly")).toBool();
        entries.push_back(std::move(e));
    }
    return entries;
}

bool shouldValidateOnDialogNext(const TableColumnType type)
{
    switch (type) {
    case TableColumnType::Integer:
    case TableColumnType::String:
    case TableColumnType::Double:
    case TableColumnType::Boolean:
    case TableColumnType::Date:
        return true;

    case TableColumnType::Image:
    case TableColumnType::File:
    case TableColumnType::FileWithLink:
    case TableColumnType::Folder:
    case TableColumnType::Link:
    case TableColumnType::ButtonDelegate:
    case TableColumnType::CustomDelegate:
    case TableColumnType::Blueprint:
    case TableColumnType::TechProcess:
    case TableColumnType::Version:
        return false;
    }
    return false;
}

QString normalizeTableName(QString tableName)
{
    tableName = tableName.trimmed().toLower();
    if (tableName.contains(QStringLiteral("."))) {
        tableName = tableName.section(QStringLiteral("."), -1);
    }
    return tableName;
}

bool isObjectInterfaceBindingInterfaceIdField(const QString &tableName,
                                              const QString &fieldDbName)
{
    return normalizeTableName(tableName) == QStringLiteral("object_interface_binding")
        && fieldDbName.trimmed().toLower() == QStringLiteral("interface_id");
}

template <typename DialogInvoker>
EditResult runValidatedDialog(DialogInvoker &&showDialog,
                              QWidget *parent,
                              const TableColumnType type,
                              const QString &tableName,
                              const QString &fieldDbName,
                              const EditResult &initial,
                              const int currentNodeId)
{
    EditResult currentInitial = initial;
    while (true) {
        EditResult result = showDialog(currentInitial);
        if (result.nav != EditNav::Next || !shouldValidateOnDialogNext(type)) {
            return result;
        }

        const auto effectiveValue = result.effectiveValue();
        const QVariant rawValue = (effectiveValue && effectiveValue->isValid()) ? *effectiveValue : QVariant();

        ValidationContext context;
        context.table = tableName;
        context.dbName = fieldDbName;
        context.type = type;
        context.isNullable = result.itsNullable;
        context.currentNodeId = currentNodeId;
        context.stage = ClientValidationStage::DialogNext;

        const ValidationResult validation = validateAndNormalize(context, rawValue, result.itsNull);
        if (!validation.ok) {
            QMessageBox::warning(parent,
                                 QStringLiteral("Ошибка"),
                                 validation.message.isEmpty()
                                     ? QStringLiteral("Невалидное значение.")
                                     : validation.message);
            currentInitial = result;
            continue;
        }

        if (!result.itsNull && validation.normalizedValue.has_value()) {
            result.setScalarPayload(*validation.normalizedValue);
        }

        return result;
    }
}
} // namespace

EditResult ValueDialogFactory::edit(QWidget* parent,
                                    TableColumnType type,
                                    const QString& tableName,
                                    const QString& fieldDbName,
                                    const QString& fieldTitle,
                                    const EditResult& initial,
                                    int currentNodeId,
                                    bool canGoBack,
                                    bool isLast)
{
    switch (type) {
    case TableColumnType::Integer:
        if (isObjectInterfaceBindingInterfaceIdField(tableName, fieldDbName)) {
            return runValidatedDialog(
                [&](const EditResult &state) {
                    return InterfaceCatalogLookupDialog::edit(
                        parent,
                        fieldTitle,
                        state,
                        canGoBack,
                        isLast);
                },
                parent,
                type,
                tableName,
                fieldDbName,
                initial,
                currentNodeId);
        }
        return runValidatedDialog(
            [&](const EditResult &state) {
                return NumAddDialog::edit(
                    parent,
                    NumAddDialog::NumberMode::Integer,
                    fieldTitle,
                    state,
                    canGoBack,
                    isLast, fieldDbName);
            },
            parent,
            type,
            tableName,
            fieldDbName,
            initial,
            currentNodeId);

    case TableColumnType::Double:
        return runValidatedDialog(
            [&](const EditResult &state) {
                return NumAddDialog::edit(
                    parent,
                    NumAddDialog::NumberMode::Double,
                    fieldTitle,
                    state,
                    canGoBack,
                    isLast);
            },
            parent,
            type,
            tableName,
            fieldDbName,
            initial,
            currentNodeId);

    case TableColumnType::Boolean:
        return runValidatedDialog(
            [&](const EditResult &state) {
                return BoolAddDialog::edit(parent, fieldTitle, state, canGoBack, isLast);
            },
            parent,
            type,
            tableName,
            fieldDbName,
            initial,
            currentNodeId);

    case TableColumnType::String: {
        const QString key = fieldDbName.trimmed().toLower();
        if (ChoiceOnlyOneAddDialog::hasOptionsForField(key, currentNodeId, tableName)) {
            return runValidatedDialog(
                [&](const EditResult &state) {
                    return ChoiceOnlyOneAddDialog::edit(
                        parent,
                        fieldDbName,
                        fieldTitle,
                        state,
                        currentNodeId,
                        tableName,
                        canGoBack,
                        isLast);
                },
                parent,
                type,
                tableName,
                fieldDbName,
                initial,
                currentNodeId);
        }
        if (ChoiceAddDialog::kFieldOptions.contains(key)) {
            return ChoiceAddDialog::edit(parent, fieldDbName, fieldTitle, initial, canGoBack, isLast);
        }
        return runValidatedDialog(
            [&](const EditResult &state) {
                return TextAddDialog::edit(parent, fieldTitle, state, canGoBack, isLast);
            },
            parent,
            type,
            tableName,
            fieldDbName,
            initial,
            currentNodeId);
    }

    case TableColumnType::Date:
        return runValidatedDialog(
            [&](const EditResult &state) {
                return DateAddDialog::edit(parent, fieldTitle, state, canGoBack, isLast);
            },
            parent,
            type,
            tableName,
            fieldDbName,
            initial,
            currentNodeId);

    case TableColumnType::Image:
        return ImageWithLinkAddDialog::edit(parent, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::Blueprint:
        return BlueprintAddDialog::edit(parent, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::TechProcess:
    {
        EditResult r;
        r.nav = EditNav::Next;
        r.setScalarPayload(QVariant());
        return r;
    }

    case TableColumnType::Version:
    {
        EditResult r;
        r.nav = EditNav::Next;
        r.setScalarPayload(QVariant());
        return r;
    }

    case TableColumnType::File:
    {
        EditResult fileInitial = initial;
        while (true) {
            EditResult out = FilesTpAddDialog::editForRowCreate(parent, fieldTitle, fileInitial, canGoBack, isLast);
            if (out.nav != EditNav::Next) {
                return out;
            }

            const QVector<FileEntry> selectedFiles = decodeSelectedFiles(out);
            const qint64 totalBytes = FilesSelectionStats::totalBytes(selectedFiles);
            if (totalBytes > FilesSelectionStats::MaxTotalBytes) {
                QMessageBox::warning(
                    parent,
                    QStringLiteral("Слишком большой объем"),
                    QStringLiteral("Суммарный размер файлов не должен превышать 1 ГБ."));
                fileInitial = out;
                continue;
            }

            // Нормализуем payload в одном месте: count + selectedFiles + totalBytes.
            const QVariantMap preservedMeta = out.payload ? out.payload->meta : QVariantMap{};
            out.setScalarPayload(selectedFiles.size());
            if (out.payload) {
                out.payload->meta = preservedMeta;
                out.payload->meta.insert(QStringLiteral("totalBytes"), totalBytes);
            }
            return out;
        }
    }

    case TableColumnType::FileWithLink:
    case TableColumnType::Folder:
    case TableColumnType::Link:
    case TableColumnType::ButtonDelegate:
    {
        EditResult r;
        r.nav = EditNav::Next;
        r.setScalarPayload(QVariant(QStringLiteral("BTNdelegate")));
        return r;
    }
    case TableColumnType::CustomDelegate:
    {
        EditResult r;
        r.nav = EditNav::Next;
        r.setScalarPayload(QVariant(QStringLiteral("CustomDelegate")));
        return r;
    }
    }
    return EditResult();
}
