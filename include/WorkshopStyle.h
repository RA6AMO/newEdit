#pragma once

#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QCoreApplication>
#include <QFont>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QPixmap>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QtMath>

#include <initializer_list>

namespace WorkshopStyle
{

enum class Icon
{
    App,
    Add,
    Filter,
    Search,
    OpenWindow,
    TreeFolder,
    TreeTool,
    TreeLink,
    TreeDrawing,
    TreeDocument,
    TreePart,
    Warehouse
};

namespace detail
{

inline void drawIcon(QPainter &p, Icon icon, const QColor &color, const QColor &accent)
{
    const qreal strokeWidth = 1.55;
    const auto linePen = [strokeWidth](const QColor &c) {
        return QPen(c, strokeWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    };
    const auto filledBrush = [](const QColor &c, int alpha) {
        QColor value = c;
        value.setAlpha(alpha);
        return QBrush(value);
    };

    p.setBrush(Qt::NoBrush);

    switch (icon)
    {
    case Icon::App:
    {
        p.setPen(Qt::NoPen);
        p.setBrush(accent);
        p.drawRoundedRect(QRectF(2.0, 2.0, 20.0, 20.0), 4.0, 4.0);

        p.setPen(QPen(QColor(0xFF, 0xFF, 0xFF), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        QPainterPath cube;
        cube.moveTo(12.0, 6.0);
        cube.lineTo(17.5, 9.0);
        cube.lineTo(17.5, 15.0);
        cube.lineTo(12.0, 18.0);
        cube.lineTo(6.5, 15.0);
        cube.lineTo(6.5, 9.0);
        cube.closeSubpath();
        cube.moveTo(6.5, 9.0);
        cube.lineTo(12.0, 12.0);
        cube.lineTo(17.5, 9.0);
        cube.moveTo(12.0, 12.0);
        cube.lineTo(12.0, 18.0);
        p.drawPath(cube);
        break;
    }
    case Icon::Add:
    {
        p.setPen(linePen(accent));
        p.setBrush(filledBrush(accent, 24));
        p.drawRoundedRect(QRectF(3.0, 3.0, 18.0, 18.0), 3.2, 3.2);
        p.setPen(linePen(accent));
        p.drawLine(QPointF(12.0, 7.5), QPointF(12.0, 16.5));
        p.drawLine(QPointF(7.5, 12.0), QPointF(16.5, 12.0));
        break;
    }
    case Icon::Filter:
    {
        QPainterPath funnel;
        funnel.moveTo(3.5, 5.0);
        funnel.lineTo(20.5, 5.0);
        funnel.lineTo(14.0, 12.5);
        funnel.lineTo(14.0, 18.0);
        funnel.lineTo(10.0, 20.0);
        funnel.lineTo(10.0, 12.5);
        funnel.closeSubpath();
        p.setPen(linePen(color));
        p.setBrush(filledBrush(accent, 28));
        p.drawPath(funnel);
        break;
    }
    case Icon::Search:
    {
        p.setPen(linePen(accent));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(10.5, 10.5), 5.6, 5.6);
        p.drawLine(QPointF(14.7, 14.7), QPointF(20.0, 20.0));
        break;
    }
    case Icon::OpenWindow:
    {
        p.setPen(linePen(color));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(3.5, 4.5, 17.0, 15.0), 2.0, 2.0);
        p.drawLine(QPointF(3.5, 8.5), QPointF(20.5, 8.5));
        p.setPen(linePen(accent));
        p.drawLine(QPointF(11.0, 16.5), QPointF(16.5, 11.0));
        p.drawLine(QPointF(12.5, 11.0), QPointF(16.5, 11.0));
        p.drawLine(QPointF(16.5, 11.0), QPointF(16.5, 15.0));
        break;
    }
    case Icon::TreeFolder:
    {
        QPainterPath folder;
        folder.moveTo(3.0, 6.5);
        folder.lineTo(9.0, 6.5);
        folder.lineTo(11.0, 8.8);
        folder.lineTo(21.0, 8.8);
        folder.lineTo(21.0, 19.0);
        folder.lineTo(3.0, 19.0);
        folder.closeSubpath();
        p.setPen(linePen(accent));
        p.setBrush(filledBrush(accent, 24));
        p.drawPath(folder);
        break;
    }
    case Icon::TreeTool:
    {
        constexpr qreal kTwoPi = 6.283185307179586;
        p.setPen(linePen(color));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(12.0, 12.0), 4.9, 4.9);
        for (int i = 0; i < 8; ++i)
        {
            const qreal angle = (kTwoPi * i) / 8.0;
            const qreal dx = qCos(angle);
            const qreal dy = qSin(angle);
            p.drawLine(QPointF(12.0 + dx * 5.0, 12.0 + dy * 5.0),
                       QPointF(12.0 + dx * 7.4, 12.0 + dy * 7.4));
        }
        p.setPen(linePen(accent));
        p.drawEllipse(QPointF(12.0, 12.0), 1.8, 1.8);
        break;
    }
    case Icon::TreeLink:
    {
        p.setPen(QPen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(3.0, 8.0, 9.5, 8.0), 4.0, 4.0);
        p.setPen(QPen(accent, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawRoundedRect(QRectF(11.5, 8.0, 9.5, 8.0), 4.0, 4.0);
        break;
    }
    case Icon::TreeDrawing:
    {
        QPainterPath sheet;
        sheet.moveTo(5.0, 3.0);
        sheet.lineTo(14.5, 3.0);
        sheet.lineTo(19.0, 7.5);
        sheet.lineTo(19.0, 21.0);
        sheet.lineTo(5.0, 21.0);
        sheet.closeSubpath();
        p.setPen(linePen(color));
        p.setBrush(Qt::NoBrush);
        p.drawPath(sheet);
        p.drawLine(QPointF(14.5, 3.0), QPointF(14.5, 7.5));
        p.drawLine(QPointF(14.5, 7.5), QPointF(19.0, 7.5));
        p.setPen(linePen(accent));
        p.drawLine(QPointF(8.0, 12.5), QPointF(16.0, 12.5));
        p.drawLine(QPointF(8.0, 15.5), QPointF(16.0, 15.5));
        p.drawLine(QPointF(8.0, 18.5), QPointF(13.5, 18.5));
        break;
    }
    case Icon::TreeDocument:
    {
        p.setPen(linePen(color));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(5.0, 3.0, 14.0, 18.0), 2.0, 2.0);
        p.setPen(linePen(accent));
        p.drawLine(QPointF(8.0, 8.0), QPointF(16.0, 8.0));
        p.drawLine(QPointF(8.0, 12.0), QPointF(16.0, 12.0));
        p.drawLine(QPointF(8.0, 16.0), QPointF(13.0, 16.0));
        break;
    }
    case Icon::TreePart:
    {
        p.setPen(linePen(color));
        p.setBrush(Qt::NoBrush);
        QPainterPath topFace;
        topFace.moveTo(12.0, 3.0);
        topFace.lineTo(20.0, 7.5);
        topFace.lineTo(12.0, 12.0);
        topFace.lineTo(4.0, 7.5);
        topFace.closeSubpath();
        p.setBrush(filledBrush(accent, 32));
        p.drawPath(topFace);

        QPainterPath body;
        body.moveTo(4.0, 7.5);
        body.lineTo(12.0, 12.0);
        body.lineTo(20.0, 7.5);
        body.lineTo(20.0, 16.5);
        body.lineTo(12.0, 21.0);
        body.lineTo(4.0, 16.5);
        body.closeSubpath();
        p.setBrush(Qt::NoBrush);
        p.drawPath(body);
        p.drawLine(QPointF(12.0, 12.0), QPointF(12.0, 21.0));
        break;
    }
    case Icon::Warehouse:
    {
        p.setPen(linePen(color));
        p.setBrush(Qt::NoBrush);
        QPainterPath roof;
        roof.moveTo(3.0, 9.5);
        roof.lineTo(12.0, 3.5);
        roof.lineTo(21.0, 9.5);
        p.drawPath(roof);
        p.drawLine(QPointF(5.0, 9.0), QPointF(5.0, 20.0));
        p.drawLine(QPointF(19.0, 9.0), QPointF(19.0, 20.0));
        p.drawLine(QPointF(5.0, 20.0), QPointF(19.0, 20.0));
        p.setPen(linePen(accent));
        p.setBrush(filledBrush(accent, 24));
        p.drawRect(QRectF(9.0, 12.5, 6.0, 7.5));
        break;
    }
    }
}

inline QPixmap renderIcon(Icon icon, int size, const QColor &color, const QColor &accent)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.scale(size / 24.0, size / 24.0);
    drawIcon(painter, icon, color, accent);
    return pixmap;
}

} // namespace detail

inline QIcon icon(Icon kind,
                  const QColor &color = QColor(0x2F, 0x43, 0x58),
                  const QColor &accent = QColor(0x0B, 0x6F, 0xBF))
{
    QIcon result;
    for (const int size : {16, 20, 24, 32, 48})
    {
        result.addPixmap(detail::renderIcon(kind, size, color, accent));
    }
    return result;
}

inline QString styleSheet()
{
    return QString::fromUtf8(R"QSS(
/* ===== Base ===== */
QWidget {
    font-family: "Segoe UI";
    font-size: 9pt;
    color: #1F2933;
}
QMainWindow, QDialog {
    background-color: #F3F5F8;
}
QMainWindow::separator {
    background-color: #D5DCE5;
    width: 1px;
    height: 1px;
}
QToolTip {
    background-color: #FFFFFF;
    color: #1F2933;
    border: 1px solid #C3CCD7;
    border-radius: 2px;
    padding: 4px 6px;
}
QLabel {
    background-color: transparent;
}
QGroupBox {
    background-color: #FFFFFF;
    border: 1px solid #D5DCE5;
    border-radius: 3px;
    margin-top: 10px;
    padding-top: 6px;
    font-weight: 600;
    color: #33475B;
}
QGroupBox::title {
    subcontrol-origin: margin;
    subcontrol-position: top left;
    left: 8px;
    padding: 0px 4px;
}

/* ===== Main window: toolbar, tree, table ===== */
#centralwidget {
    background-color: #F3F5F8;
}
#topToolbar {
    background-color: #FFFFFF;
    border: 1px solid #D2D9E2;
    border-radius: 3px;
}
#topToolbar QLabel {
    color: #4A5968;
    padding: 0px 1px;
}
#topToolbar QLabel#label_3 {
    color: #637282;
}
#topToolbar QLineEdit#lineEditID,
#topToolbar QLineEdit#lineEditSuit,
#topToolbar QLabel#label_for_info {
    font-weight: 600;
}
#topToolbar QLineEdit#lineEditID {
    color: #0A5A9C;
}
#topToolbar QLineEdit#lineEditSuit {
    background-color: #F7F9FB;
    color: #0A5A9C;
}
#topToolbar QLabel#label_for_info {
    color: #0B5FA5;
}
#treeWidget {
    background-color: #FFFFFF;
    border: 1px solid #D2D9E2;
    border-radius: 3px;
    padding: 3px;
    font-size: 9pt;
}
#tableView {
    background-color: #FFFFFF;
    alternate-background-color: #FAFBFD;
    border: 1px solid #D2D9E2;
    border-radius: 3px;
    gridline-color: #E3E8EE;
    selection-background-color: #D8E9FA;
    selection-color: #102A43;
}

