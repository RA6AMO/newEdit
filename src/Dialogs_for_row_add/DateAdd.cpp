// DateAdd.cpp
#include "Dialogs_for_row_add/DateAdd.h"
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

EditResult DateAddDialog::edit(QWidget* parent, const EditResult& initial, bool canGoBack, bool isLast)
{
    DateAddDialog dlg(parent);

    // Установка начального значения, если валидно
    if (initial.value && initial.value->isValid()) {
        const QVariant& init = *initial.value;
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
        // При "Назад" значение игнорируем
    } else if (result == ResultNext) {
        editResult.nav = EditNav::Next;
        // При "Далее" возвращаем QDateTime
        editResult.value = QVariant::fromValue(dlg.dateTime());
    } else {
        // Cancel или любое другое закрытие = отмена
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}
