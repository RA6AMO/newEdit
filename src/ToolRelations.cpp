#include "ToolRelations.h"
#include "BranchHelp.h"
#include "Domain/CutterTypeRegistry.h"
#include "Lan/RowAddConnector.h"
#include "Table/TableInteract.h"
#include "adressConfig.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <utility>

QIcon toolIcon(int id);

namespace {
const QMap<QString,QString> families={
    {"milling_tool","milling_insert"},{"special_milling_tool","milling_insert"},
    {"drilling_tool","drilling_insert"},{"thread_milling_tool","thread_mill_insert"},
    {"turning_holder","turning_insert"}
};
const QMap<QString,QString> roles={{"main","Основная"},{"wiper","Вайпер"},{"corner","Угловая"},{"center","Центральная"},{"other","Другая"}};
QString family(const QJsonObject &obj){
    return obj["key"].toString().section("_catalog:",0,0);
}
QIcon symbol(const QJsonObject &obj){
    const auto table=family(obj)+"_catalog";
    for(const auto &item:instrumentCatalogRootEntries())
        if(item.tableName==table) return toolIcon(item.nodeId);
    return toolIcon(19);
}
QString caption(const QJsonObject &obj){
    auto name=obj["name"].toString();
    if(name.isEmpty()) name=QStringLiteral("Без названия");
    return name;
}
QString identity(const QJsonObject &obj){
    return obj["key"].toString("interface:"+QString::number(obj["id"].toInteger()));
}
QString label(const QJsonObject &obj){
    return caption(obj)+"   ·   "+obj["category"].toString("Интерфейс")+"   №"+identity(obj).section(':',-1);
}
bool accepts(const QString &f,int mode){
    if(mode==18) return families.contains(f);
    if(mode==20) return !f.isEmpty()&&!f.endsWith("_insert")&&f!="turning_holder";
    return true;
}
class Relations final:public QDialog {
    QNetworkAccessManager net;
    RowAddConnector writer;
    QJsonObject data;
    QMap<qint64,QJsonObject> tools,ports;
    QMap<QString,QIcon> icons;
    QLineEdit *search=new QLineEdit;
    QComboBox *group=new QComboBox;
    QListWidget *list=new QListWidget;
    QLabel *title=new QLabel;
    QLabel *summary=new QLabel;
    QTableWidget *links=new QTableWidget(0,3);
    QPushButton *bind=new QPushButton(toolIcon(20),"Привязать интерфейс");
    QPushButton *pair=new QPushButton(toolIcon(18),"Подобрать пластину");
    QPushButton *add=new QPushButton(toolIcon(19),"Новый интерфейс");
    QPushButton *refresh=new QPushButton("Обновить");
    QString focusKey;
    int start;
    bool changed=false;

