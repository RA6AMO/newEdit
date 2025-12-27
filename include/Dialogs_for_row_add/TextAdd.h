// TextAdd.h
#pragma once

#include <QDialog>
#include <QVariant>
#include <QString>
#include <QPushButton>

#include "ui_TextEditor.h"
#include "ValueDialogFactory.h" // EditResult

class TextAddDialog : public QDialog, private Ui::TextAdd
{
    Q_OBJECT
public:
    explicit TextAddDialog(QWidget* parent = nullptr);

    void setText(const QString& text);
    QString text() const;

    static EditResult edit(QWidget* parent, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast);

private slots:
    void onBackClicked();
    void onCancelClicked();
    void onNextClicked();

private:
    static constexpr int ResultPrev = 2001;
    static constexpr int ResultNext = 2002;
};
