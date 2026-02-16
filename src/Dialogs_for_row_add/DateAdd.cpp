// DateAdd.cpp
#include "Dialogs_for_row_add/DateAdd.h"
#include "Dialogs_for_row_add/DialogUiUtils.h"
#include <QCheckBox>
#include <QMetaType>

DateAddDialog::DateAddDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUi(this);

    // Настройка QDateTimeEdit для даты и времени
    dateTimeEdit->setDisplayFormat("dd.MM.yyyy HH:mm");
    dateTimeEdit->setCalendarPopup(true);
    dateTimeEdit->setDateTime(QDateTime::currentDateTime());

    // Подключение слотов к кнопкам
    connect(BackBTN, &QPushButton::clicked, this, &DateAddDialog::onBackClicked);
    connect(CancelBTN, &QPushButton::clicked, this, &DateAddDialog::onCancelClicked);
    connect(NextBTN, &QPushButton::clicked, this, &DateAddDialog::onNextClicked);
}

void DateAddDialog::setDateTime(const QDateTime& dt)
{
    dateTimeEdit->setDateTime(dt);
}

QDateTime DateAddDialog::dateTime() const
{
    return dateTimeEdit->dateTime();
}

void DateAddDialog::onBackClicked()
{
    done(ResultPrev);
}

void DateAddDialog::onCancelClicked()
{
    reject();
}

void DateAddDialog::onNextClicked()
{
    // QDateTimeEdit всегда возвращает валидное значение, поэтому просто закрываем
    done(ResultNext);
}

EditResult DateAddDialog::edit(QWidget* parent, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast)
{
    DateAddDialog dlg(parent);
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);

    // Установка начального значения, если валидно
    const auto initialValue = initial.effectiveValue();
    if (initialValue && initialValue->isValid()) {
        const QVariant& init = *initialValue;
        QDateTime dt;

        // Попытка конвертации из разных типов
        if (init.typeId() == QMetaType::QDateTime) {
            dt = init.toDateTime();
        } else if (init.typeId() == QMetaType::QDate) {
            // Конвертируем QDate в QDateTime с временем 00:00
            dt = QDateTime(init.toDate(), QTime(0, 0, 0));
        } else if (init.typeId() == QMetaType::QString) {
            // Пытаемся распарсить строку как ISO дату/время
            QString str = init.toString();
            dt = QDateTime::fromString(str, Qt::ISODate);
            if (!dt.isValid()) {
                // Пробуем только дату
                QDate date = QDate::fromString(str, Qt::ISODate);
                if (date.isValid()) {
                    dt = QDateTime(date, QTime(0, 0, 0));
                }
            }
        }

        if (dt.isValid()) {
            dlg.setDateTime(dt);
        }
    }

    // Nullable/NULL UI
    dlg.checkBox_Nullble->setVisible(initial.itsNullable);
    dlg.checkBox_Nullble->setChecked(initial.itsNullable ? initial.itsNull : false);

    QDateTime cachedDt;
    bool hasCache = false;
    auto applyNullState = [&]() {
        const bool isNull = dlg.checkBox_Nullble->isChecked();
        if (isNull) {
            if (!hasCache) {
                cachedDt = dlg.dateTimeEdit->dateTime();
                hasCache = true;
            }
            // По твоему решению: сбросить на текущую дату/время, запретить редактирование,
            // а в результат отправлять NULL.
            dlg.dateTimeEdit->setDateTime(QDateTime::currentDateTime());
            dlg.dateTimeEdit->setEnabled(false);
        } else {
            dlg.dateTimeEdit->setEnabled(true);
            if (hasCache && cachedDt.isValid()) {
                dlg.dateTimeEdit->setDateTime(cachedDt);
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
        // При "Назад" значение игнорируем
    } else if (result == ResultNext) {
        editResult.nav = EditNav::Next;
        if (!editResult.itsNull) {
            // При "Далее" возвращаем QDateTime
            editResult.setScalarPayload(QVariant::fromValue(dlg.dateTime()));
        }
    } else {
        // Cancel или любое другое закрытие = отмена
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}