    QJsonObject current() const {
        return list->currentItem()?list->currentItem()->data(Qt::UserRole).toJsonObject():QJsonObject{};
    }
    void busy(bool state){
        for(auto w:findChildren<QPushButton*>()) w->setEnabled(!state);
        list->setEnabled(!state);
        group->setEnabled(!state);
        search->setEnabled(!state);
        links->setEnabled(!state);
    }
    void load(){
        busy(true);
        summary->setText("Загрузка каталога…");
        QNetworkRequest req(QUrl(QStringLiteral("http://" SERVER_ADDRESS ":" SERVER_PORT "/stock")));
        req.setTransferTimeout(15000);
        req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
        req.setRawHeader("token",QSettings("App","Client").value(TOKEN_KEY).toByteArray());
        auto reply=net.post(req,QByteArrayLiteral(R"({"action":"relations"})"));
        connect(reply,&QNetworkReply::finished,this,[this,reply]{
            reply->deleteLater();
            auto result=QJsonDocument::fromJson(reply->readAll()).object();
            busy(false);
            if(reply->error()||!result["items"].isArray()){
                showLinks();
                summary->setText(result["error"].toString("Не удалось загрузить каталог. Нажмите «Обновить»."));
                return;
            }
            data=result; tools.clear();ports.clear();
            for(QJsonValue v:data["items"].toArray()) if(v["global_id"].toInteger()) tools.insert(v["global_id"].toInteger(),v.toObject());
            for(QJsonValue v:data["interfaces"].toArray()) ports.insert(v["id"].toInteger(),v.toObject());
            rebuild();
            const int mode=std::exchange(start,0);
            if(mode==19) create(19);
            else if(mode) create(mode);
        });
    }
    void rebuild(){
        QSignalBlocker block(list);
        list->clear();
        int match=-1;
        auto append=[&](const QJsonObject &obj){
            const auto f=family(obj);
            auto filter=group->currentIndex();
            if((filter==1 && (f.isEmpty()||f.endsWith("_insert")||f.startsWith("spindle_")))||
               (filter==2&&!f.startsWith("spindle_"))||(filter==3&&!f.endsWith("_insert"))||
               (filter==4&&!f.isEmpty())||!label(obj).contains(search->text().trimmed(),Qt::CaseInsensitive)) return;
            if(!icons.contains(f)) icons.insert(f,symbol(obj));
            auto item=new QListWidgetItem(icons.value(f),caption(obj)+"\n"+obj["category"].toString("Интерфейс")+"   №"+identity(obj).section(':',-1),list);
            item->setData(Qt::UserRole,obj);
            item->setToolTip(label(obj));
            if(identity(obj)==focusKey) match=list->count()-1;
        };
        for(auto &obj:tools) append(obj);
        for(auto &obj:ports) append(obj);
        list->setCurrentRow(match>=0?match:(list->count()?0:-1));
        if (!start) focusKey=identity(current());
        showLinks();
    }
    void jump(const QString &key){
        QSignalBlocker a(search),b(group);
        group->setCurrentIndex(0);search->clear();focusKey=key;rebuild();
    }
    void showLinks(){
        links->setRowCount(0);
        const auto obj=current();
        auto f=family(obj);
        title->setText(obj.isEmpty()?"Ничего не найдено":caption(obj));
        bind->setEnabled(!obj.isEmpty()&&accepts(f,20));
        pair->setEnabled(accepts(f,18));
        summary->setText(obj.isEmpty()?QString():obj["description"].toString(obj["category"].toString()));
        if(obj.isEmpty()) return;
        auto row=[&](QString type,const QJsonObject &target,QString detail){
            if(target.isEmpty())return;
            int r=links->rowCount();links->insertRow(r);
            links->setItem(r,0,new QTableWidgetItem(type));
            links->setItem(r,1,new QTableWidgetItem(symbol(target),caption(target)));
            links->item(r,1)->setData(Qt::UserRole,identity(target));
            links->item(r,1)->setToolTip(label(target));
            links->setItem(r,2,new QTableWidgetItem(detail));
            links->item(r,2)->setToolTip(detail);
        };
        auto id=obj["global_id"].toInteger();
        for(QJsonValue b:data["bindings"].toArray()){
            auto owner=b["owner_global_id"].toInteger(),port=b["interface_id"].toInteger();
            if(id?owner!=id:port!=obj["id"].toInteger()) continue;
            QString role=b["role"]=="in"?"Вход":"Выход";
            QString desc=b["is_primary"].toBool()?"Основной  ":"";
            row(role,id?ports.value(port):tools.value(owner),desc+b["notes"].toString());
            if(!id)continue;
            for(QJsonValue other:data["bindings"].toArray()){
                if(other["interface_id"]!=b["interface_id"]||other["role"]==b["role"]||other["owner_global_id"]==b["owner_global_id"])continue;
                row("Ответная часть",tools.value(other["owner_global_id"].toInteger()),"По интерфейсу "+caption(ports.value(port)));
            }
        }
        for(QJsonValue p:data["pairs"].toArray()){
            auto tool=p["tool_global_id"].toInteger(), insert=p["insert_global_id"].toInteger();
            if(!id||(tool!=id&&insert!=id)) continue;
            QStringList text{roles.value(p["insert_role"].toString())};
            if(p["is_preferred"].toBool())text<<"Приоритет";
            if(!p["seat_code"].toString().isEmpty())text<<p["seat_code"].toString();
            if(p["positions_count"].toInt()>0)text<<QString::number(p["positions_count"].toInt())+" поз.";
            if(!p["notes"].toString().isEmpty())text<<p["notes"].toString();
            row(tool==id?"Пластина":"Инструмент",tools.value(tool==id?insert:tool),text.join(" · "));
        }
        if(!links->rowCount())summary->setText(summary->text()+"    Связей пока нет");
        else summary->setText(summary->text()+"    •    Связей и вариантов подбора: "+QString::number(links->rowCount()));
    }
    void create(int mode);
public:
    Relations(QWidget *parent,QString key,int mode):QDialog(parent),focusKey(key),start(mode){
        setWindowTitle("Связи инструмента");
        resize(1160,680);
        writer.setDialogParent(this);
        auto root=new QVBoxLayout(this);
        auto bar=new QHBoxLayout;
        root->addLayout(bar);
        for(auto button:{refresh,add,bind,pair})button->setAutoDefault(false);
        group->addItems({"Весь каталог","Инструменты","Оснастка","Пластины","Интерфейсы"});
        if(mode==19)group->setCurrentIndex(4);
        search->setPlaceholderText("Найти по названию, типу или номеру");
        search->setClearButtonEnabled(true);
        bar->addWidget(group);bar->addWidget(search,1);bar->addWidget(refresh);bar->addWidget(add);
        auto help = new QPushButton(tr("Инструкция"));
        help->setAutoDefault(false);
        bar->addWidget(help);
        connect(help, &QPushButton::clicked, this, [this] { BranchHelp::show(this, -13004); });
        auto split=new QSplitter;
        root->addWidget(split,1);
        list->setIconSize(QSize(20,20));
        list->setSpacing(1);
        list->setWordWrap(true);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setStyleSheet("QListWidget::item{padding:5px;border-bottom:1px solid #E1EAF2;} QListWidget::item:selected{background:#D8EBFB;color:#133D62;border-left:3px solid #1974C8;}");
        split->addWidget(list);
        auto right=new QWidget;
        auto layout=new QVBoxLayout(right);
        title->setStyleSheet("font-size: 15pt; font-weight: 600; color: #203E5B");
        for(auto l:{title,summary}){l->setTextFormat(Qt::PlainText);l->setWordWrap(true);layout->addWidget(l);}
        auto buttons=new QHBoxLayout;layout->addLayout(buttons);
        buttons->addWidget(bind);buttons->addWidget(pair);buttons->addStretch();
        links->setHorizontalHeaderLabels({"Связь","Объект","Параметры"});
        links->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        links->horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);
        links->verticalHeader()->hide();
        links->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        links->setWordWrap(true);
        links->setStyleSheet("QTableWidget::item {padding: 6px;}");
        links->setSelectionBehavior(QAbstractItemView::SelectRows);
        links->setEditTriggers(QAbstractItemView::NoEditTriggers);
        links->setAlternatingRowColors(true);
        layout->addWidget(links,1);
        auto hint=new QLabel("Двойной щелчок открывает связанный объект. Для ответных частей сверяйте размеры и ограничения сборки.");
        hint->setWordWrap(true);
        hint->setStyleSheet("color:#526D83;padding:6px");
        layout->addWidget(hint);
        split->addWidget(right);split->setSizes({400,720});
        connect(links,&QTableWidget::cellDoubleClicked,this,[this](int row,int){jump(links->item(row,1)->data(Qt::UserRole).toString());});
        connect(list,&QListWidget::currentRowChanged,this,[this]{focusKey=identity(current());showLinks();});
        connect(search,&QLineEdit::textChanged,this,[this]{rebuild();});
        connect(group,&QComboBox::currentIndexChanged,this,[this]{rebuild();});
        connect(refresh,&QPushButton::clicked,this,[this]{load();});
        connect(bind,&QPushButton::clicked,this,[this]{create(20);});
        connect(pair,&QPushButton::clicked,this,[this]{create(18);});
        connect(add,&QPushButton::clicked,this,[this]{create(19);});
        connect(&writer,&RowAddConnector::rowAdd,this,[this](quint64){
            changed=true;
            QSignalBlocker a(search),b(group);
            search->clear();
            group->setCurrentIndex(0);
            load();
        });
        connect(&writer,&RowAddConnector::rowAddError,this,[this](QString message){busy(false);showLinks();summary->setText(message);});
        load();
    }
    bool modified()const{return changed;}
};

