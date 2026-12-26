#include "SummaryDialog.h"

#include "Theme.h"

#include <QDate>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

namespace
{

QLabel *tableHead(const QString &text, Qt::Alignment align = Qt::AlignCenter)
{
    auto *label = new QLabel(text);
    label->setAlignment(align);
    label->setStyleSheet(QStringLiteral("color:#94A3B8; font-size:8pt; font-weight:700;"));
    return label;
}

QLabel *tableValue(const QString &text, const QColor &color = Theme::Ink)
{
    auto *label = new QLabel(text);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet(QStringLiteral("color:%1; font-size:10pt; font-weight:600;")
                             .arg(color.name()));
    return label;
}

QFrame *tile(const QString &label, const QString &value, const QString &hint,
             const QColor &accent)
{
    auto *frame = new QFrame;
    frame->setObjectName(QStringLiteral("Kpi"));
    frame->setMinimumHeight(96);

    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(4);

    auto *top = new QHBoxLayout;
    top->setSpacing(8);
    auto *dot = new QLabel(frame);
    dot->setFixedSize(8, 8);
    dot->setStyleSheet(QStringLiteral("background:%1; border-radius:4px;").arg(accent.name()));
    auto *caption = new QLabel(label, frame);
    caption->setStyleSheet(QStringLiteral("color:#64748B; font-size:8pt; font-weight:600;"));
    top->addWidget(dot);
    top->addWidget(caption);
    top->addStretch();

    auto *valueLabel = new QLabel(value, frame);
    valueLabel->setStyleSheet(QStringLiteral("color:#0F172A; font-size:20pt; font-weight:700;"));
    auto *hintLabel = new QLabel(hint, frame);
    hintLabel->setStyleSheet(QStringLiteral("color:#94A3B8; font-size:8pt;"));

    layout->addLayout(top);
    layout->addWidget(valueLabel);
    layout->addWidget(hintLabel);
    return frame;
}

QFrame *card(const QString &title, const QString &hint)
{
    auto *frame = new QFrame;
    frame->setObjectName(QStringLiteral("Card"));
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(8);

    auto *titleLabel = new QLabel(title, frame);
    titleLabel->setStyleSheet(QStringLiteral("color:#0F172A; font-size:11pt; font-weight:700;"));
    layout->addWidget(titleLabel);

    if (!hint.isEmpty())
    {
        auto *hintLabel = new QLabel(hint, frame);
        hintLabel->setStyleSheet(QStringLiteral("color:#94A3B8; font-size:8.5pt;"));
        layout->addWidget(hintLabel);
    }
    return frame;
}

} // namespace

