#include "logWindow.h"
#include <QApplication>
#include <QMainWindow>
#include "DBManager.h"
#include "MainWind.h"
#include <memory>

#define SERVER_ADDRESS "192.168.56.101"
#define SERVER_PORT "8080"


int main( int argc, char *argv[]) {
/*
    int a = 3;
    int b = 99;
    a += b;
    b = a - b;
    a = a-b;
*/
    QApplication app(argc, argv);

    DatabaseManager dbInit("default_connection","my_database.db");
/*
    QVariantMap userData;
    userData["login"] = "NOTADMIN";
    userData["password"] = "NOTADMIN123";
    dbInit.getModifier()->insertRecord("users", userData);
*/

    std::shared_ptr<apiConnection> apiConnectionPTR = std::make_shared<apiConnection>(SERVER_ADDRESS, SERVER_PORT);


    MainWindow mainWindow(std::move(apiConnectionPTR));
    LogWindow logWindow(mainWindow.getApiConnection());




    QObject::connect(mainWindow.getApiConnection().lock().get(), &apiConnection::loginSuccess, [&mainWindow, &logWindow](){
        mainWindow.show();
        logWindow.close();
    });

    logWindow.setWindowTitle("Logging Window");
    logWindow.show();
    //app.exec();
    return app.exec();
}
