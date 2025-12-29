#include "MainWind.h"


MainWindow::MainWindow(apiConnection* apiConnectionPTR, QMainWindow *parent)
    : QMainWindow(parent), apiConnectionPTR(apiConnectionPTR)
{
    setupUi(this);

    // `treeWidget` уже создан из .ui и по факту является `LTreeWidget` (см. MainWindow.ui).
    // НЕ создаём второй LTreeWidget (иначе он будет ребёнком treeWidget и может привести к double-delete).
    Ltree = treeWidget;

    // TableInteract создаётся с parent = this, Qt автоматически удалит его при разрушении MainWindow
    tableInteract = new TableInteract(tableView,this);

    connect(Ltree, &LTreeWidget::itemClicked, tableInteract, &TableInteract::tableInitializer);
    connect(addItem, &QPushButton::clicked, tableInteract, &TableInteract::addRowFromButton);
    connect(addFilters, &QPushButton::clicked, tableInteract, &TableInteract::showFiltersDlg);

}

void MainWindow::inicialiseTable()
{
    tableInteract->tableInitializer(1);
}

MainWindow::~MainWindow()
{

}

apiConnection* MainWindow::getApiConnection() const
{
    return apiConnectionPTR;
}
