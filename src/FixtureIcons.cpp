#include <QColor>
#include <QHash>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QString>
#include <initializer_list>

namespace {

constexpr qreal kStroke = 1.15;

QColor navy() { return QColor(0x20, 0x3E, 0x5B); }
QColor steel() { return QColor(0xAA, 0xC6, 0xDC); }
QColor blue() { return QColor(0x19, 0x74, 0xC8); }
QColor gold() { return QColor(0xF3, 0xAB, 0x32); }

QPen inkPen(qreal width = kStroke)
{
    return QPen(navy(), width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
}

void fillPath(QPainter &p, const QPainterPath &path, const QColor &fill, qreal width = kStroke)
{
    p.setPen(inkPen(width));
    p.setBrush(fill);
    p.drawPath(path);
}

void fillRoundRect(QPainter &p, qreal x, qreal y, qreal w, qreal h,
                   qreal radius, const QColor &fill, qreal width = kStroke)
{
    p.setPen(inkPen(width));
    p.setBrush(fill);
    p.drawRoundedRect(QRectF(x, y, w, h), radius, radius);
}

void fillEllipse(QPainter &p, qreal cx, qreal cy, qreal rx, qreal ry,
                 const QColor &fill, qreal width = kStroke)
{
    p.setPen(inkPen(width));
    p.setBrush(fill);
    p.drawEllipse(QPointF(cx, cy), rx, ry);
}

void strokeEllipse(QPainter &p, qreal cx, qreal cy, qreal radius,
                   const QColor &color, qreal width)
{
    p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QPointF(cx, cy), radius, radius);
}

void drawLine(QPainter &p, qreal x1, qreal y1, qreal x2, qreal y2,
              const QColor &color, qreal width)
{
    p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawLine(QPointF(x1, y1), QPointF(x2, y2));
}

void outlinedLine(QPainter &p, qreal x1, qreal y1, qreal x2, qreal y2,
                  const QColor &fill, qreal width, qreal outline = 0.95)
{
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(navy(), width + outline * 2.0, Qt::SolidLine,
                  Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(QPointF(x1, y1), QPointF(x2, y2));
    p.setPen(QPen(fill, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(QPointF(x1, y1), QPointF(x2, y2));
}

void fillPoly(QPainter &p, std::initializer_list<QPointF> points,
              const QColor &fill, qreal width = kStroke)
{
    QPolygonF polygon;
    for (const QPointF &point : points)
        polygon.append(point);
    p.setPen(inkPen(width));
    p.setBrush(fill);
    p.drawPolygon(polygon);
}

QPainterPath ringPath(qreal cx, qreal cy, qreal outer, qreal inner)
{
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    path.addEllipse(QPointF(cx, cy), outer, outer);
    path.addEllipse(QPointF(cx, cy), inner, inner);
    return path;
}

void drawVise(QPainter &p)
{
    p.save();
    p.translate(0.0, -2.0);

    fillRoundRect(p, 1.6, 13.4, 1.5, 6.6, 0.75, gold(), 0.9);
    fillEllipse(p, 2.35, 16.7, 1.1, 1.1, gold(), 0.85);
    drawLine(p, 2.35, 16.7, 5.0, 16.7, navy(), 1.2);

    fillRoundRect(p, 3.2, 18.6, 17.6, 2.7, 0.8, steel());
    fillEllipse(p, 6.2, 19.95, 0.55, 0.55, gold(), 0.55);
    fillEllipse(p, 17.8, 19.95, 0.55, 0.55, gold(), 0.55);

    fillRoundRect(p, 14.2, 7.0, 6.0, 11.6, 0.7, blue());
    fillRoundRect(p, 13.3, 7.0, 1.5, 9.9, 0.35, gold(), 0.95);

    fillRoundRect(p, 4.6, 9.6, 5.4, 9.0, 0.7, steel());
    fillRoundRect(p, 9.2, 7.4, 1.5, 10.4, 0.35, gold(), 0.95);

    p.restore();
}

void drawChuck(QPainter &p)
{
    fillPath(p, ringPath(12.0, 12.0, 8.9, 6.7), steel(), 1.25);
    fillPath(p, ringPath(12.0, 12.0, 6.7, 2.9), blue(), 1.0);

    for (qreal angle : {60.0, 180.0, 300.0}) {
        p.save();
        p.translate(12.0, 12.0);
        p.rotate(angle);
        fillEllipse(p, 0.0, -7.8, 0.72, 0.72, gold(), 0.65);
        p.restore();
    }

    for (qreal angle : {0.0, 120.0, 240.0}) {
        p.save();
        p.translate(12.0, 12.0);
        p.rotate(angle);
        QPainterPath jaw;
        jaw.moveTo(-2.3, -8.6);
        jaw.lineTo(2.3, -8.6);
        jaw.lineTo(2.3, -6.4);
        jaw.lineTo(1.4, -6.4);
        jaw.lineTo(1.4, -3.9);
        jaw.lineTo(-1.4, -3.9);
        jaw.lineTo(-1.4, -6.4);
        jaw.lineTo(-2.3, -6.4);
        jaw.closeSubpath();
        fillPath(p, jaw, gold(), 1.1);
        p.restore();
    }
}

void drawJaws(QPainter &p)
{
    for (qreal angle : {0.0, 120.0, 240.0}) {
        p.save();
        p.translate(12.0, 12.0);
        p.rotate(angle);

        QPainterPath jaw;
        jaw.moveTo(-2.7, -10.2);
        jaw.lineTo(2.7, -10.2);
        jaw.lineTo(2.7, -7.4);
        jaw.lineTo(1.8, -7.4);
        jaw.lineTo(1.8, -4.3);
        jaw.lineTo(-1.8, -4.3);
        jaw.lineTo(-1.8, -7.4);
        jaw.lineTo(-2.7, -7.4);
        jaw.closeSubpath();
        fillPath(p, jaw, gold(), 1.15);

        fillRoundRect(p, -1.55, -4.75, 3.1, 1.05, 0.3, blue(), 0.65);
        fillEllipse(p, 0.0, -8.75, 0.65, 0.65, steel(), 0.55);
        p.restore();
    }
}

void drawClamps(QPainter &p)
{
    p.save();
    p.translate(0.0, -3.0);

    fillRoundRect(p, 2.6, 19.2, 18.8, 2.4, 0.7, steel());
    fillRoundRect(p, 4.1, 15.7, 4.0, 3.5, 0.45, steel(), 1.1);
    fillRoundRect(p, 15.2, 12.8, 5.3, 6.4, 0.5, blue());
    fillRoundRect(p, 10.9, 9.3, 1.3, 9.9, 0.45, steel(), 0.95);

    QPainterPath bar;
    bar.moveTo(3.6, 14.8);
    bar.lineTo(8.5, 14.0);
    bar.lineTo(8.5, 12.4);
    bar.lineTo(19.0, 10.8);
    bar.lineTo(19.8, 12.5);
    bar.lineTo(10.5, 14.3);
    bar.lineTo(10.5, 15.8);
    bar.lineTo(4.2, 16.6);
    bar.closeSubpath();
    fillPath(p, bar, gold(), 1.1);

    fillRoundRect(p, 10.1, 8.7, 2.8, 2.0, 0.5, gold(), 0.95);

    p.restore();
}

void drawPrism(QPainter &p)
{
    p.save();
    p.translate(0.0, -1.5);

    QPainterPath block;
    block.moveTo(3.0, 20.4);
    block.lineTo(3.0, 7.2);
    block.lineTo(7.6, 7.2);
    block.lineTo(12.0, 13.4);
    block.lineTo(16.4, 7.2);
    block.lineTo(21.0, 7.2);
    block.lineTo(21.0, 20.4);
    block.closeSubpath();
    fillPath(p, block, blue(), 1.25);

    fillEllipse(p, 5.5, 18.2, 0.75, 0.75, gold(), 0.65);
    fillEllipse(p, 18.5, 18.2, 0.75, 0.75, gold(), 0.65);

    fillEllipse(p, 12.0, 10.6, 4.1, 4.1, steel(), 1.25);
    fillEllipse(p, 12.0, 10.6, 1.9, 1.9, gold(), 0.8);

    p.restore();
}

void drawAnglePlate(QPainter &p)
{
    QPainterPath plate;
    plate.moveTo(4.0, 3.0);
    plate.lineTo(9.6, 3.0);
    plate.lineTo(9.6, 14.4);
    plate.lineTo(20.6, 14.4);
    plate.lineTo(20.6, 20.6);
    plate.lineTo(4.0, 20.6);
    plate.closeSubpath();
    fillPath(p, plate, blue(), 1.25);

    fillPoly(p, {QPointF(9.6, 9.4), QPointF(15.2, 14.4), QPointF(9.6, 14.4)},
             gold(), 1.0);

    fillEllipse(p, 6.8, 5.6, 0.8, 0.8, gold(), 0.65);
    fillEllipse(p, 6.8, 17.6, 0.8, 0.8, gold(), 0.65);
    fillEllipse(p, 17.6, 17.6, 0.8, 0.8, gold(), 0.65);
}

void drawFixturePlate(QPainter &p)
{
    fillRoundRect(p, 2.7, 7.0, 18.6, 14.1, 1.0, blue(), 1.2);
    fillRoundRect(p, 2.7, 3.8, 18.6, 13.8, 1.0, steel(), 1.2);

    for (qreal y : {6.8, 10.4, 14.0})
        fillRoundRect(p, 4.2, y, 15.6, 1.3, 0.45, blue(), 0.75);

    fillEllipse(p, 4.7, 5.2, 0.65, 0.65, gold(), 0.55);
    fillEllipse(p, 19.3, 5.2, 0.65, 0.65, gold(), 0.55);
    fillEllipse(p, 4.7, 16.4, 0.65, 0.65, gold(), 0.55);
    fillEllipse(p, 19.3, 16.4, 0.65, 0.65, gold(), 0.55);
}

void drawRotaryTable(QPainter &p)
{
    fillRoundRect(p, 5.2, 17.4, 11.1, 3.9, 0.8, blue(), 1.15);
    outlinedLine(p, 16.2, 18.5, 20.0, 17.0, steel(), 1.2, 0.7);
    fillEllipse(p, 20.2, 16.7, 2.35, 2.35, gold(), 1.05);
    fillEllipse(p, 20.2, 16.7, 0.95, 0.95, blue(), 0.6);

    fillPath(p, ringPath(10.4, 10.4, 8.2, 2.6), steel(), 1.25);
    strokeEllipse(p, 10.4, 10.4, 5.9, blue(), 1.25);

    for (qreal angle : {45.0, 135.0, 225.0, 315.0}) {
        p.save();
        p.translate(10.4, 10.4);
        p.rotate(angle);
        drawLine(p, 0.0, -2.9, 0.0, -7.4, blue(), 1.25);
        p.restore();
    }
}

void drawMagnetPlate(QPainter &p)
{
    fillRoundRect(p, 2.7, 16.2, 18.6, 5.0, 0.9, blue(), 1.15);
    fillRoundRect(p, 2.7, 13.4, 18.6, 5.0, 0.9, steel(), 1.2);
    fillEllipse(p, 4.8, 16.2, 0.65, 0.65, gold(), 0.55);
    fillEllipse(p, 19.2, 16.2, 0.65, 0.65, gold(), 0.55);

    QPainterPath magnet;
    magnet.moveTo(6.4, 13.8);
    magnet.lineTo(6.4, 8.0);
    magnet.arcTo(QRectF(6.4, 2.4, 11.2, 11.2), 180.0, -180.0);
    magnet.lineTo(17.6, 13.8);
    magnet.lineTo(14.8, 13.8);
    magnet.lineTo(14.8, 8.0);
    magnet.arcTo(QRectF(9.2, 5.2, 5.6, 5.6), 0.0, 180.0);
    magnet.lineTo(9.2, 13.8);
    magnet.closeSubpath();
    fillPath(p, magnet, gold(), 1.25);

    fillRoundRect(p, 6.4, 12.2, 2.8, 1.6, 0.35, blue(), 0.9);
    fillRoundRect(p, 14.8, 12.2, 2.8, 1.6, 0.35, blue(), 0.9);
}

void drawVacuumPlate(QPainter &p)
{
    fillRoundRect(p, 2.7, 16.4, 18.6, 4.7, 0.9, blue(), 1.15);
    fillRoundRect(p, 2.7, 4.2, 18.6, 13.6, 1.0, steel(), 1.2);

    for (qreal x : {6.5, 12.0, 17.5}) {
        for (qreal y : {8.3, 13.5}) {
            fillEllipse(p, x, y, 1.75, 1.75, gold(), 0.9);
            fillEllipse(p, x, y, 0.78, 0.78, navy(), 0.45);
        }
    }
}

void drawPartFixture(QPainter &p)
{
    p.save();
    p.translate(0.0, -1.0);

    fillRoundRect(p, 2.9, 18.2, 18.2, 3.0, 0.8, steel(), 1.2);
    fillRoundRect(p, 9.4, 19.1, 5.2, 1.1, 0.5, blue(), 0.65);

    fillRoundRect(p, 4.05, 8.8, 1.3, 9.4, 0.4, steel(), 0.9);
    fillRoundRect(p, 18.65, 8.8, 1.3, 9.4, 0.4, steel(), 0.9);

    QPainterPath part;
    part.moveTo(6.4, 18.2);
    part.lineTo(6.4, 9.4);
    part.quadTo(6.4, 7.6, 8.2, 7.6);
    part.lineTo(10.9, 7.6);
    part.lineTo(10.9, 6.0);
    part.quadTo(10.9, 4.9, 12.0, 4.9);
    part.lineTo(13.4, 4.9);
    part.quadTo(14.5, 4.9, 14.5, 6.0);
    part.lineTo(14.5, 7.6);
    part.lineTo(16.2, 7.6);
    part.quadTo(17.0, 7.6, 17.0, 8.4);
    part.lineTo(17.0, 18.2);
    part.closeSubpath();
    fillPath(p, part, blue(), 1.2);

    fillEllipse(p, 11.7, 12.6, 2.0, 2.0, steel(), 0.85);
    fillEllipse(p, 11.7, 12.6, 0.85, 0.85, navy(), 0.4);

    fillRoundRect(p, 3.2, 7.4, 5.5, 1.9, 0.55, gold(), 1.05);
    fillRoundRect(p, 15.3, 7.4, 5.5, 1.9, 0.55, gold(), 1.05);
    fillRoundRect(p, 3.85, 5.5, 1.7, 1.95, 0.45, gold(), 0.9);
    fillRoundRect(p, 18.45, 5.5, 1.7, 1.95, 0.45, gold(), 0.9);

    p.restore();
}

void drawSpecialJaws(QPainter &p)
{
    p.save();
    p.translate(0.0, -1.5);

    fillRoundRect(p, 3.0, 18.3, 18.0, 2.8, 0.8, steel(), 1.2);

    fillEllipse(p, 12.0, 12.1, 4.1, 4.1, blue(), 1.2);
    fillEllipse(p, 12.0, 12.1, 1.55, 1.55, steel(), 0.8);

    QPainterPath left;
    left.moveTo(3.8, 6.2);
    left.lineTo(8.2, 6.2);
    left.lineTo(8.2, 8.2);
    left.quadTo(7.0, 12.1, 8.2, 16.0);
    left.lineTo(8.2, 18.3);
    left.lineTo(3.8, 18.3);
    left.closeSubpath();
    fillPath(p, left, gold(), 1.2);

    QPainterPath right;
    right.moveTo(20.2, 6.2);
    right.lineTo(15.8, 6.2);
    right.lineTo(15.8, 8.2);
    right.quadTo(17.0, 12.1, 15.8, 16.0);
    right.lineTo(15.8, 18.3);
    right.lineTo(20.2, 18.3);
    right.closeSubpath();
    fillPath(p, right, gold(), 1.2);

    fillEllipse(p, 6.0, 8.8, 0.95, 0.95, steel(), 0.65);
    fillEllipse(p, 6.0, 16.0, 0.95, 0.95, steel(), 0.65);
    fillEllipse(p, 18.0, 8.8, 0.95, 0.95, steel(), 0.65);
    fillEllipse(p, 18.0, 16.0, 0.95, 0.95, steel(), 0.65);

    p.restore();
}

void drawSpecialJawSet(QPainter &p)
{
    fillPath(p, ringPath(12.0, 12.0, 3.5, 1.35), blue(), 1.05);

    for (qreal angle : {0.0, 120.0, 240.0}) {
        p.save();
        p.translate(12.0, 12.0);
        p.rotate(angle);

        QPainterPath jaw;
        jaw.moveTo(-2.6, -10.0);
        jaw.lineTo(2.6, -10.0);
        jaw.lineTo(2.7, -6.2);
        jaw.quadTo(2.4, -3.9, 0.0, -3.8);
        jaw.quadTo(-2.4, -3.9, -2.7, -6.2);
        jaw.closeSubpath();
        fillPath(p, jaw, gold(), 1.15);

        fillRoundRect(p, -1.55, -4.6, 3.1, 1.4, 0.55, steel(), 0.75);
        fillEllipse(p, 0.0, -8.55, 0.68, 0.68, steel(), 0.55);
        p.restore();
    }
}

void drawMandrel(QPainter &p)
{
    fillRoundRect(p, 2.8, 11.0, 18.2, 2.2, 1.1, steel(), 1.15);
    fillRoundRect(p, 2.7, 8.4, 2.6, 7.2, 0.8, blue(), 1.2);
    fillRoundRect(p, 5.0, 8.7, 2.2, 6.8, 0.6, gold(), 1.05);
    fillRoundRect(p, 7.3, 7.0, 7.1, 10.2, 1.2, blue(), 1.25);

    drawLine(p, 9.1, 7.8, 9.1, 16.4, navy(), 0.65);
    drawLine(p, 12.6, 7.8, 12.6, 16.4, navy(), 0.65);

    fillPoly(p, {QPointF(14.5, 8.8), QPointF(17.7, 9.5),
                 QPointF(17.7, 14.7), QPointF(14.5, 15.4)},
             gold(), 1.1);

    for (qreal x : {18.4, 19.3, 20.2})
        drawLine(p, x, 11.2, x, 13.0, navy(), 0.55);
}

void drawDrillJig(QPainter &p)
{
    fillRoundRect(p, 3.0, 18.1, 18.0, 3.0, 0.8, blue(), 1.2);
    fillEllipse(p, 5.1, 19.6, 0.55, 0.55, gold(), 0.55);
    fillEllipse(p, 18.9, 19.6, 0.55, 0.55, gold(), 0.55);

    fillRoundRect(p, 7.8, 13.0, 8.4, 5.1, 0.5, steel(), 1.2);
    fillEllipse(p, 12.0, 13.45, 1.4, 0.55, blue(), 0.65);

    fillRoundRect(p, 17.4, 6.0, 3.2, 12.1, 0.7, blue(), 1.2);
    fillRoundRect(p, 10.8, 4.8, 9.8, 2.9, 0.8, blue(), 1.2);
    fillRoundRect(p, 10.3, 5.3, 3.5, 4.8, 0.9, gold(), 1.1);

    QPainterPath bit;
    bit.moveTo(11.25, 2.0);
    bit.lineTo(12.75, 2.0);
    bit.lineTo(12.75, 11.6);
    bit.lineTo(12.0, 13.7);
    bit.lineTo(11.25, 11.6);
    bit.closeSubpath();
    fillPath(p, bit, steel(), 1.0);

    for (qreal y : {4.2, 6.2, 8.2, 10.2})
        drawLine(p, 11.4, y + 0.5, 12.6, y - 0.5, navy(), 0.6);
}

void drawCradle(QPainter &p)
{
    p.save();
    p.translate(0.0, -1.5);

    fillRoundRect(p, 3.0, 18.6, 18.0, 2.6, 0.7, steel(), 1.2);
    fillEllipse(p, 5.1, 19.9, 0.55, 0.55, gold(), 0.55);
    fillEllipse(p, 18.9, 19.9, 0.55, 0.55, gold(), 0.55);

    QPainterPath body;
    body.moveTo(4.3, 18.6);
    body.lineTo(4.3, 11.0);
    body.quadTo(4.3, 8.8, 6.6, 8.8);
    body.lineTo(8.2, 8.8);
    body.quadTo(10.0, 13.4, 12.0, 13.4);
    body.quadTo(14.0, 13.4, 15.8, 8.8);
    body.lineTo(17.4, 8.8);
    body.quadTo(19.7, 8.8, 19.7, 11.0);
    body.lineTo(19.7, 18.6);
    body.closeSubpath();
    fillPath(p, body, blue(), 1.25);

    fillEllipse(p, 12.0, 10.5, 4.0, 4.0, steel(), 1.25);
    fillEllipse(p, 12.0, 10.5, 1.7, 1.7, gold(), 0.75);

    p.restore();
}

void drawStop(QPainter &p)
{
    p.save();
    p.translate(0.0, -2.0);

    fillRoundRect(p, 3.0, 18.5, 18.0, 2.8, 0.75, steel(), 1.2);
    fillEllipse(p, 5.0, 19.9, 0.55, 0.55, gold(), 0.55);
    fillEllipse(p, 19.0, 19.9, 0.55, 0.55, gold(), 0.55);

    fillRoundRect(p, 3.6, 10.9, 16.9, 1.9, 0.9, steel(), 1.05);
    for (qreal x : {18.1, 18.7, 19.3, 19.9})
        drawLine(p, x, 11.1, x, 12.6, navy(), 0.55);

    fillRoundRect(p, 7.8, 15.6, 8.0, 2.9, 0.55, blue(), 1.15);
    fillRoundRect(p, 9.2, 6.8, 5.2, 9.4, 0.65, blue(), 1.2);
    fillRoundRect(p, 15.0, 9.5, 2.4, 4.8, 0.65, gold(), 1.05);
    fillRoundRect(p, 2.9, 9.5, 2.2, 4.8, 0.85, gold(), 1.05);

    p.restore();
}

void drawPins(QPainter &p)
{
    fillRoundRect(p, 10.5, 3.2, 3.0, 6.0, 1.0, steel(), 1.15);
    fillRoundRect(p, 10.0, 11.2, 4.0, 6.2, 0.55, steel(), 1.15);
    fillRoundRect(p, 8.6, 16.9, 6.8, 3.6, 0.8, blue(), 1.15);
    fillRoundRect(p, 9.1, 8.9, 5.8, 2.5, 0.65, gold(), 1.1);

    fillRoundRect(p, 4.2, 10.3, 2.6, 7.0, 0.85, steel(), 1.15);
    fillRoundRect(p, 3.7, 16.7, 3.6, 3.2, 0.7, blue(), 1.15);
    fillRoundRect(p, 3.4, 13.7, 4.2, 1.9, 0.55, gold(), 1.0);

    fillRoundRect(p, 17.2, 8.0, 2.6, 9.3, 0.85, steel(), 1.15);
    fillRoundRect(p, 16.7, 16.7, 3.6, 3.2, 0.7, blue(), 1.15);
    fillRoundRect(p, 16.4, 12.1, 4.2, 1.9, 0.55, gold(), 1.0);
}

void drawSupports(QPainter &p)
{
    fillRoundRect(p, 10.8, 8.8, 2.4, 9.7, 0.5, steel(), 1.15);
    for (qreal y : {10.9, 11.7, 12.5, 16.7, 17.5})
        drawLine(p, 10.9, y, 13.1, y, navy(), 0.55);

    fillRoundRect(p, 4.6, 18.2, 14.8, 3.0, 0.8, steel(), 1.2);
    fillEllipse(p, 6.8, 19.7, 0.55, 0.55, gold(), 0.55);
    fillEllipse(p, 17.2, 19.7, 0.55, 0.55, gold(), 0.55);

    fillEllipse(p, 12.0, 8.7, 1.6, 1.6, gold(), 1.05);
    fillRoundRect(p, 7.2, 4.0, 9.6, 3.6, 1.2, blue(), 1.25);

    fillPoly(p, {QPointF(9.5, 13.0), QPointF(14.5, 13.0),
                 QPointF(15.1, 14.55), QPointF(14.5, 16.1),
                 QPointF(9.5, 16.1), QPointF(8.9, 14.55)},
             gold(), 1.1);
}

void drawClampElement(QPainter &p)
{
    p.save();
    p.translate(0.0, -1.5);

    fillRoundRect(p, 2.8, 19.0, 18.6, 2.5, 0.65, steel(), 1.2);
    fillEllipse(p, 19.2, 20.2, 0.55, 0.55, gold(), 0.55);

    fillRoundRect(p, 4.2, 15.3, 4.9, 3.7, 0.5, blue(), 1.2);
    fillRoundRect(p, 13.4, 11.2, 3.2, 7.8, 0.65, blue(), 1.2);

    outlinedLine(p, 15.0, 12.4, 5.1, 12.2, steel(), 1.8, 0.85);
    fillRoundRect(p, 3.9, 10.8, 2.3, 4.8, 0.75, gold(), 1.05);

    outlinedLine(p, 15.0, 12.4, 20.2, 6.8, gold(), 2.0, 0.95);
    fillEllipse(p, 15.0, 12.4, 1.55, 1.55, gold(), 1.0);
    fillEllipse(p, 15.0, 12.4, 0.58, 0.58, navy(), 0.4);

    p.restore();
}

void drawOther(QPainter &p)
{
    for (int i = 0; i < 8; ++i) {
        p.save();
        p.translate(12.0, 12.0);
        p.rotate(i * 45.0);
        fillRoundRect(p, -1.8, -10.0, 3.6, 4.2, 0.7, blue(), 1.1);
        p.restore();
    }

    fillEllipse(p, 12.0, 12.0, 7.4, 7.4, blue(), 1.25);
    fillPath(p, ringPath(12.0, 12.0, 4.6, 2.3), steel(), 0.95);
    fillPath(p, ringPath(12.0, 12.0, 2.4, 1.2), gold(), 0.9);
}

void drawAllKinds(QPainter &p)
{
    fillRoundRect(p, 3.2, 3.2, 7.6, 7.6, 1.5, steel(), 1.15);
    fillRoundRect(p, 13.2, 3.2, 7.6, 7.6, 1.5, blue(), 1.15);
    fillRoundRect(p, 3.2, 13.2, 7.6, 7.6, 1.5, gold(), 1.15);
    fillRoundRect(p, 13.2, 13.2, 7.6, 7.6, 1.5, steel(), 1.15);
}

void drawUniversalCategory(QPainter &p)
{
    fillRoundRect(p, 5.0, 3.2, 14.0, 17.4, 1.2, blue(), 1.25);
    fillRoundRect(p, 4.2, 2.8, 15.6, 2.2, 0.6, steel(), 1.15);

    fillRoundRect(p, 6.8, 6.4, 10.4, 3.5, 0.55, steel(), 0.95);
    fillRoundRect(p, 10.4, 7.8, 3.2, 0.7, 0.35, gold(), 0.55);
    fillRoundRect(p, 6.8, 11.2, 10.4, 3.5, 0.55, steel(), 0.95);
    fillRoundRect(p, 10.4, 12.6, 3.2, 0.7, 0.35, gold(), 0.55);
    fillRoundRect(p, 6.8, 16.0, 10.4, 3.1, 0.55, steel(), 0.95);
    fillRoundRect(p, 10.4, 17.25, 3.2, 0.7, 0.35, gold(), 0.55);
}

void drawSpecialCategory(QPainter &p)
{
    p.save();
    p.translate(0.0, -1.0);

    fillRoundRect(p, 3.0, 18.6, 18.0, 2.6, 0.7, steel(), 1.2);
    fillRoundRect(p, 8.8, 16.2, 2.4, 2.4, 0.45, gold(), 0.95);
    fillRoundRect(p, 12.8, 16.2, 2.4, 2.4, 0.45, gold(), 0.95);

    fillPoly(p, {QPointF(8.6, 5.4), QPointF(15.4, 5.4),
                 QPointF(18.2, 10.8), QPointF(15.4, 16.2),
                 QPointF(8.6, 16.2), QPointF(5.8, 10.8)},
             blue(), 1.25);
    fillEllipse(p, 12.0, 10.8, 2.7, 2.7, steel(), 0.95);
    fillEllipse(p, 12.0, 10.8, 1.15, 1.15, gold(), 0.65);

    p.restore();
}

void drawComponentsCategory(QPainter &p)
{
    fillRoundRect(p, 4.2, 8.0, 2.8, 12.0, 1.0, steel(), 1.15);
    fillRoundRect(p, 3.3, 12.5, 4.6, 1.9, 0.55, gold(), 0.95);

    fillRoundRect(p, 14.5, 7.0, 2.2, 13.0, 0.6, steel(), 1.15);
    fillRoundRect(p, 12.9, 4.0, 5.4, 2.9, 0.7, gold(), 1.1);
    fillRoundRect(p, 11.9, 12.0, 7.4, 3.9, 0.85, blue(), 1.15);
    for (qreal y : {17.2, 18.3})
        drawLine(p, 14.6, y, 16.6, y, navy(), 0.55);
}

using PaintFn = void (*)(QPainter &);

const QHash<QString, PaintFn> &iconPainters()
{
    static const QHash<QString, PaintFn> painters = [] {
        QHash<QString, PaintFn> table;
        table.insert(QStringLiteral("Тиски"), &drawVise);
        table.insert(QStringLiteral("Патроны"), &drawChuck);
        table.insert(QStringLiteral("Кулачки"), &drawJaws);
        table.insert(QStringLiteral("Прихваты"), &drawClamps);
        table.insert(QStringLiteral("Призмы"), &drawPrism);
        table.insert(QStringLiteral("Угольники"), &drawAnglePlate);
        table.insert(QStringLiteral("Установочные плиты"), &drawFixturePlate);
        table.insert(QStringLiteral("Поворотные столы"), &drawRotaryTable);
        table.insert(QStringLiteral("Магнитные плиты"), &drawMagnetPlate);
        table.insert(QStringLiteral("Вакуумные плиты"), &drawVacuumPlate);
        table.insert(QStringLiteral("Прочее"), &drawOther);
        table.insert(QStringLiteral("Приспособления под детали"), &drawPartFixture);
        table.insert(QStringLiteral("Специальные губки"), &drawSpecialJaws);
        table.insert(QStringLiteral("Специальные кулачки"), &drawSpecialJawSet);
        table.insert(QStringLiteral("Специальные оправки"), &drawMandrel);
        table.insert(QStringLiteral("Кондукторы"), &drawDrillJig);
        table.insert(QStringLiteral("Ложементы"), &drawCradle);
        table.insert(QStringLiteral("Упоры"), &drawStop);
        table.insert(QStringLiteral("Пальцы"), &drawPins);
        table.insert(QStringLiteral("Опоры"), &drawSupports);
        table.insert(QStringLiteral("Зажимные элементы"), &drawClampElement);
        table.insert(QStringLiteral("Универсальная"), &drawUniversalCategory);
        table.insert(QStringLiteral("Специальная"), &drawSpecialCategory);
        table.insert(QStringLiteral("Комплектующие"), &drawComponentsCategory);
        table.insert(QStringLiteral("Все виды"), &drawAllKinds);
        return table;
    }();
    return painters;
}

} // namespace

QIcon fixtureIcon(const QString &kind)
{
    const QHash<QString, PaintFn> &painters = iconPainters();
    const auto it = painters.constFind(kind.trimmed());
    PaintFn paint = (it == painters.constEnd()) ? &drawOther : it.value();

    QIcon icon;
    for (int size : {20, 40, 60}) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);

        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.scale(size / 24.0, size / 24.0);
        paint(painter);
        painter.end();

        icon.addPixmap(pixmap);
    }
    return icon;
}
