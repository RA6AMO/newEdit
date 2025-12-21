// wholeNum.h
#pragma once
#include <QDialog>
#include <QVariant>
#include <optional>
#include <QIntValidator>
#include <QMessageBox>
#include <QPushButton>
#include <limits>

#include "ui_wholeNum.h"
#include "ValueDialogFactory.h"  // EditResult

class wholeNumAddDialog : public QDialog, private Ui::wholeNumAdd
{
    Q_OBJECT
public:
    explicit wholeNumAddDialog(QWidget* parent = nullptr);

    void setValue(qint64 v);
    std::optional<qint64> value() const;  // nullopt если невалидно

    static EditResult edit(QWidget* parent, const QVariant& initial, bool canGoBack, bool isLast);

private slots:
    void onBackClicked();
    void onCancelClicked();
    void onNextClicked();

private:
    static constexpr int ResultPrev = 1001;
    static constexpr int ResultNext = 1002;
};
