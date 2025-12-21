#pragma once
#include <QStyledItemDelegate>
#include <QModelIndex>
#include <QStyleOptionViewItem>
#include <QPainter>
#include <QEvent>
#include <QMouseEvent>
#include <QApplication>

class ButtonDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit ButtonDelegate(QWidget *parent = nullptr);
    ~ButtonDelegate();

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index) override;

signals:
    void clicked(const QModelIndex &index);

private:
    static constexpr const char* BUTTON_TEXT = "Открыть";
};
