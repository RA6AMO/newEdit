#include "Table/FilterDialog.h"

#include "Dialogs_for_row_add/ChoiceAdd.h"
#include "Dialogs_for_row_add/ChoiceOnlyOneAdd.h"
#include "Domain/CutterTypeRegistry.h"

#include <QComboBox>
#include <QDoubleValidator>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>

#include <limits>

// ---------------------------------------------------------------------------
// Реестр текстовых колонок, для которых разрешена фильтрация.
// ---------------------------------------------------------------------------
const QSet<QString> FilterDialog::kFilterableTextColumns = {
    QStringLiteral("name"),
    QStringLiteral("description"),
    QStringLiteral("cutter_type"),
    QStringLiteral("thread_mill_type"),
    QStringLiteral("drill_type"),
    QStringLiteral("reamer_type"),
    QStringLiteral("reamer_profile"),
    QStringLiteral("flute_type"),
    QStringLiteral("countersink_type"),
    QStringLiteral("counterbore_type"),
    QStringLiteral("tap_type"),
    QStringLiteral("holder_type"),
    QStringLiteral("collet_type"),
    QStringLiteral("arbor_type"),
    QStringLiteral("adapter_type"),
    QStringLiteral("insert_type"),
    QStringLiteral("hole_type"),
    QStringLiteral("thread_standard_family"),
    QStringLiteral("thread_designation"),
    QStringLiteral("full_profile"),
    QStringLiteral("thread_form"),
    QStringLiteral("thread_direction"),
    QStringLiteral("thread_profile"),
    QStringLiteral("reamer_tolerance"),
    QStringLiteral("bottom_type"),
    QStringLiteral("iso_code"),
    QStringLiteral("manufacturer_code"),
    QStringLiteral("collet_series"),
    QStringLiteral("nut_type"),
    QStringLiteral("application_group"),
    QStringLiteral("chipbreaker_code"),
    QStringLiteral("coating"),
    QStringLiteral("internal_external"),
    QStringLiteral("shape_code"),
    QStringLiteral("relief_angle_code"),
    QStringLiteral("tolerance_code"),
    QStringLiteral("size_code"),
    QStringLiteral("thickness_code"),
    QStringLiteral("nose_radius_code"),
    QStringLiteral("clamping_system"),
    QStringLiteral("hand"),
    QStringLiteral("insert_interface_code"),
    QStringLiteral("tool_object_type"),
    QStringLiteral("insert_object_type"),
    QStringLiteral("insert_role"),
    QStringLiteral("role"),
    QStringLiteral("owner_object_type"),
    QStringLiteral("owner_name"),
    QStringLiteral("interface_name"),
    QStringLiteral("seat_code"),
    QStringLiteral("compatibility_source"),
    QStringLiteral("cutting_materials"),
    QStringLiteral("notes"),
    QStringLiteral("status"),
    QStringLiteral("tool_construction"),
    QStringLiteral("mounting_type"),
    QStringLiteral("tool_material"),
    QStringLiteral("rotation_direction")
};

namespace {
QWidget *buildRangeEditor(QWidget *parent, QLineEdit *&minEditOut, QLineEdit *&maxEditOut)
{
    auto *w = new QWidget(parent);
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);

    auto *minEdit = new QLineEdit(w);
    minEdit->setPlaceholderText(QObject::tr("от"));
    minEdit->setClearButtonEnabled(true);

    auto *maxEdit = new QLineEdit(w);
    maxEdit->setPlaceholderText(QObject::tr("до"));
    maxEdit->setClearButtonEnabled(true);

    h->addWidget(minEdit);
    h->addWidget(maxEdit);

    minEditOut = minEdit;
    maxEditOut = maxEdit;
    return w;
}

QValidator *createInt64Validator(QObject *parent)
{
    static const QRegularExpression re(QStringLiteral("^-?\\d*$"));
    return new QRegularExpressionValidator(re, parent);
}
} // namespace

