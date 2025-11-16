#pragma once
#include <QTreeWidget>
#include <QMainWindow>
#include <QMenu>
#include <QAction>
#include <QInputDialog>
#include <QtGlobal>
#include <vector>
#include <algorithm>
#include <map>
#include <memory>

class LTreeWidget : public QTreeWidget
{
    Q_OBJECT
public:
    explicit LTreeWidget(QWidget *parent = nullptr);
    ~LTreeWidget();

    void addNodeToRoot();
    void addNodeToParent(int parentId);
    void deleteNode(int nodeId);
    void renameNode(int nodeId);

signals:
    void itemClicked(int nodeId, const QString &nodeName, const std::vector<int> &leaves);
    void itemDoubleClicked(int nodeId, const QString &nodeName);

private slots:
    void onItemClicked(QTreeWidgetItem *item, int column);
    void onItemDoubleClicked(QTreeWidgetItem *item, int column);
    void showContextMenu(const QPoint &pos);
    void onAddChild();
    void onDeleteNode();
    void onRenameNode();

private:
    void iniTree();
    void setupContextMenu();
    std::vector<int> getAllLeaves(QTreeWidgetItem *item);
    std::map<int, std::shared_ptr<QTreeWidgetItem>> itemMap;
    QMenu *contextMenu;
    QAction *addChildAction;
    QAction *deleteAction;
    QAction *renameAction;
    QAction *addRootAction;
    int currentSelectedNodeId = 0;
    int m_nextNodeId = 1;
    int generateNodeId();
};
