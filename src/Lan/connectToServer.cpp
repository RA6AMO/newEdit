#include "connectToServer.h"

apiConnection::apiConnection(QString serverAddress, QString serverPort){
    this->serverAddress = serverAddress;
    this->serverPort = serverPort;

    int count = 0;
    while(ServerStatus == SERVER_STATUS_DISCONNECTED || count < 10){
        QThread::msleep(1000);
        count++;
    }
    if(count == 10){
        QMessageBox::critical(NULL, "Server is not running", "Error");
        QThread::msleep(1000);
        std::terminate();
    }
    serverBaseUrl = "http://" + serverAddress + ":" + serverPort;

    networkManager = std::make_unique<QNetworkAccessManager>();
}

void apiConnection::serverStatusCheck(){

    QNetworkRequest request(QUrl(serverBaseUrl + "/status"));
    QNetworkReply *reply = networkManager->get(request);

    connect(reply, &QNetworkReply::finished, this, &apiConnection::statusDetermination);

    if(reply->error() != QNetworkReply::NoError){
        ServerStatus = SERVER_STATUS_DISCONNECTED;
        return;
    }
    ServerStatus = SERVER_STATUS_CONNECTED;
}

void apiConnection::statusDetermination(){

    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply)
        return;

    if (reply->error() == QNetworkReply::NoError) {
        // 1) HTTP статус
        int httpStatus = reply->attribute(
            QNetworkRequest::HttpStatusCodeAttribute
        ).toInt();

        // 2) Тело ответа
        QByteArray body = reply->readAll();

        // здесь ты сам решаешь, что считать "всё хорошо":
        // например, httpStatus == 200 и в body какой‑то JSON/текст
        // ...
        ServerStatus = SERVER_STATUS_CONNECTED;
    } else {
        ServerStatus = SERVER_STATUS_DISCONNECTED;
    }
    reply->deleteLater();
}

apiConnection::~apiConnection(){
    if(networkManager){
        networkManager->deleteLater();
    }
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
                emit loginSuccess();
            } else {
                emit loginFailed();
            }
        } else {
            emit loginFailed();
        }
    } else {
        emit loginFailed();
    }

    reply->deleteLater();
}
