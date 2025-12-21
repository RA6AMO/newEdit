// ValueDialogFactory.cpp
#include "ValueDialogFactory.h"
#include "wholeNum.h"         // wholeNumAddDialog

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
        return wholeNumAddDialog::edit(parent, initial, canGoBack, isLast);

    case TableColumnType::Double:
        // return doubleDialog::edit(parent, initial, canGoBack, isLast);
        {
            EditResult result;
            result.nav = EditNav::Cancel;
            return result;
        }

    case TableColumnType::String:
        // return stringDialog::edit(parent, initial, canGoBack, isLast);
        {
            EditResult result;
            result.nav = EditNav::Cancel;
            return result;
        }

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
