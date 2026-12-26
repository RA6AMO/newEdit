#include "PartCard.h"

#include "Theme.h"

#include <QApplication>
#include <QDrag>
#include <QFontMetrics>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>

namespace
{
constexpr int kNameY = 13;
constexpr int kCodeY = 35;
constexpr int kPillsY = 55;
constexpr int kDividerY = 88;
constexpr int kOwnerY = 96;
constexpr int kNoteY = 124;

QString letterFor(const QString &trackKey)
{
    const int index = Demo::TrackKeys.indexOf(trackKey);
    return index >= 0 ? Demo::TrackLetters.at(index) : trackKey.left(1);
}
} // namespace

PartCard::PartCard(const Part &part, bool mine, QWidget *parent)
    : QWidget(parent)
    , m_part(part)
    , m_mine(mine)
{
    setCursor(Qt::PointingHandCursor);
    setMouseTracking(true);
    setFixedHeight(cardHeight());

    QStringList tipLines;
    tipLines << QStringLiteral("%1 · %2").arg(m_part.name, m_part.code);
    tipLines << QStringLiteral("Партия %1 · внедряем %2 шт")
                    .arg(m_part.batchQty)
                    .arg(m_part.sampleQty);
    tipLines << QStringLiteral("Маршрут: %1").arg(Demo::routeLabel(m_part));
    for (const QString &key : m_part.route)
    {
        const TrackState state = m_part.tracks.value(key, TrackState::Waiting);
        tipLines << QStringLiteral("%1: %2").arg(key, Theme::trackText(state));
    }
    if (!m_part.blocker.isEmpty())
        tipLines << QStringLiteral("Блокер: %1").arg(m_part.blocker);
    else if (m_part.rework)
        tipLines << QStringLiteral("Доработка: %1").arg(m_part.reworkReason);
    if (m_mine)
        tipLines << QStringLiteral("Ваша деталь");
    setToolTip(tipLines.join(QLatin1Char('\n')));
}

int PartCard::cardHeight() const
{
    const bool hasNote = !m_part.blocker.isEmpty() || m_part.rework;
    return hasNote ? 152 : 130;
}

QSize PartCard::sizeHint() const
{
    return QSize(272, cardHeight());
}

