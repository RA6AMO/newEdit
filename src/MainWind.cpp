#include "MainWind.h"


MainWindow::MainWindow(DatabaseManager *dbInit, QMainWindow *parent)
    : QMainWindow(parent), dbMan(dbInit)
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
