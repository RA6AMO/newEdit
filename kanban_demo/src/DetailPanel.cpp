#include "DetailPanel.h"

#include "Theme.h"

#include <QAction>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMap>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

namespace
{

QLabel *sectionTitle(const QString &text)
{
    auto *label = new QLabel(text);
    label->setObjectName(QStringLiteral("SectionTitle"));
    return label;
}

QLabel *htmlLabel(const QString &html)
{
    auto *label = new QLabel(html);
    label->setTextFormat(Qt::RichText);
    label->setWordWrap(true);
    return label;
}

QWidget *section(const QString &title, QWidget *content)
{
    auto *box = new QWidget;
    auto *layout = new QVBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    layout->addWidget(sectionTitle(title));
    layout->addWidget(content);
    return box;
}

const QMap<QString, QStringList> &checklistFor()
{
    static const QMap<QString, QStringList> data = {
        {QStringLiteral("Технолог"),
         {QStringLiteral("Разработать техпроцесс"), QStringLiteral("Согласовать с конструктором")}},
        {QStringLiteral("Программист ЧПУ"),
         {QStringLiteral("Написать управляющую программу"), QStringLiteral("Отладить на станке")}},
        {QStringLiteral("Конструктор"),
         {QStringLiteral("Спроектировать оснастку"), QStringLiteral("Выпустить чертёж")}},
        {QStringLiteral("Цех"),
         {QStringLiteral("Изготовить партию"), QStringLiteral("Принять ОТК")}}
    };
    return data;
}

QString shortStageName(const QString &stageKey)
{
    if (stageKey == QStringLiteral("Программист ЧПУ"))
        return QStringLiteral("Программист");
    return stageKey;
}

} // namespace

StageTimeline::StageTimeline(const Part &part, QWidget *parent)
    : QWidget(parent)
    , m_part(part)
{
    setFixedHeight(54);
    setMinimumWidth(280);
}

void StageTimeline::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const int count = m_part.route.size() + 1;
    if (count < 2)
        return;

    const qreal step = width() / qreal(count);
    const qreal y = 21.0;
    const int stage = qMin(m_part.stage, m_part.route.size());

    QFont labelFont = font();
    labelFont.setPointSizeF(7.3);
    const QFontMetrics labelMetrics(labelFont);

    for (int i = 0; i < count - 1; ++i)
    {
        const qreal x1 = step * (i + 0.5) + 8;
        const qreal x2 = step * (i + 1.5) - 8;
        const QColor lineColor = (i < stage) ? Theme::Success : Theme::Line;
        p.setPen(QPen(lineColor, 2));
        p.drawLine(QPointF(x1, y), QPointF(x2, y));
    }

    for (int i = 0; i < count; ++i)
    {
        const qreal cx = step * (i + 0.5);
        const bool done = i < stage;
        const bool current = (i == stage) && (stage < m_part.route.size());

        if (current)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(37, 99, 235, 40));
            p.drawEllipse(QPointF(cx, y), 13, 13);
        }

        QColor fill = QColor("#F8FAFC");
        QColor border = QColor("#CBD5E1");
        if (done)
        {
            fill = Theme::Success;
            border = Theme::Success;
        }
        else if (current)
        {
            fill = Theme::Surface;
            border = Theme::Accent;
        }

        p.setPen(QPen(border, current ? 2.6 : 2.0));
        p.setBrush(fill);
        p.drawEllipse(QPointF(cx, y), 7.0, 7.0);

        if (done)
        {
            QFont checkFont = font();
            checkFont.setPointSizeF(7.0);
            checkFont.setWeight(QFont::Bold);
            p.setFont(checkFont);
            p.setPen(Qt::white);
            p.drawText(QRectF(cx - 6, y - 7, 12, 14), Qt::AlignCenter, QStringLiteral("✓"));
        }

        p.setFont(labelFont);
        p.setPen(current ? Theme::Ink : Theme::Muted);

        QString labelText;
        if (i < m_part.route.size())
            labelText = shortStageName(m_part.route.at(i));
        else
            labelText = QStringLiteral("Готово");

        const QRectF labelRect(cx - step / 2.0 + 2, y + 13, step - 4, 16);
        p.drawText(labelRect, Qt::AlignHCenter | Qt::AlignVCenter,
                   labelMetrics.elidedText(labelText, Qt::ElideRight, int(step - 4)));
    }
}

