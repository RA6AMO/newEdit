#include "NewBatchDialog.h"

#include "DemoData.h"
#include "Theme.h"

#include <QComboBox>
#include <QDateEdit>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

namespace
{
QLabel *fieldLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setStyleSheet(QStringLiteral("color:#64748B; font-size:8.5pt; font-weight:600;"));
    return label;
}

QString stagesWord(int count)
{
    const int mod10 = count % 10;
    const int mod100 = count % 100;
    if (mod10 == 1 && mod100 != 11)
        return QStringLiteral("этап");
    if (mod10 >= 2 && mod10 <= 4 && (mod100 < 10 || mod100 >= 20))
        return QStringLiteral("этапа");
    return QStringLiteral("этапов");
}

QString letterFor(const QString &stageKey)
{
    const int index = Demo::TrackKeys.indexOf(stageKey);
    return index >= 0 ? Demo::TrackLetters.at(index) : stageKey.left(1);
}
} // namespace

NewBatchDialog::NewBatchDialog(QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("NewBatchDialog"));
    setWindowTitle(QStringLiteral("Новая партия"));
    setModal(true);
    setFixedWidth(600);

    setStyleSheet(QStringLiteral(
        "QDialog { background:#FFFFFF; }"
        "QLineEdit, QSpinBox, QDateEdit {"
        "  border:1px solid #E2E8F0; border-radius:9px; padding:8px 10px;"
        "  background:#FFFFFF; color:#0F172A; }"
        "QLineEdit:focus, QSpinBox:focus, QDateEdit:focus { border:1px solid #93C5FD; }"
        "QLineEdit::placeholder { color:#94A3B8; }"
        "QSpinBox::up-button, QSpinBox::down-button { width:16px; border:none; }"
        "QDateEdit::drop-down { border:none; width:24px; }"
        "QToolButton {"
        "  background:#FFFFFF; border:1px solid #E2E8F0; border-radius:9px;"
        "  padding:9px 10px; color:#334155; font-size:9pt; }"
        "QToolButton:hover { border:1px solid #93C5FD; }"
        "QToolButton:checked {"
        "  background:#EFF6FF; border:1px solid #2563EB; color:#1D4ED8;"
        "  font-weight:600; }"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(26, 22, 26, 20);
    root->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("Новая партия"), this);
    title->setStyleSheet(QStringLiteral("font-size:16pt; font-weight:700; color:#0F172A;"));
    root->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("Партия встанет на первый этап выбранного маршрута"), this);
    subtitle->setStyleSheet(QStringLiteral("color:#64748B; font-size:9pt;"));
    root->addWidget(subtitle);

    // Реквизиты.
    auto *form = new QGridLayout;
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(6);
    form->setColumnStretch(0, 1);
    form->setColumnStretch(1, 1);

    m_name = new QLineEdit(this);
    m_name->setPlaceholderText(QStringLiteral("Например: Корпус подшипника"));
    m_code = new QLineEdit(this);
    m_code->setPlaceholderText(QStringLiteral("КР-204.01.015"));
    m_order = new QLineEdit(this);
    m_order->setPlaceholderText(QStringLiteral("№ 2026-125"));
    m_customer = new QLineEdit(this);
    m_customer->setPlaceholderText(QStringLiteral("Цех, завод или заказчик"));

    form->addWidget(fieldLabel(QStringLiteral("ДЕТАЛЬ"), this), 0, 0, 1, 2);
    form->addWidget(m_name, 1, 0, 1, 2);
    form->addWidget(fieldLabel(QStringLiteral("ШИФР"), this), 2, 0);
    form->addWidget(fieldLabel(QStringLiteral("ЗАКАЗ"), this), 2, 1);
    form->addWidget(m_code, 3, 0);
    form->addWidget(m_order, 3, 1);
    form->addWidget(fieldLabel(QStringLiteral("ЗАКАЗЧИК"), this), 4, 0, 1, 2);
    form->addWidget(m_customer, 5, 0, 1, 2);

    auto *qtyLabel = fieldLabel(QStringLiteral("ПАРТИЯ, ШТ"), this);
    auto *dueLabel = fieldLabel(QStringLiteral("СРОК"), this);
    m_qty = new QSpinBox(this);
    m_qty->setRange(1, 9999);
    m_qty->setValue(10);
    m_due = new QDateEdit(QDate::currentDate().addDays(7), this);
    m_due->setCalendarPopup(true);
    m_due->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));

    auto *qtyRow = new QHBoxLayout;
    qtyRow->setSpacing(12);
    auto *qtyColumn = new QVBoxLayout;
    qtyColumn->setSpacing(6);
    qtyColumn->addWidget(qtyLabel);
    qtyColumn->addWidget(m_qty);
    auto *dueColumn = new QVBoxLayout;
    dueColumn->setSpacing(6);
    dueColumn->addWidget(dueLabel);
    dueColumn->addWidget(m_due);
    qtyRow->addLayout(qtyColumn, 1);
    qtyRow->addLayout(dueColumn, 1);
    form->addLayout(qtyRow, 6, 0, 1, 2);

    root->addLayout(form);

    // Маршрут.
    auto *routeHeader = new QHBoxLayout;
    routeHeader->setSpacing(10);
    auto *routeTitle = new QLabel(QStringLiteral("Маршрут"), this);
    routeTitle->setStyleSheet(QStringLiteral("font-size:9pt; font-weight:700; color:#0F172A;"));
    m_preset = new QComboBox(this);
    m_preset->setCursor(Qt::PointingHandCursor);
    m_preset->addItem(QStringLiteral("Шаблон маршрута…"), QVariant());
    const auto presets = Demo::routePresets();
    for (const auto &preset : presets)
        m_preset->addItem(preset.first, preset.second);
    m_preset->setMinimumWidth(250);

    routeHeader->addWidget(routeTitle);
    routeHeader->addStretch();
    routeHeader->addWidget(m_preset);
    root->addLayout(routeHeader);

    auto *stagesRow = new QHBoxLayout;
    stagesRow->setSpacing(8);
    auto makeStageButton = [this](const QString &text) {
        auto *button = new QToolButton(this);
        button->setText(text);
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        return button;
    };

    m_tech = makeStageButton(QStringLiteral("Т  Технолог"));
    m_prog = makeStageButton(QStringLiteral("П  Программист"));
    m_des = makeStageButton(QStringLiteral("К  Конструктор"));
    m_shop = makeStageButton(QStringLiteral("Ц  Цех"));
    stagesRow->addWidget(m_tech);
    stagesRow->addWidget(m_prog);
    stagesRow->addWidget(m_des);
    stagesRow->addWidget(m_shop);
    root->addLayout(stagesRow);

    m_preview = new QLabel(this);
    m_preview->setStyleSheet(QStringLiteral("font-size:10pt; font-weight:600; color:#0F172A;"));
    m_previewHint = new QLabel(this);
    m_previewHint->setStyleSheet(QStringLiteral("color:#64748B; font-size:8.5pt;"));
    root->addWidget(m_preview);
    root->addWidget(m_previewHint);

    root->addStretch();

    // Кнопки.
    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(10);
    buttons->addStretch();
    auto *cancel = new QPushButton(QStringLiteral("Отмена"), this);
    cancel->setObjectName(QStringLiteral("ghost"));
    cancel->setCursor(Qt::PointingHandCursor);
    m_create = new QPushButton(QStringLiteral("Создать партию"), this);
    m_create->setObjectName(QStringLiteral("primary"));
    m_create->setCursor(Qt::PointingHandCursor);
    buttons->addWidget(cancel);
    buttons->addWidget(m_create);
    root->addLayout(buttons);

    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_create, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_name, &QLineEdit::textChanged, this, [this]() { updateState(); });
    connect(m_code, &QLineEdit::textChanged, this, [this]() { updateState(); });

    for (QToolButton *button : {m_tech, m_prog, m_des, m_shop})
    {
        connect(button, &QToolButton::toggled, this, [this]() {
            if (!m_syncing)
            {
                m_syncing = true;
                m_preset->setCurrentIndex(0);
                m_syncing = false;
            }
            updateState();
        });
    }

    connect(m_preset, &QComboBox::activated, this, [this](int index) { applyPreset(index); });

    // По умолчанию — полный цикл.
    m_syncing = true;
    m_tech->setChecked(true);
    m_prog->setChecked(true);
    m_des->setChecked(true);
    m_shop->setChecked(true);
    m_preset->setCurrentIndex(1);
    m_syncing = false;

    updateState();
    m_name->setFocus();
}

