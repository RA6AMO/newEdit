#include "MainTable.h"

#include "HeaderTable.h"

#include <QAction>
#include <QContextMenuEvent>
#include <QItemSelectionModel>
#include <QMenu>
#include <QMouseEvent>

MainTable::MainTable(QWidget *parent) : QTableView(parent)
{
    m_customHeader = new CustomHeaderView(Qt::Horizontal, this);
    setHorizontalHeader(m_customHeader);

    m_rowHeader = new RowHeaderView(Qt::Vertical, this);
    setVerticalHeader(m_rowHeader);

    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);

    setSelectionBehavior(QAbstractItemView::SelectItems);
}

MainTable::~MainTable()
{

}

void MainTable::contextMenuEvent(QContextMenuEvent *event)
{
    const QModelIndex index = indexAt(event->pos());
    if (!index.isValid())
    {
        QTableView::contextMenuEvent(event);
        return;
    }

    emit cellRightClicked(index, event->globalPos());
}

void MainTable::mousePressEvent(QMouseEvent *event)
{
    if (!event) {
        QTableView::mousePressEvent(event);
        return;
    }

    if (event->button() == Qt::LeftButton) {
        const QModelIndex index = indexAt(event->pos());
        if (index.isValid()) {
            emit cellLeftClicked(index);
        }
    }

    QTableView::mousePressEvent(event);
}

void MainTable::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (!event) {
        QTableView::mouseDoubleClickEvent(event);
        return;
    }

    if (event->button() == Qt::LeftButton) {
        const QModelIndex index = indexAt(event->pos());
        if (index.isValid()) {
            emit cellLeftDoubleClicked(index);
        }
    }

    QTableView::mouseDoubleClickEvent(event);
}
