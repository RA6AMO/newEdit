#include "LTreeWidget.h"
#include <QMessageBox>

struct TreeStruct
{
    QString name;
    int parent_id;
    int id;
};

LTreeWidget::LTreeWidget(QWidget *parent) : QTreeWidget(parent)
{
    setupContextMenu();
    iniTree();

    setHeaderHidden(true);
    // Подключаем сигналы
    connect(this, &QTreeWidget::itemClicked, this, &LTreeWidget::onItemClicked);
    connect(this, &QTreeWidget::itemDoubleClicked, this, &LTreeWidget::onItemDoubleClicked);
    connect(this, &QTreeWidget::customContextMenuRequested, this, &LTreeWidget::showContextMenu);

    // Включаем контекстное меню
    setContextMenuPolicy(Qt::CustomContextMenu);
}

LTreeWidget::~LTreeWidget()
{
}

void LTreeWidget::setupContextMenu()
{
    contextMenu = new QMenu(this);

    addChildAction = contextMenu->addAction("Добавить дочерний элемент");
    deleteAction = contextMenu->addAction("Удалить");
    renameAction = contextMenu->addAction("Переименовать");
    addRootAction = contextMenu->addAction("Добавить корневой элемент");

    connect(addChildAction, &QAction::triggered, this, &LTreeWidget::onAddChild);
    connect(deleteAction, &QAction::triggered, this, &LTreeWidget::onDeleteNode);
    connect(renameAction, &QAction::triggered, this, &LTreeWidget::onRenameNode);
    connect(addRootAction, &QAction::triggered, this, &LTreeWidget::addNodeToRoot);
}

void LTreeWidget::iniTree()
{
    clear();
    itemMap.clear();

    std::vector<TreeStruct> treeNodes = {
        {"Проекты", 0, 1},
        {"Исследование", 1, 2},
        {"Отчёты", 1, 3},
        {"Личное", 0, 4},
        {"Покупки", 4, 5}
    };

    int maxId = 0;

    // Сначала создаем все элементы
    for (const auto &node : treeNodes) {
        auto item = std::make_shared<QTreeWidgetItem>();
        item->setText(0, node.name);
        item->setData(0, Qt::UserRole, node.parent_id); // Сохраняем ID родителя в данных элемента
        itemMap[node.id] = item;
        if (node.id > maxId) {
            maxId = node.id;
        }
    }

    // Затем строим иерархию
    for (const auto &node : treeNodes) {
        if (node.parent_id == 0) {
            addTopLevelItem(itemMap[node.id].get());
        } else if (itemMap.find(node.parent_id) != itemMap.end()) {
            itemMap[node.parent_id]->addChild(itemMap[node.id].get());
        }
    }

    setRootIsDecorated(true);
    m_nextNodeId = maxId + 1;
}

void LTreeWidget::onItemClicked(QTreeWidgetItem *item, int column)
{
    if (!item || column < 0) return;

    // Находим ID узла по элементу
    int nodeId = 0;
    for (auto it = itemMap.begin(); it != itemMap.end(); ++it) {
        if (it->second.get() == item) {
            nodeId = it->first;
            break;
        }
    }

    if (nodeId > 0) {
        currentSelectedNodeId = nodeId;
        std::vector<int> leaves = getAllLeaves(item);
        emit itemClicked(nodeId, item->text(column), leaves);
    }
}

void LTreeWidget::onItemDoubleClicked(QTreeWidgetItem *item, int column)
{
    if (!item || column < 0) return;

    // Находим ID узла по элементу
    int nodeId = 0;
    for (auto it = itemMap.begin(); it != itemMap.end(); ++it) {
        if (it->second.get() == item) {
            nodeId = it->first;
            break;
        }
    }

    if (nodeId > 0) {
        emit itemDoubleClicked(nodeId, item->text(column));
    }
}

void LTreeWidget::showContextMenu(const QPoint &pos)
{
    QTreeWidgetItem *item = itemAt(pos);

    if (item) {
        // Клик по элементу - показываем меню для элемента
        currentSelectedNodeId = 0;
        for (auto it = itemMap.begin(); it != itemMap.end(); ++it) {
            if (it->second.get() == item) {
                currentSelectedNodeId = it->first;
                break;
            }
        }

        // Показываем все действия для элемента
        addChildAction->setVisible(true);
        deleteAction->setVisible(true);
        renameAction->setVisible(true);
        addRootAction->setVisible(false);
    } else {
        // Клик по пустому месту - показываем только добавление корневого элемента
        currentSelectedNodeId = 0;
        addChildAction->setVisible(false);
        deleteAction->setVisible(false);
        renameAction->setVisible(false);
        addRootAction->setVisible(true);
        // Добавляем действие для корневого элемента
        //QAction *addRootAction = contextMenu->addAction("Добавить корневой элемент");
        //connect(addRootAction, &QAction::triggered, this, &LTreeWidget::addNodeToRoot);
    }

    contextMenu->exec(mapToGlobal(pos));
}

