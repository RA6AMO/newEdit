// NumAdd.cpp
#include "Dialogs_for_row_add/NumAdd.h"
#include "Dialogs_for_row_add/DialogUiUtils.h"
#include <QDoubleValidator>
#include <QCheckBox>
#include <QLocale>
#include <QMetaType>
#include <QRegularExpression>
#include <QRegularExpressionValidator>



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
            new QRegularExpressionValidator(
                QRegularExpression(QStringLiteral("^-?\\d*$")),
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
    // NULL (nullable): пропускаем валидацию и выходим
    if (checkBox_Nullble->isVisible() && checkBox_Nullble->isChecked()) {
        done(ResultNext);
        return;
    }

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

EditResult NumAddDialog::edit(QWidget* parent, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast)
{
    return edit(parent, NumberMode::Integer, fieldTitle, initial, canGoBack, isLast);
}

EditResult NumAddDialog::edit(QWidget* parent, NumberMode mode, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast)
{
    NumAddDialog dlg(parent);
    dlg.configureForMode(mode);
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);

    // Установка начального значения, если валидно
    const auto initialValue = initial.effectiveValue();
    if (initialValue && initialValue->isValid()) {
        const QVariant& init = *initialValue;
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

    // Nullable/NULL UI
    dlg.checkBox_Nullble->setVisible(initial.itsNullable);
    dlg.checkBox_Nullble->setChecked(initial.itsNullable ? initial.itsNull : false);

    QString cachedText;
    bool hasCache = false;
    auto applyNullState = [&]() {
        const bool isNull = dlg.checkBox_Nullble->isChecked();
        if (isNull) {
            if (!hasCache) {
                cachedText = dlg.lineEditWhole->text();
                hasCache = true;
            }
            dlg.lineEditWhole->clear();
            dlg.lineEditWhole->setEnabled(false);
        } else {
            dlg.lineEditWhole->setEnabled(true);
            if (hasCache) {
                dlg.lineEditWhole->setText(cachedText);
            }
        }
    };
    QObject::connect(dlg.checkBox_Nullble, &QCheckBox::toggled, &dlg, [&]() { applyNullState(); });
    applyNullState();

    DialogUiUtils::configureNavButtons(dlg.BackBTN, dlg.NextBTN, canGoBack, isLast);

    // Выполнение диалога
    const int result = dlg.exec();

    EditResult editResult;
    editResult.itsNullable = initial.itsNullable;
    editResult.itsNull = initial.itsNullable && dlg.checkBox_Nullble->isChecked();

    if (result == ResultPrev) {
        editResult.nav = EditNav::Prev;
        // При "Назад" значение игнорируем (невалидный ввод не тащим никуда)
    } else if (result == ResultNext) {
        editResult.nav = EditNav::Next;
        if (!editResult.itsNull) {
            // При "Далее" значение уже проверено в onNextClicked
            if (mode == NumberMode::Integer) {
                const auto v = dlg.value();
                if (v) editResult.setScalarPayload(QVariant::fromValue(*v));
            } else {
                const auto v = dlg.valueDouble();
                if (v) editResult.setScalarPayload(QVariant::fromValue(*v));
            }
        }
        // Если невалидно (не должно случиться, но на всякий случай)
        // value останется nullopt, цикл останется на текущей колонке
    } else {
        // Cancel или любое другое закрытие = отмена
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}