/* ===== Buttons ===== */
QPushButton {
    background-color: #FFFFFF;
    border: 1px solid #C3CCD7;
    border-radius: 3px;
    padding: 3px 10px;
    min-height: 16px;
    color: #243446;
    font-weight: 500;
}
QPushButton:hover {
    background-color: #EEF5FC;
    border-color: #8FB8DF;
    color: #0B5FA5;
}
QPushButton:pressed {
    background-color: #DCEBFA;
    border-color: #6FA4D6;
    color: #0B5FA5;
}
QPushButton:focus {
    border-color: #2E7BC4;
}
QPushButton:disabled {
    background-color: #F1F4F7;
    border-color: #D8DEE6;
    color: #98A4B1;
}
QPushButton:checked {
    background-color: #DCEBFA;
    border-color: #6FA4D6;
    color: #0B5FA5;
}
QToolButton {
    background-color: transparent;
    border: 1px solid transparent;
    border-radius: 3px;
    padding: 3px;
    color: #243446;
}
QToolButton:hover {
    background-color: #EEF5FC;
    border-color: #B9D3EC;
}
QToolButton:pressed, QToolButton:checked {
    background-color: #DCEBFA;
    border-color: #6FA4D6;
}

#topToolbar QPushButton {
    padding: 4px 10px;
    min-height: 20px;
}
#topToolbar QLineEdit, #topToolbar QSpinBox {
    padding: 4px 6px;
    min-height: 20px;
}

