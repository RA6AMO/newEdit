#pragma once

#include <QColor>
#include <QString>

#include "DemoData.h"

namespace Theme
{

inline const QColor Bg{"#EEF2F7"};
inline const QColor Surface{"#FFFFFF"};
inline const QColor Ink{"#0F172A"};
inline const QColor Muted{"#64748B"};
inline const QColor Line{"#E2E8F0"};
inline const QColor HeaderBg{"#0B1220"};
inline const QColor HeaderMuted{"#94A3B8"};
inline const QColor Accent{"#2563EB"};
inline const QColor AccentSoft{"#DBEAFE"};
inline const QColor Success{"#10B981"};
inline const QColor SuccessSoft{"#D1FAE5"};
inline const QColor Warn{"#F59E0B"};
inline const QColor WarnSoft{"#FEF3C7"};
inline const QColor Danger{"#EF4444"};
inline const QColor DangerSoft{"#FEE2E2"};
inline const QColor Violet{"#8B5CF6"};
inline const QColor Cyan{"#0EA5E9"};
inline const QColor Indigo{"#6366F1"};

QString styleSheet();

QColor stageColor(int stage);
QColor roleColor(const QString &role);

QColor trackFg(TrackState state);
QColor trackBg(TrackState state);
QString trackText(TrackState state);

} // namespace Theme
