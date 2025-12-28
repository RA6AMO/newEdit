#pragma once
#include <QObject>
#include <QString>
#include <QPointer>
#include <QDialog>
#include <QCloseEvent>

class QNetworkAccessManager;
class QThread;
class ServerStatusMonitor;


#define SERVER_STATUS_CONNECTED 1
#define SERVER_STATUS_DISCONNECTED 0

// Диалог, который нельзя закрыть пользователю
class UnclosableServerDialog : public QDialog
{
    Q_OBJECT
public:
    explicit UnclosableServerDialog(QWidget* parent = nullptr) : QDialog(parent), allowClose(false)
    {
        setWindowFlags(Qt::Dialog | Qt::WindowTitleHint | Qt::CustomizeWindowHint);
        setModal(true);
    }

    // Позволяет программно закрыть диалог
    void forceClose()
    {
        allowClose = true;
        accept();
    }

protected:
    void closeEvent(QCloseEvent* event) override
    {
        // Игнорируем попытки закрыть окно, если не разрешено программно
        if (!allowClose) {
            event->ignore();
        } else {
            QDialog::closeEvent(event);
        }
    }

private:
    bool allowClose;
};

class apiConnection: public QObject   // или QDialog, не важно
{
    Q_OBJECT
signals:
    void loginSuccess();
    void loginFailed();
    void registrationSuccess();
    void registrationFailed();


public:
    apiConnection(QString serverAddress, QString serverPort, QObject* parent = nullptr);
    ~apiConnection();

    bool connectToServer(QString login, QString password);

    void autoConnect();

    void registerUser(QString login, QString password);

    void serverStatusCheck();
    //bool disconnectFromServer();
    bool isConnected() const {return ServerStatus? true : false;}

private slots:
    void onServerDown();
    void onServerUp();

private:
    QString serverToken;
    QString serverAddress;
    QString serverPort;
    QString serverBaseUrl;

    // QNetworkAccessManager — QObject. Владение отдаём Qt через parent=this.
    QNetworkAccessManager* networkManager = nullptr;

    // Мониторинг сервера в отдельном потоке
    QThread* monitorThread;
    ServerStatusMonitor* monitor;
    QPointer<UnclosableServerDialog> serverDownDialog;

    void autoConnectResponseHandler();
    void loginResponseHandler();
    void registerResponseHandler();
    void showServerDownDialog();
    void closeServerDownDialog();
    int ServerStatus{SERVER_STATUS_DISCONNECTED};
};