QPushButton#addItem {
    background-color: #EAF4FD;
    border-color: #8FB9E0;
    color: #0A5A9C;
    font-weight: 600;
}
QPushButton#addItem:hover {
    background-color: #DCEBFA;
    border-color: #5E9AD3;
    color: #084C85;
}
QPushButton#addItem:pressed {
    background-color: #C8E0F6;
    border-color: #4A86BF;
    color: #084C85;
}

QPushButton#NextBTN,
QPushButton#acceptBtn,
QPushButton#login_btn,
QPushButton#pushButtonSendOrDonwload,
QDialogButtonBox QPushButton:default,
QMessageBox QPushButton:default {
    background-color: #0B6FBF;
    border-color: #0A62A8;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#NextBTN:hover,
QPushButton#acceptBtn:hover,
QPushButton#login_btn:hover,
QPushButton#pushButtonSendOrDonwload:hover,
QDialogButtonBox QPushButton:default:hover,
QMessageBox QPushButton:default:hover {
    background-color: #095FA6;
    border-color: #08528F;
    color: #FFFFFF;
}
QPushButton#NextBTN:pressed,
QPushButton#acceptBtn:pressed,
QPushButton#login_btn:pressed,
QPushButton#pushButtonSendOrDonwload:pressed,
QDialogButtonBox QPushButton:default:pressed,
QMessageBox QPushButton:default:pressed {
    background-color: #084F8C;
    border-color: #07457A;
    color: #FFFFFF;
}
QPushButton#NextBTN:disabled,
QPushButton#acceptBtn:disabled,
QPushButton#login_btn:disabled,
QPushButton#pushButtonSendOrDonwload:disabled,
QDialogButtonBox QPushButton:default:disabled,
QMessageBox QPushButton:default:disabled {
    background-color: #B9D3EA;
    border-color: #A8C6E1;
    color: #F3F8FC;
}

QDialogButtonBox QPushButton {
    min-width: 72px;
}

/* ===== Inputs ===== */
QLineEdit,
QSpinBox,
QDoubleSpinBox,
QComboBox,
QDateTimeEdit {
    background-color: #FFFFFF;
    border: 1px solid #C3CCD7;
    border-radius: 3px;
    padding: 2px 6px;
    min-height: 16px;
    color: #1F2933;
    selection-background-color: #CFE3F7;
    selection-color: #102A43;
}
QLineEdit:hover,
QSpinBox:hover,
QDoubleSpinBox:hover,
QComboBox:hover,
QDateTimeEdit:hover {
    border-color: #9FB6CF;
}
QLineEdit:focus,
QSpinBox:focus,
QDoubleSpinBox:focus,
QComboBox:focus,
QDateTimeEdit:focus {
    border-color: #0B6FBF;
}
QLineEdit:disabled,
QSpinBox:disabled,
QDoubleSpinBox:disabled,
QComboBox:disabled,
QDateTimeEdit:disabled {
    background-color: #F1F4F7;
    border-color: #D8DEE6;
    color: #98A4B1;
}
QLineEdit:read-only {
    background-color: #F7F9FB;
    color: #3E4F60;
}
QLineEdit:read-only:focus {
    border-color: #C3CCD7;
}
QComboBox QAbstractItemView {
    background-color: #FFFFFF;
    border: 1px solid #BFC8D3;
    selection-background-color: #DCEBFA;
    selection-color: #102A43;
    outline: 0;
}
QPlainTextEdit, QTextEdit {
    background-color: #FFFFFF;
    border: 1px solid #C3CCD7;
    border-radius: 3px;
    padding: 4px 6px;
    color: #1F2933;
    selection-background-color: #CFE3F7;
    selection-color: #102A43;
}
QPlainTextEdit:hover, QTextEdit:hover {
    border-color: #9FB6CF;
}
QPlainTextEdit:focus, QTextEdit:focus {
    border-color: #0B6FBF;
}
QCheckBox {
    spacing: 6px;
    color: #2B3B4C;
}
QCheckBox:hover {
    color: #0B5FA5;
}

/* ===== Item views ===== */
QAbstractItemView {
    background-color: #FFFFFF;
    alternate-background-color: #F8FAFC;
    border: 1px solid #D2D9E2;
    border-radius: 3px;
    outline: 0;
    selection-background-color: #D8E9FA;
    selection-color: #102A43;
}
QAbstractItemView::item:hover {
    background-color: #F0F6FC;
}
QAbstractItemView::item:selected {
    background-color: #D8E9FA;
    color: #102A43;
}
QTreeWidget::item {
    padding: 3px 4px;
    border-radius: 2px;
}
QTreeWidget::item:hover {
    background-color: #F0F6FC;
}
QTreeWidget::item:selected {
    background-color: #D8E9FA;
    color: #102A43;
}

/* ===== Headers ===== */
QHeaderView {
    background-color: #EEF2F6;
    border: none;
}
QHeaderView::section {
    background-color: #EEF2F6;
    color: #36495E;
    padding: 5px 8px;
    border: none;
    border-right: 1px solid #D5DCE5;
    border-bottom: 1px solid #CBD3DD;
    font-size: 8.5pt;
    font-weight: 600;
}
QHeaderView::section:vertical {
    background-color: #F3F6F9;
    color: #5A6878;
    padding: 2px 6px;
    font-size: 8.5pt;
    font-weight: 500;
    border-right: 1px solid #D5DCE5;
    border-bottom: 1px solid #E1E6EC;
}
QHeaderView::section:hover {
    background-color: #E4EEF9;
    color: #0B5FA5;
}
QTableCornerButton::section {
    background-color: #EEF2F6;
    border: none;
    border-right: 1px solid #D5DCE5;
    border-bottom: 1px solid #CBD3DD;
}

/* ===== Splitter, scrollbars, progress ===== */
QSplitter::handle {
    background-color: #E3E8EF;
}
QSplitter::handle:horizontal {
    width: 5px;
    margin: 0px 1px;
}
QSplitter::handle:hover {
    background-color: #9CC2E8;
}
QScrollBar:vertical {
    background-color: #F4F6F9;
    width: 11px;
    margin: 0px;
    border: none;
    border-left: 1px solid #E2E7EE;
}
QScrollBar::handle:vertical {
    background-color: #C3CCD8;
    min-height: 24px;
    margin: 2px;
    border-radius: 4px;
}
QScrollBar::handle:vertical:hover {
    background-color: #93A6BA;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
}
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: transparent;
}
QScrollBar:horizontal {
    background-color: #F4F6F9;
    height: 11px;
    margin: 0px;
    border: none;
    border-top: 1px solid #E2E7EE;
}
QScrollBar::handle:horizontal {
    background-color: #C3CCD8;
    min-width: 24px;
    margin: 2px;
    border-radius: 4px;
}
QScrollBar::handle:horizontal:hover {
    background-color: #93A6BA;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0px;
}
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    background: transparent;
}
QProgressBar {
    background-color: #EEF2F6;
    border: 1px solid #C9D2DC;
    border-radius: 3px;
    min-height: 12px;
    max-height: 15px;
    color: #2A3B4D;
    text-align: center;
    font-size: 8pt;
}
QProgressBar::chunk {
    background-color: #0B6FBF;
    border-radius: 2px;
}

