#include "StockWindow.h"
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QDateTime>
#include <QSplitter>

namespace {
QTableWidget *grid(QWidget *parent,QString name,QStringList headers){
    auto t=new QTableWidget(0,headers.size(),parent);
    t->setObjectName(name);
    t->setHorizontalHeaderLabels(headers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);
    t->verticalHeader()->hide();
    t->setAlternatingRowColors(true);
    return t;
}
void appendRow(QTableWidget *t,QStringList values,QJsonObject value={}){
    int row=t->rowCount(); t->insertRow(row);
    for(int col=0;col<values.size();++col) t->setItem(row,col,new QTableWidgetItem(values[col]));
    t->item(row,0)->setData(Qt::UserRole,value);
}
QJsonObject selected(QTableWidget *t){
    auto item=t->item(t->currentRow(),0);
    return item?item->data(Qt::UserRole).toJsonObject():QJsonObject{};
}
QString place(QString name,QString machine){
    if(name.isEmpty()) return machine.isEmpty()?QStringLiteral("Не распределено"):machine;
    return machine.isEmpty()?name:name+" • "+machine;
}
const QMap<QString,QString> operations={{"issue","Выдать"},{"return","Вернуть"},{"receive","Оприходовать"},{"transfer","Передать"},{"writeoff","Списать"}};
}

void StockWindow::buildMachines(){
    auto page=new QWidget;
    auto layout=new QVBoxLayout(page);
    tabs->addTab(page,tr("Станки"));
    auto table=grid(page,"machines",{"Название и номер станка","ID"});
    layout->addWidget(table);
    auto buttons=new QHBoxLayout;
    layout->addLayout(buttons);
    for(bool edit:{false,true}){
        auto button=new QPushButton(edit?tr("Изменить станок"):tr("Добавить станок"));
        buttons->addWidget(button);
        connect(button,&QPushButton::clicked,this,[=,this]{
            auto m=edit?selected(table):QJsonObject{};
            if(edit && m.isEmpty()) return;
            bool ok;
            auto name=QInputDialog::getText(this,button->text(),tr("Название и номер"),QLineEdit::Normal,m["name"].toString(),&ok).trimmed();
            if(ok&&!name.isEmpty()) send({{"action","machine"},{"id",m["id"].toInt()},{"name",name}});
        });
    }
    buttons->addStretch();
}
void StockWindow::renderMachines(){
    auto t=findChild<QTableWidget*>("machines");
    t->setRowCount(0);
    for(QJsonValue m:data["machines"].toArray()) appendRow(t,{m["name"].toString(),QString::number(m["id"].toInt())},m.toObject());
    if(t->rowCount()) t->selectRow(0);
}