FilterDialog::FilterDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::FilterDialog)
{
    ui->setupUi(this);

    //setFixedSize(size());
    //setSizeGripEnabled(false);


    // Внутренности QScrollArea: один контейнер (scrollAreaWidgetContents) + form layout
    m_form = new QFormLayout(ui->scrollAreaWidgetContents);
    m_form->setContentsMargins(8, 8, 8, 8);
    m_form->setHorizontalSpacing(10);
    m_form->setVerticalSpacing(8);

    ensureFactory();

    connect(ui->acceptBtn, &QPushButton::clicked, this, &FilterDialog::onApplyClicked);
}

FilterDialog::~FilterDialog()
{
    delete ui;
}

void FilterDialog::setCurrentNodeId(const int nodeId)
{
    m_currentNodeId = nodeId;
}

QComboBox *FilterDialog::createNullModeCombo(QWidget *parent) const
{
    auto *combo = new QComboBox(parent);
    combo->addItem(tr("Показывать всё"), static_cast<int>(NullMode::Any));
    combo->addItem(tr("Только NOT NULL"), static_cast<int>(NullMode::NotNull));
    combo->addItem(tr("Только NULL"), static_cast<int>(NullMode::IsNull));
    return combo;
}

void FilterDialog::ensureFactory()
{
    if (!m_creators.isEmpty()) {
        return;
    }

    m_creators.insert(static_cast<int>(TableColumnType::Integer),
                      [this](const ColumnDescriptor &col) { addIntegerRange(col); });
    m_creators.insert(static_cast<int>(TableColumnType::Double),
                      [this](const ColumnDescriptor &col) { addDoubleRange(col); });
    m_creators.insert(static_cast<int>(TableColumnType::Boolean),
                      [this](const ColumnDescriptor &col) { addBooleanTriState(col); });
    m_creators.insert(static_cast<int>(TableColumnType::String),
                      [this](const ColumnDescriptor &col) {
                          if (!isTextColumnFilterable(col)) {
                              return; // не фильтруемая текстовая колонка
                          }
                          if (ChoiceOnlyOneAddDialog::hasOptionsForField(col.dbName, m_currentNodeId)) {
                              addSingleChoiceFilter(col);
                          } else if (ChoiceAddDialog::kFieldOptions.contains(col.dbName)) {
                              addChoiceFilter(col);
                          } else {
                              addFreeTextFilter(col);
                          }
                      });
}

bool FilterDialog::isTextColumnFilterable(const ColumnDescriptor &col) const
{
    if (!kFilterableTextColumns.contains(col.dbName)) {
        return false;
    }
    if (shouldHideTypeFieldForNode(m_currentNodeId, col.dbName)) {
        return false;
    }
    return true;
}

void FilterDialog::setColumns(const QVector<ColumnDescriptor> &columns)
{
    // Формируем ключ по тем колонкам, для которых реально создаются поля.
    // Если ключ совпадает с предыдущим, то не пересоздаём UI и сохраняем введённые значения
    // между повторными открытиями (закрытие по X).
    QStringList parts;
    parts.reserve(columns.size() + 1);
    parts << (QStringLiteral("node|") + QString::number(m_currentNodeId));

    for (const ColumnDescriptor &col : columns) {
        if (col.dbName == QStringLiteral("child_type_id")) {
            continue;
        }
        if (col.title == "Локальный ID детали") continue;
        if (col.title == "Локальный ID ") continue;
        const auto it = m_creators.constFind(static_cast<int>(col.type));
        if (it == m_creators.constEnd()) {
            continue;
        }
        // Для String-колонок включаем только те, что есть в реестре фильтруемых.
        if (col.type == TableColumnType::String && !isTextColumnFilterable(col)) {
            continue;
        }
        parts << (col.dbName + "|" + QString::number(static_cast<int>(col.type)));
    }
    const QString newKey = parts.join(';');

    if (!m_bindings.isEmpty() && (newKey == m_columnsKey)) {
        return; // те же колонки — ничего не трогаем
    }

    m_columnsKey = newKey;
    clearFields();

    for (const ColumnDescriptor &col : columns) {
        if (col.dbName == QStringLiteral("child_type_id")) {
            continue;
        }
        const auto it = m_creators.constFind(static_cast<int>(col.type));
        if (col.title == "Локальный ID детали") continue;
        if(col.title == "Локальный ID") continue;
        if (it == m_creators.constEnd()) {
            continue; // пока игнорируем неподдерживаемые типы
        }
        (*it)(col);
    }
}