/* ===== Menus, status bar, dialogs ===== */
QMenuBar {
    background-color: #FFFFFF;
    border-bottom: 1px solid #D5DCE5;
    padding: 1px 4px;
    spacing: 4px;
}
QMenuBar::item {
    background-color: transparent;
    color: #33475B;
    padding: 3px 8px;
    border-radius: 2px;
}
QMenuBar::item:selected {
    background-color: #DCEBFA;
    color: #0B5FA5;
}
QMenu {
    background-color: #FFFFFF;
    border: 1px solid #C8D1DC;
    padding: 4px;
}
QMenu::item {
    padding: 5px 24px 5px 10px;
    border-radius: 2px;
    color: #243446;
}
QMenu::item:selected {
    background-color: #DCEBFA;
    color: #0B5FA5;
}
QMenu::item:disabled {
    color: #9AA6B3;
}
QMenu::separator {
    height: 1px;
    background-color: #E2E7EE;
    margin: 4px 6px;
}
QStatusBar {
    background-color: #FFFFFF;
    border-top: 1px solid #D5DCE5;
    color: #5B6B7C;
    font-size: 8.5pt;
}
QStatusBar::item {
    border: none;
}
QStatusBar QLabel {
    color: #5B6B7C;
    padding: 0px 6px;
}
QToolBar {
    background-color: #FFFFFF;
    border: none;
    border-bottom: 1px solid #D5DCE5;
    spacing: 4px;
    padding: 3px;
}
QScrollArea {
    background-color: #FFFFFF;
    border: 1px solid #D5DCE5;
    border-radius: 3px;
}
QScrollArea > QWidget > QWidget {
    background-color: transparent;
}
QDialog QLabel {
    color: #2B3B4C;
}
QLabel#labelErr {
    color: #B42318;
    font-weight: 600;
}
QMessageBox {
    background-color: #F6F8FA;
}
QMessageBox QLabel {
    color: #1F2933;
    font-size: 9pt;
}
QMessageBox QPushButton {
    min-width: 72px;
}
)QSS");
}

