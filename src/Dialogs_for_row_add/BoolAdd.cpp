// BoolAdd.cpp
#include "Dialogs_for_row_add/BoolAdd.h"
#include "Dialogs_for_row_add/DialogUiUtils.h"

BoolAddDialog::BoolAddDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUi(this);

    connect(BackBTN, &QPushButton::clicked, this, &BoolAddDialog::onBackClicked);
    connect(CancelBTN, &QPushButton::clicked, this, &BoolAddDialog::onCancelClicked);
    connect(NextBTN, &QPushButton::clicked, this, &BoolAddDialog::onNextClicked);
}

void BoolAddDialog::setValue(bool v)
{
    checkBox->setChecked(v);
}

bool BoolAddDialog::value() const
{
    return checkBox->isChecked();
}

void BoolAddDialog::onBackClicked()
{
    done(ResultPrev);
}

void BoolAddDialog::onCancelClicked()
{
    reject();
}

void BoolAddDialog::onNextClicked()
{
    // Для bool всегда валидно - просто завершаем шаг
    done(ResultNext);
}

EditResult BoolAddDialog::edit(QWidget* parent, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast)
{
    BoolAddDialog dlg(parent);
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);

    // Начальное значение
    if (initial.value && initial.value->isValid()) {
        dlg.setValue(initial.value->toBool());
    }

    DialogUiUtils::configureNavButtons(dlg.BackBTN, dlg.NextBTN, canGoBack, isLast);

    const int result = dlg.exec();

    EditResult editResult;
    if (result == ResultPrev) {
        editResult.nav = EditNav::Prev;
    } else if (result == ResultNext) {
        editResult.nav = EditNav::Next;
        editResult.value = QVariant::fromValue(dlg.value());
    } else {
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}