void Relations::create(int mode){
    QDialog d(this);
    const bool isPair=mode==18,isPort=mode==19;
    d.setWindowTitle(isPort?"Новый интерфейс":isPair?"Связать инструмент с пластиной":"Привязать интерфейс");
    d.resize(710,isPort?220:590);
    auto layout=new QVBoxLayout(&d);
    QFormLayout *form=new QFormLayout;
    QComboBox owner,role;
    QLineEdit query,name,seat,source,notes;
    QSpinBox positions;
    QCheckBox primary(isPair?"Предпочтительная пластина":"Основной интерфейс");
    QListWidget choices;
    auto save=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
    save->button(QDialogButtonBox::Save)->setText("Сохранить");
    save->button(QDialogButtonBox::Cancel)->setText("Отмена");
    auto fill=[&]{
        choices.clear();
        const auto tool=owner.currentData().toJsonObject();
        const auto target=families.value(family(tool));
        const auto &objects=isPair?tools:ports;
        for(const auto &obj:objects){
            if(isPair && family(obj)!=target)continue;
            auto text=label(obj);
            auto desc=obj["description"].toString();
            if(!desc.isEmpty())text+="   ·   "+desc;
            if(!text.contains(query.text().trimmed(),Qt::CaseInsensitive))continue;
            auto item=new QListWidgetItem(symbol(obj),text,&choices);
            item->setData(Qt::UserRole,obj);
            item->setToolTip(text);
        }
        save->button(QDialogButtonBox::Save)->setEnabled(false);
        query.setPlaceholderText(isPair?"Поиск среди пластин подходящего типа":"Поиск по названию и описанию интерфейса");
    };
    if(isPort){
        form->addRow("Название", &name);
        form->addRow("Описание", &notes);
        save->button(QDialogButtonBox::Save)->setEnabled(false);
        connect(&name,&QLineEdit::textChanged,&d,[&](QString text){save->button(QDialogButtonBox::Save)->setEnabled(!text.trimmed().isEmpty());});
    }else{
        int pos=-1;
        for(const auto &obj:tools){
            if(!accepts(family(obj),mode)) continue;
            if(!focusKey.isEmpty() && identity(obj)==focusKey)pos=owner.count();
            owner.addItem(symbol(obj),label(obj),obj);
        }
        owner.setCurrentIndex(pos);
        owner.setPlaceholderText("Выберите инструмент или оснастку");
        layout->addWidget(new QLabel(isPair?"Инструмент":"Инструмент или оснастка"));
        layout->addWidget(&owner);
        layout->addWidget(&query);layout->addWidget(&choices,1);
        connect(&query,&QLineEdit::textChanged,&d,fill);
        connect(&owner,&QComboBox::currentIndexChanged,&d,fill);
        connect(&choices,&QListWidget::currentRowChanged,&d,[&](int row){
            save->button(QDialogButtonBox::Save)->setEnabled(row>=0&&owner.currentIndex()>=0);
        });
        if(isPair){
            for(const QString key:{"main","center","corner","wiper","other"})role.addItem(roles.value(key),key);
            form->addRow("Роль пластины",&role);
            form->addRow("Код посадки",&seat);
            positions.setRange(0,100000);positions.setSpecialValueText("Не указано");
            form->addRow("Количество позиций",&positions);
            form->addRow("Источник сведений",&source);
        }else{
            role.addItem("Вход — чем крепится сам объект","in");
            role.addItem("Выход — что крепится к объекту","out");
            form->addRow("Сторона соединения",&role);
        }
        form->addRow(&primary);
        form->addRow("Комментарий",&notes);
        fill();
    }
    layout->addLayout(form);layout->addWidget(save);
    connect(save,&QDialogButtonBox::accepted,&d,&QDialog::accept);
    connect(save,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    if(!d.exec())return;
    NewRowDraft draft;
    using T=TableColumnType;
    auto put=[&](QString field,QVariant value,T type){
        draft.fields.insert(field,value);
        draft.Types.insert(field,type);
        draft.Nullables.insert(field,false);
    };
    auto optional=[&](QString field,QString value){if(!value.trimmed().isEmpty())put(field,value.trimmed(),T::String);};
    if(isPort){
        draft.table="interface_catalog";
        put("name",name.text().trimmed(),T::String);
        optional("description",notes.text());
    }else{
        if(!choices.currentItem()||owner.currentIndex()<0)return;
        auto obj=owner.currentData().toJsonObject();
        auto other=choices.currentItem()->data(Qt::UserRole).toJsonObject();
        focusKey=identity(obj);
        draft.table=isPair?"tool_insert_compatibility_catalog":"object_interface_binding";
        put(isPair?"tool_global_id":"owner_global_id",obj["global_id"].toInteger(),T::Integer);
        put(isPair?"insert_global_id":"interface_id",other[isPair?"global_id":"id"].toInteger(),T::Integer);
        put(isPair?"insert_role":"role",role.currentData(),T::String);
        put(isPair?"is_preferred":"is_primary",primary.isChecked(),T::Boolean);
        optional("notes",notes.text());
        if(isPair){
            optional("seat_code",seat.text());optional("compatibility_source",source.text());
            if(positions.value())put("positions_count",positions.value(),T::Integer);
        }
    }
    busy(true);
    writer.sendNewRow(draft);
}
} // namespace

void showToolRelations(QWidget *parent,QString key,int createFor){
    Relations window(parent,key,createFor);
    window.exec();
    if(window.modified())
        if(auto table=parent->window()->findChild<TableInteract*>())emit table->requestEmitCurrentRange();
}
