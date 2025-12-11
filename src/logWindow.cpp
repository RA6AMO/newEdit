#include "logWindow.h"
#include <QSqlRecord>

LogWindow::LogWindow(std::weak_ptr<apiConnection> apiConnectionPTR, QWidget *parent)
    : QDialog(parent), apiConnectionPTR(apiConnectionPTR)
{
    setupUi(this);
    apiConnectionPTR.lock()->autoConnect();
    //this->Manager = dbManager;

    //connect(login_btn, &QPushButton::clicked, this, &LogWindow::on_login_btn_clicked);
    //connect(Clear_fields_btn, &QPushButton::clicked, this, &LogWindow::on_Clear_fields_btn_clicked);
}

LogWindow::~LogWindow()
{

}

void LogWindow::on_login_btn_clicked()
{
    QString login = lineEdit_3->text();
    QString password = lineEdit_4->text();
    //////////////////////////////////////////////////////////////
    //emit loginSuccess(); //временное решение
    //////////////////////////////////////////////////////////////
    // Проверка валидности логина и пароля
    if (!isValidInput(login, LOG) || !isValidInput(password, PAS))
    {
        showErrorMessage("Неверный логин или пароль");
        return;
    }

    // Если валидация прошла успешно, очищаем сообщение об ошибке
    label->setStyleSheet("");
    label->setText("Введите логин и пароль");

    apiConnectionPTR.lock()->connectToServer(login, password);

}

void LogWindow::on_Clear_fields_btn_clicked()
{
    lineEdit_3->clear();
    lineEdit_4->clear();
    // Очищаем сообщение об ошибке
    label->setStyleSheet("");
    label->setText("Введите логин и пароль");
    return;
}

// Функция валидации: проверяет, что строка содержит только английские буквы и цифры
bool LogWindow::isValidInput(const QString &input, int type)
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

    if(type == LOG)
    {
        if(input.length() < 3 || input.length() > 32)
        {
            return false;
        }
    }
    else if(type == PAS)
    {
        if(input.length() < 8 || input.length() > 32)
        {
            return false;
        }
    }

    return true;
}

// Функция вывода сообщения об ошибке красным цветом
void LogWindow::showErrorMessage(const QString &message)
{
    label->setStyleSheet("QLabel { color : red; }");
    label->setText(message);
}

void LogWindow::on_NewUserDialogBTN_clicked()
{
    RegistDialog dialog(apiConnectionPTR, this);
    dialog.show();
    dialog.exec();

}
