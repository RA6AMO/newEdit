#pragma once
#include <QDialog>
#include <QMainWindow>
#include "Lan/connectToServer.h"
#include "ui_RegistrationWind.h"
#include <memory>
//#include "DBConnection.h"

class apiConnection;

class RegistDialog : public QDialog, private Ui::Register
{
    Q_OBJECT
public:
    RegistDialog(std::weak_ptr<apiConnection> apiConnectionPTR, QWidget *parent = nullptr);
    ~RegistDialog();

signals:
    void registrationSuccess();

private slots:
    void on_RegistrAkkBtn_3_clicked();
    void on_CancelAkkBtn_3_clicked();
    void onRegistrationSuccess();
    void onRegistrationFailed();

private:
    std::weak_ptr<apiConnection> apiConnectionPTR;
    //DBConnection *Connection;

    // Функции валидации
    bool isValidInput(const QString &input);
   // void showErrorMessage(const QString &message);
};
