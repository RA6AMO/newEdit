#include "Table/TechProcessFileCellDelegate.h"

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
const QString kTechProcessFilesIconPath = QStringLiteral(":/icons/Tech_Process_files.PNG");
}

TechProcessFileCellDelegate::TechProcessFileCellDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

TechProcessFileCellDelegate::~TechProcessFileCellDelegate() = default;

void TechProcessFileCellDelegate::paint(QPainter *painter,
                                         const QStyleOptionViewItem &option,
                                         const QModelIndex &index) const
{
    if (!painter) {
        return;
    }

    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    const QVariant displayV = index.data(Qt::DisplayRole);
    QString countText;
    if (displayV.isValid() && !displayV.isNull()) {
        if (displayV.canConvert<int>()) {
            countText = QString::number(displayV.toInt());
        } else {
            countText = displayV.toString();
        }
    }
    opt.text.clear();
    opt.icon = QIcon();

    const QWidget *w = opt.widget;
    QStyle *style = w ? w->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, w);

    const QRect iconRect = iconRectForOption(option);
    if (!iconRect.isValid()) {
        return;
    }

    const QIcon icon(kTechProcessFilesIconPath);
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
        painter->save();
        painter->setPen(textColor);
        painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, countText);
        painter->restore();
    }
}

bool TechProcessFileCellDelegate::editorEvent(QEvent *event,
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

        // Заготовка для double-click: можно добавить проверку mouseEvent->type() или счётчик
        // и эмитить отдельный сигнал doubleClicked(index) при двойном клике.

        const QRect iconRect = iconRectForOption(option);
        if (iconRect.contains(mouseEvent->pos())) {
            emit iconClicked(index);
            return true;
        }

        const QRect textRect = textRectForOption(option);
        if (textRect.contains(mouseEvent->pos())) {
            emit textClicked(index);
            return true;
        }
    }

    return false;
}

QRect TechProcessFileCellDelegate::iconRectForOption(const QStyleOptionViewItem &option) const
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

QRect TechProcessFileCellDelegate::textRectForOption(const QStyleOptionViewItem &option) const
{
    QRect textRect = option.rect.adjusted(kPaddingX, kPaddingY, -kPaddingX, -kPaddingY);
    const QRect iconRect = iconRectForOption(option);
    if (iconRect.isValid()) {
        textRect.setRight(iconRect.left() - kIconTextSpacing);
    }
    return textRect;
}
