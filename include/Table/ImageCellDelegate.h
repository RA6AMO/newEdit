#pragma once

#include <QStyledItemDelegate>

class ImageCellDelegate final : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit ImageCellDelegate(QObject *parent = nullptr);
    ~ImageCellDelegate() override;

    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
};
