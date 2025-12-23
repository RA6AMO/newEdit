// TextAdd.cpp
#include "Dialogs_for_row_add/TextAdd.h"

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

EditResult TextAddDialog::edit(QWidget* parent, const EditResult& initial, bool canGoBack, bool isLast)
{
    TextAddDialog dlg(parent);

    // Начальное значение
    if (initial.value && initial.value->isValid()) {
        dlg.setText(initial.value->toString());
    }

    // Управление кнопкой "Назад"
    dlg.BackBTN->setEnabled(canGoBack);
    dlg.BackBTN->setVisible(canGoBack);

    // Изменение текста кнопки "Далее" на последнем шаге
    dlg.NextBTN->setText(isLast ? "Готово" : "Добавить");

    const int result = dlg.exec();

    EditResult editResult;
    if (result == ResultPrev) {
        editResult.nav = EditNav::Prev;
    } else if (result == ResultNext) {
        editResult.nav = EditNav::Next;
        editResult.value = QVariant::fromValue(dlg.text());
    } else {
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}
