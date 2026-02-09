#include <QMainWindow>
#include "ui_MainWindow.h"

#include "LTreeWidget.h"
#include <QDateTime>
#include <QVariantMap>
#include <QPointer>
#include "TableInteract.h"
#include "Lan/connectToServer.h"

#define MAX_WINDOWS 4

class PageTable;

class MainWindow : public QMainWindow, private Ui::MainWindow
{
    Q_OBJECT
public:
    MainWindow(apiConnection* apiConnectionPTR, QMainWindow *parent = nullptr);
    ~MainWindow();

    apiConnection* getApiConnection() const;

    void inicialiseTable();

private:
    void openAdditionalWindow();

    static int s_openWindows;
    bool isPrimaryWindow = false;

    // `treeWidget` создаётся в `setupUi(this)` из `MainWindow.ui`.
    // Здесь мы храним просто указатель на уже существующий виджет (без владения),
    // чтобы не создавать второй экземпляр и не ловить double-delete.
    LTreeWidget* Ltree = nullptr;
    // TableInteract владеется Qt через parent (this), поэтому используем QPointer для безопасного доступа
    QPointer<TableInteract> tableInteract;
    // apiConnection живёт дольше окон (parent в main), поэтому владение не здесь.
    QPointer<apiConnection> apiConnectionPTR;

    // Контроллер пагинации (page/rows/total) и синхронизация spinBox/lineEdit.
    QPointer<PageTable> pageTable;

    bool tableCreater();
    bool tableFiller(const QString& tableName);
};
