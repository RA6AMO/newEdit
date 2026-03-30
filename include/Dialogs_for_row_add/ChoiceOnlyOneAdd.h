#pragma once

#include <QDialog>
#include <QString>

#include "Domain/CutterTypeRegistry.h"
#include "Dialogs_for_row_add/ui_ChoiceOnlyOneAdd.h"
#include "ValueDialogFactory.h" // EditResult

class ChoiceOnlyOneAddDialog : public QDialog, private Ui::ChoiceOnlyOneAdd
{
    Q_OBJECT
public:
    explicit ChoiceOnlyOneAddDialog(QWidget* parent = nullptr);

    static EditResult edit(QWidget* parent,
                           const QString& fieldDbName,
                           const QString& fieldTitle,
                           const EditResult& initial,
                           int currentNodeId,
                           const QString &tableName,
                           bool canGoBack,
                           bool isLast);

    // Упрощённый вариант для выбора значения фильтра (без Back/Next/Null).
    // Возвращает canonical значение; при отмене — возвращает initial.
    static QString selectForFilter(QWidget* parent,
                                   const QString& fieldDbName,
                                   const QString& fieldTitle,
                                   const QString& initial,
                                   int currentNodeId = -1,
                                   const QString &tableName = QString());

    static bool hasOptionsForField(const QString &fieldDbName,
                                   int currentNodeId = 0,
                                   const QString &tableName = QString());
    static QString displayLabelForFieldValue(const QString &fieldDbName,
                                             const QString &value,
                                             int currentNodeId = 0,
                                             const QString &tableName = QString());

private slots:
    void onBackClicked();
    void onCancelClicked();
    void onNextClicked();

private:
    QVector<ChoiceOptionEntry> optionsForField(const QString& fieldDbName,
                                               int nodeId,
                                               const QString &tableName) const;
    void setupOptions(const QString& fieldDbName,
                      const EditResult& initial,
                      int nodeId,
                      const QString &tableName);
    void setupOptionsForFilter(const QString& fieldDbName,
                               const QString& initial,
                               int nodeId,
                               const QString &tableName);
    QString resultValueString() const;

private:
    QString m_fieldDbName;
    QString m_selectedCanonicalValue;

private:
    static constexpr int ResultPrev = 5001;
    static constexpr int ResultNext = 5002;
};
