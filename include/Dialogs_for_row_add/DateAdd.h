// DateAdd.h
#pragma once

#include <QDialog>
#include <QVariant>
#include <QDateTime>
#include <QPushButton>

#include "ui_DateAdd.h"
#include "ValueDialogFactory.h" // EditResult

class DateAddDialog : public QDialog, private Ui::DateAdd
{
    Q_OBJECT
public:
    explicit DateAddDialog(QWidget* parent = nullptr);

    void setDateTime(const QDateTime& dt);
    QDateTime dateTime() const;

    static EditResult edit(QWidget* parent, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast);

private slots:
    void onBackClicked();
    void onCancelClicked();
    void onNextClicked();

private:
    static constexpr int ResultPrev = 3001;
    static constexpr int ResultNext = 3002;
};
