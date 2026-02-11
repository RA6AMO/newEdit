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

    // Упрощённый вариант для выбора значений фильтра (без Back/Next/Null).
    // Возвращает выбранные значения; при отмене — возвращает initial.
    static QStringList selectForFilter(QWidget *parent,
                                       const QString &fieldDbName,
                                       const QString &fieldTitle,
                                       const QStringList &initial);

    // Реестр предопределённых вариантов для текстовых колонок (dbName -> список значений).
    static const QHash<QString, QStringList> kFieldOptions;

private slots:
    void onBackClicked();
    void onCancelClicked();
    void onNextClicked();
    void onAddOptionClicked();
    void onRemoveOptionClicked();

private:
    QStringList optionsForField(const QString& fieldDbName) const;
    void setupOptions(const QString& fieldDbName, const EditResult& initial);
    void setupOptionsFromList(const QString& fieldDbName, const QStringList& initial);
    void refillAvailableOptions();
    void updateSelectedListWidget();
    void updateRemoveButtonState();
    QString selectedValuesString() const;
    QString resultValueString() const;

private:
    QString m_fieldDbName;
    QStringList m_selectedOptions;

private:
    static constexpr int ResultPrev = 5001;
    static constexpr int ResultNext = 5002;
};
