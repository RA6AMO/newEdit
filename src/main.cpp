#include "logWindow.h"
#include <QApplication>
#include <QMainWindow>
#include "MainWind.h"
#include "adressConfig.h"



int main( int argc, char *argv[]) {
/*
    int a = 3;
    int b = 99;
    a += b;
    b = a - b;
    a = a-b;
*/



    QApplication app(argc, argv);



    // apiConnection — QObject, владение отдаём QApplication (удалится автоматически при завершении).
    apiConnection* apiConnectionPTR = new apiConnection(SERVER_ADDRESS, SERVER_PORT, &app);


    MainWindow mainWindow(apiConnectionPTR);
    LogWindow logWindow(mainWindow.getApiConnection());




    QObject::connect(apiConnectionPTR, &apiConnection::loginSuccess, [&mainWindow, &logWindow](){
        mainWindow.show();
        logWindow.close();
        mainWindow.inicialiseTable();
    });

    logWindow.setWindowTitle("Logging Window");
    logWindow.show();
    //app.exec();
    return app.exec();
}
