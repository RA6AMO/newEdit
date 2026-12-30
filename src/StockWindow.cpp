#include "StockWindow.h"
#include "BranchHelp.h"
#include "adressConfig.h"
#include "Table/TableInteract.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QSettings>
#include <QLabel>
#include <QPushButton>
#include <QMessageBox>
#include <QTimer>
#include <QScreen>

StockWindow::StockWindow(QWidget *parent) : QDialog(parent),network(new QNetworkAccessManager(this))
{
    setWindowTitle(tr("Склад и оснастка"));
    setWindowFlag(Qt::WindowMaximizeButtonHint);
    resize(QSize(1280,820).boundedTo(screen()->availableSize()*0.92));
    auto layout = new QVBoxLayout(this);
    tabs = new QTabWidget;
    layout->addWidget(tabs,1);
    auto page = [this](const QString &title){
        auto widget = new QWidget;
        tabs->addTab(widget,title);
        return new QVBoxLayout(widget);
    };
    stockLayout = page(tr("Остатки и выдача"));
    fixtureLayout = page(tr("Станочная оснастка"));
    auto fixtureHelp = new QPushButton(tr("Инструкция"));
    fixtureHelp->setAutoDefault(false);
    tabs->setCornerWidget(fixtureHelp);
    fixtureHelp->hide();
    connect(tabs, &QTabWidget::currentChanged, this, [fixtureHelp](int index) {
        fixtureHelp->setVisible(index == 1);
    });
    connect(fixtureHelp, &QPushButton::clicked, this, [this] { BranchHelp::show(this, -13003); });
    staffLayout = page(tr("Сотрудники"));
    buildStock();
    buildFixtures();
    buildStaff();
    buildMachines();
    auto bottom = new QHBoxLayout;
    layout->addLayout(bottom);
    status = new QLabel;
    bottom->addWidget(status,1);
    auto reload = new QPushButton(tr("Обновить"));
    bottom->addWidget(reload);
    connect(reload,&QPushButton::clicked,this,[this]{send({{"action","list"}});});
    QTimer::singleShot(0,reload,&QPushButton::click);
}

void StockWindow::openFor(QWidget *owner, QString key, int detail, QString section, QString kind)
{
    StockWindow dialog(owner);
    dialog.initial = [&]{
        if (!key.isEmpty()) dialog.selectItem(key);
        else if (detail) dialog.selectDetail(detail);
        else if (!kind.isEmpty()) dialog.selectKind(section,kind);
    };
    dialog.exec();
    if (auto table=owner->window()->findChild<TableInteract*>()) emit table->requestEmitCurrentRange();
}

void StockWindow::send(QJsonObject request)
{
    if (pending) return;
    pending=true;
    tabs->setEnabled(false);
    status->setText(tr("Обмен с сервером…"));
    QNetworkRequest req(QUrl(QStringLiteral("http://" SERVER_ADDRESS ":" SERVER_PORT "/stock")));
    req.setTransferTimeout(25000);
    req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    req.setRawHeader("token",QSettings("App","Client").value(TOKEN_KEY).toByteArray());
    auto reply=network->post(req,QJsonDocument(request).toJson(QJsonDocument::Compact));
    connect(reply,&QNetworkReply::finished,this,[this,reply]{
        reply->deleteLater();
        pending=false;
        auto obj=QJsonDocument::fromJson(reply->readAll()).object();
        tabs->setEnabled(!data.isEmpty());
        if (reply->error() || !obj["items"].isArray()) {
            status->setText(tr("Обновите данные перед повторной операцией"));
            QMessageBox::warning(this,windowTitle(),obj["error"].toString(reply->errorString()));
            return;
        }
        data=obj;
        tabs->setEnabled(true);
        renderStock();
        renderFixtures();
        renderStaff();
        renderMachines();
        status->setText(tr("Данные обновлены"));
        if (initial) { initial(); initial={}; }
    });
}
