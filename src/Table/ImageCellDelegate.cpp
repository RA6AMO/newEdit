#include "Table/ImageCellDelegate.h"

#include "Table/TableCellImage.h"

#include <QAbstractItemModel>
#include <QEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QApplication>

namespace {
QImage extractImage(const QVariant &v, TableCellImage *outCell)
{
    if (outCell) {
        *outCell = TableCellImage{};
    }

    if (!v.isValid() || v.isNull()) {
        return QImage();
    }

    if (v.canConvert<TableCellImage>()) {
        const TableCellImage cell = qvariant_cast<TableCellImage>(v);
        if (outCell) {
            *outCell = cell;
        }
        return cell.image;
    }

    if (v.canConvert<QImage>()) {
        return qvariant_cast<QImage>(v);
    }

    return QImage();
}
} // namespace

ImageCellDelegate::ImageCellDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

ImageCellDelegate::~ImageCellDelegate() = default;

void ImageCellDelegate::paint(QPainter *painter,
                              const QStyleOptionViewItem &option,
                              const QModelIndex &index) const
{
    if (!painter) {
        return;
    }

    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);

    // Текст/иконки рисовать не будем — только фон/selection.
    opt.text.clear();
    opt.icon = QIcon();

    const QWidget *w = opt.widget;
    QStyle *style = w ? w->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, w);

    const QVariant raw = index.data(Qt::EditRole);
    TableCellImage cell;
    const QImage img = extractImage(raw, &cell);
    if (img.isNull()) {
        return;
    }

    QRect r = option.rect.adjusted(2, 2, -2, -2);
    if (r.width() <= 0 || r.height() <= 0) {
        return;
    }

    // Не апскейлим: если картинка меньше ячейки — рисуем 1:1, только центрируем.
    QImage toDraw = img;
    const bool needDownscale = (img.width() > r.width() || img.height() > r.height());
    if (needDownscale) {
        toDraw = img.scaled(r.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    const int x = r.x() + (r.width() - toDraw.width()) / 2;
    const int y = r.y() + (r.height() - toDraw.height()) / 2;
    const QRect dst(QPoint(x, y), toDraw.size());

    painter->save();
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter->drawImage(dst, toDraw);
    painter->restore();
}

bool ImageCellDelegate::editorEvent(QEvent *event,
                                   QAbstractItemModel * /*model*/,
                                   const QStyleOptionViewItem &option,
                                   const QModelIndex &index)
{
    if (!event || !index.isValid()) {
        return false;
    }

    if (event->type() == QEvent::MouseButtonDblClick) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton && option.rect.contains(me->pos())) {
            emit openRequested(index);
            return true;
        }
    }

    return false;
}
