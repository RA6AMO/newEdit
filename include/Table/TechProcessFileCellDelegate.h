#pragma once

#include <QRect>
#include <QStyledItemDelegate>

class TechProcessFileCellDelegate final : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit TechProcessFileCellDelegate(QObject *parent = nullptr);
    ~TechProcessFileCellDelegate() override;

    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    bool editorEvent(QEvent *event,
                     QAbstractItemModel *model,
                     const QStyleOptionViewItem &option,
                     const QModelIndex &index) override;

signals:
    void iconClicked(const QModelIndex &index);
    void textClicked(const QModelIndex &index);

private:
    QRect iconRectForOption(const QStyleOptionViewItem &option) const;
    QRect textRectForOption(const QStyleOptionViewItem &option) const;
};
