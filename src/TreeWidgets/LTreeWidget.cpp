#include "ToolRelations.h"
#include "StockWindow.h"
#include "LTreeWidget.h"
#include "Domain/CutterTypeRegistry.h"

#include <QHeaderView>
#include <QIcon>
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>

QIcon toolIcon(int id);
QIcon fixtureIcon(const QString &kind);

struct TreeStruct
{
    QString name;
    int parent_id;
    int id;
};

namespace {

constexpr int kInstrumentRootNodeId = 10000;
constexpr int kToolingRootNodeId = -13000;
constexpr int kInstrumentToolingNodeId = -13002;
constexpr int kShrinkFitHolderNodeId = 21004;
constexpr int kToolingInterfacesGroupNodeId = -13001;
constexpr int kTurningToolsGroupNodeId = -12000;

bool isTurningCatalogRoot(const InstrumentCatalogRootEntry &entry)
{
    return entry.tableName == QStringLiteral("turning_holder_catalog")
        || entry.tableName == QStringLiteral("turning_insert_catalog");
}

bool isToolingCatalogRoot(const InstrumentCatalogRootEntry &entry)
{
    return entry.tableName == QStringLiteral("spindle_tool_holder_catalog")
        || entry.tableName == QStringLiteral("spindle_collet_catalog")
        || entry.tableName == QStringLiteral("spindle_arbor_catalog")
        || entry.tableName == QStringLiteral("spindle_adapter_catalog");
}

class TreeVisualDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        if (index.model()->hasChildren(index)
            && !(option.state & (QStyle::State_Selected | QStyle::State_MouseOver))) {
            painter->fillRect(option.rect, QColor(index.parent().isValid() ? "#EFF4F9" : "#DDE8F2"));
        }
        QStyledItemDelegate::paint(painter, option, index);
    }

protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (!index.model()->hasChildren(index)) return;

        const bool root = !index.parent().isValid();
        option->font.setWeight(root ? QFont::Bold : QFont::DemiBold);
        option->fontMetrics = QFontMetrics(option->font);
        option->palette.setColor(QPalette::Text, QColor("#183B5B"));
    }
};

} // namespace

std::vector<TreeStruct> buildTreeNodes()
{
    std::vector<TreeStruct> nodes = {
        {"Инструменты", 0, kInstrumentRootNodeId},
        {"Оснастка", 0, kToolingRootNodeId},
        {"Инструментальная", kToolingRootNodeId, kInstrumentToolingNodeId},
        {"Станочная", kToolingRootNodeId, -13003},
        {"Связи инструмента", 0, kToolingInterfacesGroupNodeId},
        {"Подбор и связи", kToolingInterfacesGroupNodeId, -13004},
        {"Интерфейсы", kToolingInterfacesGroupNodeId, 19},
        {"Входы и выходы", kToolingInterfacesGroupNodeId, 20},
        {"Детали", 0, 3},
        {"Чертежи", 0, 4},
        {"Техпроцессы", 0, 5},
        {"Версии техпроцессов", 5, 6}
    };

    int nextId = -14000;
    const auto groups = StockWindow::kinds();
    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        const int group = nextId--;
        nodes.push_back({it.key(),-13003,group});
        for (const auto &kind : it.value()) nodes.push_back({kind,group,nextId--});
    }
    const auto &catalogRoots = instrumentCatalogRootEntries();
    nodes.reserve(nodes.size()
                  + 1
                  + static_cast<std::size_t>(catalogRoots.size())
                  + static_cast<std::size_t>(cutterTypeRegistryEntries().size()));
    bool turningGroupInserted = false;
    for (const InstrumentCatalogRootEntry &entry : catalogRoots) {
        int parentId = kInstrumentRootNodeId;
        if (entry.nodeId == 18) {
            nodes.push_back({"Инструмент и пластины",kToolingInterfacesGroupNodeId,18});
            continue;
        }
        if (isToolingCatalogRoot(entry)) {
            parentId = kInstrumentToolingNodeId;
        } else if (isTurningCatalogRoot(entry)) {
            if (!turningGroupInserted) {
                nodes.push_back({QStringLiteral("Токарный инструмент"),
                                 kInstrumentRootNodeId,
                                 kTurningToolsGroupNodeId});
                turningGroupInserted = true;
            }
            parentId = kTurningToolsGroupNodeId;
        }
        nodes.push_back({entry.treeTitleRu, parentId, entry.nodeId});
    }

    const auto &cutterEntries = cutterTypeRegistryEntries();
    for (const CutterTypeRegistryEntry &entry : cutterEntries) {
        // Отдельная ветка в навигации. В реестре термопатроны остаются типом патрона.
        const int parentId = entry.nodeId == kShrinkFitHolderNodeId
            ? kInstrumentToolingNodeId : entry.parentNodeId;
        nodes.push_back({entry.treeTitleRu, parentId, entry.nodeId});
    }

    return nodes;
}

