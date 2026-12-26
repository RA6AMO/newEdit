#pragma once

#include <QDialog>

#include "DemoData.h"

class QCheckBox;
class QLineEdit;
class QListWidget;
class QPushButton;

// Окно причины при перемещении карточки: готовый список + «другая причина».
class ReasonDialog : public QDialog
{
    Q_OBJECT
public:
    ReasonDialog(const Part &part, int targetColumn, bool isReturn,
                 const QStringList &reasons, QWidget *parent = nullptr);

    QString reason() const { return m_reason; }
    QString comment() const;

private:
    void updateOkState();

    Part m_part;
    int m_targetColumn = 0;
    bool m_isReturn = false;

    QListWidget *m_list = nullptr;
    QCheckBox *m_customCheck = nullptr;
    QLineEdit *m_customEdit = nullptr;
    QLineEdit *m_comment = nullptr;
    QPushButton *m_ok = nullptr;

    QString m_reason;
};