void StockWindow::buildStock(){
    auto search=new QLineEdit;
    search->setObjectName("stockSearch");
    search->setPlaceholderText(tr("Поиск по названию, категории или глобальному ID"));
    stockLayout->addWidget(search);
    auto split=new QSplitter(Qt::Vertical);
    stockLayout->addWidget(split);
    auto items=grid(split,"balances",{"Позиция","Категория","ID","На складе","В работе","Ед."});
    auto lower=new QWidget(split);
    auto layout=new QVBoxLayout(lower);
    layout->setContentsMargins(0,0,0,0);
    auto actions=new QHBoxLayout;
    layout->addLayout(actions);
    auto holdings=grid(lower,"holdings",{"Сотрудник / станок","Количество"});
    layout->addWidget(holdings);
    layout->addWidget(new QLabel(tr("История выбранной позиции")));
    auto history=grid(lower,"history",{"Операция","Дата","Кол-во","Откуда","Куда","Комментарий"});
    layout->addWidget(history);
    split->setSizes({330,360});
    connect(search,&QLineEdit::textChanged,this,[this]{renderStock();});
    connect(items,&QTableWidget::currentCellChanged,this,[=,this]{
        holdings->setRowCount(0);
        history->setRowCount(0);
        auto key=selected(items)["key"].toString();
        QMap<int,QString> names;
        for(QJsonValue e:data["employees"].toArray()) names[e["id"].toInt()]=e["name"].toString();
        for(QJsonValue h:data["holdings"].toArray()) if(h["key"]==key)
            appendRow(holdings,{place(names.value(h["employee_id"].toInt()),h["machine"].toString()),QString::number(h["qty"].toInt())},h.toObject());
        for(QJsonValue m:data["history"].toArray()) if(m["key"]==key){
            auto time=QDateTime::fromString(m["at"].toString(),Qt::ISODate).toLocalTime();
            appendRow(history,{operations.value(m["action"].toString()),time.toString("dd.MM.yyyy HH:mm"),QString::number(m["qty"].toInt()),
                place(m["from_name"].toString(),m["from_machine"].toString()),place(m["to_name"].toString(),m["to_machine"].toString()),m["notes"].toString()});
        }
    });
    for(auto op:operations.keys()){
        auto button=new QPushButton(operations[op]);
        actions->addWidget(button);
        connect(button,&QPushButton::clicked,this,[=,this]{
            auto item=selected(items);
            if(item.isEmpty()) return;
            QDialog dialog(this);
            dialog.setWindowTitle(button->text());
            QFormLayout form(&dialog);
            form.addRow(new QLabel(item["name"].toString()));
            QComboBox source,person,machine;
            if(op=="writeoff") source.addItem(tr("Склад"));
            if(op=="return"||op=="transfer"||op=="writeoff"){
                for(int r=0;r<holdings->rowCount();r++){
                    auto cell=holdings->item(r,0);
                    source.addItem(cell->text()+" ("+holdings->item(r,1)->text()+")",cell->data(Qt::UserRole));
                }
                if(!source.count()){QMessageBox::information(this,windowTitle(),tr("Выдач нет"));return;}
                if(holdings->currentRow()>=0) source.setCurrentIndex(holdings->currentRow()+(op=="writeoff"));
                form.addRow(tr("Откуда"),&source);
            }
            if(op=="issue"||op=="transfer"){
                person.addItem(tr("Без сотрудника"),0);
                machine.addItem(tr("Без станка"),"");
                for(QJsonValue e:data["employees"].toArray()) person.addItem(e["name"].toString()+" №"+QString::number(e["id"].toInt()),e["id"].toInt());
                for(QJsonValue m:data["machines"].toArray()) machine.addItem(m["name"].toString(),m["name"].toString());
                form.addRow(tr("Кому"),&person);
                form.addRow(tr("На станок"),&machine);
            }
            QSpinBox qty; qty.setRange(1,1000000000);
            QLineEdit notes;
            form.addRow(tr("Количество, ")+item["unit"].toString(),&qty);
            form.addRow(tr("Комментарий"),&notes);
            QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
            buttons.button(QDialogButtonBox::Ok)->setText(button->text());
            buttons.button(QDialogButtonBox::Cancel)->setText(tr("Отмена"));
            form.addRow(&buttons);
            connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
            connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
            if(!dialog.exec()) return;
            auto from=source.currentData().toJsonObject();
            send({{"action",op},{"key",item["key"]},{"qty",qty.value()},{"notes",notes.text()},
                  {"from_holding",!from.isEmpty()},{"from_id",from["employee_id"]},{"from_machine",from["machine"]},
                  {"to_id",person.currentData().toInt()},{"to_machine",machine.currentData().toString()}});
        });
    }
}
void StockWindow::renderStock(){
    auto t=findChild<QTableWidget*>("balances");
    auto key=selected(t)["key"].toString();
    auto filter=findChild<QLineEdit*>("stockSearch")->text().trimmed();
    t->setRowCount(0);
    int row=0;
    bool numeric = false;
    const auto id = filter.toLongLong(&numeric);
    for(QJsonValue i:data["items"].toArray()){
        QStringList cells={i["name"].toString(),i["category"].toString(),i["key"].toString().startsWith("fixture:")
            ? tr("Осн. %1").arg(i["key"].toString().section(':',-1))
            : i["global_id"].toVariant().toString()};
        if (numeric ? !i["global_id"].isDouble() || i["global_id"].toInteger() != id
                    : !cells.join(" ").contains(filter, Qt::CaseInsensitive)) continue;
        if(i["key"]==key) row=t->rowCount();
        cells<<QString::number(i["stock"].toInt())<<QString::number(i["used"].toInt())<<i["unit"].toString();
        appendRow(t,cells,i.toObject());
    }
    if(t->rowCount()) t->setCurrentCell(row,0);
}
void StockWindow::selectItem(const QString &key){
    tabs->setCurrentIndex(0);
    findChild<QLineEdit*>("stockSearch")->clear();
    auto t=findChild<QTableWidget*>("balances");
    for(int r=0;r<t->rowCount();r++) if(t->item(r,0)->data(Qt::UserRole).toJsonObject()["key"]==key){
        t->setCurrentCell(r,0); return;
    }
    t->setCurrentCell(-1,-1);
    QMessageBox::information(this,windowTitle(),tr("Позиция не найдена"));
}
