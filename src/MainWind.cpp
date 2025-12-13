#include "MainWind.h"


MainWindow::MainWindow(std::shared_ptr<apiConnection> apiConnectionPTR, QMainWindow *parent)
    : QMainWindow(parent), apiConnectionPTR(apiConnectionPTR)
{
    setupUi(this);

    // `treeWidget` уже создан из .ui и по факту является `LTreeWidget` (см. MainWindow.ui).
    // НЕ создаём второй LTreeWidget (иначе он будет ребёнком treeWidget и может привести к double-delete).
    Ltree = treeWidget;
    connect(Ltree, &LTreeWidget::itemClicked, this, &MainWindow::onTreeItemClicked);
    connect(Ltree, &LTreeWidget::itemDoubleClicked, this, &MainWindow::onTreeItemDoubleClicked);

    // TableInteract создаётся с parent = this, Qt автоматически удалит его при разрушении MainWindow
    tableInteract = new TableInteract(tableView, this);

}

MainWindow::~MainWindow()
{

}

std::weak_ptr<apiConnection> MainWindow::getApiConnection() const
{
    std::weak_ptr<apiConnection> weakApiConnection = apiConnectionPTR;
    return weakApiConnection;
}


void MainWindow::onTreeItemClicked(int nodeId, const QString &nodeName, const std::vector<int> &leaves)
{
    // Здесь обрабатываем клик по элементу дерева
    qDebug() << "Клик по элементу:" << nodeName << "ID:" << nodeId;
    qDebug() << "Листья:" << leaves.size();
    // Добавьте свою логику обработки клика
}

void MainWindow::onTreeItemDoubleClicked(int nodeId, const QString &nodeName)
{
    // Здесь обрабатываем двойной клик по элементу дерева
    qDebug() << "Двойной клик по элементу:" << nodeName << "ID:" << nodeId;
    // Добавьте свою логику обработки двойного клика
}