LTreeWidget::LTreeWidget(QWidget *parent) : QTreeWidget(parent)
{
    setItemDelegate(new TreeVisualDelegate(this));
    setMouseTracking(true);
    //setupContextMenu();
    iniTree();

    setHeaderHidden(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    setTextElideMode(Qt::ElideNone);
    if (QHeaderView *treeHeader = header()) {
        treeHeader->setStretchLastSection(false);
        treeHeader->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    }
    resizeColumnToContents(0);
    // Подключаем сигналы
    connect(this, &QTreeWidget::itemClicked, this, &LTreeWidget::onItemClicked);
    connect(this, &QTreeWidget::itemDoubleClicked, this, &LTreeWidget::onItemDoubleClicked);
    //connect(this, &QTreeWidget::customContextMenuRequested, this, &LTreeWidget::showContextMenu);

    // Включаем контекстное меню
    //setContextMenuPolicy(Qt::CustomContextMenu);
}

LTreeWidget::~LTreeWidget()
{
}

void LTreeWidget::drawBranches(QPainter *painter, const QRect &rect,
                               const QModelIndex &index) const
{
    QTreeWidget::drawBranches(painter, rect, index);
    painter->save();
    painter->setPen(QColor("#B4C7D8"));
    int x = rect.right() + 1 - indentation() / 2;
    for (auto parent = index.parent(); parent.isValid(); parent = parent.parent()) {
        x -= indentation();
        painter->drawLine(x, rect.top(), x, rect.bottom());
    }
    if (model()->hasChildren(index)) {
        const QColor accent(index.parent().isValid() ? "#88A8C4" : "#316A99");
        painter->fillRect(rect.right() - 1, rect.top() + 2, 2, rect.height() - 4, accent);
    }
    painter->restore();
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

    const std::vector<TreeStruct> treeNodes = buildTreeNodes();

    int maxId = 0;

    // Сначала создаем все элементы
    for (const auto &node : treeNodes) {
        auto *item = new QTreeWidgetItem();
        item->setText(0, node.name);
        item->setIcon(0, node.id <= -14000 ? fixtureIcon(node.name) : toolIcon(node.id));
        if (node.id==-13004) item->setToolTip(0,tr("Выбрать инструмент, посмотреть и добавить связи"));
        item->setData(0, ParentIdRole, node.parent_id); // ID родителя
        item->setData(0, NodeIdRole, node.id);          // ID самого узла
        itemMap[node.id] = item;
        if (node.id > maxId) {
            maxId = node.id;
        }
    }

    // Затем строим иерархию
    for (const auto &node : treeNodes) {
        if (node.parent_id == 0) {
            addTopLevelItem(itemMap[node.id]);
        } else if (itemMap.find(node.parent_id) != itemMap.end()) {
            itemMap[node.parent_id]->addChild(itemMap[node.id]);
        }
    }

    setRootIsDecorated(true);
    m_nextNodeId = maxId + 1;
    resizeColumnToContents(0);
}

void LTreeWidget::onItemClicked(QTreeWidgetItem *item, int column)
{
    if (!item || column < 0) return;

    const int nodeId = item->data(0, NodeIdRole).toInt();

    if (nodeId == -13004) { showToolRelations(this); return; }
    if (nodeId <= -14000 && item->childCount()==0) {
        StockWindow::openFor(this,{},0,item->parent()->text(0),item->text(0));
        return;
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

    const int nodeId = item->data(0, NodeIdRole).toInt();

    if (nodeId > 0) {
        emit itemDoubleClicked(nodeId, item->text(column));
    }
}

void LTreeWidget::showContextMenu(const QPoint &pos)
{
    QTreeWidgetItem *item = itemAt(pos);

    if (item) {
        // Клик по элементу - показываем меню для элемента
        currentSelectedNodeId = item->data(0, NodeIdRole).toInt();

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

    auto *item = new QTreeWidgetItem();
    item->setText(0, name);
    item->setData(0, ParentIdRole, 0);
    const int newId = generateNodeId();
    item->setData(0, NodeIdRole, newId);
    itemMap[newId] = item;
    addTopLevelItem(item);
    resizeColumnToContents(0);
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

    auto *item = new QTreeWidgetItem();
    item->setText(0, name);
    item->setData(0, ParentIdRole, parentId);
    const int newId = generateNodeId();
    item->setData(0, NodeIdRole, newId);
    itemMap[newId] = item;
    itemMap[parentId]->addChild(item);
    resizeColumnToContents(0);
}

void LTreeWidget::deleteNode(int nodeId)
{
    if (itemMap.find(nodeId) == itemMap.end()) return;

    QTreeWidgetItem *nodeItem = itemMap[nodeId];
    QString nodeName = nodeItem->text(0);
    if (QMessageBox::question(this, tr("Удалить"), tr("Удалить '%1'?").arg(nodeName),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    // Получаем родителя удаляемого узла
    const int parentId = nodeItem->data(0, ParentIdRole).toInt();

    // Обновляем UI: перепривязываем детей в дереве
    QList<QTreeWidgetItem*> childrenToMove;
    for (auto it = itemMap.begin(); it != itemMap.end(); ++it) {
        if (it->second && it->second->data(0, ParentIdRole).toInt() == nodeId) {
            childrenToMove.append(it->second);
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
        child->setData(0, ParentIdRole, parentId);
    }

    // Удаляем сам узел из UI
    if (nodeItem->parent()) {
        nodeItem->parent()->removeChild(nodeItem);
        delete nodeItem;
    } else {
        QTreeWidgetItem *taken = takeTopLevelItem(indexOfTopLevelItem(nodeItem));
        delete taken;
    }

    // Удаляем из карты
    itemMap.erase(nodeId);
    if (currentSelectedNodeId == nodeId) {
        currentSelectedNodeId = 0;
    }
    resizeColumnToContents(0);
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
    resizeColumnToContents(0);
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
        const int nodeId = item->data(0, NodeIdRole).toInt();
        if (nodeId > 0) {
            leaves.push_back(nodeId);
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
