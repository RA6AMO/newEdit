#include "RegistDialog.h"
#include <QTimer>

RegistDialog::RegistDialog(std::weak_ptr<apiConnection> apiConnectionPTR, QWidget *parent)
    : QDialog(parent), apiConnectionPTR(apiConnectionPTR)
{
    setupUi(this);

    // Подключаем сигналы регистрации от apiConnection
    auto apiConn = apiConnectionPTR.lock();
    if (apiConn) {
        connect(apiConn.get(), &apiConnection::registrationSuccess,
                this, &RegistDialog::onRegistrationSuccess);
        connect(apiConn.get(), &apiConnection::registrationFailed,
                this, &RegistDialog::onRegistrationFailed);
    }
}

RegistDialog::~RegistDialog()
{

}

void RegistDialog::on_RegistrAkkBtn_3_clicked()
{
    QString login = lineEdit_regLogin->text();
    QString password = lineEdit_regPass1->text();
    QString password2 = lineEdit_regPass2->text();
    if (!isValidInput(login) || !isValidInput(password) || !isValidInput(password2))
    {
        label_error->setStyleSheet("color: red;");
        label_error->setText("Неверный формат");
        return;
    }
    if (password != password2)
    {
        label_error->setStyleSheet("color: red;");
        label_error->setText("Пароли не совпадают");
        return;
    }
    apiConnectionPTR.lock()->registerUser(login, password);
}

void RegistDialog::on_CancelAkkBtn_3_clicked()
{
    close();
}

bool RegistDialog::isValidInput(const QString &input)
{
    if (input.isEmpty())
    {
        return false;
    }

    for (const QChar &ch : input)
    {
        if (!((ch >= 'a' && ch <= 'z') ||
              (ch >= 'A' && ch <= 'Z') ||
              (ch >= '0' && ch <= '9')))
        {
            return false;
        }
    }

    return true;
}

void RegistDialog::onRegistrationSuccess()
{
    label_error->setStyleSheet("color: green;");
    label_error->setText("Регистрация успешна!");
    // Можно закрыть диалог через некоторое время или сразу
    QTimer::singleShot(1500, this, &QDialog::accept);
}

void RegistDialog::onRegistrationFailed()
{
    label_error->setStyleSheet("color: red;");
    label_error->setText("Ошибка регистрации. Попробуйте снова.");
}
