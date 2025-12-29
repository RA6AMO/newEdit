#pragma once

#include <QDialog>
#include <QHash>
#include <QPointer>
#include <QString>
#include <QVariant>
#include <QVector>

#include <functional>

#include "ui_FilterDialog.h"

#include "Table/TableColumnType.h"

class QComboBox;
class QFormLayout;
class QLineEdit;

namespace Ui {
class FilterDialog;
}

class FilterDialog : public QDialog
{
    Q_OBJECT
public:
    enum class FilterOp
    {
        Equals, // для Boolean
        Range,  // для Integer/Double (min/max)
    };

    struct FilterSpec
    {
        QString dbName;
        TableColumnType type = TableColumnType::String;
        FilterOp op = FilterOp::Equals;
        QVariant v1; // для Equals: значение; для Range: min (может быть invalid)
        QVariant v2; // для Range: max (может быть invalid)
    };

    explicit FilterDialog(QWidget *parent = nullptr);
    ~FilterDialog() override;

    void setColumns(const QVector<ColumnDescriptor> &columns);
    void clearFields();

signals:
    void filtersAccepted(const QVector<FilterDialog::FilterSpec> &filters);

private slots:
    void onApplyClicked();

private:
    struct FieldBinding
    {
        ColumnDescriptor col;
        QPointer<QLineEdit> minEdit;
        QPointer<QLineEdit> maxEdit;
        QPointer<QComboBox> boolCombo;
    };

    using CreatorFn = std::function<void(const ColumnDescriptor &)>;

    void ensureFactory();

    void addIntegerRange(const ColumnDescriptor &col);
    void addDoubleRange(const ColumnDescriptor &col);
    void addBooleanTriState(const ColumnDescriptor &col);

    QVector<FilterSpec> collectFilters() const;

private:
    Ui::FilterDialog *ui = nullptr;
    QFormLayout *m_form = nullptr;

    // key = static_cast<int>(TableColumnType) (так проще, чем qHash для enum class)
    QHash<int, CreatorFn> m_creators;
    QVector<FieldBinding> m_bindings;
};
