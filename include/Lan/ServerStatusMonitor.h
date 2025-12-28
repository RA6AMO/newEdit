#pragma once
#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

class ServerStatusMonitor : public QObject
{
    Q_OBJECT

public:
    explicit ServerStatusMonitor(const QString& serverBaseUrl, QObject* parent = nullptr);
    ~ServerStatusMonitor();

    void startMonitoring();
    void stopMonitoring();

    // Разовая проверка статуса сервера (можно вызвать из любого потока)
    void checkStatusOnce();

signals:
    void serverDown();
    void serverUp();

private slots:
    void performCheck();
    void onReplyFinished();
    void onTimeout();

private:
    QString serverBaseUrl;
    QNetworkAccessManager* networkManager;
    QTimer* checkTimer;
    QTimer* timeoutTimer;
    QNetworkReply* currentReply;
    bool isChecking;

    void cleanupReply();
};
