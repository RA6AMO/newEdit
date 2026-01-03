#include "Table/FilterDialog.h"

#include <QComboBox>
#include <QDoubleValidator>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>

#include <limits>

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
}

void FilterDialog::setColumns(const QVector<ColumnDescriptor> &columns)
{
    // Формируем ключ по тем колонкам, для которых реально создаются поля.
    // Если ключ совпадает с предыдущим, то не пересоздаём UI и сохраняем введённые значения
    // между повторными открытиями (закрытие по X).
    QStringList parts;
    parts.reserve(columns.size());

    for (const ColumnDescriptor &col : columns) {
        if (col.title == "ID") continue;
        const auto it = m_creators.constFind(static_cast<int>(col.type));
        if (it == m_creators.constEnd()) {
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
        const auto it = m_creators.constFind(static_cast<int>(col.type));
        if(col.title == "ID") continue;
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

    auto *vMin = new QIntValidator(std::numeric_limits<int>::min(), std::numeric_limits<int>::max(), minEdit);
    auto *vMax = new QIntValidator(std::numeric_limits<int>::min(), std::numeric_limits<int>::max(), maxEdit);
    minEdit->setValidator(vMin);
    maxEdit->setValidator(vMax);

    m_form->addRow(col.title + ":", editor);

    FieldBinding b;
    b.col = col;
    b.minEdit = minEdit;
    b.maxEdit = maxEdit;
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

    m_form->addRow(col.title + ":", editor);

    FieldBinding b;
    b.col = col;
    b.minEdit = minEdit;
    b.maxEdit = maxEdit;
    m_bindings.push_back(b);
}

void FilterDialog::addBooleanTriState(const ColumnDescriptor &col)
{
    auto *combo = new QComboBox(ui->scrollAreaWidgetContents);
    combo->addItem(tr("Любой"), QVariant());          // invalid => Any (не фильтруем)
    combo->addItem(tr("Да"), QVariant(true));
    combo->addItem(tr("Нет"), QVariant(false));

    m_form->addRow(col.title + ":", combo);

    FieldBinding b;
    b.col = col;
    b.boolCombo = combo;
    m_bindings.push_back(b);
}

QVector<FilterDialog::FilterSpec> FilterDialog::collectFiltersImpl() const
{
    QVector<FilterSpec> out;
    out.reserve(m_bindings.size());

    const QLocale loc;

    for (const FieldBinding &b : m_bindings) {
        switch (b.col.type) {
        case TableColumnType::Boolean: {
            if (!b.boolCombo) {
                break;
            }
            const QVariant v = b.boolCombo->currentData();
            if (!v.isValid()) {
                break; // Any
            }
            FilterSpec s;
            s.dbName = b.col.dbName;
            s.type = b.col.type;
            s.op = FilterOp::Equals;
            s.v1 = v;
            out.push_back(s);
            break;
        }
        case TableColumnType::Integer: {
            if (!b.minEdit || !b.maxEdit) {
                break;
            }
            const QString minText = b.minEdit->text().trimmed();
            const QString maxText = b.maxEdit->text().trimmed();
            if (minText.isEmpty() && maxText.isEmpty()) {
                break;
            }

            QVariant v1;
            QVariant v2;
            if (!minText.isEmpty()) {
                bool ok = false;
                const int x = minText.toInt(&ok);
                if (ok) {
                    v1 = x;
                }
            }
            if (!maxText.isEmpty()) {
                bool ok = false;
                const int x = maxText.toInt(&ok);
                if (ok) {
                    v2 = x;
                }
            }

            if (!v1.isValid() && !v2.isValid()) {
                break;
            }

            FilterSpec s;
            s.dbName = b.col.dbName;
            s.type = b.col.type;
            s.op = FilterOp::Range;
            s.v1 = v1;
            s.v2 = v2;
            out.push_back(s);
            break;
        }
        case TableColumnType::Double: {
            if (!b.minEdit || !b.maxEdit) {
                break;
            }
            const QString minText = b.minEdit->text().trimmed();
            const QString maxText = b.maxEdit->text().trimmed();
            if (minText.isEmpty() && maxText.isEmpty()) {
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

            if (!v1.isValid() && !v2.isValid()) {
                break;
            }

            FilterSpec s;
            s.dbName = b.col.dbName;
            s.type = b.col.type;
            s.op = FilterOp::Range;
            s.v1 = v1;
            s.v2 = v2;
            out.push_back(s);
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
            const int minVal = minText.toInt(&okMin);
            const int maxVal = maxText.toInt(&okMax);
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
