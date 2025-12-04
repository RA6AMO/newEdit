#include <QMainWindow>
#include "ui_MainWindow.h"
#include "DBManager.h"
#include "LTreeWidget.h"
#include "memory"
#include <QDateTime>
#include <QVariantMap>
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

    std::unique_ptr<LTreeWidget> Ltree;
    std::unique_ptr<TableInteract> tableInteract;
    std::shared_ptr<apiConnection> apiConnectionPTR;

    bool tableCreater();
    bool tableFiller(const QString& tableName);
};