void FilterDialog::clearFields()
{
    m_bindings.clear();

    if (!m_form) {
        return;
    }

    // В QFormLayout элементы идут как label-item + field-item
    while (QLayoutItem *item = m_form->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            // Важно удалять сразу: setColumns() может вызываться несколько раз подряд,
            // а deleteLater() оставляет "осиротевшие" виджеты, которые рисуются
            // поверх новых элементов до следующего прохода event loop.
            w->setParent(nullptr);
            delete w;
        }
        if (QLayout *l = item->layout()) {
            while (QLayoutItem *sub = l->takeAt(0)) {
                if (QWidget *sw = sub->widget()) {
                    sw->setParent(nullptr);
                    delete sw;
                }
                delete sub;
            }
            delete l;
        }
        delete item;
    }

    // Страхуем пересчёт геометрии после полного очищения
    m_form->invalidate();
    ui->scrollAreaWidgetContents->updateGeometry();
}

void FilterDialog::addIntegerRange(const ColumnDescriptor &col)
{
    QLineEdit *minEdit = nullptr;
    QLineEdit *maxEdit = nullptr;
    QWidget *editor = buildRangeEditor(ui->scrollAreaWidgetContents, minEdit, maxEdit);

    minEdit->setValidator(createInt64Validator(minEdit));
    maxEdit->setValidator(createInt64Validator(maxEdit));

    QComboBox *nullCombo = nullptr;
    if (col.isNullable) {
        nullCombo = createNullModeCombo(editor);
        editor->layout()->addWidget(nullCombo);
    }

    m_form->addRow(col.title + ":", editor);

    FieldBinding b;
    b.col = col;
    b.minEdit = minEdit;
    b.maxEdit = maxEdit;
    b.nullCombo = nullCombo;
    m_bindings.push_back(b);
}

void FilterDialog::addDoubleRange(const ColumnDescriptor &col)
{
    QLineEdit *minEdit = nullptr;
    QLineEdit *maxEdit = nullptr;
    QWidget *editor = buildRangeEditor(ui->scrollAreaWidgetContents, minEdit, maxEdit);

    auto *vMin = new QDoubleValidator(-std::numeric_limits<double>::max(),
                                      std::numeric_limits<double>::max(),
                                      12,
                                      minEdit);
    vMin->setNotation(QDoubleValidator::StandardNotation);
    vMin->setLocale(QLocale()); // системная локаль (точка/запятая)

    auto *vMax = new QDoubleValidator(-std::numeric_limits<double>::max(),
                                      std::numeric_limits<double>::max(),
                                      12,
                                      maxEdit);
    vMax->setNotation(QDoubleValidator::StandardNotation);
    vMax->setLocale(QLocale());

    minEdit->setValidator(vMin);
    maxEdit->setValidator(vMax);

    QComboBox *nullCombo = nullptr;
    if (col.isNullable) {
        nullCombo = createNullModeCombo(editor);
        editor->layout()->addWidget(nullCombo);
    }

    m_form->addRow(col.title + ":", editor);

    FieldBinding b;
    b.col = col;
    b.minEdit = minEdit;
    b.maxEdit = maxEdit;
    b.nullCombo = nullCombo;
    m_bindings.push_back(b);
}

