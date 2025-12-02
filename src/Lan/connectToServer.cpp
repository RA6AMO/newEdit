#include "connectToServer.h"

apiConnection::apiConnection(QString serverAddress, QString serverPort){
    this->serverAddress = serverAddress;
    this->serverPort = serverPort;

    int count = 0;
    while(!serverStatus() && count < 10){
        Sleep(1000);
        count++;
    }
    if(count == 10){
        MessageBox(NULL, "Server is not running", "Error", MB_OK | MB_ICONERROR);
        Sleep(10000);
        std::terminate();
    }
    serverBaseUrl = "http://" + serverAddress + ":" + serverPort;

    networkManager = std::make_unique<QNetworkAccessManager>();
}

bool apiConnection::serverStatus(){

    QNetworkRequest request(QUrl(serverBaseUrl + "/status"));
    QNetworkReply *reply = networkManager->get(request);

    connect(reply, &QNetworkReply::finished, this, statusDetermination);

    if(reply->error() != QNetworkReply::NoError){
        return false;
    }
    return true;
}

apiConnection::~apiConnection(){
    if(networkManager){
        networkManager->deleteLater();
    }
}

bool apiConnection::statusDetermination(){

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
    } else {
        // Ошибка сети (сервер недоступен, таймаут, DNS и т.п.)
        qDebug() << "Ошибка сети:" << reply->error()
                 << reply->errorString();
    }
    reply->deleteLater();

}
