// NumAdd.cpp
#include "Dialogs_for_row_add/NumAdd.h"
#include <QDoubleValidator>
#include <QLocale>
#include <QMetaType>



NumAddDialog::NumAddDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUi(this);

    configureForMode(NumberMode::Integer);


    // Подключение слотов к кнопкам
    connect(BackBTN, &QPushButton::clicked, this, &NumAddDialog::onBackClicked);
    connect(CancelBTN, &QPushButton::clicked, this, &NumAddDialog::onCancelClicked);
    connect(NextBTN, &QPushButton::clicked, this, &NumAddDialog::onNextClicked);
}

void NumAddDialog::configureForMode(NumberMode mode)
{
    m_mode = mode;

    if (mode == NumberMode::Integer) {
        label->setText("Целое число");
        lineEditWhole->setValidator(
            new QIntValidator(std::numeric_limits<int>::min(),
                              std::numeric_limits<int>::max(),
                              lineEditWhole)
        );
        return;
    }

    // Double (locale-aware)
    label->setText("Введите число");
    auto* v = new QDoubleValidator(-1e9, 1e9, 6, lineEditWhole);
    v->setNotation(QDoubleValidator::StandardNotation);
    v->setLocale(QLocale::system());
    lineEditWhole->setValidator(v);
}

void NumAddDialog::setValue(qint64 v)
{
    lineEditWhole->setText(QString::number(v));
}

std::optional<qint64> NumAddDialog::value() const
{
    bool ok = false;
    const qint64 v = lineEditWhole->text().trimmed().toLongLong(&ok);
    if (!ok) return std::nullopt;
    return v;
}

void NumAddDialog::setValueDouble(double v)
{
    lineEditWhole->setText(QLocale::system().toString(v, 'f', 6));
}

std::optional<double> NumAddDialog::valueDouble() const
{
    const QString text = lineEditWhole->text().trimmed();
    bool ok = false;
    const double v = QLocale::system().toDouble(text, &ok);
    if (!ok) return std::nullopt;
    return v;
}

void NumAddDialog::onBackClicked()
{
    done(ResultPrev);
}

void NumAddDialog::onCancelClicked()
{
    reject();
}

void NumAddDialog::onNextClicked()
{
    // Валидация только при нажатии "Далее"
    if (m_mode == NumberMode::Integer) {
        const auto v = value();
        if (!v) {
            QMessageBox::warning(this, "Ошибка", "Введите целое число.");
            return; // Не закрываем диалог, остаёмся на текущей колонке
        }
    } else {
        const auto v = valueDouble();
        if (!v) {
            QMessageBox::warning(this, "Ошибка", "Введите число.");
            return; // Не закрываем диалог, остаёмся на текущей колонке
        }
    }
    // Если валидно - закрываем с кодом ResultNext
    done(ResultNext);
}

EditResult NumAddDialog::edit(QWidget* parent, const EditResult& initial, bool canGoBack, bool isLast)
{
    return edit(parent, NumberMode::Integer, initial, canGoBack, isLast);
}

EditResult NumAddDialog::edit(QWidget* parent, NumberMode mode, const EditResult& initial, bool canGoBack, bool isLast)
{
    NumAddDialog dlg(parent);
    dlg.configureForMode(mode);

    // Установка начального значения, если валидно
    if (initial.value && initial.value->isValid()) {
        const QVariant& init = *initial.value;
        if (mode == NumberMode::Integer) {
            bool ok = false;
            const qint64 val = init.toLongLong(&ok);
            if (ok) dlg.setValue(val);
        } else {
            bool ok = false;
            double val = 0.0;
            if (init.typeId() == QMetaType::QString) {
                val = QLocale::system().toDouble(init.toString().trimmed(), &ok);
            } else {
                val = init.toDouble(&ok);
            }
            if (ok) dlg.setValueDouble(val);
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
        if (mode == NumberMode::Integer) {
            const auto v = dlg.value();
            if (v) editResult.value = QVariant::fromValue(*v);
        } else {
            const auto v = dlg.valueDouble();
            if (v) editResult.value = QVariant::fromValue(*v);
        }
        // Если невалидно (не должно случиться, но на всякий случай)
        // value останется nullopt, цикл останется на текущей колонке
    } else {
        // Cancel или любое другое закрытие = отмена
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}