SummaryDialog::SummaryDialog(const QVector<Part> &parts, QWidget *parent)
    : QDialog(parent)
    , m_parts(parts)
{
    setWindowTitle(QStringLiteral("Сводка руководителя"));
    setObjectName(QStringLiteral("SummaryDialog"));
    setModal(true);
    resize(980, 950);
    setMinimumSize(860, 680);

    int work = 0;
    int late = 0;
    int blocked = 0;
    int done = 0;
    const QDate today = QDate::currentDate();

    for (const Part &part : m_parts)
    {
        if (part.stage >= part.route.size())
        {
            ++done;
            continue;
        }
        ++work;
        if (part.due < today)
            ++late;
        if (!part.blocker.isEmpty())
            ++blocked;
    }

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Шапка.
    auto *header = new QWidget(this);
    header->setStyleSheet(QStringLiteral("background:#FFFFFF;"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(24, 18, 18, 16);
    headerLayout->setSpacing(10);

    auto *titles = new QVBoxLayout;
    titles->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("Сводка руководителя"), header);
    title->setStyleSheet(QStringLiteral("font-size:18pt; font-weight:700; color:#0F172A;"));
    auto *subtitle = new QLabel(
        QStringLiteral("на %1 · партий в работе %2 из %3 · данные демонстрационные")
            .arg(today.toString(QStringLiteral("dd.MM.yyyy")))
            .arg(work)
            .arg(m_parts.size()),
        header);
    subtitle->setStyleSheet(QStringLiteral("color:#64748B; font-size:9pt;"));
    titles->addWidget(title);
    titles->addWidget(subtitle);

    auto *close = new QPushButton(QStringLiteral("✕"), header);
    close->setObjectName(QStringLiteral("iconBtn"));
    close->setFixedSize(34, 34);
    close->setCursor(Qt::PointingHandCursor);

    headerLayout->addLayout(titles, 1);
    headerLayout->addWidget(close, 0, Qt::AlignTop);
    root->addWidget(header);

    auto *headerLine = new QFrame(this);
    headerLine->setFixedHeight(1);
    headerLine->setStyleSheet(QStringLiteral("background:#E2E8F0;"));
    root->addWidget(headerLine);

    // Контент.
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet(QStringLiteral("QScrollArea{background:transparent;border:none;}"));

    auto *content = new QWidget;
    content->setObjectName(QStringLiteral("SummaryBody"));
    content->setAttribute(Qt::WA_StyledBackground, true);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(24, 18, 24, 20);
    layout->setSpacing(14);

    // KPI.
    auto *kpiRow = new QHBoxLayout;
    kpiRow->setSpacing(12);
    kpiRow->addWidget(tile(QStringLiteral("В РАБОТЕ"), QString::number(work),
                           QStringLiteral("из %1 партий").arg(m_parts.size()), Theme::Indigo),
                      1);
    kpiRow->addWidget(tile(QStringLiteral("ПРОСРОЧЕНО"), QString::number(late),
                           QStringLiteral("срок уже прошёл"), Theme::Danger),
                      1);
    kpiRow->addWidget(tile(QStringLiteral("С БЛОКЕРОМ"), QString::number(blocked),
                           QStringLiteral("мешают движению"), Theme::Warn),
                      1);
    kpiRow->addWidget(tile(QStringLiteral("ВНЕДРЕНО"), QString::number(done),
                           QStringLiteral("партий закрыто"), Theme::Success),
                      1);
    layout->addLayout(kpiRow);

    // Таблица по этапам.
    auto *stageCard = card(QStringLiteral("По этапам"),
                           QStringLiteral("Среднее — сколько дней партии уже стоят на этапе"));
    auto *stageLayout = qobject_cast<QVBoxLayout *>(stageCard->layout());

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(0);
    grid->setColumnStretch(0, 1);
    for (int column = 1; column < 5; ++column)
        grid->setColumnMinimumWidth(column, 96);

    grid->addWidget(tableHead(QStringLiteral("Этап"), Qt::AlignLeft), 0, 0);
    grid->addWidget(tableHead(QStringLiteral("В работе")), 0, 1);
    grid->addWidget(tableHead(QStringLiteral("Среднее")), 0, 2);
    grid->addWidget(tableHead(QStringLiteral("Просрочено")), 0, 3);
    grid->addWidget(tableHead(QStringLiteral("Блокеры")), 0, 4);

    int row = 1;
    for (int stage = 0; stage < Demo::Stages.size() - 1; ++stage)
    {
        int count = 0;
        int lateCount = 0;
        int blockedCount = 0;
        int daysSum = 0;

        for (const Part &part : m_parts)
        {
            if (part.stage >= part.route.size() || Demo::columnOf(part) != stage)
                continue;
            ++count;
            daysSum += int(part.stageSince.daysTo(today));
            if (part.due < today)
                ++lateCount;
            if (!part.blocker.isEmpty())
                ++blockedCount;
        }

        const QString avg = count > 0
                                ? QStringLiteral("%1 дн.").arg(QString::number(double(daysSum) / count, 'f', 1))
                                : QStringLiteral("—");

        auto *name = new QLabel(Demo::Stages.at(stage));
        name->setStyleSheet(QStringLiteral("color:#0F172A; font-size:9.5pt; font-weight:600;"
                                           "padding:7px 0;"));
        grid->addWidget(name, row, 0);
        grid->addWidget(tableValue(QString::number(count)), row, 1);
        grid->addWidget(tableValue(avg, count > 0 ? Theme::Ink : Theme::Muted), row, 2);
        grid->addWidget(tableValue(QString::number(lateCount),
                                   lateCount > 0 ? Theme::Danger : Theme::Muted),
                        row, 3);
        grid->addWidget(tableValue(QString::number(blockedCount),
                                   blockedCount > 0 ? QColor("#B45309") : Theme::Muted),
                        row, 4);

        auto *line = new QFrame;
        line->setFixedHeight(1);
        line->setStyleSheet(QStringLiteral("background:#F1F5F9;"));
        grid->addWidget(line, row, 0, 1, 5);
        ++row;
    }

    auto *doneName = new QLabel(QStringLiteral("Внедрено"));
    doneName->setStyleSheet(QStringLiteral("color:#047857; font-size:9.5pt; font-weight:600;"
                                           "padding:9px 0;"));
    grid->addWidget(doneName, row, 0);
    grid->addWidget(tableValue(QString::number(done), Theme::Success), row, 1);
    grid->addWidget(tableValue(QStringLiteral("—"), Theme::Muted), row, 2);
    grid->addWidget(tableValue(QStringLiteral("—"), Theme::Muted), row, 3);
    grid->addWidget(tableValue(QStringLiteral("—"), Theme::Muted), row, 4);

    stageLayout->addLayout(grid);
    layout->addWidget(stageCard);

    // Самые застрявшие.
    QVector<Part> stuck;
    for (const Part &part : m_parts)
        if (part.stage < part.route.size())
            stuck.append(part);
    std::sort(stuck.begin(), stuck.end(), [](const Part &a, const Part &b) {
        return a.stageSince < b.stageSince;
    });

    auto *stuckCard = card(QStringLiteral("Самые застрявшие"),
                           QStringLiteral("Дольше всех стоят на этапе — с них начинать разбор"));
    auto *stuckLayout = qobject_cast<QVBoxLayout *>(stuckCard->layout());

    const int limit = qMin(5, int(stuck.size()));
    for (int i = 0; i < limit; ++i)
    {
        const Part &part = stuck.at(i);
        const int days = int(part.stageSince.daysTo(today));
        const QString stageName = part.route.value(part.stage);
        const QColor daysColor = days > 7 ? Theme::Danger : (days > 3 ? Theme::Warn : Theme::Muted);

        QString text = QStringLiteral("<b>%1</b> <span style='color:#94A3B8'>%2</span>")
                           .arg(part.name, part.code);
        text += QStringLiteral(" &nbsp; <span style='color:%1; font-weight:600'>%2 дн.</span>")
                    .arg(daysColor.name())
                    .arg(days);
        text += QStringLiteral("<br><span style='color:#64748B'>%1 · партия %2 шт</span>")
                    .arg(stageName)
                    .arg(part.batchQty);
        if (!part.blocker.isEmpty())
            text += QStringLiteral("<span style='color:#B91C1C'> · блокер: %1</span>")
                        .arg(part.blocker);
        else if (part.rework)
            text += QStringLiteral("<span style='color:#B45309'> · доработка: %1</span>")
                        .arg(part.reworkReason);

        auto *rowLabel = new QLabel(text);
        rowLabel->setTextFormat(Qt::RichText);
        rowLabel->setWordWrap(true);
        rowLabel->setStyleSheet(QStringLiteral("font-size:9pt; padding:6px 0;"));
        stuckLayout->addWidget(rowLabel);

        if (i < limit - 1)
        {
            auto *line = new QFrame;
            line->setFixedHeight(1);
            line->setStyleSheet(QStringLiteral("background:#F1F5F9;"));
            stuckLayout->addWidget(line);
        }
    }

    if (stuck.isEmpty())
    {
        auto *empty = new QLabel(QStringLiteral("Застрявших партий нет"));
        empty->setStyleSheet(QStringLiteral("color:#64748B; font-size:9pt;"));
        stuckLayout->addWidget(empty);
    }

    layout->addWidget(stuckCard);
    layout->addStretch();

    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    // Футер.
    auto *footer = new QWidget(this);
    footer->setStyleSheet(QStringLiteral("background:#FFFFFF;"));
    auto *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(24, 12, 24, 14);
    footerLayout->addStretch();
    auto *closeButton = new QPushButton(QStringLiteral("Закрыть"), footer);
    closeButton->setObjectName(QStringLiteral("ghost"));
    closeButton->setCursor(Qt::PointingHandCursor);
    footerLayout->addWidget(closeButton);
    root->addWidget(footer);

    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
}
