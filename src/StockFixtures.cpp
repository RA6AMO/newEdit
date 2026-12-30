#include "StockWindow.h"
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QMessageBox>
#include <QSplitter>

QMap<QString,QStringList> StockWindow::kinds(){
    return {
        {"Универсальная",{"Тиски","Патроны","Кулачки","Прихваты","Призмы","Угольники","Установочные плиты","Поворотные столы","Магнитные плиты","Вакуумные плиты","Прочее"}},
        {"Специальная",{"Приспособления под детали","Специальные губки","Специальные кулачки","Специальные оправки","Кондукторы","Ложементы","Прочее"}},
        {"Комплектующие",{"Упоры","Пальцы","Опоры","Зажимные элементы","Прочее"}}
    };
}
namespace {
QString detailTitle(QJsonValue part){
    return part["part_number"].toString()+"  "+part["name"].toString();
}
const QList<QPair<QString,QString>> fields={
    {"name","Наименование *"},{"code","Обозначение"},{"inventory","Инвентарный №"},
    {"location","Где хранится"},{"manufacturer","Производитель"},{"dimensions","Габариты, мм"},
    {"weight","Масса, кг"},{"material","Материал"},{"condition","Состояние"},
    {"photo","Ссылка на фото"},{"drawing","Ссылка на чертёж"},{"model","Ссылка на 3D-модель"},{"notes","Комментарий"}
};
}
void StockWindow::buildFixtures(){
    auto bar=new QHBoxLayout;
    fixtureLayout->addLayout(bar);
    auto filter=new QLineEdit;
    filter->setObjectName("fixtureFilter");
    filter->setPlaceholderText(tr("Поиск по названию, номеру, месту хранения"));
    auto type=new QComboBox;
    type->setObjectName("fixtureType");
    type->addItem(tr("Все виды"));
    const auto groups=kinds();
    for(auto g=groups.begin();g!=groups.end();++g)
        for(auto kind:g.value()) type->addItem(g.key()+" / "+kind,QStringList{g.key(),kind});
    auto part=new QComboBox;
    part->setObjectName("fixturePart");
    part->setMaximumWidth(360);
    bar->addWidget(filter,1);
    bar->addWidget(type);
    bar->addWidget(part);
    auto t=new QTableWidget(0,7);
    t->setObjectName("fixtures");
    t->setHorizontalHeaderLabels({"Наименование","Вид","Обозначение","Инв. №","Хранение","Ед.","Для каких деталей"});
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);
    t->horizontalHeader()->setSectionResizeMode(6,QHeaderView::Stretch);
    t->verticalHeader()->hide();
    t->setAlternatingRowColors(true);
    fixtureLayout->addWidget(t);
    connect(filter,&QLineEdit::textChanged,this,[this]{renderFixtures();});
    connect(type,&QComboBox::currentIndexChanged,this,[this]{renderFixtures();});
    connect(part,&QComboBox::currentIndexChanged,this,[this]{renderFixtures();});
    auto actions=new QHBoxLayout;
    fixtureLayout->addLayout(actions);
    auto current=[t]{
        auto cell=t->item(t->currentRow(),0);
        return cell?cell->data(Qt::UserRole).toJsonObject():QJsonObject{};
    };
    for(bool edit:{false,true}){
        auto btn=new QPushButton(edit?tr("Изменить и связать с деталями"):tr("Добавить оснастку"));
        actions->addWidget(btn);
        if(edit) connect(t,&QTableWidget::cellDoubleClicked,btn,&QPushButton::click);
        connect(btn,&QPushButton::clicked,this,[=,this]{
            auto obj=edit?current():QJsonObject{};
            if(edit&&obj.isEmpty()) return;
            QDialog d(this);
            d.setWindowTitle(btn->text());
            d.resize(950,620);
            auto outer=new QVBoxLayout(&d);
            auto sides=new QHBoxLayout;
            outer->addLayout(sides);
            auto form=new QFormLayout;
            sides->addLayout(form,1);
            auto category=new QComboBox;
            category->addItems(groups.keys());
            auto kind=new QComboBox;
            auto unit=new QComboBox;
            unit->addItems({"шт.","компл."});
            form->addRow(tr("Раздел"),category);
            form->addRow(tr("Вид"),kind);
            form->addRow(tr("Учёт"),unit);
            auto refresh=[=]{kind->clear();kind->addItems(groups.value(category->currentText()));};
            connect(category,&QComboBox::currentIndexChanged,&d,refresh);
            refresh();
            auto defaults=type->currentData().toStringList();
            category->setCurrentText(obj["section"].toString(defaults.value(0,"Универсальная")));
            kind->setCurrentText(obj["kind"].toString(defaults.value(1)));
            unit->setCurrentText(obj["unit"].toString());
            QMap<QString,QLineEdit*> inputs;
            for(const auto &[key,title]:fields){
                inputs[key]=new QLineEdit(obj[key].toString());
                form->addRow(title,inputs[key]);
            }
            auto right=new QVBoxLayout;
            sides->addLayout(right,1);
            right->addWidget(new QLabel(tr("Для каких деталей подходит оснастка")));
            auto search=new QLineEdit;
            search->setPlaceholderText(tr("Обозначение или название детали"));
            right->addWidget(search);
            auto parts=new QListWidget;
            right->addWidget(parts);
            for(QJsonValue p:data["details"].toArray()){
                auto row=new QListWidgetItem(detailTitle(p),parts);
                int id=p["id"].toInt();
                row->setData(Qt::UserRole,id);
                row->setCheckState((edit?obj["details"].toArray().contains(id):part->currentData().toInt()==id)?Qt::Checked:Qt::Unchecked);
            }
            connect(search,&QLineEdit::textChanged,parts,[parts](QString q){
                for(int i=0;i<parts->count();++i) parts->item(i)->setHidden(!parts->item(i)->text().contains(q,Qt::CaseInsensitive));
            });
            auto buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
            buttons->button(QDialogButtonBox::Save)->setText(tr("Сохранить"));
            buttons->button(QDialogButtonBox::Cancel)->setText(tr("Отмена"));
            outer->addWidget(buttons);
            connect(buttons,&QDialogButtonBox::accepted,&d,[&]{
                if(inputs["name"]->text().trimmed().isEmpty()) inputs["name"]->setFocus();
                else d.accept();
            });
            connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
            if(!d.exec()) return;
            QJsonArray links;
            for(int i=0;i<parts->count();++i) if(parts->item(i)->checkState()==Qt::Checked)
                links.append(parts->item(i)->data(Qt::UserRole).toInt());
            obj["action"]="fixture";
            obj["section"]=category->currentText();
            obj["kind"]=kind->currentText();
            obj["unit"]=unit->currentText();
            obj["details"]=links;
            for(const auto &[key,title]:fields) obj[key]=inputs[key]->text().trimmed();
            send(obj);
        });
    }
    auto stock=new QPushButton(tr("Остатки и выдача"));
    actions->addWidget(stock);
    actions->addStretch();
    connect(stock,&QPushButton::clicked,this,[=,this]{
        if(!current().isEmpty()) selectItem("fixture:"+QString::number(current()["id"].toInt()));
    });
}
void StockWindow::renderFixtures(){
    auto part=findChild<QComboBox*>("fixturePart");
    QSignalBlocker block(part);
    int id=part->currentData().toInt();
    part->clear();
    part->addItem(tr("Все детали"),0);
    for(QJsonValue p:data["details"].toArray()) part->addItem(detailTitle(p),p["id"].toInt());
    part->setCurrentIndex(qMax(0,part->findData(id)));
    auto type=findChild<QComboBox*>("fixtureType")->currentData().toStringList();
    auto filter=findChild<QLineEdit*>("fixtureFilter")->text().trimmed();
    auto t=findChild<QTableWidget*>("fixtures");
    t->setRowCount(0);
    for(QJsonValue f:data["fixtures"].toArray()){
        if(!type.isEmpty()&&(f["section"]!=type[0]||f["kind"]!=type[1])) continue;
        auto links=f["details"].toArray();
        if(part->currentIndex()>0&&!links.contains(id)) continue;
        QStringList names,cells;
        for(QJsonValue link:links) names<<part->itemText(part->findData(link.toInt()));
        for(auto key:{"name","kind","code","inventory","location","unit"}) cells<<f[key].toString();
        cells<<names.join(", ");
        if(!cells.join(" ").contains(filter,Qt::CaseInsensitive)) continue;
        int r=t->rowCount();t->insertRow(r);
        for(int i=0;i<cells.size();i++) t->setItem(r,i,new QTableWidgetItem(cells[i]));
        t->item(r,0)->setData(Qt::UserRole,f.toObject());
        t->item(r,6)->setToolTip(names.join("\n"));
    }
    if(t->rowCount()) t->setCurrentCell(0,0);
}
void StockWindow::selectDetail(int id){
    tabs->setCurrentIndex(1);
    auto box=findChild<QComboBox*>("fixturePart");
    box->setCurrentIndex(box->findData(id));
}
void StockWindow::selectKind(const QString &section,const QString &kind){
    tabs->setCurrentIndex(1);
    auto box=findChild<QComboBox*>("fixtureType");
    box->setCurrentIndex(box->findData(QStringList{section,kind}));
}