void LTreeWidget::onAddChild()
{
    if (currentSelectedNodeId > 0) {
        addNodeToParent(currentSelectedNodeId);
    }
}

void LTreeWidget::onDeleteNode()
{
    if (currentSelectedNodeId > 0) {
        deleteNode(currentSelectedNodeId);
    }
}

void LTreeWidget::onRenameNode()
{
    if (currentSelectedNodeId > 0) {
        renameNode(currentSelectedNodeId);
    }
}

void LTreeWidget::addNodeToRoot()
{
    bool ok = false;
    QString name = QInputDialog::getText(
    this,
    tr("Новый узел"),
    tr("Имя:"),
    QLineEdit::Normal,
    QString(),
    &ok
    ).trimmed();

    if (!ok) {
        return;
    }
    name = name.trimmed();
    if (name.isEmpty()) {
        return;
    }

    auto item = std::make_shared<QTreeWidgetItem>();
    item->setText(0, name);
    item->setData(0, Qt::UserRole, 0);
    const int newId = generateNodeId();
    itemMap[newId] = item;
    addTopLevelItem(item.get());
}

void LTreeWidget::addNodeToParent(int parentId)
{
    if (itemMap.find(parentId) == itemMap.end()) return;

    bool ok = false;
    QString name = QInputDialog::getText(
        this,
        tr("Новый узел"),
        tr("Имя:"),
        QLineEdit::Normal,
        QString(),
        &ok
    ).trimmed();

    if (!ok || name.isEmpty()) return;

    auto item = std::make_shared<QTreeWidgetItem>();
    item->setText(0, name);
    item->setData(0, Qt::UserRole, parentId);
    const int newId = generateNodeId();
    itemMap[newId] = item;
    itemMap[parentId]->addChild(item.get());
}

void LTreeWidget::deleteNode(int nodeId)
{
    if (itemMap.find(nodeId) == itemMap.end()) return;

    QString nodeName = itemMap[nodeId]->text(0);
    if (QMessageBox::question(this, tr("Удалить"), tr("Удалить '%1'?").arg(nodeName),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    // Получаем родителя удаляемого узла
    const int parentId = itemMap[nodeId]->data(0, Qt::UserRole).toInt();

    // Обновляем UI: перепривязываем детей в дереве
    QList<QTreeWidgetItem*> childrenToMove;
    for (auto it = itemMap.begin(); it != itemMap.end(); ++it) {
        if (it->second->data(0, Qt::UserRole).toInt() == nodeId) {
            childrenToMove.append(it->second.get());
        }
    }

    for (QTreeWidgetItem* child : childrenToMove) {
        // Удаляем из текущего родителя
        if (child->parent()) {
            child->parent()->removeChild(child);
        } else {
            takeTopLevelItem(indexOfTopLevelItem(child));
        }

        // Перепривязываем к новому родителю
        if (parentId == 0) {
            addTopLevelItem(child);
        } else if (itemMap.find(parentId) != itemMap.end()) {
            itemMap[parentId]->addChild(child);
        }

        // Обновляем данные
        child->setData(0, Qt::UserRole, parentId);
    }

    // Удаляем сам узел из UI
    if (parentId == 0) {
        takeTopLevelItem(indexOfTopLevelItem(itemMap[nodeId].get()));
    } else if (itemMap.find(parentId) != itemMap.end()) {
        itemMap[parentId]->removeChild(itemMap[nodeId].get());
    }

    // Удаляем из карты
    itemMap.erase(nodeId);
    if (currentSelectedNodeId == nodeId) {
        currentSelectedNodeId = 0;
    }
}

void LTreeWidget::renameNode(int nodeId)
{
    if (itemMap.find(nodeId) == itemMap.end()) return;

    QString current = itemMap[nodeId]->text(0);
    bool ok;
    QString name = QInputDialog::getText(this, tr("Переименовать"), tr("Имя:"),
                                         QLineEdit::Normal, current, &ok);
    if (!ok || name.isEmpty() || name == current) return;

    itemMap[nodeId]->setText(0, name);
}

int LTreeWidget::generateNodeId()
{
    return m_nextNodeId++;
}

std::vector<int> LTreeWidget::getAllLeaves(QTreeWidgetItem *item)
{
    std::vector<int> leaves;

    if (!item) {
        return leaves;
    }

    // Если у элемента нет дочерних элементов, это лист
    if (item->childCount() == 0) {
        // Находим ID этого элемента
        for (auto it = itemMap.begin(); it != itemMap.end(); ++it) {
            if (it->second.get() == item) {
                leaves.push_back(it->first);
                break;
            }
        }
    } else {
        // Рекурсивно обходим всех детей
        for (int i = 0; i < item->childCount(); ++i) {
            QTreeWidgetItem *child = item->child(i);
            std::vector<int> childLeaves = getAllLeaves(child);
            leaves.insert(leaves.end(), childLeaves.begin(), childLeaves.end());
        }
    }

    return leaves;
}
