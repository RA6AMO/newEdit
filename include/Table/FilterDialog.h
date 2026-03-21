#pragma once

#include <QDialog>
#include <QHash>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVector>

#include <functional>

#include "ui_FilterDialog.h"

#include "Table/TableColumnType.h"

class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPushButton;

namespace Ui {
class FilterDialog;
}

class FilterDialog : public QDialog
{
    Q_OBJECT
public:
    enum class FilterOp
    {
        Equals,       // для Boolean
        Range,        // для Integer/Double (min/max)
        In,           // мульти-выбор из предопределённых значений (String choice)
        TextContains, // подстрока (String свободный ввод)
    };

    enum class NullMode
    {
        Any,     // показывать всё (не фильтровать по NULL)
        NotNull, // показывать только NOT NULL
        IsNull,  // показывать только NULL
    };

    struct FilterSpec
    {
        QString dbName;
        TableColumnType type = TableColumnType::String;
        FilterOp op = FilterOp::Equals;
        NullMode nullMode = NullMode::Any;
        QVariant v1; // для Equals: значение; для Range: min (может быть invalid)
        QVariant v2; // для Range: max (может быть invalid)
        bool isExplicitAny = false; // для UI: "Любой" выбран явно (не отправлять фильтр)
    };

    explicit FilterDialog(QWidget *parent = nullptr);
    ~FilterDialog() override;

    void setCurrentNodeId(int nodeId);
    void setColumns(const QVector<ColumnDescriptor> &columns);
    void clearFields();

    // Публичный сбор фильтров: возвращает фильтры и очищает невалидные диапазоны (min/max).
    // Невалидные поля становятся пустыми.
    QVector<FilterSpec> collectFilters();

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
        QPointer<QComboBox> nullCombo;

        // --- текстовые фильтры ---
        QPointer<QLineEdit> textEdit;       // свободный ввод (TextContains)
        QPointer<QPushButton> choiceBtn;    // кнопка «Выбрать…» (In)
        QPointer<QLabel> choiceLabel;       // отображение выбранных значений
        QStringList choiceSelected;         // хранение выбранных опций
        bool isChoiceBased = false;         // true = choice-popup, false = free-text
        bool isSingleChoice = false;        // true = Equals (одно значение), false = In (список)
    };

    using CreatorFn = std::function<void(const ColumnDescriptor &)>;

    void ensureFactory();

    void addIntegerRange(const ColumnDescriptor &col);
    void addDoubleRange(const ColumnDescriptor &col);
    void addBooleanTriState(const ColumnDescriptor &col);
    void addChoiceFilter(const ColumnDescriptor &col);
    void addSingleChoiceFilter(const ColumnDescriptor &col);
    void addFreeTextFilter(const ColumnDescriptor &col);
    void openChoicePopup(int bindingIndex);
    void openSingleChoicePopup(int bindingIndex);
    QComboBox *createNullModeCombo(QWidget *parent) const;
    bool isTextColumnFilterable(const ColumnDescriptor &col) const;

    QVector<FilterSpec> collectFiltersImpl() const;
    // Если clearInvalid == false: при первой ошибке вернёт false, заполнит errorTextOut и focusOut.
    // Если clearInvalid == true: очистит невалидные диапазоны (оба поля), продолжит проверку и
    // вернёт false если были очистки, иначе true.
    bool validateRangeFields(bool clearInvalid, QString *errorTextOut, QLineEdit **focusOut);

private:
    Ui::FilterDialog *ui = nullptr;
    QFormLayout *m_form = nullptr;

    // key = static_cast<int>(TableColumnType) (так проще, чем qHash для enum class)
    QHash<int, CreatorFn> m_creators;
    QVector<FieldBinding> m_bindings;

    // Сигнатура колонок, по которым реально созданы поля. Нужна, чтобы не пересоздавать поля
    // при повторном открытии диалога на тех же колонках (значения сохраняются).
    QString m_columnsKey;
    int m_currentNodeId = -1;

    // Реестр dbName текстовых колонок, для которых разрешена фильтрация.
    static const QSet<QString> kFilterableTextColumns;
};
