#include <QMainWindow>
#include "ui_MainWindow.h"
#include "DBManager.h"
#include "LTreeWidget.h"
#include "memory"
#include <QDateTime>
#include <QVariantMap>
#include "DataModifier.h"
#include "TableInteract.h"

class MainWindow : public QMainWindow, private Ui::MainWindow
{
    Q_OBJECT
public:
    MainWindow(DatabaseManager *dbInit, QMainWindow *parent = nullptr);
    ~MainWindow();

private slots:
    void onTreeItemClicked(int nodeId, const QString &nodeName, const std::vector<int> &leaves);
    void onTreeItemDoubleClicked(int nodeId, const QString &nodeName);

private:
    DatabaseManager *dbMan;
    std::unique_ptr<LTreeWidget> Ltree;
    std::unique_ptr<TableInteract> tableInteract;

    bool tableCreater();
    bool tableFiller(const QString& tableName);
};
