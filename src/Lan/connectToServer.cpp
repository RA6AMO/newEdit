#include "connectToServer.h"

#include "ServerStatusMonitor.h"

#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QThread>
#include <QUrl>
#include <QVBoxLayout>
apiConnection::apiConnection(QString serverAddress, QString serverPort, QObject* parent)
    : QObject(parent)
{
    this->serverAddress = serverAddress;
    this->serverPort = serverPort;
    serverBaseUrl = "http://" + serverAddress + ":" + serverPort;

    networkManager = new QNetworkAccessManager(this);

    // Создаём поток для мониторинга сервера
    monitorThread = new QThread(this);
    monitor = new ServerStatusMonitor(serverBaseUrl);
    monitor->moveToThread(monitorThread);

    // Подключаем сигналы монитора
    connect(monitor, &ServerStatusMonitor::serverDown, this, &apiConnection::onServerDown, Qt::QueuedConnection);
    connect(monitor, &ServerStatusMonitor::serverUp, this, &apiConnection::onServerUp, Qt::QueuedConnection);

    // Запускаем поток и мониторинг
    monitorThread->start();
    QMetaObject::invokeMethod(monitor, &ServerStatusMonitor::startMonitoring, Qt::QueuedConnection);
}

void apiConnection::serverStatusCheck(){
    // Используем монитор для разовой проверки статуса
    // Монитор уже обновляет ServerStatus через сигналы onServerUp/onServerDown
    if (monitor) {
        QMetaObject::invokeMethod(monitor, &ServerStatusMonitor::checkStatusOnce, Qt::QueuedConnection);
    }
}

apiConnection::~apiConnection(){
    // Останавливаем мониторинг и поток
    if (monitor) {
        QMetaObject::invokeMethod(monitor, &ServerStatusMonitor::stopMonitoring, Qt::QueuedConnection);
        monitor->deleteLater();
    }
    if (monitorThread) {
        monitorThread->quit();
        monitorThread->wait(3000); // Ждём до 3 секунд
        if (monitorThread->isRunning()) {
            monitorThread->terminate();
            monitorThread->wait(1000);
        }
    }

    // Закрываем модальное окно, если открыто
    closeServerDownDialog();
    // networkManager — дочерний QObject (parent=this), удалится автоматически.
}

