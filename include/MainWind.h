#include <QMainWindow>
#include "ui_MainWindow.h"

#include "LTreeWidget.h"
#include <QDateTime>
#include <QVariantMap>
#include <QPointer>
#include "Table/DrillDownRequest.h"
#include "TableInteract.h"
#include "Lan/connectToServer.h"

#define MAX_WINDOWS 4

class PageTable;
class QProgressBar;
class QPushButton;
class QCloseEvent;

class MainWindow : public QMainWindow, private Ui::MainWindow
{
    Q_OBJECT
public:
    MainWindow(apiConnection* apiConnectionPTR, QMainWindow *parent = nullptr);
    ~MainWindow();

    apiConnection* getApiConnection() const;

    void inicialiseTable();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void openAdditionalWindow();
    void openKanbanWindow();
    void openDrillDownWindow(const DrillDownRequest &request);
    void updateBranchHelpButton(int nodeId);
    void setBlueprintUploadBusy(bool busy);
    void setTechProcessFilesUploadBusy(bool busy);
    void setTechProcessFilesEditUploadBusy(bool busy);
    void setBlueprintDownloadBusy(bool busy);
    void setTechProcessFilesDownloadBusy(bool busy);
    void setBlueprintUpdateUploadBusy(bool busy);
    void updateBlueprintUploadProgress(qint64 sent, qint64 total);
    void updateTechProcessFilesUploadProgress(qint64 sent, qint64 total);
    void updateTechProcessFilesEditUploadProgress(qint64 sent, qint64 total);
    void updateBlueprintDownloadProgress(qint64 sent, qint64 total);
    void updateTechProcessFilesDownloadProgress(qint64 received, qint64 total);
    void updateBlueprintUpdateUploadProgress(qint64 sent, qint64 total);
    void resetBlueprintUploadUi();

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
    QPointer<QProgressBar> m_progressBarMain;
    QPointer<QPushButton> m_branchHelpButton;
    int m_currentBranchNodeId = 0;
    bool m_blueprintUploadBusyCursorOwned = false;
    bool m_blueprintUploadBusy = false;
    bool m_techProcessFilesUploadBusy = false;
    bool m_techProcessFilesEditUploadBusy = false;
    bool m_blueprintDownloadBusy = false;
    bool m_techProcessFilesDownloadBusy = false;
    bool m_blueprintUpdateUploadBusy = false;

    bool tableCreater();
    bool tableFiller(const QString& tableName);
};
