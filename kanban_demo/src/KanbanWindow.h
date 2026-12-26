#pragma once

#include <QFrame>
#include <QMainWindow>
#include <QVector>

#include "DemoData.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPropertyAnimation;
class QTimer;
class BoardColumn;
class DetailPanel;

// Небольшая KPI-плитка в шапке.
class KpiCard : public QFrame
{
public:
    KpiCard(const QString &label, const QColor &accent, QWidget *parent = nullptr);
    void setValue(const QString &value, const QString &hint);

private:
    QLabel *m_value = nullptr;
    QLabel *m_hint = nullptr;
};

class KanbanWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit KanbanWindow(QWidget *parent = nullptr);

    // Хелперы для режима автоскриншотов (--screenshot).
    void selectRole(const QString &role);
    void setOnlyMine(bool enabled);
    void openPartById(int id);
    void demoTakeWork(int id);
    void demoAddStage(int id, const QString &stage);
    void demoSummary(const QString &shotPath);
    void demoReason(int id, int targetColumn, const QString &shotPath);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void buildUi();
    void refresh();
    void updateKpi();

    bool matches(const Part &part) const;
    bool isMine(const Part &part) const;
    int mineStage() const;
    QString currentRole() const;
    Part *findPart(int id);

    void movePart(int id, int targetColumn);
    void applyMove(int id, int targetColumn, const QString &reason, const QString &comment);
    void createBatch();
    void addStage(int id, const QString &stage);
    void openPart(int id);
    void closePanel();
    void takeWork(int id);
    void requestBlocker(int id);
    void clearBlocker(int id);
    void positionPanel(bool animate);
    void toast(const QString &text);

    QVector<Part> m_parts;
    QVector<BoardColumn *> m_columns;

    KpiCard *m_kpiWork = nullptr;
    KpiCard *m_kpiLate = nullptr;
    KpiCard *m_kpiBlocked = nullptr;
    KpiCard *m_kpiDone = nullptr;

    QLineEdit *m_search = nullptr;
    QComboBox *m_role = nullptr;
    QCheckBox *m_onlyMine = nullptr;
    QLabel *m_hint = nullptr;
    QWidget *m_root = nullptr;
    DetailPanel *m_panel = nullptr;
    QLabel *m_toast = nullptr;
    QTimer *m_toastTimer = nullptr;
    QPropertyAnimation *m_panelAnimation = nullptr;

    int m_openPartId = -1;
    static constexpr int kHeaderHeight = 76;
};
