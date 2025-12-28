#pragma once
#include <QTableView>
#include <QModelIndex>

class QContextMenuEvent;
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

protected:
    void contextMenuEvent(QContextMenuEvent *event) override;

private:
    CustomHeaderView *m_customHeader;
    RowHeaderView *m_rowHeader;
};