void FilterDialog::addBooleanTriState(const ColumnDescriptor &col)
{
    auto *editor = new QWidget(ui->scrollAreaWidgetContents);
    auto *h = new QHBoxLayout(editor);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);

    auto *combo = new QComboBox(editor);
    combo->addItem(tr("Любой"), QVariant()); // invalid => Any (не фильтруем)
    combo->addItem(tr("Да"), QVariant(true));
    combo->addItem(tr("Нет"), QVariant(false));
    if (col.dbName == QStringLiteral("is_deleted")) {
        const int idx = combo->findData(QVariant(false));
        if (idx >= 0) {
            combo->setCurrentIndex(idx);
        }
    }

    h->addWidget(combo);

    QComboBox *nullCombo = nullptr;
    if (col.isNullable) {
        nullCombo = createNullModeCombo(editor);
        h->addWidget(nullCombo);
    }

    m_form->addRow(col.title + ":", editor);

    FieldBinding b;
    b.col = col;
    b.boolCombo = combo;
    b.nullCombo = nullCombo;
    m_bindings.push_back(b);
}

void FilterDialog::addChoiceFilter(const ColumnDescriptor &col)
{
    auto *editor = new QWidget(ui->scrollAreaWidgetContents);
    auto *h = new QHBoxLayout(editor);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);

    auto *label = new QLabel(tr("не выбрано"), editor);
    label->setWordWrap(true);
    h->addWidget(label, /*stretch=*/1);

    auto *btn = new QPushButton(tr("Выбрать…"), editor);
    h->addWidget(btn);

    QComboBox *nullCombo = nullptr;
    if (col.isNullable) {
        nullCombo = createNullModeCombo(editor);
        h->addWidget(nullCombo);
    }

    m_form->addRow(col.title + ":", editor);

    FieldBinding b;
    b.col = col;
    b.choiceBtn = btn;
    b.choiceLabel = label;
    b.isChoiceBased = true;
    b.nullCombo = nullCombo;
    m_bindings.push_back(b);

    const int idx = m_bindings.size() - 1;
    connect(btn, &QPushButton::clicked, this, [this, idx]() { openChoicePopup(idx); });
}

void FilterDialog::addSingleChoiceFilter(const ColumnDescriptor &col)
{
    auto *editor = new QWidget(ui->scrollAreaWidgetContents);
    auto *h = new QHBoxLayout(editor);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);

    auto *label = new QLabel(tr("не выбрано"), editor);
    label->setWordWrap(true);
    h->addWidget(label, /*stretch=*/1);

    auto *btn = new QPushButton(tr("Выбрать…"), editor);
    h->addWidget(btn);

    QComboBox *nullCombo = nullptr;
    if (col.isNullable) {
        nullCombo = createNullModeCombo(editor);
        h->addWidget(nullCombo);
    }

    m_form->addRow(col.title + ":", editor);

    FieldBinding b;
    b.col = col;
    b.choiceBtn = btn;
    b.choiceLabel = label;
    b.isChoiceBased = true;
    b.isSingleChoice = true;
    b.nullCombo = nullCombo;
    m_bindings.push_back(b);

    const int idx = m_bindings.size() - 1;
    connect(btn, &QPushButton::clicked, this, [this, idx]() { openSingleChoicePopup(idx); });
}

void FilterDialog::addFreeTextFilter(const ColumnDescriptor &col)
{
    auto *editor = new QWidget(ui->scrollAreaWidgetContents);
    auto *h = new QHBoxLayout(editor);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);

    auto *lineEdit = new QLineEdit(editor);
    lineEdit->setPlaceholderText(tr("Поиск…"));
    lineEdit->setClearButtonEnabled(true);
    h->addWidget(lineEdit);

    QComboBox *nullCombo = nullptr;
    if (col.isNullable) {
        nullCombo = createNullModeCombo(editor);
        h->addWidget(nullCombo);
    }

    m_form->addRow(col.title + ":", editor);

    FieldBinding b;
    b.col = col;
    b.textEdit = lineEdit;
    b.isChoiceBased = false;
    b.nullCombo = nullCombo;
    m_bindings.push_back(b);
}