QString NewBatchDialog::partName() const
{
    return m_name->text().trimmed();
}

QString NewBatchDialog::code() const
{
    return m_code->text().trimmed();
}

QString NewBatchDialog::order() const
{
    const QString text = m_order->text().trimmed();
    return text.isEmpty() ? QStringLiteral("№ б/н") : text;
}

QString NewBatchDialog::customer() const
{
    const QString text = m_customer->text().trimmed();
    return text.isEmpty() ? QStringLiteral("Внутренний заказ") : text;
}

int NewBatchDialog::quantity() const
{
    return m_qty->value();
}

QDate NewBatchDialog::due() const
{
    return m_due->date();
}

QStringList NewBatchDialog::route() const
{
    QStringList result;
    if (m_tech->isChecked())
        result << Demo::TrackKeys.at(0);
    if (m_prog->isChecked())
        result << Demo::TrackKeys.at(1);
    if (m_des->isChecked())
        result << Demo::TrackKeys.at(2);
    if (m_shop->isChecked())
        result << Demo::TrackKeys.at(3);
    return result;
}

void NewBatchDialog::applyPreset(int index)
{
    if (index <= 0)
        return;

    const QStringList stages = m_preset->itemData(index).toStringList();
    if (stages.isEmpty())
        return;

    m_syncing = true;
    m_tech->setChecked(stages.contains(Demo::TrackKeys.at(0)));
    m_prog->setChecked(stages.contains(Demo::TrackKeys.at(1)));
    m_des->setChecked(stages.contains(Demo::TrackKeys.at(2)));
    m_shop->setChecked(stages.contains(Demo::TrackKeys.at(3)));
    m_syncing = false;

    updateState();
}

