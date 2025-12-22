// ValueDialogFactory.cpp
#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "Dialogs_for_row_add/NumAdd.h"  // NumAddDialog
#include "Dialogs_for_row_add/TextAdd.h" // TextAddDialog

// + другие диалоги: double/string/date/image...

EditResult ValueDialogFactory::edit(QWidget* parent,
                                    TableColumnType type,
                                    const QVariant& initial,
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
        // return dateDialog::edit(parent, initial, canGoBack, isLast);
        {
            EditResult result;
            result.nav = EditNav::Cancel;
            return result;
        }

    // Image / ImageWithLink / delegates — как решишь по UX
    default:
        {
            EditResult result;
            result.nav = EditNav::Cancel;
            return result;
        }
    }
}