void FilterDialog::openChoicePopup(int bindingIndex)
{
    if (bindingIndex < 0 || bindingIndex >= m_bindings.size()) {
        return;
    }

    FieldBinding &b = m_bindings[bindingIndex];
    const QStringList result = ChoiceAddDialog::selectForFilter(
        this,
        b.col.dbName,
        b.col.title,
        b.choiceSelected);

    b.choiceSelected = result;
    if (b.choiceLabel) {
        b.choiceLabel->setText(result.isEmpty() ? tr("не выбрано") : result.join(QStringLiteral(", ")));
    }
}

void FilterDialog::openSingleChoicePopup(int bindingIndex)
{
    if (bindingIndex < 0 || bindingIndex >= m_bindings.size()) {
        return;
    }

    FieldBinding &b = m_bindings[bindingIndex];
    const QString current = b.choiceSelected.isEmpty() ? QString() : b.choiceSelected.constFirst();
    const QString result = ChoiceOnlyOneAddDialog::selectForFilter(
        this,
        b.col.dbName,
        b.col.title,
        current,
        m_currentNodeId);

    b.choiceSelected = result.isEmpty() ? QStringList() : QStringList{result};
    if (b.choiceLabel) {
        b.choiceLabel->setText(result.isEmpty()
                                   ? tr("не выбрано")
                                   : ChoiceOnlyOneAddDialog::displayLabelForFieldValue(
                                         b.col.dbName,
                                         result,
                                         m_currentNodeId));
    }
}

