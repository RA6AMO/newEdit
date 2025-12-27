// NumAdd.h
#pragma once
#include <QDialog>
#include <QVariant>
#include <optional>
#include <QIntValidator>
#include <QMessageBox>
#include <QPushButton>
#include <limits>

#include "ui_NumAdd.h"
#include "ValueDialogFactory.h"  // EditResult

class NumAddDialog : public QDialog, private Ui::NumAdd
{
    Q_OBJECT
public:
    enum class NumberMode { Integer, Double };


    explicit NumAddDialog(QWidget* parent = nullptr);

    void setValue(qint64 v);
    std::optional<qint64> value() const;  // nullopt если невалидно

    void setValueDouble(double v);
    std::optional<double> valueDouble() const; // nullopt если невалидно

    static EditResult edit(QWidget* parent, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast);
    static EditResult edit(QWidget* parent, NumberMode mode, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast);

private slots:
    void onBackClicked();
    void onCancelClicked();
    void onNextClicked();

private:
    void configureForMode(NumberMode mode);

    NumberMode m_mode = NumberMode::Integer;
    static constexpr int ResultPrev = 1001;
    static constexpr int ResultNext = 1002;
};
