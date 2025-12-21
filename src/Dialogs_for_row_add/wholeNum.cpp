// wholeNum.cpp
#include "wholeNum.h"



wholeNumAddDialog::wholeNumAddDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUi(this);

    lineEditWhole->setValidator(
        new QIntValidator(std::numeric_limits<int>::min(),
                          std::numeric_limits<int>::max(),
                          lineEditWhole)
    );

    // Настройка текстов кнопок
    BackBTN->setText("Назад");
    CancelBTN->setText("Отмена");

    // Подключение слотов к кнопкам
    connect(BackBTN, &QPushButton::clicked, this, &wholeNumAddDialog::onBackClicked);
    connect(CancelBTN, &QPushButton::clicked, this, &wholeNumAddDialog::onCancelClicked);
    connect(NextBTN, &QPushButton::clicked, this, &wholeNumAddDialog::onNextClicked);
}

void wholeNumAddDialog::setValue(qint64 v)
{
    lineEditWhole->setText(QString::number(v));
}

std::optional<qint64> wholeNumAddDialog::value() const
{
    bool ok = false;
    const qint64 v = lineEditWhole->text().trimmed().toLongLong(&ok);
    if (!ok) return std::nullopt;
    return v;
}

void wholeNumAddDialog::onBackClicked()
{
    done(ResultPrev);
}

void wholeNumAddDialog::onCancelClicked()
{
    reject();
}

void wholeNumAddDialog::onNextClicked()
{
    // Валидация только при нажатии "Далее"
    const auto v = value();
    if (!v) {
        QMessageBox::warning(this, "Ошибка", "Введите целое число.");
        return; // Не закрываем диалог, остаёмся на текущей колонке
    }
    // Если валидно - закрываем с кодом ResultNext
    done(ResultNext);
}

EditResult wholeNumAddDialog::edit(QWidget* parent, const QVariant& initial, bool canGoBack, bool isLast)
{
    wholeNumAddDialog dlg(parent);

    // Установка начального значения, если валидно
    if (initial.isValid()) {
        bool ok = false;
        qint64 val = initial.toLongLong(&ok);
        if (ok) {
            dlg.setValue(val);
        }
    }

    // Управление кнопкой "Назад"
    dlg.BackBTN->setEnabled(canGoBack);
    dlg.BackBTN->setVisible(canGoBack);

    // Изменение текста кнопки "Далее" на последнем шаге
    if (isLast) {
        dlg.NextBTN->setText("Готово");
    } else {
        dlg.NextBTN->setText("Добавить");
    }

    // Выполнение диалога
    const int result = dlg.exec();

    EditResult editResult;

    if (result == ResultPrev) {
        editResult.nav = EditNav::Prev;
        // При "Назад" значение игнорируем (невалидный ввод не тащим никуда)
    } else if (result == ResultNext) {
        editResult.nav = EditNav::Next;
        // При "Далее" значение уже проверено в onNextClicked
        const auto v = dlg.value();
        if (v) {
            editResult.value = QVariant::fromValue(*v);
        }
        // Если невалидно (не должно случиться, но на всякий случай)
        // value останется nullopt, цикл останется на текущей колонке
    } else {
        // Cancel или любое другое закрытие = отмена
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}