void PartCard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const bool done = (m_part.stage >= m_part.route.size());
    const bool hasBlocker = !m_part.blocker.isEmpty();
    const bool hasRework = !hasBlocker && m_part.rework;

    const qreal radius = 13.0;
    const QRectF card(0.5, 0.5, width() - 1.0, height() - 2.0);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 23, 42, m_hover ? 18 : 10));
    p.drawRoundedRect(card.adjusted(1.0, 3.0, -1.0, 1.0), radius, radius);

    QColor border = Theme::Line;
    if (m_mine)
        border = QColor("#BFDBFE");
    else if (hasRework)
        border = QColor("#FCD34D");
    else if (m_hover)
        border = QColor("#CBD5E1");

    QPen borderPen(border);
    borderPen.setWidthF(m_mine ? 1.4 : 1.0);
    p.setPen(borderPen);
    p.setBrush(Theme::Surface);
    p.drawRoundedRect(card, radius, radius);

    if (hasBlocker || hasRework)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(hasBlocker ? Theme::Danger : Theme::Warn);
        p.drawRoundedRect(QRectF(1.5, 14.0, 4.0, height() - 30.0), 2.0, 2.0);
    }

    const int left = 16;
    const int rightPad = 16;
    const int fullWidth = width() - left - rightPad;

    // «Дней в статусе» справа сверху.
    const int daysInStage = static_cast<int>(m_part.stageSince.daysTo(QDate::currentDate()));
    QString chipText = QStringLiteral("%1 дн.").arg(daysInStage);
    QColor chipFg("#64748B");
    QColor chipBg("#F1F5F9");
    if (done)
    {
        chipText = QStringLiteral("готово");
        chipFg = QColor("#047857");
        chipBg = QColor("#D1FAE5");
    }
    else if (m_part.rework)
    {
        chipFg = QColor("#B45309");
        chipBg = QColor("#FEF3C7");
    }
    else if (daysInStage > 7)
    {
        chipFg = QColor("#B91C1C");
        chipBg = QColor("#FEE2E2");
    }
    else if (daysInStage > 3)
    {
        chipFg = QColor("#B45309");
        chipBg = QColor("#FEF3C7");
    }

    QFont chipFont = font();
    chipFont.setPointSizeF(8.0);
    chipFont.setWeight(QFont::DemiBold);
    const QFontMetrics chipMetrics(chipFont);
    const int chipWidth = chipMetrics.horizontalAdvance(chipText) + 16;
    const QRectF chipRect(width() - rightPad - chipWidth, 11, chipWidth, 20);
    p.setPen(Qt::NoPen);
    p.setBrush(chipBg);
    p.drawRoundedRect(chipRect, 10, 10);
    p.setFont(chipFont);
    p.setPen(chipFg);
    p.drawText(chipRect, Qt::AlignCenter, chipText);

    // Название.
    QFont nameFont = font();
    nameFont.setPointSizeF(10.6);
    nameFont.setWeight(QFont::DemiBold);
    const QFontMetrics nameMetrics(nameFont);
    const int nameWidth = fullWidth - chipWidth - 8;
    const QString name = nameMetrics.elidedText(m_part.name, Qt::ElideRight, nameWidth);
    p.setFont(nameFont);
    p.setPen(Theme::Ink);
    p.drawText(QRect(left, kNameY, nameWidth, 20), Qt::AlignLeft | Qt::AlignVCenter, name);

    // Шифр, заказ и размер партии.
    QFont codeFont(QStringLiteral("Consolas"));
    codeFont.setPointSizeF(8.2);
    codeFont.setStyleHint(QFont::Monospace);
    const QFontMetrics codeMetrics(codeFont);
    const QString meta = QStringLiteral("%1   ·   парт. %2 шт")
                             .arg(m_part.code)
                             .arg(m_part.batchQty);
    p.setFont(codeFont);
    p.setPen(Theme::Muted);
    p.drawText(QRect(left, kCodeY, fullWidth, 14), Qt::AlignLeft | Qt::AlignVCenter,
               codeMetrics.elidedText(meta, Qt::ElideRight, fullWidth));

    // Отметки только тех отделов, которые есть в маршруте.
    QFont pillFont = font();
    pillFont.setPointSizeF(8.4);
    pillFont.setWeight(QFont::Bold);
    p.setFont(pillFont);
    int pillX = left;
    for (const QString &key : m_part.route)
    {
        const TrackState state = m_part.tracks.value(key, TrackState::Waiting);
        const QRectF pill(pillX, kPillsY, 36, 22);
        QColor pillBorder("#DCE3EC");
        if (state == TrackState::Active)
            pillBorder = QColor("#93C5FD");
        else if (state == TrackState::Done)
            pillBorder = QColor("#A7F3D0");
        else if (state == TrackState::Blocked)
            pillBorder = QColor("#FECACA");

        p.setPen(QPen(pillBorder, 1.0));
        p.setBrush(Theme::trackBg(state));
        p.drawRoundedRect(pill, 7, 7);
        p.setPen(Theme::trackFg(state));
        p.drawText(pill, Qt::AlignCenter, letterFor(key));
        pillX += 42;
    }

    p.setPen(QPen(QColor("#EEF2F7"), 1));
    p.drawLine(left, kDividerY, width() - rightPad, kDividerY);

    // Ответственный.
    const QColor roleColor = Theme::roleColor(m_part.ownerRole);
    const QRectF avatar(left, kOwnerY, 24, 24);
    p.setPen(Qt::NoPen);
    p.setBrush(m_part.owner.isEmpty() ? Theme::Success : roleColor);
    p.drawEllipse(avatar);
    if (m_mine)
    {
        QPen ring(Theme::Accent);
        ring.setWidthF(2.0);
        p.setPen(ring);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(avatar.adjusted(-3, -3, 3, 3));
    }

    QFont initialsFont = font();
    initialsFont.setPointSizeF(7.5);
    initialsFont.setWeight(QFont::Bold);
    p.setFont(initialsFont);
    p.setPen(Qt::white);
    p.drawText(avatar, Qt::AlignCenter,
               m_part.owner.isEmpty() ? QStringLiteral("✓") : Demo::shortName(m_part.owner));

    // Срок справа.
    const int overdue = static_cast<int>(m_part.due.daysTo(QDate::currentDate()));
    QString dueText;
    QColor dueColor = Theme::Muted;
    if (done)
    {
        dueText = QStringLiteral("внедрено");
        dueColor = QColor("#047857");
    }
    else if (overdue > 0)
    {
        dueText = QStringLiteral("просрочен на %1 дн.").arg(overdue);
        dueColor = Theme::Danger;
    }
    else
    {
        dueText = QStringLiteral("до %1").arg(m_part.due.toString(QStringLiteral("dd.MM")));
    }

    QFont dueFont = font();
    dueFont.setPointSizeF(8.2);
    const QFontMetrics dueMetrics(dueFont);
    const int dueWidth = dueMetrics.horizontalAdvance(dueText) + 2;
    p.setFont(dueFont);
    p.setPen(dueColor);
    p.drawText(QRect(width() - rightPad - dueWidth, kOwnerY, dueWidth, 24),
               Qt::AlignRight | Qt::AlignVCenter, dueText);

    QFont ownerFont = font();
    ownerFont.setPointSizeF(8.8);
    const QFontMetrics ownerMetrics(ownerFont);
    const int ownerWidth = fullWidth - 32 - dueWidth - 10;
    p.setFont(ownerFont);
    p.setPen(Theme::Ink);
    p.drawText(QRect(left + 32, kOwnerY, ownerWidth, 24), Qt::AlignLeft | Qt::AlignVCenter,
               ownerMetrics.elidedText(m_part.owner.isEmpty() ? QStringLiteral("—") : m_part.owner,
                                       Qt::ElideRight, ownerWidth));

    if (hasBlocker || hasRework)
    {
        const QString badgeText = hasBlocker ? QStringLiteral("БЛОКЕР") : QStringLiteral("ДОРАБОТКА");
        const QString noteText = hasBlocker ? m_part.blocker : m_part.reworkReason;
        const QColor badgeBg = hasBlocker ? Theme::DangerSoft : Theme::WarnSoft;
        const QColor noteFg = hasBlocker ? QColor("#B91C1C") : QColor("#B45309");

        QFont badgeFont = font();
        badgeFont.setPointSizeF(7.2);
        badgeFont.setWeight(QFont::Bold);
        const QFontMetrics badgeMetrics(badgeFont);
        const int badgeWidth = badgeMetrics.horizontalAdvance(badgeText) + 16;
        const QRectF badge(left, kNoteY, badgeWidth, 17);
        p.setPen(Qt::NoPen);
        p.setBrush(badgeBg);
        p.drawRoundedRect(badge, 6, 6);
        p.setFont(badgeFont);
        p.setPen(noteFg);
        p.drawText(badge, Qt::AlignCenter, badgeText);

        QFont blockerFont = font();
        blockerFont.setPointSizeF(8.0);
        const QFontMetrics blockerMetrics(blockerFont);
        const int textX = left + badgeWidth + 8;
        const int textWidth = width() - rightPad - textX;
        p.setFont(blockerFont);
        p.setPen(noteFg);
        p.drawText(QRect(textX, kNoteY, textWidth, 17), Qt::AlignLeft | Qt::AlignVCenter,
                   blockerMetrics.elidedText(noteText, Qt::ElideRight, textWidth));
    }
}

void PartCard::enterEvent(QEnterEvent *event)
{
    m_hover = true;
    update();
    QWidget::enterEvent(event);
}

void PartCard::leaveEvent(QEvent *event)
{
    m_hover = false;
    update();
    QWidget::leaveEvent(event);
}

void PartCard::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        m_pressPos = event->pos();
    QWidget::mousePressEvent(event);
}

void PartCard::mouseMoveEvent(QMouseEvent *event)
{
    if (!(event->buttons() & Qt::LeftButton))
        return;
    if ((event->pos() - m_pressPos).manhattanLength() < QApplication::startDragDistance())
        return;

    auto *drag = new QDrag(this);
    auto *mime = new QMimeData;
    mime->setData(Demo::PartMime, QByteArray::number(m_part.id));
    drag->setMimeData(mime);

    QPixmap pixmap = grab();
    drag->setPixmap(pixmap);
    drag->setHotSpot(m_pressPos);
    drag->exec(Qt::MoveAction);
}

void PartCard::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && rect().contains(event->pos()))
        emit clicked(m_part.id);
    QWidget::mouseReleaseEvent(event);
}
