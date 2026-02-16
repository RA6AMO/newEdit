// BoolAdd.cpp
#include "Dialogs_for_row_add/BoolAdd.h"
#include "Dialogs_for_row_add/DialogUiUtils.h"
#include <QCheckBox>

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
    const auto initialValue = initial.effectiveValue();
    if (initialValue && initialValue->isValid()) {
        dlg.setValue(initialValue->toBool());
    }

    // Nullable/NULL UI
    dlg.checkBox_Nullble->setVisible(initial.itsNullable);
    dlg.checkBox_Nullble->setChecked(initial.itsNullable ? initial.itsNull : false);

    bool cachedValue = false;
    bool hasCache = false;
    auto applyNullState = [&]() {
        const bool isNull = dlg.checkBox_Nullble->isChecked();
        if (isNull) {
            if (!hasCache) {
                cachedValue = dlg.checkBox->isChecked();
                hasCache = true;
            }
            dlg.checkBox->setChecked(false);
            dlg.checkBox->setEnabled(false);
        } else {
            dlg.checkBox->setEnabled(true);
            if (hasCache) {
                dlg.checkBox->setChecked(cachedValue);
            }
        }
    };
    QObject::connect(dlg.checkBox_Nullble, &QCheckBox::toggled, &dlg, [&]() { applyNullState(); });
    applyNullState();

    DialogUiUtils::configureNavButtons(dlg.BackBTN, dlg.NextBTN, canGoBack, isLast);

    const int result = dlg.exec();

    EditResult editResult;
    editResult.itsNullable = initial.itsNullable;
    editResult.itsNull = initial.itsNullable && dlg.checkBox_Nullble->isChecked();
    if (result == ResultPrev) {
        editResult.nav = EditNav::Prev;
    } else if (result == ResultNext) {
        editResult.nav = EditNav::Next;
        if (!editResult.itsNull) {
            editResult.setScalarPayload(QVariant::fromValue(dlg.value()));
        }
    } else {
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}
