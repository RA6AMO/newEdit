#include "ServerStatusMonitor.h"
#include <QDebug>

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

ServerStatusMonitor::ServerStatusMonitor(const QString& serverBaseUrl, QObject* parent)
    : QObject(parent)
    , serverBaseUrl(serverBaseUrl)
    , checkTimer(nullptr)
    , timeoutTimer(nullptr)
    , currentReply(nullptr)
    , isChecking(false)
{
    networkManager = new QNetworkAccessManager(this);

    checkTimer = new QTimer(this);
    checkTimer->setInterval(10000); // 10 секунд
    checkTimer->setSingleShot(false);
    connect(checkTimer, &QTimer::timeout, this, &ServerStatusMonitor::performCheck);

    timeoutTimer = new QTimer(this);
    timeoutTimer->setSingleShot(true);
    timeoutTimer->setInterval(5000); // 5 секунд на ответ
    connect(timeoutTimer, &QTimer::timeout, this, &ServerStatusMonitor::onTimeout);
}

ServerStatusMonitor::~ServerStatusMonitor()
{
    stopMonitoring();
    cleanupReply();
}

void ServerStatusMonitor::startMonitoring()
{
    if (!checkTimer->isActive()) {
        // Выполняем первую проверку сразу
        performCheck();
        checkTimer->start();
    }
}

void ServerStatusMonitor::stopMonitoring()
{
    if (checkTimer) {
        checkTimer->stop();
    }
    if (timeoutTimer) {
        timeoutTimer->stop();
    }
    cleanupReply();
}

void ServerStatusMonitor::checkStatusOnce()
{
    // Выполняем разовую проверку, используя ту же логику
    performCheck();
}

void ServerStatusMonitor::performCheck()
{
    // Не запускаем новый запрос, если предыдущий ещё идёт
    if (isChecking || currentReply) {
        return;
    }

    QNetworkRequest request(QUrl(serverBaseUrl + "/status"));
    currentReply = networkManager->get(request);
    isChecking = true;

    connect(currentReply, &QNetworkReply::finished, this, &ServerStatusMonitor::onReplyFinished);
    timeoutTimer->start();
}

void ServerStatusMonitor::onReplyFinished()
{
    timeoutTimer->stop();

    if (!currentReply) {
        isChecking = false;
        return;
    }

    bool serverAvailable = false;

    if (currentReply->error() == QNetworkReply::NoError) {
        int httpStatus = currentReply->attribute(
            QNetworkRequest::HttpStatusCodeAttribute
        ).toInt();

        if (httpStatus == 200) {
            serverAvailable = true;
        }
    }

    cleanupReply();
    isChecking = false;

    if (serverAvailable) {
        emit serverUp();
    } else {
        emit serverDown();
    }
}

void ServerStatusMonitor::onTimeout()
{
    if (currentReply && currentReply->isRunning()) {
        currentReply->abort();
    }

    cleanupReply();
    isChecking = false;

    emit serverDown();
}

void ServerStatusMonitor::cleanupReply()
{
    if (currentReply) {
        currentReply->disconnect();
        currentReply->deleteLater();
        currentReply = nullptr;
    }
}
