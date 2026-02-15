// ValueDialogFactory.cpp
#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "Dialogs_for_row_add/NumAdd.h"  // NumAddDialog
#include "Dialogs_for_row_add/TextAdd.h" // TextAddDialog
#include "Dialogs_for_row_add/DateAdd.h"  // DateAddDialog
#include "Dialogs_for_row_add/ImageWithLinkAdd.h" // ImageWithLinkAddDialog
#include "Dialogs_for_row_add/BoolAdd.h" // BoolAddDialog
#include "Dialogs_for_row_add/ChoiceAdd.h" // ChoiceAddDialog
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
        if (fieldDbName.trimmed().compare(QStringLiteral("cutting_materials"), Qt::CaseInsensitive) == 0) {
            return ChoiceAddDialog::edit(parent, fieldDbName, fieldTitle, initial, canGoBack, isLast);
        }
        return TextAddDialog::edit(parent, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::Date:
        return DateAddDialog::edit(parent, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::Image:
        return ImageWithLinkAddDialog::edit(parent, ImageWithLinkAddDialog::ImageMode::Image, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::ImageWithLink:
        return ImageWithLinkAddDialog::edit(parent, ImageWithLinkAddDialog::ImageMode::ImageWithLink, fieldTitle, initial, canGoBack, isLast);

    case TableColumnType::Blueprint:
    {
        qWarning() << "Blueprint editor is not implemented yet for field:" << fieldDbName;
        EditResult r;
        r.nav = EditNav::Next;
        r.value = QVariant();
        return r;
    }
    case TableColumnType::TechProcess:
    {
        qWarning() << "TechProcess editor is not implemented yet for field:" << fieldDbName;
        EditResult r;
        r.nav = EditNav::Next;
        r.value = QVariant();
        return r;
    }

    case TableColumnType::File:
    case TableColumnType::FileWithLink:
    case TableColumnType::Folder:
    case TableColumnType::Link:
    case TableColumnType::ButtonDelegate:
    {
        EditResult r;
        r.nav = EditNav::Next;
        r.value = QVariant(QStringLiteral("BTNdelegate"));
        return r;
    }
    case TableColumnType::CustomDelegate:
    {
        EditResult r;
        r.nav = EditNav::Next;
        r.value = QVariant(QStringLiteral("CustomDelegate"));
        return r;
    }
    }
    return EditResult();
}
