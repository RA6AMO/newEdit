// ValueDialogFactory.cpp
#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "Dialogs_for_row_add/NumAdd.h"  // NumAddDialog
#include "Dialogs_for_row_add/TextAdd.h" // TextAddDialog
#include "Dialogs_for_row_add/DateAdd.h"  // DateAddDialog
#include "Dialogs_for_row_add/ImageWithLinkAdd.h" // ImageWithLinkAddDialog
#include "Dialogs_for_row_add/BoolAdd.h" // BoolAddDialog
#include "Dialogs_for_row_add/ChoiceAdd.h" // ChoiceAddDialog
#include "Dialogs_for_row_add/BlueprintAdd.h" // BlueprintAddDialog
#include "Dialogs_for_row_add/FilesAdd/FilesTpAddDialog.h"
#include <QDebug>

// + другие диалоги: image...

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

    case TableColumnType::String:
        if (fieldDbName.trimmed().compare(QStringLiteral("cutting_materials"), Qt::CaseInsensitive) == 0 ||
            fieldDbName.trimmed().compare(QStringLiteral("status"), Qt::CaseInsensitive) == 0) {
            return ChoiceAddDialog::edit(parent, fieldDbName, fieldTitle, initial, canGoBack, isLast);
        }
        return TextAddDialog::edit(parent, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::Date:
        return DateAddDialog::edit(parent, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::Image:
    {
        qWarning() << "Delegate editor is not implemented yet for field:" << fieldDbName;
        EditResult r;
        r.nav = EditNav::Next;
        r.setScalarPayload(QVariant());
        return r;
    }

    {
        qWarning() << "Delegate editor is not implemented yet for field:" << fieldDbName;
        EditResult r;
        r.nav = EditNav::Next;
        r.setScalarPayload(QVariant());
        return r;
    }

        return ImageWithLinkAddDialog::edit(parent, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::Blueprint:
        return BlueprintAddDialog::edit(parent, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::TechProcess:
    case TableColumnType::Version:

    case TableColumnType::File:
        return FilesTpAddDialog::editForRowCreate(parent, fieldTitle, initial, canGoBack, isLast);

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
