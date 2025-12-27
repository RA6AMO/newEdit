// BoolAdd.h
#pragma once

#include <QDialog>
#include <QVariant>
#include <QPushButton>
#include <QCheckBox>

#include "ui_BoolAdd.h"
#include "ValueDialogFactory.h" // EditResult

class BoolAddDialog : public QDialog, private Ui::BoolAdd
{
    Q_OBJECT
public:
    explicit BoolAddDialog(QWidget* parent = nullptr);

    void setValue(bool v);
    bool value() const;

    static EditResult edit(QWidget* parent, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast);

private slots:
    void onBackClicked();
    void onCancelClicked();
    void onNextClicked();

private:
    static constexpr int ResultPrev = 3001;
    static constexpr int ResultNext = 3002;
};
