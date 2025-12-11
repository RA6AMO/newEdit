#include "connectToServer.h"

apiConnection::apiConnection(QString serverAddress, QString serverPort){
    this->serverAddress = serverAddress;
    this->serverPort = serverPort;
    serverBaseUrl = "http://" + serverAddress + ":" + serverPort;

    networkManager = std::make_unique<QNetworkAccessManager>();

    serverStatusCheck();
}

void apiConnection::serverStatusCheck(){

    QNetworkRequest request(QUrl(serverBaseUrl + "/status"));
    QNetworkReply *reply = networkManager->get(request);

    // Таймер для таймаута ответа сервера
    QTimer *timeoutTimer = new QTimer(reply);
    timeoutTimer->setSingleShot(true);
    timeoutTimer->setInterval(5000); // 5 секунд на ответ

    // Когда ответ пришёл — останавливаем таймер и разбираем результат
    connect(reply, &QNetworkReply::finished,
            timeoutTimer, &QTimer::stop);
    connect(reply, &QNetworkReply::finished,
            this, &apiConnection::statusDetermination);

    // Обработка таймаута: если по истечении времени запрос всё ещё идёт — обрываем
    connect(timeoutTimer, &QTimer::timeout, this, [this, reply]() {
        if (reply->isRunning()) {
            reply->abort();
            ServerStatus = SERVER_STATUS_DISCONNECTED;
            QMessageBox::critical(nullptr, "Server is not running", "Error");
            std::terminate();
        }
    });

    timeoutTimer->start();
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
