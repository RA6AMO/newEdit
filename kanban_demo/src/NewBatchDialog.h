#pragma once

#include <QDialog>

class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QToolButton;

// Простое окно создания партии: реквизиты, размер партии, срок и маршрут.
class NewBatchDialog : public QDialog
{
    Q_OBJECT
public:
    explicit NewBatchDialog(QWidget *parent = nullptr);

    QString partName() const;
    QString code() const;
    QString order() const;
    QString customer() const;
    int quantity() const;
    QDate due() const;
    QStringList route() const;   // этапы в каноническом порядке

private:
    void applyPreset(int index);
    void updateState();

    QLineEdit *m_name = nullptr;
    QLineEdit *m_code = nullptr;
    QLineEdit *m_order = nullptr;
    QLineEdit *m_customer = nullptr;
    QSpinBox *m_qty = nullptr;
    QDateEdit *m_due = nullptr;
    QComboBox *m_preset = nullptr;

    QToolButton *m_tech = nullptr;
    QToolButton *m_prog = nullptr;
    QToolButton *m_des = nullptr;
    QToolButton *m_shop = nullptr;

    QLabel *m_preview = nullptr;
    QLabel *m_previewHint = nullptr;
    QPushButton *m_create = nullptr;

    bool m_syncing = false;
};