bool apiConnection::connectToServer(QString login, QString password){
    // Формируем JSON с логином и паролем
    QJsonObject jsonObject;
    jsonObject["login"] = login;
    jsonObject["password"] = password;

    QJsonDocument jsonDoc(jsonObject);
    QByteArray jsonData = jsonDoc.toJson();

    // Создаем POST запрос на эндпоинт /login
    QNetworkRequest request(QUrl(serverBaseUrl + "/login"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkReply *reply = networkManager->post(request, jsonData);

    // Подключаем обработчик ответа
    connect(reply, &QNetworkReply::finished, this, &apiConnection::loginResponseHandler);

    return true; // Запрос отправлен, результат будет обработан асинхронно
}

void apiConnection::loginResponseHandler(){
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply)
        return;

    if (reply->error() == QNetworkReply::NoError) {
        // Проверяем HTTP статус
        int httpStatus = reply->attribute(
            QNetworkRequest::HttpStatusCodeAttribute
        ).toInt();

        if (httpStatus == 200) {
            // Читаем тело ответа
            QByteArray body = reply->readAll();

            // Парсим JSON ответ
            QJsonDocument jsonDoc = QJsonDocument::fromJson(body);
            QJsonObject jsonObj = jsonDoc.object();

            // Извлекаем токен
            if (jsonObj.contains("token")) {
                serverToken = jsonObj["token"].toString();

            // Если токен получен, испускаем сигнал успеха
            if (!serverToken.isEmpty()) {

                QSettings settings("App", "Client");
                settings.setValue("auth/token", serverToken);
                settings.sync();
                emit loginSuccess();
            }
            else {
                emit loginFailed();
            }
        }
        else {
            emit loginFailed();
        }
    }
    else {
        emit loginFailed();
    }

    reply->deleteLater();
    }
}


void apiConnection::registerUser(QString login, QString password){
    // Формируем JSON с логином и паролем
    QJsonObject jsonObject;
    jsonObject["login"] = login;
    jsonObject["password"] = password;

    QJsonDocument jsonDoc(jsonObject);
    QByteArray jsonData = jsonDoc.toJson();

    // Создаем POST запрос на эндпоинт /register
    QNetworkRequest request(QUrl(serverBaseUrl + "/register"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkReply *reply = networkManager->post(request, jsonData);

    // Подключаем обработчик ответа
    connect(reply, &QNetworkReply::finished, this, &apiConnection::registerResponseHandler);
}

void apiConnection::registerResponseHandler(){
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply)
        return;

    if (reply->error() == QNetworkReply::NoError) {
        // Проверяем HTTP статус
        int httpStatus = reply->attribute(
            QNetworkRequest::HttpStatusCodeAttribute
        ).toInt();

        if (httpStatus == 200) {
            // Читаем тело ответа
            QByteArray body = reply->readAll();

            // Парсим JSON ответ
            QJsonDocument jsonDoc = QJsonDocument::fromJson(body);
            QJsonObject jsonObj = jsonDoc.object();

            int userId;
            // Извлекаем токен (если сервер возвращает токен при регистрации)
            if (jsonObj.contains("user_id")) {
                userId = jsonObj["user_id"].toInt();
            }

            // Если токен получен, испускаем сигнал успеха
            if (userId != 0) {
                emit registrationSuccess();
            }
            else {
                emit registrationFailed();
            }
        }
        else {
            emit registrationFailed();
        }
    }
    else {
        emit registrationFailed();
    }

    reply->deleteLater();
}

void apiConnection::autoConnect(){
    QSettings settings("App", "Client");
    QVariant tokenVariant = settings.value("auth/token");

    if (!tokenVariant.isValid()) {
        return;
    }

    QString serverToken = tokenVariant.toString();
    if (serverToken.isEmpty()) {
        return;
    }

    QJsonObject jsonObject;
    jsonObject["token"] = serverToken;

    QJsonDocument jsonDoc(jsonObject);
    QByteArray jsonData = jsonDoc.toJson();

    QNetworkRequest request(QUrl(serverBaseUrl + "/autoConnect"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkReply *reply = networkManager->post(request, jsonData);

    connect(reply, &QNetworkReply::finished, this, &apiConnection::autoConnectResponseHandler);
}

void apiConnection::autoConnectResponseHandler(){
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply)
        return;

    if (reply->error() == QNetworkReply::NoError) {
        // Проверяем HTTP статус
        int httpStatus = reply->attribute(
            QNetworkRequest::HttpStatusCodeAttribute
        ).toInt();

        // Если статус не 401, стираем токен из памяти
        if (httpStatus == 401) {
            QSettings settings("App", "Client");
            settings.remove("auth/token");
            settings.sync();
        }

        // Если статус 200, вызываем loginSuccess
        if (httpStatus == 200) {
            emit loginSuccess();
        }
    }

    reply->deleteLater();
}

void apiConnection::onServerDown()
{
    ServerStatus = SERVER_STATUS_DISCONNECTED;
    showServerDownDialog();
}

void apiConnection::onServerUp()
{
    ServerStatus = SERVER_STATUS_CONNECTED;
    closeServerDownDialog();
}

void apiConnection::showServerDownDialog()
{
    // Если диалог уже показан, не создаём новый
    if (serverDownDialog && serverDownDialog->isVisible()) {
        return;
    }

    // Создаём модальное окно, которое нельзя закрыть
    serverDownDialog = new UnclosableServerDialog(nullptr);
    serverDownDialog->setWindowTitle("Сервер недоступен");
    serverDownDialog->setMinimumSize(400, 150);

    QVBoxLayout* layout = new QVBoxLayout(serverDownDialog);

    QLabel* messageLabel = new QLabel("Сервер недоступен. Пожалуйста, дождитесь восстановления соединения.", serverDownDialog);
    messageLabel->setWordWrap(true);
    messageLabel->setAlignment(Qt::AlignCenter);

    layout->addWidget(messageLabel);
    layout->setAlignment(Qt::AlignCenter);

    serverDownDialog->setLayout(layout);
    serverDownDialog->show();
}

void apiConnection::closeServerDownDialog()
{
    if (serverDownDialog && serverDownDialog->isVisible()) {
        serverDownDialog->forceClose();
        serverDownDialog->deleteLater();
        serverDownDialog = nullptr;
    }
}
