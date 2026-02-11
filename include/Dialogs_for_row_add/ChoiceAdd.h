#pragma once

#include <QDialog>
#include <QHash>
#include <QStringList>

#include "Dialogs_for_row_add/ui_ChoiceAdd.h"
#include "ValueDialogFactory.h" // EditResult

class ChoiceAddDialog : public QDialog, private Ui::ChoiceAdd
{
    Q_OBJECT
public:
    explicit ChoiceAddDialog(QWidget* parent = nullptr);

    static EditResult edit(QWidget* parent,
                           const QString& fieldDbName,
                           const QString& fieldTitle,
                           const EditResult& initial,
                           bool canGoBack,
                           bool isLast);

private slots:
    void onBackClicked();
    void onCancelClicked();
    void onNextClicked();

private:
    QStringList optionsForField(const QString& fieldDbName) const;
    void setupOptions(const QString& fieldDbName, const EditResult& initial);

private:
    static const QHash<QString, QStringList> kFieldOptions;

    static constexpr int ResultPrev = 5001;
    static constexpr int ResultNext = 5002;
};