inline void applyToApplication()
{
    QApplication *app = qobject_cast<QApplication *>(QCoreApplication::instance());
    if (!app)
    {
        return;
    }
    if (app->property("_workshopNxStyleApplied").toBool())
    {
        return;
    }
    app->setProperty("_workshopNxStyleApplied", true);

    QFont appFont(QStringLiteral("Segoe UI"));
    appFont.setPointSizeF(9.0);
    appFont.setStyleHint(QFont::SansSerif);
    app->setFont(appFont);

    QPalette palette = app->palette();
    palette.setColor(QPalette::Window, QColor(0xF3, 0xF5, 0xF8));
    palette.setColor(QPalette::WindowText, QColor(0x1F, 0x29, 0x33));
    palette.setColor(QPalette::Base, QColor(0xFF, 0xFF, 0xFF));
    palette.setColor(QPalette::AlternateBase, QColor(0xF8, 0xFA, 0xFC));
    palette.setColor(QPalette::Text, QColor(0x1F, 0x29, 0x33));
    palette.setColor(QPalette::Button, QColor(0xFF, 0xFF, 0xFF));
    palette.setColor(QPalette::ButtonText, QColor(0x24, 0x34, 0x46));
    palette.setColor(QPalette::Highlight, QColor(0xD8, 0xE9, 0xFA));
    palette.setColor(QPalette::HighlightedText, QColor(0x10, 0x2A, 0x43));
    palette.setColor(QPalette::ToolTipBase, QColor(0xFF, 0xFF, 0xFF));
    palette.setColor(QPalette::ToolTipText, QColor(0x1F, 0x29, 0x33));
    palette.setColor(QPalette::Mid, QColor(0xC3, 0xCC, 0xD7));
    palette.setColor(QPalette::Dark, QColor(0xAE, 0xB8, 0xC4));
    palette.setColor(QPalette::Light, QColor(0xFF, 0xFF, 0xFF));
    palette.setColor(QPalette::Midlight, QColor(0xF0, 0xF3, 0xF6));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor(0x98, 0xA4, 0xB1));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x98, 0xA4, 0xB1));
    palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x98, 0xA4, 0xB1));
    app->setPalette(palette);

    app->setStyleSheet(styleSheet());
    app->setWindowIcon(icon(Icon::App));
}

} // namespace WorkshopStyle
