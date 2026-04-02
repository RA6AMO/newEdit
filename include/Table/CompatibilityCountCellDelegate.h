#pragma once

#include <QRect>
#include <QStyledItemDelegate>

class CompatibilityCountCellDelegate final : public QStyledItemDelegate
{
    Q_OBJECT
public:
    enum class Mode {
        Insert,
        Tool
    };

    explicit CompatibilityCountCellDelegate(Mode mode, QObject *parent = nullptr);
    ~CompatibilityCountCellDelegate() override;

    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    bool editorEvent(QEvent *event,
                     QAbstractItemModel *model,
                     const QStyleOptionViewItem &option,
                     const QModelIndex &index) override;

signals:
    void clicked(const QModelIndex &index);

private:
    QRect iconRectForOption(const QStyleOptionViewItem &option) const;
    QRect textRectForOption(const QStyleOptionViewItem &option) const;
    bool hasPositiveCount(const QModelIndex &index) const;
    QString iconPath() const;

    Mode m_mode;
};
