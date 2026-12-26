#pragma once

#include <QWidget>

#include "DemoData.h"

// Карточка детали на доске. Рисуется вручную, чтобы держать плотный
// «продуктовый» вид без тяжёлых вложенных виджетов.
class PartCard : public QWidget
{
    Q_OBJECT
public:
    explicit PartCard(const Part &part, bool mine, QWidget *parent = nullptr);

    int partId() const { return m_part.id; }
    QSize sizeHint() const override;

signals:
    void clicked(int id);

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    int cardHeight() const;

    Part m_part;
    bool m_mine = false;
    bool m_hover = false;
    QPoint m_pressPos;
};
