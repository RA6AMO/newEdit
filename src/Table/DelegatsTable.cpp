#include "DelegatsTable.h"

#include <QApplication>
#include <QMouseEvent>
#include <QStyle>
#include <QStyleOptionButton>
ButtonDelegate::ButtonDelegate(QWidget *parent)
    : QStyledItemDelegate(parent)
{
}

ButtonDelegate::~ButtonDelegate()
{
}

void ButtonDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    Q_UNUSED(index);

    // Рисуем кнопку используя стиль Qt
    QStyleOptionButton buttonOption;
    buttonOption.rect = option.rect.adjusted(4, 4, -4, -4);
    buttonOption.state = QStyle::State_Enabled;
    if (option.state & QStyle::State_MouseOver) {
        buttonOption.state |= QStyle::State_MouseOver;
    }
    if (option.state & QStyle::State_Selected) {
        buttonOption.state |= QStyle::State_Selected;
    }
    buttonOption.text = QStringLiteral(BUTTON_TEXT);

    QApplication::style()->drawControl(QStyle::CE_PushButton, &buttonOption, painter);
}

bool ButtonDelegate::editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index)
{
    Q_UNUSED(model);
    Q_UNUSED(option);

    if (event->type() == QEvent::MouseButtonRelease) {
        QMouseEvent *mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() == Qt::LeftButton) {
            // Проверяем, что клик был внутри прямоугольника кнопки
            QRect buttonRect = option.rect.adjusted(4, 4, -4, -4);
            if (buttonRect.contains(mouseEvent->pos())) {
                emit clicked(index);
                return true;
            }
        }
    }

    return false;
}
