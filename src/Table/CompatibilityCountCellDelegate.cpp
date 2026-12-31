#include "Table/CompatibilityCountCellDelegate.h"

#include <QAbstractItemModel>
#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>

namespace {
constexpr int kPaddingX = 6;
constexpr int kPaddingY = 2;
constexpr int kIconTextSpacing = 6;
constexpr int kMinIconSide = 16;
constexpr double kIconSizeRatio = 0.85;
const QString kInsertIconPath = QStringLiteral(":/icons/Inserts.png");
const QString kToolIconPath = QStringLiteral(":/icons/Instrument.png");
}

CompatibilityCountCellDelegate::CompatibilityCountCellDelegate(Mode mode, QObject *parent)
    : QStyledItemDelegate(parent)
    , m_mode(mode)
{
}

CompatibilityCountCellDelegate::~CompatibilityCountCellDelegate() = default;

void CompatibilityCountCellDelegate::paint(QPainter *painter,
                                           const QStyleOptionViewItem &option,
                                           const QModelIndex &index) const
{
    if (!painter) {
        return;
    }

    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    QVariant countValue = index.data(Qt::DisplayRole);
    if (!countValue.isValid() || countValue.isNull() || countValue.toString().isEmpty()) {
        countValue = index.data(Qt::EditRole);
    }
    const QString countText = countValue.toString();
    opt.text.clear();
    opt.icon = QIcon();

    const QWidget *w = opt.widget;
    QStyle *style = w ? w->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, w);

    const QRect iconRect = iconRectForOption(option);
    if (!iconRect.isValid()) {
        return;
    }

    const QIcon icon(iconPath());
    const QPixmap pm = icon.pixmap(iconRect.size());
    if (!pm.isNull()) {
        painter->drawPixmap(iconRect.topLeft(), pm);
    }

    const QRect textRect = textRectForOption(option);
    if (textRect.isValid()) {
        const QColor textColor =
            (option.state & QStyle::State_Selected)
                ? option.palette.color(QPalette::HighlightedText)
                : option.palette.color(QPalette::Text);
        const QFontMetrics fm = painter->fontMetrics();
#if QT_VERSION >= QT_VERSION_CHECK(5, 11, 0)
        const int textWidth = fm.horizontalAdvance(countText);
#else
        const int textWidth = fm.width(countText);
#endif
        QRect drawRect = textRect;
        const int desiredRight = iconRect.left() - kIconTextSpacing;
        const int desiredLeft = desiredRight - textWidth;
        drawRect.setLeft(qMax(textRect.left(), desiredLeft));
        drawRect.setRight(desiredRight);
        painter->save();
        painter->setPen(textColor);
        painter->drawText(drawRect, Qt::AlignVCenter | Qt::AlignRight, countText);
        painter->restore();
    }
}

bool CompatibilityCountCellDelegate::editorEvent(QEvent *event,
                                                 QAbstractItemModel *model,
                                                 const QStyleOptionViewItem &option,
                                                 const QModelIndex &index)
{
    Q_UNUSED(model);

    if (!event || !index.isValid()) {
        return false;
    }

    if (event->type() == QEvent::MouseButtonRelease) {
        const auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (mouseEvent->button() != Qt::LeftButton) {
            return false;
        }
        if (!option.rect.contains(mouseEvent->pos())) {
            return false;
        }
        if (!hasPositiveCount(index)) {
            return false;
        }

        emit clicked(index);
        return true;
    }

    return false;
}

QRect CompatibilityCountCellDelegate::iconRectForOption(const QStyleOptionViewItem &option) const
{
    QRect contentRect = option.rect.adjusted(kPaddingX, kPaddingY, -kPaddingX, -kPaddingY);
    if (contentRect.width() <= 0 || contentRect.height() <= 0) {
        return QRect();
    }

    const int maxSide = qMin(contentRect.width(), contentRect.height());
    const int iconSide = qBound(kMinIconSide,
                                static_cast<int>(maxSide * kIconSizeRatio),
                                maxSide);
    const int y = contentRect.top() + (contentRect.height() - iconSide) / 2;
    const int x = contentRect.right() - iconSide + 1;
    return QRect(x, y, iconSide, iconSide);
}

QRect CompatibilityCountCellDelegate::textRectForOption(const QStyleOptionViewItem &option) const
{
    QRect textRect = option.rect.adjusted(kPaddingX, kPaddingY, -kPaddingX, -kPaddingY);
    const QRect iconRect = iconRectForOption(option);
    if (iconRect.isValid()) {
        textRect.setRight(iconRect.left() - kIconTextSpacing);
    }
    return textRect;
}

bool CompatibilityCountCellDelegate::hasPositiveCount(const QModelIndex &index) const
{
    bool ok = false;
    qlonglong count = index.data(Qt::EditRole).toLongLong(&ok);
    if (!ok) {
        count = index.data(Qt::DisplayRole).toLongLong(&ok);
    }
    return ok && count > 0;
}

QString CompatibilityCountCellDelegate::iconPath() const
{
    switch (m_mode) {
    case Mode::Insert:
        return kInsertIconPath;
    case Mode::Tool:
        return kToolIconPath;
    }
    return QString();
}
