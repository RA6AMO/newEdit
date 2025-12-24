// ValueDialogFactory.cpp
#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "Dialogs_for_row_add/NumAdd.h"  // NumAddDialog
#include "Dialogs_for_row_add/TextAdd.h" // TextAddDialog
#include "Dialogs_for_row_add/DateAdd.h"  // DateAddDialog
#include "Dialogs_for_row_add/ImageWithLinkAdd.h" // ImageWithLinkAddDialog

// + другие диалоги: image...

EditResult ValueDialogFactory::edit(QWidget* parent,
                                    TableColumnType type,
                                    const EditResult& initial,
                                    int numOfColumn,
                                    bool isLast)
{
    const bool canGoBack = (numOfColumn > 0);

    switch (type) {
    case TableColumnType::Integer:
        return NumAddDialog::edit(parent, NumAddDialog::NumberMode::Integer, initial, canGoBack, isLast);

    case TableColumnType::Double:
        return NumAddDialog::edit(parent, NumAddDialog::NumberMode::Double, initial, canGoBack, isLast);

    case TableColumnType::String:
        return TextAddDialog::edit(parent, initial, canGoBack, isLast);

    case TableColumnType::Date:
        return DateAddDialog::edit(parent, initial, canGoBack, isLast);

    case TableColumnType::Image:
        return ImageWithLinkAddDialog::edit(parent, ImageWithLinkAddDialog::ImageMode::Image, initial, canGoBack, isLast);

    case TableColumnType::ImageWithLink:
        return ImageWithLinkAddDialog::edit(parent, ImageWithLinkAddDialog::ImageMode::ImageWithLink, initial, canGoBack, isLast);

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
