#include "ReasonDialog.h"

#include "Theme.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace
{
QLabel *chip(const QString &text, const QColor &color, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet(QStringLiteral(
                             "background:rgba(%1,%2,%3,28); color:%4; border-radius:8px;"
                             "padding:5px 12px; font-size:9pt; font-weight:600;")
                             .arg(color.red())
                             .arg(color.green())
                             .arg(color.blue())
                             .arg(color.name()));
    return label;
}
} // namespace

ReasonDialog::ReasonDialog(const Part &part, int targetColumn, bool isReturn,
                           const QStringList &reasons, QWidget *parent)
    : QDialog(parent)
    , m_part(part)
    , m_targetColumn(targetColumn)
    , m_isReturn(isReturn)
{
    setObjectName(QStringLiteral("ReasonDialog"));
    setModal(true);
    setWindowTitle(QStringLiteral("Передача партии"));
    setFixedWidth(540);

    setStyleSheet(QStringLiteral(
        "QDialog { background: #FFFFFF; }"
        "QListWidget { border: 1px solid #E2E8F0; border-radius: 10px; background: #FFFFFF;"
        "              padding: 4px; outline: none; }"
        "QListWidget::item { padding: 8px 10px; border-radius: 7px; color: #0F172A; }"
        "QListWidget::item:hover { background: #F8FAFC; }"
        "QListWidget::item:selected { background: #EFF6FF; color: #1D4ED8; }"
        "QLineEdit { border: 1px solid #E2E8F0; border-radius: 9px; padding: 8px 10px; }"
        "QLineEdit:focus { border: 1px solid #93C5FD; }"
        "QLineEdit:disabled { background: #F8FAFC; color: #94A3B8; }"
        "QCheckBox { color: #334155; }"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 20);
    root->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("Передача партии"), this);
    title->setStyleSheet(QStringLiteral("font-size:15pt; font-weight:700; color:#0F172A;"));
    root->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("%1 · %2 · партия %3 шт").arg(m_part.name, m_part.code).arg(m_part.batchQty),
        this);
    subtitle->setStyleSheet(QStringLiteral("color:#64748B; font-size:9pt;"));
    root->addWidget(subtitle);

    // Откуда и куда.
    const bool done = (m_part.stage >= m_part.route.size());
    const QString fromText = done ? QStringLiteral("Внедрено")
                                  : m_part.route.value(m_part.stage);
    const QString toText = (m_targetColumn >= Demo::Stages.size() - 1)
                               ? QStringLiteral("Внедрено")
                               : Demo::Stages.value(m_targetColumn);

    auto *transition = new QHBoxLayout;
    transition->setSpacing(8);
    transition->addWidget(chip(fromText, Theme::Muted, this));
    auto *arrow = new QLabel(QStringLiteral("→"), this);
    arrow->setStyleSheet(QStringLiteral("color:#94A3B8; font-size:12pt;"));
    transition->addWidget(arrow);
    transition->addWidget(chip(toText, Theme::stageColor(m_targetColumn), this));
    if (m_isReturn)
    {
        auto *badge = new QLabel(QStringLiteral("возврат на доработку"), this);
        badge->setStyleSheet(QStringLiteral(
            "background:#FEF3C7; color:#B45309; border-radius:8px;"
            "padding:5px 10px; font-size:8pt; font-weight:600;"));
        transition->addWidget(badge);
    }
    transition->addStretch();
    root->addLayout(transition);

    auto *reasonLabel = new QLabel(QStringLiteral("Причина"), this);
    reasonLabel->setStyleSheet(QStringLiteral("font-weight:700; font-size:9pt; color:#0F172A;"));
    root->addWidget(reasonLabel);

    m_list = new QListWidget(this);
    m_list->setWordWrap(true);
    m_list->setFixedHeight(230);
    for (const QString &reason : reasons)
    {
        auto *item = new QListWidgetItem(reason, m_list);
        item->setSizeHint(QSize(0, 44));
    }
    root->addWidget(m_list);

    m_customCheck = new QCheckBox(QStringLiteral("Другая причина (внештатная)"), this);
    root->addWidget(m_customCheck);

    m_customEdit = new QLineEdit(this);
    m_customEdit->setPlaceholderText(QStringLiteral("Опишите причину своими словами"));
    m_customEdit->setEnabled(false);
    root->addWidget(m_customEdit);

    auto *commentLabel = new QLabel(QStringLiteral("Комментарий (необязательно)"), this);
    commentLabel->setStyleSheet(QStringLiteral("color:#64748B; font-size:8.5pt;"));
    root->addWidget(commentLabel);

    m_comment = new QLineEdit(this);
    m_comment->setPlaceholderText(QStringLiteral("Например: уточнить у мастера"));
    root->addWidget(m_comment);

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(10);
    buttons->addStretch();
    auto *cancel = new QPushButton(QStringLiteral("Отмена"), this);
    cancel->setObjectName(QStringLiteral("ghost"));
    cancel->setCursor(Qt::PointingHandCursor);
    m_ok = new QPushButton(QStringLiteral("Передать"), this);
    m_ok->setObjectName(QStringLiteral("primary"));
    m_ok->setCursor(Qt::PointingHandCursor);
    m_ok->setEnabled(false);
    buttons->addWidget(cancel);
    buttons->addWidget(m_ok);
    root->addLayout(buttons);

    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_ok, &QPushButton::clicked, this, [this]() {
        if (m_customCheck->isChecked())
            m_reason = m_customEdit->text().trimmed();
        else if (m_list->currentItem())
            m_reason = m_list->currentItem()->text();
        if (!m_reason.isEmpty())
            accept();
    });

    connect(m_list, &QListWidget::itemSelectionChanged, this, [this]() {
        if (m_list->currentItem())
            m_customCheck->setChecked(false);
        updateOkState();
    });
    connect(m_customCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_customEdit->setEnabled(checked);
        if (checked)
        {
            m_list->clearSelection();
            m_list->setCurrentRow(-1);
            m_customEdit->setFocus();
        }
        updateOkState();
    });
    connect(m_customEdit, &QLineEdit::textChanged, this, [this]() { updateOkState(); });
    connect(m_comment, &QLineEdit::returnPressed, this, [this]() {
        if (m_ok->isEnabled())
            m_ok->click();
    });
}

QString ReasonDialog::comment() const
{
    return m_comment ? m_comment->text().trimmed() : QString();
}

void ReasonDialog::updateOkState()
{
    const bool custom = m_customCheck->isChecked();
    const bool hasCustomText = !m_customEdit->text().trimmed().isEmpty();
    const bool hasSelection = m_list->currentItem() != nullptr && !custom;
    m_ok->setEnabled(hasCustomText || hasSelection);
}
