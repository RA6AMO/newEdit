#include "BoardColumn.h"

#include "PartCard.h"
#include "Theme.h"

#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QFrame>
#include <QLabel>
#include <QMimeData>
#include <QPainter>
#include <QScrollArea>
#include <QVBoxLayout>

BoardColumn::BoardColumn(int stage, const QString &title, const QColor &accent, QWidget *parent)
    : QWidget(parent)
    , m_stage(stage)
    , m_accent(accent)
{
    setAcceptDrops(true);
    setFixedWidth(300);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    setMinimumHeight(240);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *header = new QWidget(this);
    header->setFixedHeight(30);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(4, 0, 4, 0);
    headerLayout->setSpacing(8);

    auto *dot = new QLabel(header);
    dot->setFixedSize(9, 9);
    dot->setStyleSheet(QStringLiteral("background:%1;border-radius:4px;").arg(accent.name()));

    auto *titleLabel = new QLabel(title, header);
    titleLabel->setStyleSheet(QStringLiteral("font-size:10.5pt;font-weight:600;color:%1;")
                                  .arg(Theme::Ink.name()));

    m_count = new QLabel(QStringLiteral("0"), header);
    m_count->setAlignment(Qt::AlignCenter);

    headerLayout->addWidget(dot);
    headerLayout->addWidget(titleLabel);
    headerLayout->addWidget(m_count);
    headerLayout->addStretch();

    auto *line = new QFrame(this);
    line->setFixedHeight(2);
    line->setStyleSheet(QStringLiteral("background:%1;border-radius:1px;").arg(accent.name()));

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setStyleSheet(QStringLiteral("background:transparent;"));
    m_scroll->viewport()->setAutoFillBackground(false);
    m_scroll->viewport()->setAcceptDrops(true);
    m_scroll->viewport()->installEventFilter(this);

    m_host = new QWidget;
    m_host->setStyleSheet(QStringLiteral("background:transparent;"));
    m_cardsLayout = new QVBoxLayout(m_host);
    m_cardsLayout->setContentsMargins(0, 0, 0, 0);
    m_cardsLayout->setSpacing(10);
    m_cardsLayout->addStretch();
    m_scroll->setWidget(m_host);

    root->addWidget(header);
    root->addWidget(line);
    root->addWidget(m_scroll, 1);

    setCount(0);
}

void BoardColumn::setCount(int count)
{
    m_count->setText(QString::number(count));
    m_count->setStyleSheet(QStringLiteral(
                               "background:rgba(%1,%2,%3,30);color:%4;border-radius:9px;"
                               "padding:1px 8px;font-size:8pt;font-weight:700;")
                               .arg(m_accent.red())
                               .arg(m_accent.green())
                               .arg(m_accent.blue())
                               .arg(m_accent.name()));
}

void BoardColumn::setCards(const QVector<Part> &parts, int myStage, const QString &emptyText)
{
    while (m_cardsLayout->count() > 1)
    {
        QLayoutItem *item = m_cardsLayout->takeAt(0);
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }

    setCount(parts.size());

    if (parts.isEmpty())
    {
        auto *empty = new QLabel(emptyText, m_host);
        empty->setAlignment(Qt::AlignCenter);
        empty->setStyleSheet(QStringLiteral("color:#94A3B8;font-size:9pt;padding:24px 0;"));
        m_cardsLayout->insertWidget(m_cardsLayout->count() - 1, empty);
        return;
    }

    for (const Part &part : parts)
    {
        const bool mine = (m_stage == myStage) && part.stage < part.route.size();
        auto *card = new PartCard(part, mine, m_host);
        connect(card, &PartCard::clicked, this, &BoardColumn::partClicked);
        m_cardsLayout->insertWidget(m_cardsLayout->count() - 1, card);
    }
}

void BoardColumn::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF rect(0.5, 0.5, width() - 1.0, height() - 1.0);
    p.setPen(Qt::NoPen);
    p.setBrush(m_dragOver ? QColor("#E3ECFF") : QColor("#E8EDF4"));
    p.drawRoundedRect(rect, 18, 18);

    if (m_dragOver)
    {
        QPen pen(QColor("#3B82F6"));
        pen.setWidthF(1.6);
        pen.setStyle(Qt::DashLine);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(rect.adjusted(1.5, 1.5, -1.5, -1.5), 17, 17);
    }
}

void BoardColumn::setDragOver(bool value)
{
    if (m_dragOver == value)
        return;
    m_dragOver = value;
    update();
}

bool BoardColumn::handleDrag(QEvent *event)
{
    switch (event->type())
    {
    case QEvent::DragEnter:
    case QEvent::DragMove:
    {
        auto *dragEvent = static_cast<QDragMoveEvent *>(event);
        if (dragEvent->mimeData()->hasFormat(Demo::PartMime))
        {
            setDragOver(true);
            dragEvent->acceptProposedAction();
            return true;
        }
        break;
    }
    case QEvent::DragLeave:
        setDragOver(false);
        return true;
    case QEvent::Drop:
    {
        auto *dropEvent = static_cast<QDropEvent *>(event);
        if (dropEvent->mimeData()->hasFormat(Demo::PartMime))
        {
            bool ok = false;
            const int id = dropEvent->mimeData()->data(Demo::PartMime).toInt(&ok);
            setDragOver(false);
            if (ok)
                emit partDropped(id, m_stage);
            dropEvent->acceptProposedAction();
            return true;
        }
        break;
    }
    default:
        break;
    }
    return false;
}

bool BoardColumn::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_scroll->viewport() && handleDrag(event))
        return true;
    return QWidget::eventFilter(watched, event);
}

void BoardColumn::dragEnterEvent(QDragEnterEvent *event)
{
    if (!handleDrag(event))
        QWidget::dragEnterEvent(event);
}

void BoardColumn::dragLeaveEvent(QDragLeaveEvent *event)
{
    if (!handleDrag(event))
        QWidget::dragLeaveEvent(event);
}

void BoardColumn::dropEvent(QDropEvent *event)
{
    if (!handleDrag(event))
        QWidget::dropEvent(event);
}
