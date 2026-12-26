#pragma once

#include <QColor>
#include <QWidget>

#include "DemoData.h"

class QLabel;
class QScrollArea;
class QVBoxLayout;
class QDragEnterEvent;
class QDropEvent;

// Колонка доски: заголовок, счётчик и прокручиваемый список карточек.
// Принимает карточки, перетащенные из других колонок.
class BoardColumn : public QWidget
{
    Q_OBJECT
public:
    BoardColumn(int stage, const QString &title, const QColor &accent, QWidget *parent = nullptr);

    int stage() const { return m_stage; }
    void setCards(const QVector<Part> &parts, int myStage,
                  const QString &emptyText = QStringLiteral("Нет деталей"));

signals:
    void partClicked(int id);
    void partDropped(int id, int stage);

protected:
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    bool handleDrag(QEvent *event);
    void setDragOver(bool value);
    void setCount(int count);

    int m_stage = 0;
    QColor m_accent;
    QScrollArea *m_scroll = nullptr;
    QVBoxLayout *m_cardsLayout = nullptr;
    QWidget *m_host = nullptr;
    QLabel *m_count = nullptr;
    bool m_dragOver = false;
};