QVector<FilterDialog::FilterSpec> FilterDialog::collectFiltersImpl() const
{
    QVector<FilterSpec> out;
    out.reserve(m_bindings.size());

    const QLocale loc;

    for (const FieldBinding &b : m_bindings) {
        NullMode nullMode = NullMode::Any;
        if (b.nullCombo) {
            bool ok = false;
            const int v = b.nullCombo->currentData().toInt(&ok);
            if (ok) {
                nullMode = static_cast<NullMode>(v);
            }
        }

        switch (b.col.type) {
        case TableColumnType::Boolean: {
            if (!b.boolCombo) {
                break;
            }

            // NULL-only: игнорируем значение bool и отправляем только nullMode.
            if (nullMode == NullMode::IsNull) {
                FilterSpec s;
                s.dbName = b.col.dbName;
                s.type = b.col.type;
                s.op = FilterOp::Equals;
                s.nullMode = nullMode;
                out.push_back(s);
                break;
            }

            const QVariant v = b.boolCombo->currentData();
            const bool hasBoolValue = v.isValid();

            // Если нет значения и нет NOT NULL режима — фильтр не добавляем.
            if (!hasBoolValue && (nullMode == NullMode::Any)) {
                if (b.col.dbName == QStringLiteral("is_deleted")) {
                    FilterSpec s;
                    s.dbName = b.col.dbName;
                    s.type = b.col.type;
                    s.op = FilterOp::Equals;
                    s.nullMode = nullMode;
                    s.isExplicitAny = true;
                    out.push_back(s);
                }
                break; // Any
            }

            FilterSpec s;
            s.dbName = b.col.dbName;
            s.type = b.col.type;
            s.op = FilterOp::Equals;
            s.nullMode = nullMode;
            if (hasBoolValue) {
                s.v1 = v;
            }
            out.push_back(s);
            break;
        }
        case TableColumnType::Integer: {
            if (!b.minEdit || !b.maxEdit) {
                break;
            }

            // NULL-only: игнорируем диапазон и отправляем только nullMode.
            if (nullMode == NullMode::IsNull) {
                FilterSpec s;
                s.dbName = b.col.dbName;
                s.type = b.col.type;
                s.op = FilterOp::Range;
                s.nullMode = nullMode;
                out.push_back(s);
                break;
            }

            const QString minText = b.minEdit->text().trimmed();
            const QString maxText = b.maxEdit->text().trimmed();
            if (minText.isEmpty() && maxText.isEmpty() && (nullMode == NullMode::Any)) {
                break;
            }

            QVariant v1;
            QVariant v2;
            if (!minText.isEmpty()) {
                bool ok = false;
                const qint64 x = minText.toLongLong(&ok);
                if (ok) {
                    v1 = QVariant::fromValue(x);
                }
            }
            if (!maxText.isEmpty()) {
                bool ok = false;
                const qint64 x = maxText.toLongLong(&ok);
                if (ok) {
                    v2 = QVariant::fromValue(x);
                }
            }

            if (!v1.isValid() && !v2.isValid() && (nullMode == NullMode::Any)) {
                break;
            }

            FilterSpec s;
            s.dbName = b.col.dbName;
            s.type = b.col.type;
            s.op = FilterOp::Range;
            s.nullMode = nullMode;
            s.v1 = v1;
            s.v2 = v2;
            out.push_back(s);
            break;
        }
        case TableColumnType::Double: {
            if (!b.minEdit || !b.maxEdit) {
                break;
            }

            // NULL-only: игнорируем диапазон и отправляем только nullMode.
            if (nullMode == NullMode::IsNull) {
                FilterSpec s;
                s.dbName = b.col.dbName;
                s.type = b.col.type;
                s.op = FilterOp::Range;
                s.nullMode = nullMode;
                out.push_back(s);
                break;
            }

            const QString minText = b.minEdit->text().trimmed();
            const QString maxText = b.maxEdit->text().trimmed();
            if (minText.isEmpty() && maxText.isEmpty() && (nullMode == NullMode::Any)) {
                break;
            }

            QVariant v1;
            QVariant v2;
            if (!minText.isEmpty()) {
                bool ok = false;
                const double x = loc.toDouble(minText, &ok);
                if (ok) {
                    v1 = x;
                }
            }
            if (!maxText.isEmpty()) {
                bool ok = false;
                const double x = loc.toDouble(maxText, &ok);
                if (ok) {
                    v2 = x;
                }
            }

            if (!v1.isValid() && !v2.isValid() && (nullMode == NullMode::Any)) {
                break;
            }

            FilterSpec s;
            s.dbName = b.col.dbName;
            s.type = b.col.type;
            s.op = FilterOp::Range;
            s.nullMode = nullMode;
            s.v1 = v1;
            s.v2 = v2;
            out.push_back(s);
            break;
        }
        case TableColumnType::String: {
            // NULL-only: игнорируем текст и отправляем только nullMode.
            if (nullMode == NullMode::IsNull) {
                FilterSpec s;
                s.dbName = b.col.dbName;
                s.type = b.col.type;
                s.op = b.isSingleChoice ? FilterOp::Equals
                      : (b.isChoiceBased ? FilterOp::In : FilterOp::TextContains);
                s.nullMode = nullMode;
                out.push_back(s);
                break;
            }

            if (b.isChoiceBased) {
                if (b.choiceSelected.isEmpty() && (nullMode == NullMode::Any)) {
                    break; // ничего не выбрано и null-режим не задан
                }
                FilterSpec s;
                s.dbName = b.col.dbName;
                s.type = b.col.type;
                s.op = b.isSingleChoice ? FilterOp::Equals : FilterOp::In;
                s.nullMode = nullMode;
                if (!b.choiceSelected.isEmpty()) {
                    s.v1 = b.isSingleChoice ? QVariant::fromValue(b.choiceSelected.constFirst())
                                            : QVariant::fromValue(b.choiceSelected);
                }
                out.push_back(s);
            } else {
                // Свободный ввод: подстрока
                const QString text = b.textEdit ? b.textEdit->text().trimmed() : QString();
                if (text.isEmpty() && (nullMode == NullMode::Any)) {
                    break;
                }
                FilterSpec s;
                s.dbName = b.col.dbName;
                s.type = b.col.type;
                s.op = FilterOp::TextContains;
                s.nullMode = nullMode;
                if (!text.isEmpty()) {
                    s.v1 = text;
                }
                out.push_back(s);
            }
            break;
        }
        default:
            break;
        }
    }

    return out;
}