void NewBatchDialog::updateState()
{
    const QStringList stages = route();
    const bool hasName = !partName().isEmpty();
    const bool hasCode = !code().isEmpty();

    m_create->setEnabled(hasName && hasCode && !stages.isEmpty());

    if (stages.isEmpty())
    {
        m_preview->setText(QStringLiteral("Выберите хотя бы один этап"));
        m_preview->setStyleSheet(QStringLiteral("font-size:10pt; font-weight:600; color:#B91C1C;"));
        m_previewHint->clear();
        return;
    }

    QStringList letters;
    for (const QString &stage : stages)
        letters << letterFor(stage);

    m_preview->setText(QStringLiteral("%1  ·  %2 %3")
                           .arg(letters.join(QStringLiteral(" → ")))
                           .arg(stages.size())
                           .arg(stagesWord(stages.size())));
    m_preview->setStyleSheet(QStringLiteral("font-size:10pt; font-weight:600; color:#0F172A;"));
    m_previewHint->setText(QStringLiteral("Партия встанет в колонку «%1»").arg(stages.first()));

    if (!hasName || !hasCode)
    {
        QStringList missing;
        if (!hasName)
            missing << QStringLiteral("название детали");
        if (!hasCode)
            missing << QStringLiteral("шифр");
        m_previewHint->setText(QStringLiteral("Заполните: %1").arg(missing.join(QStringLiteral(", "))));
    }
}
