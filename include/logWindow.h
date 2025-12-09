#pragma once
#include <QWidget>
#include <QMainWindow>
#include "Lan/connectToServer.h"
#include "ui_login.h"
#include "connectToServer.h"
#include <memory>
#include "RegistDialog.h"
//#include "DBConnection.h"

#define LOG 0
#define PAS 1

class apiConnection;

class LogWindow : public QDialog, private Ui::Login
{
    Q_OBJECT
public:
    LogWindow(std::weak_ptr<apiConnection> apiConnectionPTR, QWidget *parent = nullptr);
    ~LogWindow();

signals:
    void loginSuccess();

private slots:
    void on_login_btn_clicked();
    void on_Clear_fields_btn_clicked();
    void on_NewUserDialogBTN_clicked();

private:
    std::weak_ptr<apiConnection> apiConnectionPTR;


    bool isValidInput(const QString &input, int type);
    void showErrorMessage(const QString &message);
};
