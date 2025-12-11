#pragma once
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QDebug>
#include <QMessageBox>
#include <QThread>
#include <QString>
#include <QTimer>
#include <QJsonObject>
#include <QJsonDocument>
#include <QSettings>


#define SERVER_STATUS_CONNECTED 1
#define SERVER_STATUS_DISCONNECTED 0

class apiConnection: public QObject   // или QDialog, не важно
{
    Q_OBJECT
signals:
    void loginSuccess();
    void loginFailed();
    void registrationSuccess();
    void registrationFailed();


public:
    apiConnection(QString serverAddress, QString serverPort);
    ~apiConnection();

    bool connectToServer(QString login, QString password);

    void autoConnect();

    void registerUser(QString login, QString password);

    void serverStatusCheck();
    //bool disconnectFromServer();
    bool isConnected() const {return ServerStatus == SERVER_STATUS_CONNECTED;}
    bool isDisconnected() const {return ServerStatus == SERVER_STATUS_DISCONNECTED;}

private:
    QString serverToken;
    QString serverAddress;
    QString serverPort;
    QString serverBaseUrl;

    std::unique_ptr<QNetworkAccessManager> networkManager;

    void autoConnectResponseHandler();
    void statusDetermination();
    void loginResponseHandler();
    void registerResponseHandler();
    int ServerStatus{SERVER_STATUS_DISCONNECTED};
};
