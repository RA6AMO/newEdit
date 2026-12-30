#include <QColor>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <Qt>
#include <cmath>
#include <initializer_list>

namespace {

const QColor kOutline(0x20, 0x3E, 0x5B);
const QColor kSteel(0xAA, 0xC6, 0xDC);
const QColor kBlue(0x19, 0x74, 0xC8);
const QColor kGold(0xF3, 0xAB, 0x32);
constexpr qreal kPi = 3.14159265358979323846;

inline QPointF pt(qreal x, qreal y)
{
    return QPointF(x, y);
}

QPainterPath makePoly(std::initializer_list<QPointF> points)
{
    QPainterPath path;
    bool first = true;
    for (const QPointF &point : points) {
        if (first) {
            path.moveTo(point);
            first = false;
        } else {
            path.lineTo(point);
        }
    }
    path.closeSubpath();
    return path;
}

void drawPath(QPainter &p, const QPainterPath &path, const QColor &fill,
              const QColor &stroke = kOutline, qreal width = 1.25)
{
    p.save();
    p.setPen(QPen(stroke, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(fill);
    p.drawPath(path);
    p.restore();
}

void strokePath(QPainter &p, const QPainterPath &path, const QColor &color,
                qreal width = 1.0)
{
    p.save();
    p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
    p.restore();
}

void drawPoly(QPainter &p, std::initializer_list<QPointF> points,
              const QColor &fill, const QColor &stroke = kOutline,
              qreal width = 1.25)
{
    drawPath(p, makePoly(points), fill, stroke, width);
}

void drawRect(QPainter &p, qreal x, qreal y, qreal w, qreal h,
              const QColor &fill, qreal radius = 0.8,
              const QColor &stroke = kOutline, qreal width = 1.25)
{
    QPainterPath path;
    if (radius > 0.0) {
        path.addRoundedRect(QRectF(x, y, w, h), radius, radius);
    } else {
        path.addRect(QRectF(x, y, w, h));
    }
    drawPath(p, path, fill, stroke, width);
}

void drawEllipse(QPainter &p, qreal cx, qreal cy, qreal rx, qreal ry,
                 const QColor &fill, const QColor &stroke = kOutline,
                 qreal width = 1.25)
{
    QPainterPath path;
    path.addEllipse(QPointF(cx, cy), rx, ry);
    drawPath(p, path, fill, stroke, width);
}

void drawCircle(QPainter &p, qreal cx, qreal cy, qreal radius,
                const QColor &fill, const QColor &stroke = kOutline,
                qreal width = 1.25)
{
    drawEllipse(p, cx, cy, radius, radius, fill, stroke, width);
}

void drawLine(QPainter &p, qreal x1, qreal y1, qreal x2, qreal y2,
              const QColor &color = kOutline, qreal width = 1.1)
{
    p.save();
    p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(QPointF(x1, y1), QPointF(x2, y2));
    p.restore();
}

void drawRing(QPainter &p, qreal cx, qreal cy, qreal rx, qreal ry,
              qreal thickness, const QColor &fill,
              const QColor &stroke = kOutline, qreal width = 1.0)
{
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    path.addEllipse(QPointF(cx, cy), rx, ry);
    const qreal innerRx = rx - thickness > 0.2 ? rx - thickness : 0.2;
    const qreal innerRy = ry - thickness > 0.2 ? ry - thickness : 0.2;
    path.addEllipse(QPointF(cx, cy), innerRx, innerRy);
    drawPath(p, path, fill, stroke, width);
}

void drawDiamond(QPainter &p, qreal cx, qreal cy, qreal rx, qreal ry,
                 const QColor &fill, const QColor &stroke = kOutline,
                 qreal width = 1.25)
{
    drawPoly(p, {pt(cx, cy - ry), pt(cx + rx, cy), pt(cx, cy + ry),
                 pt(cx - rx, cy)}, fill, stroke, width);
}

void drawInsertHole(QPainter &p, qreal cx, qreal cy, qreal radius = 1.5)
{
    drawCircle(p, cx, cy, radius, kSteel, kOutline, 1.0);
    drawCircle(p, cx, cy, radius * 0.42, kOutline, kOutline, 0.4);
}

void drawShank(QPainter &p, qreal top, qreal bottom, qreal halfW,
               const QColor &fill = kSteel)
{
    drawRect(p, 12.0 - halfW, top, halfW * 2.0, bottom - top, fill, 0.7);
}

void drawVerticalFlutes(QPainter &p, qreal x0, qreal x1, qreal y0, qreal y1,
                        int count, const QColor &color = kBlue,
                        qreal width = 1.0)
{
    for (int i = 0; i < count; ++i) {
        const qreal x = count == 1 ? (x0 + x1) * 0.5
                                   : x0 + (x1 - x0) * qreal(i) / qreal(count - 1);
        drawLine(p, x, y0, x, y1, color, width);
    }
}

void drawThreadBands(QPainter &p, qreal left, qreal right, qreal y0, qreal y1,
                     int count, const QColor &color = kBlue,
                     qreal width = 1.0)
{
    for (int i = 0; i < count; ++i) {
        const qreal t = count == 1 ? 0.5 : qreal(i) / qreal(count - 1);
        const qreal y = y0 + (y1 - y0) * t;
        drawLine(p, left, y + 0.35, right, y - 0.35, color, width);
    }
}

void drawRadialTeeth(QPainter &p, qreal cx, qreal cy, qreal innerR,
                     qreal outerR, int count, qreal halfAngle = 0.20,
                     qreal phase = 0.0, const QColor &fill = kGold)
{
    const qreal step = 2.0 * kPi / qreal(count);
    for (int i = 0; i < count; ++i) {
        const qreal a = phase + step * qreal(i);
        const QPointF b1(cx + innerR * std::cos(a - halfAngle),
                         cy + innerR * std::sin(a - halfAngle));
        const QPointF b2(cx + innerR * std::cos(a + halfAngle),
                         cy + innerR * std::sin(a + halfAngle));
        const QPointF tip(cx + outerR * std::cos(a),
                          cy + outerR * std::sin(a));
        drawPoly(p, {b1, tip, b2}, fill);
    }
}

// ---------------------------------------------------------------------------
// Milling tools
// ---------------------------------------------------------------------------

void drawEndMill(QPainter &p)
{
    drawShank(p, 2.5, 8.0, 2.4);
    drawRect(p, 8.6, 8.0, 6.8, 10.5, kSteel, 0.6);
    drawRect(p, 8.6, 18.0, 6.8, 2.4, kGold, 0.5);
    drawLine(p, 9.8, 9.2, 10.2, 17.6, kBlue, 1.1);
    drawLine(p, 12.0, 9.2, 12.0, 17.6, kBlue, 1.1);
    drawLine(p, 14.2, 9.2, 13.8, 17.6, kBlue, 1.1);
}

void drawBallEndMill(QPainter &p)
{
    drawShank(p, 2.5, 8.0, 2.4);
    drawCircle(p, 12.0, 16.6, 3.4, kGold, kOutline, 1.25);
    drawRect(p, 8.6, 8.0, 6.8, 8.6, kSteel, 0.4);
    drawLine(p, 9.8, 9.2, 10.5, 15.6, kBlue, 1.1);
    drawLine(p, 12.0, 9.2, 12.0, 16.0, kBlue, 1.1);
    drawLine(p, 14.2, 9.2, 13.5, 15.6, kBlue, 1.1);
}

void drawCornerRadiusMill(QPainter &p)
{
    drawShank(p, 2.5, 8.0, 2.4);
    QPainterPath body;
    body.moveTo(8.6, 8.0);
    body.lineTo(15.4, 8.0);
    body.lineTo(15.4, 18.4);
    body.quadTo(15.4, 20.5, 13.4, 20.5);
    body.lineTo(10.6, 20.5);
    body.quadTo(8.6, 20.5, 8.6, 18.4);
    body.closeSubpath();
    drawPath(p, body, kSteel);

    QPainterPath edge;
    edge.moveTo(8.6, 18.2);
    edge.lineTo(8.6, 18.4);
    edge.quadTo(8.6, 20.5, 10.6, 20.5);
    edge.lineTo(13.4, 20.5);
    edge.quadTo(15.4, 20.5, 15.4, 18.4);
    edge.lineTo(15.4, 18.2);
    edge.lineTo(14.1, 18.2);
    edge.lineTo(14.1, 18.4);
    edge.quadTo(14.1, 19.3, 13.4, 19.3);
    edge.lineTo(10.6, 19.3);
    edge.quadTo(9.9, 19.3, 9.9, 18.4);
    edge.lineTo(9.9, 18.2);
    edge.closeSubpath();
    drawPath(p, edge, kGold);

    drawLine(p, 10.6, 9.0, 10.7, 17.6, kBlue, 1.1);
    drawLine(p, 12.0, 9.0, 12.0, 17.6, kBlue, 1.1);
    drawLine(p, 13.4, 9.0, 13.3, 17.6, kBlue, 1.1);
}

void drawFaceMill(QPainter &p)
{
    drawRect(p, 10.6, 2.5, 2.8, 4.6, kSteel, 0.5);
    drawRect(p, 4.8, 7.0, 14.4, 7.8, kSteel, 1.2);
    drawRect(p, 5.6, 10.4, 12.8, 2.2, kBlue, 0.4);
    drawCircle(p, 12.0, 11.0, 1.6, kSteel, kOutline, 1.0);
    drawCircle(p, 12.0, 11.0, 0.65, kBlue, kOutline, 0.5);
    drawRect(p, 4.0, 9.2, 1.4, 2.8, kGold, 0.3);
    drawRect(p, 18.6, 9.2, 1.4, 2.8, kGold, 0.3);
    for (int i = 0; i < 4; ++i) {
        drawRect(p, 5.2 + qreal(i) * 3.6, 14.3, 2.4, 2.3, kGold, 0.35);
    }
}

void drawChamferMill(QPainter &p)
{
    drawShank(p, 2.5, 8.0, 2.4);
    drawPoly(p, {pt(8.8, 8.0), pt(15.2, 8.0), pt(13.2, 18.6),
                 pt(12.6, 20.8), pt(11.4, 20.8), pt(10.8, 18.6)}, kSteel);
    drawLine(p, 10.4, 8.8, 11.2, 18.2, kBlue, 1.0);
    drawLine(p, 12.0, 8.8, 12.0, 19.4, kBlue, 1.0);
    drawLine(p, 13.6, 8.8, 12.8, 18.2, kBlue, 1.0);
    drawPoly(p, {pt(10.8, 18.4), pt(13.2, 18.4), pt(12.6, 20.8),
                 pt(11.4, 20.8)}, kGold);
}

void drawDiscMill(QPainter &p)
{
    drawRect(p, 2.5, 11.2, 19.0, 1.6, kSteel, 0.5);
    drawRadialTeeth(p, 12.0, 12.0, 6.0, 8.2, 8, 0.22);
    drawCircle(p, 12.0, 12.0, 6.6, kSteel);
    drawRing(p, 12.0, 12.0, 4.6, 4.6, 1.0, kBlue, kOutline, 0.8);
    drawCircle(p, 12.0, 12.0, 2.3, kBlue);
    drawCircle(p, 12.0, 12.0, 1.1, kSteel, kOutline, 0.9);
}

void drawBarrelMill(QPainter &p)
{
    drawShank(p, 2.5, 7.2, 2.2);
    QPainterPath barrel;
    barrel.moveTo(9.0, 7.2);
    barrel.cubicTo(7.2, 10.4, 7.2, 15.8, 9.0, 19.0);
    barrel.lineTo(15.0, 19.0);
    barrel.cubicTo(16.8, 15.8, 16.8, 10.4, 15.0, 7.2);
    barrel.closeSubpath();
    drawPath(p, barrel, kSteel);
    drawLine(p, 10.3, 8.2, 9.7, 18.3, kBlue, 1.0);
    drawLine(p, 12.0, 8.2, 12.0, 18.3, kBlue, 1.0);
    drawLine(p, 13.7, 8.2, 14.3, 18.3, kBlue, 1.0);
    drawRect(p, 9.0, 17.8, 6.0, 1.2, kGold, 0.35);
    drawLine(p, 8.4, 14.5, 9.1, 17.9, kGold, 1.3);
    drawLine(p, 15.6, 14.5, 14.9, 17.9, kGold, 1.3);
}

void drawMushroomMill(QPainter &p)
{
    drawRect(p, 10.3, 2.5, 3.4, 11.8, kSteel, 0.7);
    drawLine(p, 11.4, 4.2, 11.4, 12.6, kBlue, 0.9);
    drawEllipse(p, 12.0, 15.9, 6.1, 3.9, kSteel);
    QPainterPath rim;
    rim.moveTo(5.9, 16.3);
    rim.cubicTo(7.4, 19.5, 16.6, 19.5, 18.1, 16.3);
    rim.cubicTo(16.2, 18.2, 7.8, 18.2, 5.9, 16.3);
    rim.closeSubpath();
    drawPath(p, rim, kGold, kOutline, 0.9);
    drawLine(p, 9.2, 14.0, 14.8, 14.0, kBlue, 0.9);
}

void drawTSlotMill(QPainter &p)
{
    drawRect(p, 10.2, 2.5, 3.6, 11.8, kSteel, 0.6);
    drawLine(p, 11.3, 4.0, 11.3, 13.5, kBlue, 0.9);
    drawRect(p, 4.5, 14.1, 15.0, 5.4, kSteel, 0.8);
    drawRect(p, 4.0, 14.8, 1.6, 4.0, kGold, 0.35);
    drawRect(p, 18.4, 14.8, 1.6, 4.0, kGold, 0.35);
    drawRect(p, 5.7, 17.9, 4.0, 1.4, kGold, 0.3);
    drawRect(p, 10.0, 17.9, 4.0, 1.4, kGold, 0.3);
    drawRect(p, 14.3, 17.9, 4.0, 1.4, kGold, 0.3);
    drawLine(p, 8.3, 15.0, 8.3, 17.4, kBlue, 0.9);
    drawLine(p, 12.0, 15.0, 12.0, 17.4, kBlue, 0.9);
    drawLine(p, 15.7, 15.0, 15.7, 17.4, kBlue, 0.9);
}

void drawWoodruffMill(QPainter &p)
{
    drawRect(p, 10.5, 2.5, 3.0, 10.2, kSteel, 0.6);
    drawRect(p, 5.8, 12.0, 12.4, 6.6, kSteel, 1.0);
    drawLine(p, 8.4, 13.0, 8.4, 17.5, kBlue, 1.0);
    drawLine(p, 15.6, 13.0, 15.6, 17.5, kBlue, 1.0);
    drawCircle(p, 12.0, 15.1, 2.1, kBlue);
    drawCircle(p, 12.0, 15.1, 0.9, kSteel, kOutline, 0.9);
    for (int i = 0; i < 4; ++i) {
        drawRect(p, 6.2 + qreal(i) * 3.3, 17.3, 2.1, 2.0, kGold, 0.3);
    }
}

void drawLollipopMill(QPainter &p)
{
    drawRect(p, 11.3, 2.5, 1.4, 10.8, kSteel, 0.5);
    drawCircle(p, 12.0, 16.5, 4.6, kGold);
    QPainterPath upper;
    upper.arcMoveTo(QRectF(7.4, 11.9, 9.2, 9.2), 0.0);
    upper.arcTo(QRectF(7.4, 11.9, 9.2, 9.2), 0.0, 180.0);
    upper.closeSubpath();
    drawPath(p, upper, kSteel);
    drawLine(p, 9.4, 14.5, 14.6, 14.5, kBlue, 0.9);
}

// Catalog root 1: standard milling cutters.
void drawCatalogMilling(QPainter &p)
{
    drawRect(p, 6.6, 4.5, 3.0, 4.5, kSteel, 0.6);
    drawRect(p, 5.8, 9.0, 4.4, 9.0, kSteel, 0.5);
    drawRect(p, 5.8, 17.8, 4.4, 2.2, kGold, 0.4);
    drawLine(p, 7.2, 9.8, 7.4, 17.4, kBlue, 1.0);
    drawLine(p, 8.8, 9.8, 8.6, 17.4, kBlue, 1.0);

    drawRect(p, 13.5, 2.5, 3.0, 5.5, kSteel, 0.6);
    drawRect(p, 12.8, 8.0, 4.4, 10.4, kSteel, 0.5);
    drawRect(p, 12.8, 18.2, 4.4, 2.4, kGold, 0.4);
    drawLine(p, 14.1, 8.8, 14.3, 17.8, kBlue, 1.0);
    drawLine(p, 15.8, 8.8, 15.6, 17.8, kBlue, 1.0);
}

// Catalog root 2: special / form milling cutters.
void drawCatalogSpecialMilling(QPainter &p)
{
    drawRect(p, 2.5, 11.2, 19.0, 1.6, kSteel, 0.5);
    QPainterPath form;
    form.moveTo(8.2, 5.8);
    form.lineTo(15.8, 5.8);
    form.lineTo(17.0, 9.2);
    form.lineTo(13.8, 10.6);
    form.lineTo(13.8, 13.4);
    form.lineTo(17.0, 14.8);
    form.lineTo(15.8, 18.2);
    form.lineTo(8.2, 18.2);
    form.lineTo(7.0, 14.8);
    form.lineTo(10.2, 13.4);
    form.lineTo(10.2, 10.6);
    form.lineTo(7.0, 9.2);
    form.closeSubpath();
    drawPath(p, form, kSteel);
    drawPoly(p, {pt(9.2, 5.8), pt(8.2, 3.8), pt(10.4, 5.8)}, kGold);
    drawPoly(p, {pt(12.0, 5.8), pt(12.0, 3.5), pt(13.0, 5.8)}, kGold);
    drawPoly(p, {pt(14.8, 5.8), pt(15.8, 3.8), pt(13.6, 5.8)}, kGold);
    drawPoly(p, {pt(9.2, 18.2), pt(8.2, 20.2), pt(10.4, 18.2)}, kGold);
    drawPoly(p, {pt(12.0, 18.2), pt(12.0, 20.5), pt(13.0, 18.2)}, kGold);
    drawPoly(p, {pt(14.8, 18.2), pt(15.8, 20.2), pt(13.6, 18.2)}, kGold);
    drawLine(p, 10.5, 9.0, 13.5, 9.0, kBlue, 1.0);
    drawLine(p, 10.5, 12.0, 13.5, 12.0, kBlue, 1.0);
    drawLine(p, 10.5, 15.0, 13.5, 15.0, kBlue, 1.0);
    drawCircle(p, 12.0, 12.0, 1.3, kBlue, kOutline, 0.8);
}

// ---------------------------------------------------------------------------
// Drilling, reaming, countersinking, counterboring
// ---------------------------------------------------------------------------

void drawTwistDrill(QPainter &p)
{
    drawShank(p, 2.5, 7.5, 2.4);
    drawRect(p, 8.7, 7.5, 6.6, 10.4, kSteel, 0.5);
    drawPoly(p, {pt(8.7, 17.9), pt(15.3, 17.9), pt(12.0, 21.6)}, kGold);
    QPainterPath f1;
    f1.moveTo(9.7, 8.2);
    f1.cubicTo(12.1, 10.5, 10.3, 13.4, 13.0, 17.5);
    strokePath(p, f1, kBlue, 1.2);
    QPainterPath f2;
    f2.moveTo(14.3, 8.2);
    f2.cubicTo(12.1, 10.6, 13.8, 13.5, 11.2, 17.5);
    strokePath(p, f2, kBlue, 1.0);
    drawLine(p, 12.0, 18.0, 12.0, 21.2, kGold, 1.0);
}

void drawSpotDrill(QPainter &p)
{
    drawRect(p, 8.8, 2.5, 6.4, 4.2, kSteel, 0.6);
    drawRect(p, 8.0, 6.7, 8.0, 7.2, kSteel, 0.5);
    drawPoly(p, {pt(8.0, 13.9), pt(16.0, 13.9), pt(12.0, 20.5)}, kGold);
    drawLine(p, 10.4, 7.5, 10.5, 13.2, kBlue, 1.2);
    drawLine(p, 12.0, 7.5, 12.0, 13.4, kBlue, 1.2);
    drawLine(p, 13.6, 7.5, 13.5, 13.2, kBlue, 1.2);
}

void drawCenterDrill(QPainter &p)
{
    drawRect(p, 9.0, 2.5, 6.0, 6.5, kSteel, 0.6);
    drawRect(p, 8.2, 9.0, 7.6, 3.0, kSteel, 0.4);
    drawPoly(p, {pt(8.2, 12.0), pt(15.8, 12.0), pt(13.3, 15.0),
                 pt(10.7, 15.0)}, kGold);
    drawRect(p, 11.2, 15.0, 1.6, 5.0, kSteel, 0.4);
    drawPoly(p, {pt(11.2, 20.0), pt(12.8, 20.0), pt(12.0, 22.0)}, kGold);
    drawLine(p, 10.4, 10.0, 10.4, 11.5, kBlue, 0.9);
    drawLine(p, 12.0, 10.0, 12.0, 11.5, kBlue, 0.9);
    drawLine(p, 13.6, 10.0, 13.6, 11.5, kBlue, 0.9);
    drawLine(p, 12.0, 15.8, 12.0, 19.6, kBlue, 0.8);
}

void drawStepDrill(QPainter &p)
{
    drawRect(p, 10.5, 2.5, 3.0, 3.0, kSteel, 0.5);
    drawRect(p, 7.4, 5.5, 9.2, 3.5, kSteel, 0.4);
    drawRect(p, 8.5, 9.0, 7.0, 3.2, kSteel, 0.4);
    drawRect(p, 9.6, 12.2, 4.8, 3.2, kSteel, 0.4);
    drawPoly(p, {pt(9.6, 15.4), pt(14.4, 15.4), pt(12.0, 20.9)}, kGold);
    drawLine(p, 9.5, 5.8, 9.5, 8.6, kBlue, 0.9);
    drawLine(p, 12.0, 5.8, 12.0, 8.6, kBlue, 0.9);
    drawLine(p, 14.5, 5.8, 14.5, 8.6, kBlue, 0.9);
    drawLine(p, 10.3, 9.3, 10.3, 11.8, kBlue, 0.9);
    drawLine(p, 12.0, 9.3, 12.0, 11.8, kBlue, 0.9);
    drawLine(p, 13.7, 9.3, 13.7, 11.8, kBlue, 0.9);
    drawLine(p, 11.0, 12.5, 11.0, 15.1, kBlue, 0.9);
    drawLine(p, 13.0, 12.5, 13.0, 15.1, kBlue, 0.9);
    drawRect(p, 7.4, 8.3, 9.2, 0.7, kGold, 0.2);
    drawRect(p, 8.5, 11.5, 7.0, 0.7, kGold, 0.2);
}

void drawGunDrill(QPainter &p)
{
    drawRect(p, 10.2, 2.0, 3.6, 16.0, kSteel, 0.6);
    drawRect(p, 11.3, 4.4, 1.4, 12.6, kBlue, 0.5);
    drawPoly(p, {pt(10.2, 17.8), pt(13.8, 17.8), pt(14.0, 19.8),
                 pt(12.4, 21.4), pt(10.2, 20.2)}, kGold);
    drawCircle(p, 11.4, 19.4, 0.55, kBlue, kOutline, 0.5);
    drawLine(p, 12.7, 18.2, 13.0, 20.0, kOutline, 0.7);
}

void drawCatalogDrilling(QPainter &p)
{
    drawRect(p, 4.0, 18.6, 16.0, 3.4, kSteel, 0.7);
    drawEllipse(p, 12.0, 18.8, 2.2, 0.8, kBlue, kOutline, 0.9);
    drawShank(p, 2.5, 7.2, 2.3);
    drawRect(p, 8.8, 7.2, 6.4, 9.4, kSteel, 0.5);
    QPainterPath f1;
    f1.moveTo(9.8, 8.0);
    f1.cubicTo(12.0, 10.2, 10.4, 12.6, 12.7, 16.1);
    strokePath(p, f1, kBlue, 1.1);
    QPainterPath f2;
    f2.moveTo(14.2, 8.0);
    f2.cubicTo(12.0, 10.3, 13.6, 12.7, 11.3, 16.1);
    strokePath(p, f2, kBlue, 0.95);
    drawPoly(p, {pt(8.8, 16.5), pt(15.2, 16.5), pt(12.0, 20.4)}, kGold);
}

void drawMachineReamer(QPainter &p)
{
    drawShank(p, 2.5, 7.8, 2.4);
    drawRect(p, 8.5, 7.8, 7.0, 11.4, kSteel, 0.5);
    drawVerticalFlutes(p, 10.0, 14.0, 8.6, 18.6, 3, kBlue, 1.0);
    drawPoly(p, {pt(8.5, 18.9), pt(15.5, 18.9), pt(14.4, 21.3),
                 pt(9.6, 21.3)}, kGold);
}

void drawHandReamer(QPainter &p)
{
    drawRect(p, 10.4, 2.0, 3.2, 3.0, kBlue, 0.4);
    drawRect(p, 11.0, 5.0, 2.0, 2.0, kSteel, 0.4);
    drawRect(p, 8.3, 7.0, 7.4, 12.0, kSteel, 0.5);
    drawVerticalFlutes(p, 9.7, 14.3, 7.8, 18.4, 4, kBlue, 0.95);
    drawPoly(p, {pt(8.3, 18.8), pt(15.7, 18.8), pt(14.4, 21.2),
                 pt(9.6, 21.2)}, kGold);
}

void drawCatalogReamer(QPainter &p)
{
    drawShank(p, 2.5, 7.0, 2.2);
    drawRect(p, 8.0, 7.0, 8.0, 1.9, kBlue, 0.45);
    drawRect(p, 8.2, 8.9, 7.6, 10.1, kSteel, 0.5);
    drawVerticalFlutes(p, 9.3, 14.7, 9.7, 18.3, 5, kBlue, 0.9);
    drawPoly(p, {pt(8.2, 18.8), pt(15.8, 18.8), pt(14.5, 21.4),
                 pt(9.5, 21.4)}, kGold);
}

void drawConicalCountersink(QPainter &p)
{
    drawShank(p, 2.5, 8.0, 2.0);
    drawPoly(p, {pt(8.0, 8.0), pt(16.0, 8.0), pt(12.9, 18.4),
                 pt(11.1, 18.4)}, kSteel);
    drawLine(p, 9.8, 8.8, 11.4, 14.5, kBlue, 0.9);
    drawLine(p, 12.0, 8.8, 12.0, 14.7, kBlue, 0.9);
    drawLine(p, 14.2, 8.8, 12.6, 14.5, kBlue, 0.9);
    drawPoly(p, {pt(10.1, 14.8), pt(13.9, 14.8), pt(12.9, 18.4),
                 pt(11.1, 18.4)}, kGold);
}

void drawPilotedCountersink(QPainter &p)
{
    drawShank(p, 2.5, 7.5, 2.0);
    drawPoly(p, {pt(8.0, 7.5), pt(16.0, 7.5), pt(12.7, 15.2),
                 pt(11.3, 15.2)}, kSteel);
    drawLine(p, 9.8, 8.3, 11.5, 11.5, kBlue, 0.9);
    drawLine(p, 12.0, 8.3, 12.0, 11.5, kBlue, 0.9);
    drawLine(p, 14.2, 8.3, 12.5, 11.5, kBlue, 0.9);
    drawPoly(p, {pt(9.9, 12.0), pt(14.1, 12.0), pt(12.7, 15.2),
                 pt(11.3, 15.2)}, kGold);
    drawRect(p, 10.9, 15.2, 2.2, 5.4, kSteel, 0.5);
    drawLine(p, 12.0, 16.0, 12.0, 20.0, kBlue, 0.8);
    drawPoly(p, {pt(10.9, 20.0), pt(13.1, 20.0), pt(12.0, 22.0)}, kGold);
}

void drawBackCountersink(QPainter &p)
{
    drawShank(p, 2.5, 10.0, 1.7);
    drawRect(p, 11.0, 10.0, 2.0, 2.3, kSteel, 0.4);
    drawPoly(p, {pt(11.0, 12.0), pt(13.0, 12.0), pt(17.0, 20.0),
                 pt(7.0, 20.0)}, kSteel);
    drawLine(p, 11.1, 12.9, 9.1, 16.8, kBlue, 0.9);
    drawLine(p, 12.0, 12.9, 12.0, 17.1, kBlue, 0.9);
    drawLine(p, 12.9, 12.9, 14.9, 16.8, kBlue, 0.9);
    drawPoly(p, {pt(8.25, 17.4), pt(15.75, 17.4), pt(17.0, 20.0),
                 pt(7.0, 20.0)}, kGold);
}

void drawCatalogCountersink(QPainter &p)
{
    drawRect(p, 3.0, 18.4, 18.0, 3.5, kSteel, 0.7);
    drawPoly(p, {pt(7.8, 18.4), pt(16.2, 18.4), pt(13.5, 21.4),
                 pt(10.5, 21.4)}, kBlue);
    drawShank(p, 2.2, 7.2, 2.0);
    drawPoly(p, {pt(8.0, 7.2), pt(16.0, 7.2), pt(12.8, 16.5),
                 pt(11.2, 16.5)}, kSteel);
    drawLine(p, 9.8, 8.0, 11.5, 13.2, kBlue, 0.85);
    drawLine(p, 12.0, 8.0, 12.0, 13.4, kBlue, 0.85);
    drawLine(p, 14.2, 8.0, 12.5, 13.2, kBlue, 0.85);
    drawPoly(p, {pt(10.2, 13.8), pt(13.8, 13.8), pt(12.8, 16.5),
                 pt(11.2, 16.5)}, kGold);
}

void drawCatalogCounterbore(QPainter &p)
{
    drawShank(p, 2.5, 8.5, 2.0);
    drawRect(p, 6.5, 8.5, 11.0, 7.5, kSteel, 0.8);
    drawVerticalFlutes(p, 8.6, 15.4, 9.3, 14.6, 4, kBlue, 1.0);
    drawRect(p, 6.5, 15.2, 11.0, 1.8, kGold, 0.4);
    drawRect(p, 10.5, 17.0, 3.0, 4.0, kSteel, 0.5);
    drawRect(p, 10.5, 20.2, 3.0, 0.9, kGold, 0.25);
    drawLine(p, 12.0, 17.6, 12.0, 20.0, kBlue, 0.8);
}

// ---------------------------------------------------------------------------
// Taps
// ---------------------------------------------------------------------------

void drawCatalogTap(QPainter &p)
{
    drawRect(p, 10.0, 2.0, 4.0, 2.6, kBlue, 0.4);
    drawRect(p, 9.0, 4.6, 6.0, 14.4, kSteel, 0.6);
    drawThreadBands(p, 9.3, 14.7, 6.4, 17.6, 6, kBlue, 1.0);
    drawPoly(p, {pt(9.0, 18.8), pt(15.0, 18.8), pt(14.0, 21.5),
                 pt(10.0, 21.5)}, kGold);
}

void drawBlindTap(QPainter &p)
{
    drawRect(p, 10.2, 1.5, 3.6, 2.2, kBlue, 0.35);
    drawRect(p, 9.2, 3.7, 5.6, 10.2, kSteel, 0.5);
    drawThreadBands(p, 9.4, 14.6, 5.2, 12.6, 4, kBlue, 0.95);
    drawPoly(p, {pt(9.2, 13.7), pt(14.8, 13.7), pt(14.1, 16.2),
                 pt(9.9, 16.2)}, kGold);
    drawRect(p, 7.5, 17.8, 9.0, 4.0, kSteel, 0.8);
    QPainterPath hole;
    hole.moveTo(9.8, 18.0);
    hole.lineTo(9.8, 20.8);
    hole.lineTo(14.2, 20.8);
    hole.lineTo(14.2, 18.0);
    strokePath(p, hole, kBlue, 1.7);
}

void drawThroughTap(QPainter &p)
{
    drawRect(p, 10.2, 1.5, 3.6, 2.2, kBlue, 0.35);
    drawRect(p, 9.2, 3.7, 5.6, 8.2, kSteel, 0.5);
    drawThreadBands(p, 9.4, 14.6, 5.0, 10.6, 4, kBlue, 0.95);
    drawPoly(p, {pt(9.2, 11.7), pt(14.8, 11.7), pt(13.6, 15.8),
                 pt(10.4, 15.8)}, kGold);
    drawRect(p, 7.5, 17.8, 9.0, 4.0, kSteel, 0.8);
    drawRect(p, 10.8, 17.8, 2.4, 4.0, kBlue, 0.25);
}

void drawUniversalTap(QPainter &p)
{
    drawRect(p, 10.2, 1.5, 3.6, 2.2, kBlue, 0.35);
    drawRect(p, 9.2, 3.7, 5.6, 9.2, kSteel, 0.5);
    drawThreadBands(p, 9.4, 14.6, 5.1, 11.7, 4, kBlue, 0.95);
    drawPoly(p, {pt(9.2, 12.7), pt(14.8, 12.7), pt(14.1, 15.2),
                 pt(9.9, 15.2)}, kGold);
    drawRect(p, 7.5, 17.8, 9.0, 4.0, kSteel, 0.8);
    drawCircle(p, 12.0, 19.8, 1.6, kBlue, kOutline, 0.9);
    drawCircle(p, 12.0, 19.8, 0.75, kSteel, kOutline, 0.5);
}

// ---------------------------------------------------------------------------
// Turning holders and inserts
// ---------------------------------------------------------------------------

void drawExternalHolder(QPainter &p)
{
    drawPoly(p, {pt(3.0, 17.8), pt(20.8, 17.8), pt(20.8, 13.8),
                 pt(11.0, 13.8), pt(9.5, 10.8), pt(5.5, 8.8),
                 pt(3.0, 12.2)}, kSteel);
    drawRect(p, 3.5, 15.6, 16.6, 1.4, kBlue, 0.35);
    drawDiamond(p, 7.2, 8.0, 3.1, 3.1, kGold);
    drawInsertHole(p, 7.2, 8.0, 1.0);
}

void drawBoringBar(QPainter &p)
{
    drawRect(p, 2.5, 10.2, 13.4, 4.4, kSteel, 1.2);
    drawRect(p, 6.0, 10.5, 1.5, 3.8, kBlue, 0.25);
    drawRect(p, 15.2, 11.7, 4.2, 1.8, kSteel, 0.4);
    drawDiamond(p, 19.6, 14.5, 2.2, 2.2, kGold);
    drawInsertHole(p, 19.6, 14.5, 0.7);
}

void drawGroovingHolder(QPainter &p)
{
    drawRect(p, 2.8, 10.4, 13.6, 5.4, kSteel, 0.6);
    drawRect(p, 3.2, 13.6, 12.0, 1.2, kBlue, 0.25);
    drawRect(p, 15.6, 5.8, 3.5, 12.0, kBlue, 0.6);
    drawRect(p, 16.2, 17.0, 2.4, 4.8, kGold, 0.65);
    drawLine(p, 15.9, 16.5, 18.8, 16.5, kOutline, 1.0);
}

void drawPartingHolder(QPainter &p)
{
    drawRect(p, 2.5, 11.0, 15.0, 5.2, kSteel, 0.6);
    drawRect(p, 3.0, 14.1, 13.4, 1.2, kBlue, 0.25);
    drawRect(p, 16.0, 4.5, 3.2, 13.4, kBlue, 0.55);
    drawPoly(p, {pt(16.6, 17.0), pt(18.6, 17.0), pt(18.6, 20.8),
                 pt(17.6, 22.2), pt(16.6, 20.8)}, kGold);
    drawLine(p, 16.2, 7.0, 19.0, 7.0, kOutline, 0.9);
}

void drawThreadingHolder(QPainter &p)
{
    drawRect(p, 2.8, 10.8, 13.4, 5.4, kSteel, 0.6);
    drawRect(p, 3.2, 14.0, 11.8, 1.2, kBlue, 0.25);
    drawPoly(p, {pt(14.8, 11.0), pt(17.6, 12.4), pt(19.4, 14.8),
                 pt(16.2, 15.8)}, kSteel);
    drawPoly(p, {pt(18.4, 14.6), pt(21.2, 21.2), pt(15.4, 21.2)}, kGold);
    drawInsertHole(p, 18.3, 18.7, 1.15);
}

void drawProfilingHolder(QPainter &p)
{
    drawRect(p, 2.5, 12.2, 12.2, 4.8, kSteel, 0.6);
    drawRect(p, 3.0, 15.0, 10.8, 1.1, kBlue, 0.25);
    drawPoly(p, {pt(12.2, 12.6), pt(16.8, 7.8), pt(20.0, 9.4),
                 pt(17.0, 14.6), pt(13.6, 16.8)}, kBlue);
    drawCircle(p, 19.0, 9.7, 3.0, kGold);
    drawInsertHole(p, 19.0, 9.7, 1.15);
}

void drawCatalogHolder(QPainter &p)
{
    drawPoly(p, {pt(2.8, 18.3), pt(20.8, 18.3), pt(20.8, 14.4),
                 pt(11.2, 14.4), pt(9.4, 10.0), pt(5.2, 10.0),
                 pt(2.8, 13.6)}, kSteel);
    drawRect(p, 3.2, 16.1, 16.8, 1.3, kBlue, 0.3);
    drawDiamond(p, 7.4, 8.3, 3.3, 3.3, kGold);
    drawInsertHole(p, 7.4, 8.3, 1.05);
    drawPoly(p, {pt(18.5, 12.6), pt(21.0, 12.6), pt(20.2, 14.2),
                 pt(17.7, 14.2)}, kBlue);
}

void drawTurningInsert(QPainter &p)
{
    drawPoly(p, {pt(4.8, 10.0), pt(13.8, 5.0), pt(19.2, 14.0),
                 pt(10.2, 19.0)}, kGold);
    strokePath(p, makePoly({pt(7.0, 10.4), pt(13.4, 7.0), pt(17.0, 13.6),
                            pt(10.6, 17.0)}), kBlue, 0.95);
    drawInsertHole(p, 12.0, 12.0, 1.55);
}

void drawGroovingInsert(QPainter &p)
{
    drawRect(p, 8.8, 4.0, 6.4, 16.0, kGold, 1.6);
    QPainterPath groove;
    groove.moveTo(9.9, 8.0);
    groove.quadTo(12.0, 6.0, 14.1, 8.0);
    strokePath(p, groove, kBlue, 1.1);
    drawLine(p, 12.0, 9.0, 12.0, 18.4, kBlue, 1.0);
}

void drawPartingInsert(QPainter &p)
{
    drawPoly(p, {pt(8.4, 5.5), pt(15.6, 5.5), pt(15.6, 15.5),
                 pt(12.0, 20.5), pt(8.4, 15.5)}, kGold);
    drawLine(p, 9.8, 8.8, 14.2, 8.8, kBlue, 1.0);
    drawInsertHole(p, 12.0, 13.5, 1.25);
}

void drawThreadingInsert(QPainter &p)
{
    drawPoly(p, {pt(12.0, 4.2), pt(20.2, 18.4), pt(3.8, 18.4)}, kGold);
    QPainterPath groove;
    groove.moveTo(10.1, 11.8);
    groove.lineTo(12.0, 9.2);
    groove.lineTo(13.9, 11.8);
    strokePath(p, groove, kBlue, 1.0);
    drawInsertHole(p, 12.0, 14.3, 1.5);
}

void drawCatalogTurningInsert(QPainter &p)
{
    drawDiamond(p, 13.4, 13.4, 6.1, 6.1, kBlue);
    drawDiamond(p, 10.5, 10.5, 6.0, 6.0, kGold);
    drawInsertHole(p, 10.5, 10.5, 1.6);
}

void drawCatalogTurningHolder(QPainter &p)
{
    drawCatalogHolder(p);
    drawDiamond(p, 15, 7, 3.2, 3.2, kGold);
}

// ---------------------------------------------------------------------------
// Milling inserts, thread mill and drilling inserts
// ---------------------------------------------------------------------------

void drawCatalogThreadMill(QPainter &p)
{
    drawShank(p, 2.5, 6.5, 2.2);
    QPainterPath body;
    body.moveTo(9.0, 6.5);
    body.lineTo(15.0, 6.5);
    body.lineTo(15.8, 7.6);
    body.lineTo(14.8, 9.4);
    body.lineTo(15.8, 11.2);
    body.lineTo(14.8, 13.0);
    body.lineTo(15.8, 14.8);
    body.lineTo(14.8, 16.5);
    body.lineTo(9.2, 16.5);
    body.lineTo(8.2, 14.8);
    body.lineTo(9.2, 13.0);
    body.lineTo(8.2, 11.2);
    body.lineTo(9.2, 9.4);
    body.lineTo(8.2, 7.6);
    body.closeSubpath();
    drawPath(p, body, kSteel);
    drawLine(p, 9.4, 8.5, 14.6, 8.5, kBlue, 0.9);
    drawLine(p, 9.4, 11.1, 14.6, 11.1, kBlue, 0.9);
    drawLine(p, 9.4, 13.7, 14.6, 13.7, kBlue, 0.9);
    drawPoly(p, {pt(9.2, 16.5), pt(14.8, 16.5), pt(13.7, 20.8),
                 pt(10.3, 20.8)}, kGold);
    drawLine(p, 12.0, 16.8, 12.0, 20.4, kBlue, 0.8);
}

void drawCatalogMillingInsert(QPainter &p)
{
    drawRect(p, 4.8, 4.8, 14.4, 14.4, kGold, 2.2);
    QPainterPath inner;
    inner.addRoundedRect(QRectF(7.1, 7.1, 9.8, 9.8), 1.2, 1.2);
    strokePath(p, inner, kBlue, 1.0);
    drawInsertHole(p, 12.0, 12.0, 2.0);
    drawLine(p, 5.8, 5.8, 7.6, 7.6, kBlue, 0.8);
    drawLine(p, 18.2, 18.2, 16.4, 16.4, kBlue, 0.8);
}

void drawCatalogThreadInsert(QPainter &p)
{
    drawPoly(p, {pt(7.5, 5.5), pt(19.5, 8.5), pt(16.5, 20.5),
                 pt(4.5, 17.5)}, kGold);
    drawPoly(p, {pt(7.3, 6.8), pt(6.8, 8.9), pt(3.6, 7.5)}, kGold);
    drawPoly(p, {pt(6.5, 9.9), pt(6.0, 12.0), pt(2.8, 10.6)}, kGold);
    drawPoly(p, {pt(5.7, 13.0), pt(5.2, 15.1), pt(2.0, 13.7)}, kGold);
    drawLine(p, 17.2, 10.0, 14.4, 18.2, kBlue, 0.95);
    drawInsertHole(p, 12.0, 13.0, 1.65);
}

void drawCatalogDrillInsert(QPainter &p)
{
    drawRect(p, 6.0, 13.6, 12.0, 6.8, kBlue, 1.0);
    drawPoly(p, {pt(12.0, 3.8), pt(18.0, 10.0), pt(15.2, 18.5),
                 pt(12.0, 20.2), pt(8.8, 18.5), pt(6.0, 10.0)}, kGold);
    QPainterPath groove;
    groove.moveTo(10.3, 8.4);
    groove.lineTo(12.0, 6.5);
    groove.lineTo(13.7, 8.4);
    strokePath(p, groove, kBlue, 1.0);
    drawInsertHole(p, 12.0, 11.8, 1.7);
}

// ---------------------------------------------------------------------------
// Spindle tooling: holders, collets, arbors, adapters
// ---------------------------------------------------------------------------

void drawCatalogHolderTooling(QPainter &p)
{
    drawRect(p, 10.2, 2.5, 3.6, 3.8, kSteel, 0.5);
    drawRect(p, 7.8, 6.3, 8.4, 2.2, kBlue, 0.5);
    drawRect(p, 8.8, 8.5, 6.4, 9.5, kSteel, 0.8);
    drawLine(p, 9.0, 11.5, 15.0, 11.5, kBlue, 1.0);
    drawRect(p, 9.7, 18.0, 4.6, 2.5, kSteel, 0.7);
    drawEllipse(p, 12.0, 19.6, 1.35, 0.9, kBlue, kOutline, 0.9);
}

void drawColletChuck(QPainter &p)
{
    drawPoly(p, {pt(10.2, 2.5), pt(13.8, 2.5), pt(14.6, 6.0),
                 pt(9.4, 6.0)}, kSteel);
    drawRect(p, 7.4, 6.0, 9.2, 2.4, kBlue, 0.5);
    drawRect(p, 7.6, 8.4, 8.8, 10.6, kSteel, 1.0);
    drawLine(p, 8.4, 9.7, 15.6, 9.7, kBlue, 1.0);
    drawVerticalFlutes(p, 9.6, 14.4, 11.0, 17.6, 4, kBlue, 1.2);
    drawEllipse(p, 12.0, 18.7, 1.7, 0.9, kBlue, kOutline, 0.9);
}

void drawPowerChuck(QPainter &p)
{
    drawPoly(p, {pt(10.4, 2.5), pt(13.6, 2.5), pt(14.4, 5.5),
                 pt(9.6, 5.5)}, kSteel);
    drawRect(p, 6.0, 5.5, 12.0, 2.5, kBlue, 0.6);
    drawRect(p, 5.6, 8.0, 12.8, 8.8, kSteel, 1.0);
    drawLine(p, 6.4, 10.8, 17.6, 10.8, kBlue, 1.2);
    drawEllipse(p, 12.0, 15.4, 2.4, 1.5, kBlue, kOutline, 0.9);
    drawRect(p, 6.3, 16.6, 3.0, 4.4, kSteel, 0.5);
    drawRect(p, 10.5, 16.6, 3.0, 4.4, kSteel, 0.5);
    drawRect(p, 14.7, 16.6, 3.0, 4.4, kSteel, 0.5);
    drawRect(p, 6.5, 19.8, 2.6, 0.8, kBlue, 0.2);
    drawRect(p, 10.7, 19.8, 2.6, 0.8, kBlue, 0.2);
    drawRect(p, 14.9, 19.8, 2.6, 0.8, kBlue, 0.2);
}

void drawHydraulicChuck(QPainter &p)
{
    drawPoly(p, {pt(10.4, 2.3), pt(13.6, 2.3), pt(14.3, 5.3),
                 pt(9.7, 5.3)}, kSteel);
    drawRect(p, 8.2, 5.3, 7.6, 2.1, kBlue, 0.5);
    drawRect(p, 9.0, 7.4, 6.0, 9.6, kSteel, 0.8);
    drawRect(p, 9.0, 10.0, 6.0, 1.3, kBlue, 0.2);
    drawRect(p, 9.0, 13.4, 6.0, 1.3, kBlue, 0.2);
    drawPoly(p, {pt(9.0, 17.0), pt(15.0, 17.0), pt(14.4, 20.2),
                 pt(9.6, 20.2)}, kSteel);
    drawEllipse(p, 12.0, 19.8, 1.2, 0.75, kBlue, kOutline, 0.85);
}

void drawShrinkFitHolder(QPainter &p)
{
    drawPoly(p, {pt(10.4, 2.2), pt(13.6, 2.2), pt(14.3, 5.2),
                 pt(9.7, 5.2)}, kSteel);
    drawRect(p, 8.2, 5.2, 7.6, 2.2, kBlue, 0.5);
    drawPoly(p, {pt(9.2, 7.4), pt(14.8, 7.4), pt(14.1, 18.0),
                 pt(9.9, 18.0)}, kSteel);
    drawPoly(p, {pt(9.9, 18.0), pt(14.1, 18.0), pt(13.2, 21.0),
                 pt(10.8, 21.0)}, kSteel);
    drawEllipse(p, 12.0, 20.5, 1.2, 0.75, kBlue, kOutline, 0.85);
    QPainterPath waveL;
    waveL.moveTo(6.2, 13.2);
    waveL.cubicTo(4.8, 14.8, 7.1, 16.8, 5.7, 19.0);
    strokePath(p, waveL, kGold, 1.2);
    QPainterPath waveR;
    waveR.moveTo(17.8, 13.2);
    waveR.cubicTo(19.2, 14.8, 16.9, 16.8, 18.3, 19.0);
    strokePath(p, waveR, kGold, 1.2);
}

void drawWeldonHolder(QPainter &p)
{
    drawPoly(p, {pt(10.4, 2.3), pt(13.6, 2.3), pt(14.3, 5.6),
                 pt(9.7, 5.6)}, kSteel);
    drawRect(p, 8.2, 5.6, 7.6, 2.2, kBlue, 0.5);
    drawRect(p, 8.6, 7.8, 6.8, 9.8, kSteel, 0.8);
    drawRect(p, 14.0, 10.2, 1.5, 5.2, kBlue, 0.2);
    drawCircle(p, 14.2, 12.5, 1.15, kSteel, kOutline, 1.0);
    drawLine(p, 13.5, 12.5, 14.9, 12.5, kBlue, 0.8);
    drawEllipse(p, 12.0, 17.8, 1.5, 0.8, kBlue, kOutline, 0.85);
}

void drawCatalogCollet(QPainter &p)
{
    drawCircle(p, 12.0, 12.0, 8.4, kSteel);
    for (int i = 0; i < 8; ++i) {
        const qreal a = (qreal(i) + 0.5) * 2.0 * kPi / 8.0;
        drawLine(p, 12.0 + 3.5 * std::cos(a), 12.0 + 3.5 * std::sin(a),
                 12.0 + 8.2 * std::cos(a), 12.0 + 8.2 * std::sin(a),
                 kBlue, 1.25);
    }
    drawCircle(p, 12.0, 12.0, 3.1, kBlue);
    drawCircle(p, 12.0, 12.0, 1.45, kSteel, kOutline, 0.9);
}

void drawErCollet(QPainter &p)
{
    drawPoly(p, {pt(7.8, 4.5), pt(16.2, 4.5), pt(15.2, 20.0),
                 pt(8.8, 20.0)}, kSteel);
    drawEllipse(p, 12.0, 4.5, 4.1, 1.2, kBlue);
    drawLine(p, 10.0, 5.8, 10.5, 15.6, kBlue, 1.3);
    drawLine(p, 14.0, 5.8, 13.5, 15.6, kBlue, 1.3);
    drawLine(p, 9.4, 9.8, 9.8, 19.0, kBlue, 1.1);
    drawLine(p, 14.6, 9.8, 14.2, 19.0, kBlue, 1.1);
    drawEllipse(p, 12.0, 19.6, 1.6, 0.75, kBlue, kOutline, 0.85);
}

void drawSealedErCollet(QPainter &p)
{
    drawPoly(p, {pt(7.8, 4.5), pt(16.2, 4.5), pt(15.2, 20.0),
                 pt(8.8, 20.0)}, kSteel);
    drawEllipse(p, 12.0, 4.5, 4.0, 1.1, kBlue);
    drawRect(p, 8.1, 5.9, 7.8, 1.8, kBlue, 0.35);
    drawRect(p, 9.0, 16.3, 6.0, 1.8, kBlue, 0.35);
    drawLine(p, 10.2, 8.1, 10.5, 15.8, kBlue, 1.15);
    drawLine(p, 13.8, 8.1, 13.5, 15.8, kBlue, 1.15);
    drawLine(p, 9.4, 10.1, 9.7, 18.5, kBlue, 1.0);
    drawLine(p, 14.6, 10.1, 14.3, 18.5, kBlue, 1.0);
}

void drawTapCollet(QPainter &p)
{
    drawPoly(p, {pt(8.0, 4.2), pt(16.0, 4.2), pt(15.2, 20.0),
                 pt(8.8, 20.0)}, kSteel);
    drawRect(p, 8.3, 4.4, 7.4, 1.9, kBlue, 0.4);
    drawLine(p, 10.2, 6.8, 10.5, 15.0, kBlue, 1.2);
    drawLine(p, 13.8, 6.8, 13.5, 15.0, kBlue, 1.2);
    drawLine(p, 9.5, 16.5, 9.7, 19.2, kBlue, 1.0);
    drawLine(p, 14.5, 16.5, 14.3, 19.2, kBlue, 1.0);
    drawRect(p, 10.2, 15.8, 3.6, 4.1, kBlue, 0.35);
    drawRect(p, 11.0, 16.6, 2.0, 2.5, kSteel, 0.2);
}

void drawCatalogArbor(QPainter &p)
{
    drawPoly(p, {pt(10.4, 2.5), pt(13.6, 2.5), pt(14.4, 5.8),
                 pt(9.6, 5.8)}, kSteel);
    drawRect(p, 7.2, 5.8, 9.6, 2.4, kBlue, 0.6);
    drawRect(p, 9.6, 8.2, 4.8, 10.4, kSteel, 0.6);
    drawRect(p, 9.2, 12.2, 1.2, 3.0, kBlue, 0.2);
    drawRect(p, 9.9, 18.2, 4.2, 2.5, kSteel, 0.5);
    drawEllipse(p, 12.0, 20.0, 1.2, 0.7, kBlue, kOutline, 0.85);
}

void drawShellMillArbor(QPainter &p)
{
    drawPoly(p, {pt(10.4, 2.5), pt(13.6, 2.5), pt(14.4, 5.6),
                 pt(9.6, 5.6)}, kSteel);
    drawRect(p, 6.8, 5.6, 10.4, 2.4, kBlue, 0.6);
    drawRect(p, 10.4, 8.0, 3.2, 13.0, kSteel, 0.55);
    drawRect(p, 8.2, 12.4, 2.2, 4.2, kGold, 0.4);
    drawLine(p, 10.6, 10.6, 13.4, 10.6, kBlue, 0.9);
    drawEllipse(p, 12.0, 20.6, 1.1, 0.65, kBlue, kOutline, 0.8);
}

void drawFaceMillArbor(QPainter &p)
{
    drawPoly(p, {pt(10.4, 2.5), pt(13.6, 2.5), pt(14.4, 5.2),
                 pt(9.6, 5.2)}, kSteel);
    drawRect(p, 5.2, 5.2, 13.6, 4.4, kSteel, 1.0);
    drawRect(p, 6.2, 7.0, 11.6, 1.2, kBlue, 0.2);
    drawCircle(p, 7.4, 7.6, 0.85, kBlue);
    drawCircle(p, 16.6, 7.6, 0.85, kBlue);
    drawRect(p, 10.4, 9.6, 3.2, 5.4, kSteel, 0.55);
    drawEllipse(p, 12.0, 14.6, 1.15, 0.7, kBlue, kOutline, 0.85);
}

void drawSlittingSawArbor(QPainter &p)
{
    drawRect(p, 2.5, 11.2, 19.0, 1.6, kSteel, 0.5);
    drawRadialTeeth(p, 12.0, 12.0, 6.1, 8.2, 16, 0.13);
    drawCircle(p, 12.0, 12.0, 6.6, kSteel);
    drawRect(p, 7.2, 9.0, 1.6, 6.0, kBlue, 0.45);
    drawRect(p, 15.2, 9.0, 1.6, 6.0, kBlue, 0.45);
    drawCircle(p, 12.0, 12.0, 2.3, kBlue);
    drawCircle(p, 12.0, 12.0, 1.0, kSteel, kOutline, 0.85);
}

void drawDiscMillArbor(QPainter &p)
{
    drawPoly(p, {pt(10.4, 2.0), pt(13.6, 2.0), pt(14.4, 5.0),
                 pt(9.6, 5.0)}, kSteel);
    drawRect(p, 8.0, 5.0, 8.0, 2.0, kBlue, 0.5);
    drawRect(p, 10.7, 7.0, 2.6, 14.0, kSteel, 0.5);
    drawRect(p, 9.5, 7.2, 5.0, 1.8, kBlue, 0.4);
    drawRect(p, 4.9, 9.0, 14.2, 5.4, kSteel, 0.8);
    drawRect(p, 4.2, 9.7, 1.4, 4.0, kGold, 0.3);
    drawRect(p, 18.4, 9.7, 1.4, 4.0, kGold, 0.3);
    drawLine(p, 8.8, 9.8, 8.8, 13.6, kBlue, 0.9);
    drawLine(p, 12.0, 9.8, 12.0, 13.6, kBlue, 0.9);
    drawLine(p, 15.2, 9.8, 15.2, 13.6, kBlue, 0.9);
    drawRect(p, 10.2, 14.4, 3.6, 1.6, kBlue, 0.3);
    drawEllipse(p, 12.0, 20.4, 1.1, 0.65, kBlue, kOutline, 0.8);
}

void drawCatalogAdapter(QPainter &p)
{
    drawPoly(p, {pt(10.3, 2.5), pt(13.7, 2.5), pt(14.6, 6.2),
                 pt(9.4, 6.2)}, kSteel);
    drawRect(p, 7.2, 6.2, 9.6, 5.0, kBlue, 1.0);
    drawPoly(p, {pt(9.5, 11.2), pt(14.5, 11.2), pt(13.9, 20.5),
                 pt(10.1, 20.5)}, kSteel);
    drawRect(p, 9.5, 13.0, 5.0, 1.2, kBlue, 0.2);
    drawCircle(p, 12.0, 8.7, 1.1, kGold, kOutline, 0.8);
    drawEllipse(p, 12.0, 20.4, 1.2, 0.7, kBlue, kOutline, 0.85);
}

void drawExtensionAdapter(QPainter &p)
{
    drawRect(p, 8.0, 2.5, 8.0, 2.8, kSteel, 0.7);
    drawRect(p, 9.1, 5.3, 5.8, 13.7, kSteel, 0.6);
    drawRect(p, 9.1, 9.5, 5.8, 2.6, kBlue, 0.25);
    drawRect(p, 8.0, 19.0, 8.0, 2.5, kSteel, 0.7);
}

void drawReducingAdapter(QPainter &p)
{
    drawPoly(p, {pt(8.8, 2.5), pt(15.2, 2.5), pt(16.5, 6.2),
                 pt(7.5, 6.2)}, kSteel);
    drawRect(p, 7.5, 6.2, 9.0, 2.4, kBlue, 0.5);
    drawPoly(p, {pt(7.5, 8.6), pt(16.5, 8.6), pt(14.2, 12.8),
                 pt(9.8, 12.8)}, kSteel);
    drawRect(p, 9.8, 12.8, 4.4, 7.6, kSteel, 0.5);
    drawRect(p, 9.8, 15.0, 4.4, 1.2, kBlue, 0.1);
    drawEllipse(p, 12.0, 20.2, 1.15, 0.7, kBlue, kOutline, 0.85);
}

void drawMorseSleeve(QPainter &p)
{
    drawRect(p, 6.2, 3.8, 11.6, 2.3, kBlue, 0.5);
    drawRect(p, 10.5, 3.5, 3.0, 1.2, kSteel, 0.25);
    drawPoly(p, {pt(8.0, 6.1), pt(16.0, 6.1), pt(14.1, 20.2),
                 pt(9.9, 20.2)}, kSteel);
    drawEllipse(p, 12.0, 6.1, 4.0, 1.0, kBlue);
    drawPoly(p, {pt(10.7, 7.0), pt(13.3, 7.0), pt(12.9, 19.4),
                 pt(11.1, 19.4)}, kBlue);
}

void drawInterfaceAdapter(QPainter &p)
{
    drawPoly(p, {pt(9.0, 2.3), pt(15.0, 2.3), pt(16.2, 5.0),
                 pt(7.8, 5.0)}, kSteel);
    drawRect(p, 7.0, 5.0, 10.0, 2.0, kBlue, 0.5);
    drawRect(p, 8.0, 7.0, 8.0, 4.6, kSteel, 0.8);
    drawCircle(p, 12.0, 9.3, 1.2, kGold, kOutline, 0.9);
    drawRect(p, 8.4, 11.6, 7.2, 6.8, kBlue, 0.8);
    drawRect(p, 10.0, 13.2, 4.0, 3.6, kSteel, 0.5);
    drawRect(p, 10.4, 18.4, 3.2, 2.3, kSteel, 0.4);
}

void drawReductionSleeve(QPainter &p)
{
    drawRect(p, 5.5, 3.8, 13.0, 2.8, kBlue, 0.7);
    drawRect(p, 7.5, 6.6, 9.0, 14.0, kSteel, 0.8);
    drawRect(p, 9.4, 6.8, 5.2, 4.0, kBlue, 0.35);
    drawRect(p, 10.7, 10.8, 2.6, 9.6, kBlue, 0.3);
}

// ---------------------------------------------------------------------------
// Tree nodes and groups
// ---------------------------------------------------------------------------

void drawParts(QPainter &p)
{
    QPainterPath gear;
    const qreal cx = 12.0;
    const qreal cy = 12.0;
    const qreal rOut = 8.2;
    const qreal rRoot = 5.9;
    const qreal step = 2.0 * kPi / 8.0;
    for (int i = 0; i < 8; ++i) {
        const qreal a = step * qreal(i);
        const QPointF p1(cx + rRoot * std::cos(a - step * 0.30),
                         cy + rRoot * std::sin(a - step * 0.30));
        const QPointF p2(cx + rOut * std::cos(a - step * 0.18),
                         cy + rOut * std::sin(a - step * 0.18));
        const QPointF p3(cx + rOut * std::cos(a + step * 0.18),
                         cy + rOut * std::sin(a + step * 0.18));
        const QPointF p4(cx + rRoot * std::cos(a + step * 0.30),
                         cy + rRoot * std::sin(a + step * 0.30));
        if (i == 0) {
            gear.moveTo(p1);
        } else {
            gear.lineTo(p1);
        }
        gear.lineTo(p2);
        gear.lineTo(p3);
        gear.lineTo(p4);
    }
    gear.closeSubpath();
    drawPath(p, gear, kSteel);
    drawCircle(p, 12.0, 12.0, 3.6, kBlue);
    drawCircle(p, 12.0, 12.0, 1.65, kSteel, kOutline, 1.0);
}

void drawDrawings(QPainter &p)
{
    drawPoly(p, {pt(4.5, 3.2), pt(15.8, 3.2), pt(19.5, 6.9),
                 pt(19.5, 20.8), pt(4.5, 20.8)}, kSteel);
    drawPoly(p, {pt(15.8, 3.2), pt(15.8, 6.9), pt(19.5, 6.9)}, kBlue);
    drawCircle(p, 10.3, 11.0, 3.1, kSteel, kBlue, 0.95);
    drawLine(p, 10.3, 7.2, 10.3, 14.8, kBlue, 0.8);
    drawLine(p, 6.5, 11.0, 14.1, 11.0, kBlue, 0.8);
    drawRect(p, 7.0, 16.0, 7.0, 2.0, kSteel, 0.25, kBlue, 0.85);
    drawLine(p, 6.5, 18.8, 17.5, 18.8, kGold, 1.3);
    drawLine(p, 6.5, 18.1, 6.5, 19.5, kGold, 1.0);
    drawLine(p, 17.5, 18.1, 17.5, 19.5, kGold, 1.0);
    drawPoly(p, {pt(16.0, 17.9), pt(18.0, 18.8), pt(16.0, 19.7)}, kGold);
}

void drawProcesses(QPainter &p)
{
    drawRect(p, 4.5, 3.5, 15.0, 17.0, kSteel, 1.0);
    drawRect(p, 5.2, 4.2, 13.6, 2.2, kBlue, 0.5);
    drawLine(p, 12.0, 7.4, 12.0, 17.2, kBlue, 1.2);
    drawCircle(p, 12.0, 8.1, 1.7, kBlue);
    drawCircle(p, 12.0, 12.3, 1.7, kSteel, kBlue, 1.1);
    drawCircle(p, 12.0, 16.5, 1.7, kGold);
    drawPoly(p, {pt(10.5, 15.0), pt(12.0, 13.9), pt(13.5, 15.0)}, kGold);
    drawLine(p, 7.0, 9.7, 10.0, 9.7, kBlue, 0.75);
    drawLine(p, 7.0, 14.0, 10.0, 14.0, kBlue, 0.75);
}

void drawProcessVersions(QPainter &p)
{
    drawRect(p, 7.6, 2.5, 12.4, 14.8, kBlue, 1.0);
    drawRect(p, 5.8, 4.3, 12.4, 14.8, kSteel, 1.0);
    drawRect(p, 4.0, 6.2, 12.4, 15.0, kSteel, 1.0);
    drawLine(p, 8.0, 9.0, 8.0, 18.8, kBlue, 1.1);
    drawCircle(p, 8.0, 10.0, 1.15, kBlue);
    drawCircle(p, 8.0, 14.0, 1.15, kSteel, kBlue, 0.95);
    drawCircle(p, 8.0, 18.0, 1.15, kBlue);
    drawLine(p, 8.0, 14.0, 11.4, 11.0, kBlue, 0.95);
    drawLine(p, 8.0, 14.0, 11.4, 16.0, kBlue, 0.95);
    drawCircle(p, 11.4, 11.0, 0.9, kGold);
    drawCircle(p, 11.4, 16.0, 0.9, kGold);
    drawCircle(p, 16.6, 17.7, 2.2, kGold);
    drawLine(p, 16.6, 17.7, 16.6, 16.3, kOutline, 0.85);
    drawLine(p, 16.6, 17.7, 17.8, 18.3, kOutline, 0.85);
}

void drawCompatibility(QPainter &p)
{
    drawLine(p, 6.2, 4.5, 18.4, 4.5, kBlue, 1.5);
    drawPoly(p, {pt(4.0, 4.5), pt(7.0, 3.2), pt(7.0, 5.8)}, kBlue);
    drawPoly(p, {pt(20.6, 4.5), pt(17.6, 3.2), pt(17.6, 5.8)}, kBlue);

    drawRect(p, 5.9, 6.0, 3.2, 4.2, kSteel, 0.55);
    drawRect(p, 5.3, 10.2, 4.4, 7.4, kSteel, 0.5);
    drawRect(p, 5.3, 17.6, 4.4, 2.2, kGold, 0.4);
    drawLine(p, 6.5, 10.9, 6.7, 17.1, kBlue, 0.95);
    drawLine(p, 8.5, 10.9, 8.3, 17.1, kBlue, 0.95);

    drawDiamond(p, 17.0, 13.5, 4.4, 5.2, kGold);
    drawInsertHole(p, 17.0, 13.5, 1.45);
}

void drawInterfaces(QPainter &p)
{
    drawRect(p, 9.5, 1.8, 5.0, 3.7, kSteel, 0.6);
    drawRect(p, 7.4, 5.5, 9.2, 2.3, kBlue, 0.55);
    drawPoly(p, {pt(8.2, 7.8), pt(15.8, 7.8), pt(13.6, 12.2),
                 pt(10.4, 12.2)}, kSteel);
    drawRect(p, 8.9, 12.9, 6.2, 1.1, kGold, 0.25);

    drawRect(p, 5.5, 14.8, 13.0, 6.8, kSteel, 1.0);
    drawPoly(p, {pt(9.2, 15.0), pt(14.8, 15.0), pt(13.4, 18.5),
                 pt(10.6, 18.5)}, kBlue, kOutline, 1.0);
    drawLine(p, 6.5, 20.2, 17.5, 20.2, kBlue, 0.9);
}

void drawObjectLinks(QPainter &p)
{
    drawRect(p, 2.8, 7.5, 5.2, 9.5, kBlue, 1.0);
    drawRect(p, 16.0, 7.5, 5.2, 9.5, kSteel, 1.0);
    drawCircle(p, 5.4, 12.2, 1.7, kSteel, kOutline, 0.9);
    drawCircle(p, 18.6, 12.2, 1.7, kBlue, kOutline, 0.9);
    drawLine(p, 8.0, 12.2, 16.0, 12.2, kBlue, 1.3);
    drawRing(p, 10.9, 12.2, 2.2, 1.45, 1.0, kGold, kOutline, 0.9);
    drawRing(p, 13.1, 12.2, 2.2, 1.45, 1.0, kGold, kOutline, 0.9);
}

void drawToolsRoot(QPainter &p)
{
    p.save();
    p.translate(12.0, 12.0);
    p.rotate(-38.0);
    p.translate(-12.0, -12.0);
    drawEndMill(p);
    p.restore();
    p.save();
    p.translate(12.0, 12.0);
    p.rotate(38.0);
    p.translate(-12.0, -12.0);
    drawTwistDrill(p);
    p.restore();
}

void drawTurningGroup(QPainter &p)
{
    drawPoly(p, {pt(2.8, 18.5), pt(21.0, 18.5), pt(21.0, 14.0),
                 pt(11.0, 14.0), pt(9.2, 9.4), pt(4.6, 9.4),
                 pt(2.8, 13.2)}, kSteel);
    drawRect(p, 3.2, 16.3, 17.2, 1.3, kBlue, 0.3);
    drawDiamond(p, 6.9, 7.5, 3.5, 3.5, kGold);
    drawInsertHole(p, 6.9, 7.5, 1.1);
    QPainterPath chip;
    chip.moveTo(14.6, 8.2);
    chip.cubicTo(17.2, 7.0, 18.2, 9.0, 16.6, 10.2);
    strokePath(p, chip, kGold, 1.25);
}

void drawToolingRoot(QPainter &p)
{
    drawPoly(p, {pt(10.3, 2.2), pt(13.7, 2.2), pt(14.5, 5.0),
                 pt(9.5, 5.0)}, kSteel);
    drawRect(p, 7.4, 5.0, 9.2, 2.1, kBlue, 0.5);
    drawRect(p, 8.2, 7.1, 7.6, 7.2, kSteel, 0.8);
    drawRect(p, 7.6, 14.3, 8.8, 2.7, kBlue, 0.6);
    drawVerticalFlutes(p, 9.2, 14.8, 15.0, 16.3, 3, kSteel, 1.0);
    drawRect(p, 10.7, 17.0, 2.6, 2.6, kSteel, 0.4);
    drawRect(p, 10.7, 19.5, 2.6, 2.2, kGold, 0.4);
}

void drawInterfacesGroup(QPainter &p)
{
    drawRect(p, 2.8, 8.2, 5.7, 7.6, kBlue, 0.8);
    drawPoly(p, {pt(8.5, 9.7), pt(12.6, 11.2), pt(12.6, 12.9),
                 pt(8.5, 14.3)}, kSteel);
    drawRect(p, 15.5, 8.2, 5.7, 7.6, kSteel, 0.8);
    drawPoly(p, {pt(15.5, 9.7), pt(12.3, 11.1), pt(12.3, 13.0),
                 pt(15.5, 14.3)}, kBlue, kOutline, 1.0);
    drawRect(p, 12.95, 10.4, 0.8, 3.1, kGold, 0.2);
    drawRing(p, 12.0, 18.8, 3.0, 1.9, 1.05, kGold, kOutline, 0.9);
    drawLine(p, 4.8, 10.2, 7.8, 10.2, kSteel, 0.8);
    drawLine(p, 16.3, 13.8, 19.2, 13.8, kGold, 0.8);
}

void drawInstrumentalGroup(QPainter &p)
{
    drawPoly(p, {pt(10.3, 2.2), pt(13.7, 2.2), pt(14.5, 5.5),
                 pt(9.5, 5.5)}, kSteel);
    drawRect(p, 7.4, 5.5, 9.2, 2.4, kBlue, 0.5);
    drawRect(p, 8.2, 7.9, 7.6, 8.6, kSteel, 0.8);
    drawRect(p, 7.8, 16.5, 8.4, 3.0, kBlue, 0.7);
    drawVerticalFlutes(p, 9.5, 14.5, 17.1, 18.9, 3, kSteel, 1.0);
    drawEllipse(p, 12.0, 19.4, 1.45, 0.75, kSteel, kOutline, 0.85);
}

void drawMachineGroup(QPainter &p)
{
    drawRect(p, 2.5, 19.0, 19.0, 2.5, kSteel, 0.5);
    drawRect(p, 4.0, 6.5, 4.8, 12.5, kBlue, 0.7);
    drawRect(p, 7.2, 5.8, 12.8, 4.0, kSteel, 0.8);
    drawRect(p, 8.5, 7.0, 6.0, 1.2, kBlue, 0.2);
    drawRect(p, 14.8, 9.8, 3.0, 4.5, kSteel, 0.5);
    drawPoly(p, {pt(15.1, 14.3), pt(17.5, 14.3), pt(16.3, 16.8)}, kGold);
    drawRect(p, 9.5, 16.5, 10.8, 1.8, kSteel, 0.4);
    drawLine(p, 5.2, 9.0, 7.6, 9.0, kSteel, 0.7);
}

void drawGenericTool(QPainter &p)
{
    drawEndMill(p);
}

void paintIcon(QPainter &p, int id)
{
    switch (id) {
    case 1: drawCatalogMilling(p); break;
    case 2: drawCatalogSpecialMilling(p); break;
    case 3: drawParts(p); break;
    case 4: drawDrawings(p); break;
    case 5: drawProcesses(p); break;
    case 6: drawProcessVersions(p); break;
    case 7: drawCatalogDrilling(p); break;
    case 8: drawCatalogReamer(p); break;
    case 9: drawCatalogCountersink(p); break;
    case 10: drawCatalogCounterbore(p); break;
    case 11: drawCatalogTap(p); break;
    case 12: drawCatalogTurningHolder(p); break;
    case 13: drawCatalogTurningInsert(p); break;
    case 14: drawCatalogThreadMill(p); break;
    case 15: drawCatalogMillingInsert(p); break;
    case 16: drawCatalogThreadInsert(p); break;
    case 17: drawCatalogDrillInsert(p); break;
    case 18: drawCompatibility(p); break;
    case 19: drawInterfaces(p); break;
    case 20: drawObjectLinks(p); break;
    case 21: drawCatalogHolderTooling(p); break;
    case 22: drawCatalogCollet(p); break;
    case 23: drawCatalogArbor(p); break;
    case 24: drawCatalogAdapter(p); break;

    case 1001: drawEndMill(p); break;
    case 1002: drawBallEndMill(p); break;
    case 1003: drawCornerRadiusMill(p); break;
    case 1004: drawFaceMill(p); break;
    case 1005: drawChamferMill(p); break;
    case 2001: drawDiscMill(p); break;
    case 2002: drawBarrelMill(p); break;
    case 2003: drawMushroomMill(p); break;
    case 2004: drawTSlotMill(p); break;
    case 2005: drawWoodruffMill(p); break;
    case 2006: drawLollipopMill(p); break;
    case 3001: drawTwistDrill(p); break;
    case 3002: drawSpotDrill(p); break;
    case 3003: drawCenterDrill(p); break;
    case 3004: drawStepDrill(p); break;
    case 3005: drawGunDrill(p); break;
    case 4001: drawMachineReamer(p); break;
    case 4002: drawHandReamer(p); break;
    case 5001: drawConicalCountersink(p); break;
    case 5002: drawPilotedCountersink(p); break;
    case 5003: drawBackCountersink(p); break;
    case 7001: drawBlindTap(p); break;
    case 7002: drawThroughTap(p); break;
    case 7003: drawUniversalTap(p); break;
    case 8001: drawExternalHolder(p); break;
    case 8002: drawBoringBar(p); break;
    case 8003: drawGroovingHolder(p); break;
    case 8004: drawPartingHolder(p); break;
    case 8005: drawThreadingHolder(p); break;
    case 8006: drawProfilingHolder(p); break;
    case 9001: drawTurningInsert(p); break;
    case 9002: drawGroovingInsert(p); break;
    case 9003: drawPartingInsert(p); break;
    case 9004: drawThreadingInsert(p); break;

    case 21001: drawColletChuck(p); break;
    case 21002: drawPowerChuck(p); break;
    case 21003: drawHydraulicChuck(p); break;
    case 21004: drawShrinkFitHolder(p); break;
    case 21005: drawWeldonHolder(p); break;
    case 22001: drawErCollet(p); break;
    case 22002: drawSealedErCollet(p); break;
    case 22003: drawTapCollet(p); break;
    case 23001: drawShellMillArbor(p); break;
    case 23002: drawFaceMillArbor(p); break;
    case 23003: drawSlittingSawArbor(p); break;
    case 23004: drawDiscMillArbor(p); break;
    case 24001: drawExtensionAdapter(p); break;
    case 24002: drawReducingAdapter(p); break;
    case 24003: drawMorseSleeve(p); break;
    case 24004: drawInterfaceAdapter(p); break;
    case 24005: drawReductionSleeve(p); break;

    case 10000: drawToolsRoot(p); break;
    case -12000: drawTurningGroup(p); break;
    case -13000: drawToolingRoot(p); break;
    case -13001: drawInterfacesGroup(p); break;
    case -13002: drawInstrumentalGroup(p); break;
    case -13003: drawMachineGroup(p); break;
    case -13004:
        drawLine(p,14,14,21,21,kOutline,3.2);
        drawCircle(p,10,10,7,kSteel,kOutline,1.8);
        drawLine(p,6,10,14,10,kBlue,2.1);
        drawCircle(p,7,10,1.8,kGold);
        drawCircle(p,13,10,1.8,kBlue);
        break;
    default:
        if (id > 0) {
            drawGenericTool(p);
        }
        break;
    }
}

QPixmap renderIcon(int id, int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, false);
    const qreal scale = qreal(size) / 24.0;
    painter.scale(scale, scale);
    paintIcon(painter, id);
    painter.end();
    return pixmap;
}

} // namespace

QIcon toolIcon(int id)
{
    if (id <= -14000) {
        return QIcon();
    }
    if (id < 0 && id != -12000 && id != -13000 && id != -13001
        && id != -13002 && id != -13003 && id != -13004) {
        return QIcon();
    }

    QIcon icon;
    const int sizes[] = {20, 40, 60};
    for (int size : sizes) {
        icon.addPixmap(renderIcon(id, size));
    }
    return icon;
}
