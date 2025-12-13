#include <QMainWindow>
#include "ui_MainWindow.h"
#include "DBManager.h"
#include "LTreeWidget.h"
#include "memory"
#include <QDateTime>
#include <QVariantMap>
#include <QPointer>
#include "DataModifier.h"
#include "TableInteract.h"
#include "connectToServer.h"

class MainWindow : public QMainWindow, private Ui::MainWindow
{
    Q_OBJECT
public:
    MainWindow(std::shared_ptr<apiConnection> apiConnectionPTR, QMainWindow *parent = nullptr);
    ~MainWindow();

    std::weak_ptr<apiConnection> getApiConnection() const ;

private slots:
    void onTreeItemClicked(int nodeId, const QString &nodeName, const std::vector<int> &leaves);
    void onTreeItemDoubleClicked(int nodeId, const QString &nodeName);

private:

    // `treeWidget` создаётся в `setupUi(this)` из `MainWindow.ui`.
    // Здесь мы храним просто указатель на уже существующий виджет (без владения),
    // чтобы не создавать второй экземпляр и не ловить double-delete.
    LTreeWidget* Ltree = nullptr;
    // TableInteract владеется Qt через parent (this), поэтому используем QPointer для безопасного доступа
    QPointer<TableInteract> tableInteract;
    std::shared_ptr<apiConnection> apiConnectionPTR;

    bool tableCreater();
    bool tableFiller(const QString& tableName);
};
