// ValueDialogFactory.cpp
#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "Dialogs_for_row_add/NumAdd.h"  // NumAddDialog
#include "Dialogs_for_row_add/TextAdd.h" // TextAddDialog
#include "Dialogs_for_row_add/DateAdd.h"  // DateAddDialog
#include "Dialogs_for_row_add/ImageWithLinkAdd.h" // ImageWithLinkAddDialog
#include "Dialogs_for_row_add/BoolAdd.h" // BoolAddDialog
#include "Dialogs_for_row_add/ChoiceAdd.h" // ChoiceAddDialog
#include "Dialogs_for_row_add/ChoiceOnlyOneAdd.h" // ChoiceOnlyOneAddDialog
#include "Dialogs_for_row_add/BlueprintAdd.h" // BlueprintAddDialog
#include "Dialogs_for_row_add/FilesAdd/FilesTpAddDialog.h"
#include "Dialogs_for_row_add/FilesAdd/FilesSelectionStats.h"
#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"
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
} // namespace

EditResult ValueDialogFactory::edit(QWidget* parent,
                                    TableColumnType type,
                                    const QString& fieldDbName,
                                    const QString& fieldTitle,
                                    const EditResult& initial,
                                    bool canGoBack,
                                    bool isLast)
{
    switch (type) {
    case TableColumnType::Integer:
        return NumAddDialog::edit(parent, NumAddDialog::NumberMode::Integer, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::Double:
        return NumAddDialog::edit(parent, NumAddDialog::NumberMode::Double, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::Boolean:
        return BoolAddDialog::edit(parent, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::String: {
        const QString key = fieldDbName.trimmed().toLower();
        if (ChoiceOnlyOneAddDialog::kSingleChoiceFieldOptions.contains(key)) {
            return ChoiceOnlyOneAddDialog::edit(parent, fieldDbName, fieldTitle, initial, canGoBack, isLast);
        }
        if (ChoiceAddDialog::kFieldOptions.contains(key)) {
            return ChoiceAddDialog::edit(parent, fieldDbName, fieldTitle, initial, canGoBack, isLast);
        }
        return TextAddDialog::edit(parent, fieldTitle, initial, canGoBack, isLast);
    }

    case TableColumnType::Date:
        return DateAddDialog::edit(parent, fieldTitle, initial, canGoBack, isLast);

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
