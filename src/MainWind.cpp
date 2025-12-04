#include "MainWind.h"


MainWindow::MainWindow(std::shared_ptr<apiConnection> apiConnectionPTR, QMainWindow *parent)
    : QMainWindow(parent), apiConnectionPTR(apiConnectionPTR)
{
    setupUi(this);

    Ltree = std::make_unique<LTreeWidget>(treeWidget);
    connect(Ltree.get(), &LTreeWidget::itemClicked, this, &MainWindow::onTreeItemClicked);
    connect(Ltree.get(), &LTreeWidget::itemDoubleClicked, this, &MainWindow::onTreeItemDoubleClicked);

    tableInteract = std::make_unique<TableInteract>(tableView, this);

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