DetailPanel::DetailPanel(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("Panel"));
    setFixedWidth(430);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *header = new QWidget(this);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(22, 20, 14, 14);
    headerLayout->setSpacing(10);

    auto *titles = new QVBoxLayout;
    titles->setSpacing(4);
    m_title = new QLabel(header);
    m_title->setObjectName(QStringLiteral("PanelTitle"));
    m_title->setWordWrap(true);
    m_code = new QLabel(header);
    m_code->setObjectName(QStringLiteral("PanelCode"));
    titles->addWidget(m_title);
    titles->addWidget(m_code);

    auto *closeButton = new QPushButton(QStringLiteral("✕"), header);
    closeButton->setObjectName(QStringLiteral("iconBtn"));
    closeButton->setFixedSize(32, 32);
    closeButton->setCursor(Qt::PointingHandCursor);

    headerLayout->addLayout(titles, 1);
    headerLayout->addWidget(closeButton, 0, Qt::AlignTop);

    auto *divider = new QFrame(this);
    divider->setObjectName(QStringLiteral("Divider"));
    divider->setFixedHeight(1);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setStyleSheet(QStringLiteral("QScrollArea{background:transparent;border:none;}"));

    m_content = new QWidget;
    m_content->setObjectName(QStringLiteral("PanelBody"));
    m_content->setAttribute(Qt::WA_StyledBackground, true);
    m_body = new QVBoxLayout(m_content);
    m_body->setContentsMargins(20, 14, 20, 16);
    m_body->setSpacing(12);
    m_body->addStretch();
    m_scroll->setWidget(m_content);

    auto *footer = new QWidget(this);
    auto *footerLayout = new QVBoxLayout(footer);
    footerLayout->setContentsMargins(22, 12, 22, 18);
    footerLayout->setSpacing(8);

    m_take = new QPushButton(QStringLiteral("Взять в работу"), footer);
    m_take->setObjectName(QStringLiteral("primary"));
    m_take->setCursor(Qt::PointingHandCursor);

    auto *row = new QHBoxLayout;
    row->setSpacing(10);
    m_blocker = new QPushButton(QStringLiteral("Сообщить о блокере"), footer);
    m_blocker->setObjectName(QStringLiteral("danger"));
    m_blocker->setCursor(Qt::PointingHandCursor);
    auto *closeSecondary = new QPushButton(QStringLiteral("Закрыть"), footer);
    closeSecondary->setObjectName(QStringLiteral("ghost"));
    closeSecondary->setCursor(Qt::PointingHandCursor);
    row->addWidget(m_blocker, 1);
    row->addWidget(closeSecondary, 0);

    footerLayout->addWidget(m_take);
    footerLayout->addLayout(row);

    root->addWidget(header);
    root->addWidget(divider);
    root->addWidget(m_scroll, 1);
    root->addWidget(footer);

    connect(closeButton, &QPushButton::clicked, this, &DetailPanel::closed);
    connect(closeSecondary, &QPushButton::clicked, this, &DetailPanel::closed);
    connect(m_take, &QPushButton::clicked, this, [this]() { emit takeWork(m_part.id); });
    connect(m_blocker, &QPushButton::clicked, this, [this]() {
        if (m_part.blocker.isEmpty())
            emit blockerRequested(m_part.id);
        else
            emit clearBlockerRequested(m_part.id);
    });
}

void DetailPanel::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), Theme::Surface);
    p.setPen(QPen(Theme::Line, 1));
    p.drawLine(0, 0, 0, height());
}

void DetailPanel::showPart(const Part &part, const QString &currentRole)
{
    m_part = part;
    m_role = currentRole;

    m_title->setText(part.name);
    m_code->setText(QStringLiteral("%1   ·   %2   ·   %3")
                        .arg(part.code, part.order, part.batch));

    rebuildBody();

    const bool done = (part.stage >= part.route.size());
    const bool myStage = !done && (Demo::columnOf(part) == Demo::stageForRole(currentRole));
    m_take->setEnabled(myStage);
    if (done)
        m_take->setText(QStringLiteral("Партия внедрена"));
    else if (!myStage)
        m_take->setText(QStringLiteral("Этап другого отдела"));
    else
        m_take->setText(QStringLiteral("Взять в работу"));

    m_blocker->setText(part.blocker.isEmpty() ? QStringLiteral("Сообщить о блокере")
                                              : QStringLiteral("Снять блокер"));
    m_blocker->setObjectName(part.blocker.isEmpty() ? QStringLiteral("danger")
                                                    : QStringLiteral("ghost"));
    m_blocker->style()->unpolish(m_blocker);
    m_blocker->style()->polish(m_blocker);
    m_blocker->update();
}

