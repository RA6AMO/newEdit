// TextAdd.cpp
#include "Dialogs_for_row_add/TextAdd.h"
#include "Dialogs_for_row_add/DialogUiUtils.h"
#include <QCheckBox>

TextAddDialog::TextAddDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUi(this);

    connect(BackBTN, &QPushButton::clicked, this, &TextAddDialog::onBackClicked);
    connect(CancelBTN, &QPushButton::clicked, this, &TextAddDialog::onCancelClicked);
    connect(NextBTN, &QPushButton::clicked, this, &TextAddDialog::onNextClicked);
}

void TextAddDialog::setText(const QString& text)
{
    plainTextEdit->setPlainText(text);
}

QString TextAddDialog::text() const
{
    return plainTextEdit->toPlainText();
}

void TextAddDialog::onBackClicked()
{
    done(ResultPrev);
}

void TextAddDialog::onCancelClicked()
{
    reject();
}

void TextAddDialog::onNextClicked()
{
    // Пустой текст разрешён — просто завершаем шаг.
    done(ResultNext);
}

EditResult TextAddDialog::edit(QWidget* parent, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast)
{
    TextAddDialog dlg(parent);
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);

    // Начальное значение
    const auto initialValue = initial.effectiveValue();
    if (initialValue && initialValue->isValid()) {
        dlg.setText(initialValue->toString());
    }

    // Nullable/NULL UI
    dlg.checkBox_Nullble->setVisible(initial.itsNullable);
    dlg.checkBox_Nullble->setChecked(initial.itsNullable ? initial.itsNull : false);

    QString cachedText;
    bool hasCache = false;
    auto applyNullState = [&]() {
        const bool isNull = dlg.checkBox_Nullble->isChecked();
        if (isNull) {
            if (!hasCache) {
                cachedText = dlg.plainTextEdit->toPlainText();
                hasCache = true;
            }
            dlg.plainTextEdit->clear();
            dlg.plainTextEdit->setEnabled(false);
        } else {
            dlg.plainTextEdit->setEnabled(true);
            if (hasCache) {
                dlg.plainTextEdit->setPlainText(cachedText);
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
            editResult.setScalarPayload(QVariant::fromValue(dlg.text()));
        }
    } else {
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}
