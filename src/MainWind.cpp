#include "MainWind.h"

#include "pageTable.h"

MainWindow::MainWindow(apiConnection* apiConnectionPTR, QMainWindow *parent)
    : QMainWindow(parent), apiConnectionPTR(apiConnectionPTR)
{
    setupUi(this);

    // `treeWidget` уже создан из .ui и по факту является `LTreeWidget` (см. MainWindow.ui).
    // НЕ создаём второй LTreeWidget (иначе он будет ребёнком treeWidget и может привести к double-delete).
    Ltree = treeWidget;

    // TableInteract создаётся с parent = this, Qt автоматически удалит его при разрушении MainWindow
    tableInteract = new TableInteract(tableView,this);

    // Контроллер пагинации (страница/строк на странице/подходящих всего).
    pageTable = new PageTable(spinBoxPages, spinBoxRow, lineEditSuit, this);

    connect(Ltree, &LTreeWidget::itemClicked, tableInteract, &TableInteract::tableInitializer);
    connect(addItem, &QPushButton::clicked, tableInteract, &TableInteract::addRowFromButton);
    connect(addFilters, &QPushButton::clicked, tableInteract, &TableInteract::showFiltersDlg);

    // PageTable -> TableInteract: когда меняется страница/лимит, запрашиваем нужный диапазон.
    connect(pageTable, &PageTable::rangeChanged,
            tableInteract, &TableInteract::onRangeChanged);

    // TableInteract -> PageTable: когда сервер прислал totalCount, обновляем UI и пересчитываем maxPages.
    connect(tableInteract, &TableInteract::totalCountChanged,
            pageTable, &PageTable::setTotalCount);

    // TableInteract -> PageTable: управление эмиссией rangeChanged (вариант B).
    connect(tableInteract, &TableInteract::requestResetToFirstPage,
            pageTable, &PageTable::resetToFirstPageAndEmitRange);
    connect(tableInteract, &TableInteract::requestEmitCurrentRange,
            pageTable, &PageTable::emitCurrentRange);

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
