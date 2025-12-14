#pragma once
#include <QWidget>
#include <QMainWindow>
#include <QPointer>
#include "Lan/connectToServer.h"
#include "ui_login.h"
#include "RegistDialog.h"
//#include "DBConnection.h"

#define LOG 0
#define PAS 1

class apiConnection;

class LogWindow : public QDialog, private Ui::Login
{
    Q_OBJECT
public:
    LogWindow(apiConnection* apiConnectionPTR, QWidget *parent = nullptr);
    ~LogWindow();

signals:
    void loginSuccess();

private slots:
    void on_login_btn_clicked();
    void on_Clear_fields_btn_clicked();
    void on_NewUserDialogBTN_clicked();

private:
    QPointer<apiConnection> apiConnectionPTR;


    bool isValidInput(const QString &input, int type);
    void showErrorMessage(const QString &message);
};