void DetailPanel::rebuildBody()
{
    while (m_body->count() > 1)
    {
        QLayoutItem *item = m_body->takeAt(0);
        if (QWidget *widget = item->widget())
            delete widget;
        delete item;
    }

    const bool done = (m_part.stage >= m_part.route.size());

    // Мета-строка: заказчик, партия, срок, ответственный.
    QString meta = QStringLiteral("<span style='color:#64748B'>%1 · %2</span>")
                       .arg(m_part.customer, m_part.order);
    meta += QStringLiteral("<br><span style='color:#64748B'>Партия %1 шт · внедряем %2 шт</span>")
                .arg(m_part.batchQty)
                .arg(m_part.sampleQty);
    if (!done)
    {
        const int overdue = int(m_part.due.daysTo(QDate::currentDate()));
        meta += QStringLiteral("<br><span style='color:%1'>%2</span>")
                    .arg(overdue > 0 ? QString("#EF4444") : QString("#64748B"),
                         overdue > 0
                             ? QStringLiteral("просрочен на %1 дн.").arg(overdue)
                             : QStringLiteral("срок до %1").arg(m_part.due.toString(
                                   QStringLiteral("dd.MM"))));
    }
    if (!m_part.owner.isEmpty())
        meta += QStringLiteral(" <span style='color:#64748B'>· ответственный: %1</span>")
                    .arg(m_part.owner);

    m_body->insertWidget(m_body->count() - 1, htmlLabel(meta));

    // Степпер по маршруту партии.
    m_body->insertWidget(m_body->count() - 1, new StageTimeline(m_part));

    // Маршрут: какие этапы нужны, какие пропущены.
    QString routeHtml = QStringLiteral("<b>%1</b>").arg(Demo::routeLabel(m_part));
    QStringList skipped;
    for (const QString &key : Demo::TrackKeys)
        if (!m_part.route.contains(key))
            skipped << key;
    if (!skipped.isEmpty())
        routeHtml += QStringLiteral("<br><span style='color:#94A3B8'>Без этапа: %1 — не требуется</span>")
                         .arg(skipped.join(QStringLiteral(", ")));
    else
        routeHtml += QStringLiteral("<br><span style='color:#94A3B8'>Все четыре этапа</span>");

    auto *routeBox = new QWidget;
    auto *routeLayout = new QVBoxLayout(routeBox);
    routeLayout->setContentsMargins(0, 0, 0, 0);
    routeLayout->setSpacing(8);
    routeLayout->addWidget(htmlLabel(routeHtml));

    // Какие недостающие этапы ещё можно добавить: только те, что идут после текущего.
    QStringList addable;
    if (!done)
    {
        const QString currentKey = m_part.route.value(m_part.stage);
        const int currentPos = Demo::TrackKeys.indexOf(currentKey);
        for (const QString &key : Demo::TrackKeys)
            if (!m_part.route.contains(key) && Demo::TrackKeys.indexOf(key) > currentPos)
                addable << key;
    }

    if (!addable.isEmpty())
    {
        auto *addButton = new QPushButton(QStringLiteral("+ Добавить этап"), routeBox);
        addButton->setObjectName(QStringLiteral("MiniBtn"));
        addButton->setCursor(Qt::PointingHandCursor);
        addButton->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        connect(addButton, &QPushButton::clicked, this, [this, addButton, addable]() {
            QMenu menu(this);
            for (const QString &stage : addable)
            {
                QAction *action = menu.addAction(QStringLiteral("Добавить «%1»").arg(stage));
                connect(action, &QAction::triggered, this, [this, stage]() {
                    QTimer::singleShot(0, this, [this, stage]() {
                        emit addStageRequested(m_part.id, stage);
                    });
                });
            }
            menu.exec(addButton->mapToGlobal(QPoint(0, addButton->height() + 4)));
        });
        routeLayout->addWidget(addButton, 0, Qt::AlignLeft);
    }

    m_body->insertWidget(m_body->count() - 1,
                         section(QStringLiteral("Маршрут партии"), routeBox));

    // Отметки отделов только по маршруту.
    QString trackHtml = QStringLiteral("<table width='100%' cellspacing='0' cellpadding='3'>");
    for (const QString &key : m_part.route)
    {
        const TrackState state = m_part.tracks.value(key, TrackState::Waiting);
        trackHtml += QStringLiteral(
                         "<tr><td width='18' style='color:%1;font-size:12pt'>●</td>"
                         "<td style='color:#0F172A'>%2</td>"
                         "<td align='right' style='color:%3'>%4</td></tr>")
                         .arg(Theme::trackFg(state).name(), key, Theme::trackFg(state).name(),
                              Theme::trackText(state));
    }
    trackHtml += QStringLiteral("</table>");
    m_body->insertWidget(m_body->count() - 1, section(QStringLiteral("Маршрут по отделам"),
                                                      htmlLabel(trackHtml)));

    // Чек-лист только по маршруту.
    QString checkHtml;
    for (const QString &key : m_part.route)
    {
        const QStringList items = checklistFor().value(key);
        const TrackState state = m_part.tracks.value(key, TrackState::Waiting);
        int doneItems = 0;
        if (state == TrackState::Done)
            doneItems = int(items.size());
        else if (state == TrackState::Active || state == TrackState::Blocked)
            doneItems = qMin(1, int(items.size()));

        QString statusColor = QStringLiteral("#94A3B8");
        if (state == TrackState::Done)
            statusColor = QStringLiteral("#047857");
        else if (state == TrackState::Active)
            statusColor = QStringLiteral("#1D4ED8");
        else if (state == TrackState::Blocked)
            statusColor = QStringLiteral("#B91C1C");

        checkHtml += QStringLiteral("<div style='margin-bottom:7px'>"
                                    "<b>%1</b> <span style='color:%2;font-size:8pt'>· %3</span>")
                         .arg(key, statusColor, Theme::trackText(state));
        for (int i = 0; i < items.size(); ++i)
        {
            const bool checked = i < doneItems;
            checkHtml += QStringLiteral("<br><span style='color:%1'>%2</span> %3")
                             .arg(checked ? QStringLiteral("#047857") : QStringLiteral("#CBD5E1"),
                                  checked ? QStringLiteral("✓") : QStringLiteral("○"),
                                  items.at(i).toHtmlEscaped());
        }
        checkHtml += QStringLiteral("</div>");
    }
    m_body->insertWidget(m_body->count() - 1, section(QStringLiteral("Чек-лист"),
                                                      htmlLabel(checkHtml)));

    // Доработка.
    if (m_part.rework)
    {
        auto *box = new QFrame;
        box->setObjectName(QStringLiteral("ReworkBox"));
        auto *layout = new QVBoxLayout(box);
        layout->setContentsMargins(14, 12, 14, 12);
        layout->setSpacing(4);
        auto *title = new QLabel(QStringLiteral("Доработка"), box);
        title->setObjectName(QStringLiteral("ReworkTitle"));
        auto *text = new QLabel(m_part.reworkReason, box);
        text->setObjectName(QStringLiteral("ReworkText"));
        text->setWordWrap(true);
        layout->addWidget(title);
        layout->addWidget(text);
        m_body->insertWidget(m_body->count() - 1, box);
    }

    // Блокер.
    if (!m_part.blocker.isEmpty())
    {
        auto *box = new QFrame;
        box->setObjectName(QStringLiteral("BlockerBox"));
        auto *layout = new QVBoxLayout(box);
        layout->setContentsMargins(14, 12, 14, 12);
        layout->setSpacing(4);
        auto *title = new QLabel(QStringLiteral("Блокер"), box);
        title->setObjectName(QStringLiteral("BlockerTitle"));
        auto *text = new QLabel(m_part.blocker, box);
        text->setObjectName(QStringLiteral("BlockerText"));
        text->setWordWrap(true);
        layout->addWidget(title);
        layout->addWidget(text);
        m_body->insertWidget(m_body->count() - 1, box);
    }

    // История.
    QString historyHtml;
    for (const auto &entry : m_part.history)
    {
        historyHtml += QStringLiteral(
                           "<div style='margin-bottom:6px'>"
                           "<span style='color:#94A3B8'>%1</span>&nbsp;&nbsp;%2</div>")
                           .arg(entry.first.toString(QStringLiteral("dd.MM")),
                                entry.second.toHtmlEscaped());
    }
    m_body->insertWidget(m_body->count() - 1, section(QStringLiteral("История"),
                                                      htmlLabel(historyHtml)));
}