bool FilterDialog::validateRangeFields(bool clearInvalid, QString *errorTextOut, QLineEdit **focusOut)
{
    if (errorTextOut) {
        errorTextOut->clear();
    }
    if (focusOut) {
        *focusOut = nullptr;
    }

    bool allValid = true;
    const QLocale loc;

    for (const FieldBinding &b : m_bindings) {
        if ((b.col.type != TableColumnType::Integer) && (b.col.type != TableColumnType::Double)) {
            continue;
        }
        if (!b.minEdit || !b.maxEdit) {
            continue;
        }

        // Если выбран "только NULL", то диапазон игнорируем и не валидируем.
        if (b.nullCombo) {
            bool ok = false;
            const int v = b.nullCombo->currentData().toInt(&ok);
            if (ok) {
                const NullMode nm = static_cast<NullMode>(v);
                if (nm == NullMode::IsNull) {
                    continue;
                }
            }
        }

        const QString minText = b.minEdit->text().trimmed();
        const QString maxText = b.maxEdit->text().trimmed();

        // Одна граница (или обе пустые) — валидно.
        if (minText.isEmpty() || maxText.isEmpty()) {
            continue;
        }

        bool okMin = false;
        bool okMax = false;
        bool invalid = false;
        QString err;
        QLineEdit *focus = b.minEdit;

        if (b.col.type == TableColumnType::Integer) {
            const qint64 minVal = minText.toLongLong(&okMin);
            const qint64 maxVal = maxText.toLongLong(&okMax);
            if (!okMin || !okMax) {
                invalid = true;
                err = tr("Ошибка: для «%1» некорректное число.").arg(b.col.title);
                focus = (okMin ? b.maxEdit.data() : b.minEdit.data());
            } else if (minVal > maxVal) {
                invalid = true;
                err = tr("Ошибка: для «%1» значение \"от\" должно быть меньше или равно \"до\".").arg(b.col.title);
                focus = b.minEdit;
            }
        } else { // Double
            const double minVal = loc.toDouble(minText, &okMin);
            const double maxVal = loc.toDouble(maxText, &okMax);
            if (!okMin || !okMax) {
                invalid = true;
                err = tr("Ошибка: для «%1» некорректное число.").arg(b.col.title);
                focus = (okMin ? b.maxEdit.data() : b.minEdit.data());
            } else if (minVal > maxVal) {
                invalid = true;
                err = tr("Ошибка: для «%1» значение \"от\" должно быть меньше или равно \"до\".").arg(b.col.title);
                focus = b.minEdit;
            }
        }

        if (!invalid) {
            continue;
        }

        allValid = false;

        if (clearInvalid) {
            b.minEdit->clear();
            b.maxEdit->clear();
            continue; // чистим и проверяем остальные
        }

        if (errorTextOut) {
            *errorTextOut = err;
        }
        if (focusOut) {
            *focusOut = focus;
        }
        return false; // в режиме блокировки — выходим на первой ошибке
    }

    return allValid;
}

QVector<FilterDialog::FilterSpec> FilterDialog::collectFilters()
{
    // Санитизация: невалидные диапазоны очищаем (оба поля), дальше собираем то, что осталось.
    validateRangeFields(true, nullptr, nullptr);
    return collectFiltersImpl();
}

void FilterDialog::onApplyClicked()
{
    QString err;
    QLineEdit *focus = nullptr;
    if (!validateRangeFields(false, &err, &focus)) {
        ui->labelErr->setText(err);
        if (focus) {
            focus->setFocus();
        }
        return;
    }

    ui->labelErr->clear();
    const QVector<FilterSpec> filters = collectFiltersImpl();
    emit filtersAccepted(filters);
    accept();
}
