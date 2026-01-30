#pragma once
#include <QTableView>
#include <QModelIndex>
#include <QPoint>

class QContextMenuEvent;
class QMouseEvent;
class CustomHeaderView;
class RowHeaderView;


class MainTable : public QTableView
{
    Q_OBJECT
public:
    MainTable(QWidget *parent = nullptr);
    ~MainTable();

    CustomHeaderView* getCustomHeader() const { return m_customHeader; }
    RowHeaderView* getRowHeader() const { return m_rowHeader; }

signals:
    void editCellRequested(QModelIndex index);
    void cellLeftClicked(QModelIndex index);
    void cellLeftDoubleClicked(QModelIndex index);
    void cellRightClicked(QModelIndex index, QPoint globalPos);

protected:
    void contextMenuEvent(QContextMenuEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    CustomHeaderView *m_customHeader;
    RowHeaderView *m_rowHeader;
};
