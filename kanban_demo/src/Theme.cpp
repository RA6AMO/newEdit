#include "Theme.h"

namespace Theme
{

QString styleSheet()
{
    return QStringLiteral(R"(
QWidget {
    font-family: "Segoe UI";
    font-size: 10pt;
    color: #0F172A;
}
QMainWindow, #Root {
    background: #EEF2F7;
}
#Header {
    background: #0B1220;
}
#Logo {
    background: #2563EB;
    color: #FFFFFF;
    border-radius: 10px;
    font-size: 13pt;
    font-weight: 700;
}
#HeaderTitle {
    color: #F8FAFC;
    font-size: 15pt;
    font-weight: 600;
}
#HeaderSub {
    color: #94A3B8;
    font-size: 8.5pt;
}
#DemoBadge {
    background: #111C2E;
    color: #93C5FD;
    border: 1px solid #26364F;
    border-radius: 11px;
    padding: 5px 12px;
    font-size: 8pt;
    font-weight: 600;
}
#HeaderBtn {
    background: #111C2E;
    color: #E2E8F0;
    border: 1px solid #26364F;
    border-radius: 9px;
    padding: 7px 14px;
    font-size: 8.5pt;
    font-weight: 600;
}
#HeaderBtn:hover {
    background: #1B2A42;
    border: 1px solid #35507A;
}
#HeaderPrimary {
    background: #2563EB;
    color: #FFFFFF;
    border: none;
    border-radius: 9px;
    padding: 8px 16px;
    font-size: 8.5pt;
    font-weight: 600;
}
#HeaderPrimary:hover {
    background: #1D4ED8;
}
#SummaryDialog {
    background: #F1F5F9;
}
#SummaryBody {
    background: #F1F5F9;
}
#Card {
    background: #FFFFFF;
    border: 1px solid #E2E8F0;
    border-radius: 14px;
}
#MiniBtn {
    background: #FFFFFF;
    border: 1px dashed #CBD5E1;
    border-radius: 8px;
    padding: 6px 12px;
    color: #2563EB;
    font-size: 8.5pt;
    font-weight: 600;
}
#MiniBtn:hover {
    background: #EFF6FF;
    border: 1px dashed #93C5FD;
}
QMenu {
    background: #FFFFFF;
    border: 1px solid #E2E8F0;
    border-radius: 8px;
    padding: 6px;
}
QMenu::item {
    padding: 7px 22px 7px 10px;
    border-radius: 6px;
    color: #0F172A;
}
QMenu::item:selected {
    background: #EFF6FF;
    color: #1D4ED8;
}
#Kpi {
    background: #FFFFFF;
    border: 1px solid #E2E8F0;
    border-radius: 14px;
}
#KpiLabel {
    color: #64748B;
    font-size: 8pt;
    font-weight: 600;
}
#KpiValue {
    color: #0F172A;
    font-size: 21pt;
    font-weight: 700;
}
#KpiHint {
    color: #94A3B8;
    font-size: 8pt;
}
#Hint {
    color: #64748B;
    font-size: 8.5pt;
}
QLineEdit#Search {
    background: #FFFFFF;
    border: 1px solid #E2E8F0;
    border-radius: 10px;
    padding: 7px 12px;
    selection-background-color: #DBEAFE;
    selection-color: #1E3A8A;
}
QLineEdit#Search:focus {
    border: 1px solid #93C5FD;
}
QComboBox {
    background: #FFFFFF;
    border: 1px solid #E2E8F0;
    border-radius: 10px;
    padding: 6px 10px;
    min-height: 20px;
}
QComboBox:focus {
    border: 1px solid #93C5FD;
}
QComboBox::drop-down {
    border: none;
    width: 22px;
}
QComboBox QAbstractItemView {
    background: #FFFFFF;
    border: 1px solid #E2E8F0;
    border-radius: 8px;
    padding: 4px;
    outline: none;
    selection-background-color: #EFF6FF;
    selection-color: #1D4ED8;
}
QCheckBox {
    color: #334155;
    font-size: 9pt;
    spacing: 8px;
}
QCheckBox::indicator {
    width: 18px;
    height: 18px;
    border: 1px solid #CBD5E1;
    border-radius: 5px;
    background: #FFFFFF;
}
QCheckBox::indicator:hover {
    border: 1px solid #93C5FD;
}
QCheckBox::indicator:checked {
    background: #2563EB;
    border: 1px solid #2563EB;
}
QPushButton#primary {
    background: #2563EB;
    color: #FFFFFF;
    border: none;
    border-radius: 9px;
    padding: 10px 16px;
    font-weight: 600;
}
QPushButton#primary:hover {
    background: #1D4ED8;
}
QPushButton#primary:disabled {
    background: #E2E8F0;
    color: #94A3B8;
}
QPushButton#danger {
    background: #FEF2F2;
    color: #B91C1C;
    border: 1px solid #FECACA;
    border-radius: 9px;
    padding: 9px 14px;
    font-weight: 600;
}
QPushButton#danger:hover {
    background: #FEE2E2;
}
QPushButton#ghost {
    background: #FFFFFF;
    color: #334155;
    border: 1px solid #E2E8F0;
    border-radius: 9px;
    padding: 9px 14px;
    font-weight: 600;
}
QPushButton#ghost:hover {
    background: #F8FAFC;
}
QPushButton#iconBtn {
    background: transparent;
    border: none;
    border-radius: 8px;
    color: #64748B;
    font-size: 13pt;
    font-weight: 600;
}
QPushButton#iconBtn:hover {
    background: #F1F5F9;
    color: #0F172A;
}
QScrollArea {
    background: transparent;
    border: none;
}
QScrollBar:vertical {
    background: transparent;
    width: 8px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: #CBD5E1;
    border-radius: 4px;
    min-height: 30px;
}
QScrollBar::handle:vertical:hover {
    background: #94A3B8;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0;
}
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: transparent;
}
QScrollBar:horizontal {
    background: transparent;
    height: 10px;
    margin: 2px 0;
}
QScrollBar::handle:horizontal {
    background: #CBD5E1;
    border-radius: 4px;
    min-width: 40px;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0;
}
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    background: transparent;
}
QToolTip {
    background: #0F172A;
    color: #F8FAFC;
    border: none;
    padding: 6px 8px;
    border-radius: 6px;
    font-size: 8.5pt;
}
#Panel {
    background: #FFFFFF;
}
#PanelBody {
    background: #FFFFFF;
}
#PanelTitle {
    font-size: 15pt;
    font-weight: 600;
}
#PanelCode {
    color: #64748B;
    font-size: 9pt;
    font-family: "Consolas";
}
#SectionTitle {
    color: #0F172A;
    font-size: 9pt;
    font-weight: 700;
}
#Divider {
    background: #E2E8F0;
}
#BlockerBox {
    background: #FEF2F2;
    border: 1px solid #FECACA;
    border-radius: 10px;
}
#ReworkBox {
    background: #FFFBEB;
    border: 1px solid #FDE68A;
    border-radius: 10px;
}
#ReworkTitle {
    color: #B45309;
    font-weight: 700;
    font-size: 9pt;
}
#ReworkText {
    color: #92400E;
    font-size: 9pt;
}
#BlockerTitle {
    color: #B91C1C;
    font-weight: 700;
    font-size: 9pt;
}
#BlockerText {
    color: #7F1D1D;
    font-size: 9pt;
}
#Timestamp {
    color: #94A3B8;
    font-size: 8pt;
}
#Toast {
    background: #0F172A;
    color: #F8FAFC;
    border-radius: 10px;
    padding: 10px 18px;
    font-size: 9.5pt;
}
)");
}

QColor stageColor(int stage)
{
    switch (stage)
    {
    case 0: return Indigo;
    case 1: return Cyan;
    case 2: return Violet;
    case 3: return Warn;
    default: return Success;
    }
}

QColor roleColor(const QString &role)
{
    return stageColor(Demo::stageForRole(role));
}

QColor trackFg(TrackState state)
{
    switch (state)
    {
    case TrackState::Done: return QColor("#047857");
    case TrackState::Active: return QColor("#1D4ED8");
    case TrackState::Blocked: return QColor("#B91C1C");
    default: return QColor("#64748B");
    }
}

QColor trackBg(TrackState state)
{
    switch (state)
    {
    case TrackState::Done: return QColor("#D1FAE5");
    case TrackState::Active: return QColor("#CFE2FF");
    case TrackState::Blocked: return QColor("#FEE2E2");
    default: return QColor("#E9EEF5");
    }
}

QString trackText(TrackState state)
{
    switch (state)
    {
    case TrackState::Done: return QStringLiteral("готово");
    case TrackState::Active: return QStringLiteral("в работе");
    case TrackState::Blocked: return QStringLiteral("блокер");
    default: return QStringLiteral("ожидает");
    }
}

} // namespace Theme
