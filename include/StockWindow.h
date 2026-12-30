#pragma once
#include <QDialog>
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>
#include <functional>
class QNetworkAccessManager;
class QLabel;

class StockWindow : public QDialog {
public:
    explicit StockWindow(QWidget *parent);
    static QMap<QString,QStringList> kinds();
    static void openFor(QWidget *owner, QString key={}, int detail=0, QString section={}, QString kind={});
    void selectItem(const QString &key);
    void selectDetail(int id);
    void selectKind(const QString &section,const QString &kind);
private:
    QJsonObject data;
    QTabWidget *tabs;
    QVBoxLayout *stockLayout,*fixtureLayout,*staffLayout;
    QLabel *status;
    QNetworkAccessManager *network;
    bool pending=false;
    std::function<void()> initial;
    void send(QJsonObject request);
    void buildStock();
    void renderStock();
    void buildFixtures();
    void renderFixtures();
    void buildMachines();
    void renderMachines();
    void buildStaff();
    void renderStaff();
};
