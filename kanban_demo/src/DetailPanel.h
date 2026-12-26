#pragma once

#include <QWidget>

#include "DemoData.h"

class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

// Горизонтальный степпер стадий внутри карточки детали.
class StageTimeline : public QWidget
{
public:
    explicit StageTimeline(const Part &part, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    Part m_part;
};

// Правая выдвижная панель с подробностями по детали.
class DetailPanel : public QWidget
{
    Q_OBJECT
public:
    explicit DetailPanel(QWidget *parent = nullptr);

    void showPart(const Part &part, const QString &currentRole);

signals:
    void closed();
    void takeWork(int id);
    void blockerRequested(int id);
    void clearBlockerRequested(int id);
    void addStageRequested(int id, const QString &stage);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void rebuildBody();

    Part m_part;
    QString m_role;

    QLabel *m_title = nullptr;
    QLabel *m_code = nullptr;
    QScrollArea *m_scroll = nullptr;
    QWidget *m_content = nullptr;
    QVBoxLayout *m_body = nullptr;
    QPushButton *m_take = nullptr;
    QPushButton *m_blocker = nullptr;
};
