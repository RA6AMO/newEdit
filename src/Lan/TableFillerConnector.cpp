#include "TableFillerConnector.h"

#include <QHash>
#include <QMap>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>
#include "adressConfig.h"

namespace {
QString buildServerBaseUrl()
{
    // SERVER_ADDRESS / SERVER_PORT - строковые литералы из adressConfig.h
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}

QString displayTitleForColumn(const QString &table, const QString &dbName)
{
    const QString t = table.toLower();
    const bool isMillingToolCatalog =
        (t == QStringLiteral("milling_tool_catalog")) ||
        t.endsWith(QStringLiteral(".milling_tool_catalog"));

    if (!isMillingToolCatalog) {
        return dbName;
    }

    const QString key = dbName.toLower();
    static const QHash<QString, QString> ru = {
        { QStringLiteral("id"), QStringLiteral("ID") },
        { QStringLiteral("name"), QStringLiteral("Наименование") },
        { QStringLiteral("tool_type_id"), QStringLiteral("Тип фрезы") },
        { QStringLiteral("brand_id"), QStringLiteral("Бренд") },
        { QStringLiteral("shank_type_id"), QStringLiteral("Тип хвостовика") },
        { QStringLiteral("coolant_through"), QStringLiteral("СОЖ через инструмент") },
        { QStringLiteral("shank_diameter_mm"), QStringLiteral("Диаметр хвостовика, мм") },
        { QStringLiteral("overall_length_mm"), QStringLiteral("Общая длина, мм") },
        { QStringLiteral("cutting_diameter_mm"), QStringLiteral("Режущий диаметр, мм") },
        { QStringLiteral("flute_length_mm"), QStringLiteral("Длина режущей части, мм") },
        { QStringLiteral("corner_radius_mm"), QStringLiteral("Радиус на углу, мм") },
        { QStringLiteral("taper_angle_deg"), QStringLiteral("Угол конусности, град") },
        { QStringLiteral("flutes_count"), QStringLiteral("Количество зубьев") },
        { QStringLiteral("qty_on_stock"), QStringLiteral("Кол-во на складе, шт") },
        { QStringLiteral("qty_in_use"), QStringLiteral("Кол-во в работе, шт") },
        { QStringLiteral("notes"), QStringLiteral("Примечания") },
        { QStringLiteral("image_exists"), QStringLiteral("Изображение") },
    };

    const auto it = ru.constFind(key);
    return (it == ru.cend()) ? dbName : *it;
}
/*
QString toString(TableColumnType t)
{
    switch (t) {
    case TableColumnType::Integer:        return QStringLiteral("Integer");
    case TableColumnType::String:         return QStringLiteral("String");
    case TableColumnType::Double:         return QStringLiteral("Double");
    case TableColumnType::Date:           return QStringLiteral("Date");
    case TableColumnType::Image:          return QStringLiteral("Image");
    case TableColumnType::ImageWithLink:  return QStringLiteral("ImageWithLink");
    case TableColumnType::File:           return QStringLiteral("File");
    case TableColumnType::FileWithLink:   return QStringLiteral("FileWithLink");
    case TableColumnType::Folder:         return QStringLiteral("Folder");
    case TableColumnType::Link:           return QStringLiteral("Link");
    case TableColumnType::ButtonDelegate: return QStringLiteral("ButtonDelegate");
    case TableColumnType::CustomDelegate: return QStringLiteral("CustomDelegate");
    }
    return QStringLiteral("Unknown");
}
*/
} // namespace

TableFillerConnector::TableFillerConnector(QObject *parent)
    : QObject(parent),
      serverBaseUrl(buildServerBaseUrl()),
      networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    token = settings.value(TOKEN_KEY).toString();
}


TableFillerConnector::TableFillerConnector(QString serverBaseUrl,QObject *parent)
    : QObject(parent),
      serverBaseUrl(std::move(serverBaseUrl)),
      networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    token = settings.value(TOKEN_KEY).toString();
}

TableFillerConnector::~TableFillerConnector()
{

}

void TableFillerConnector::requestDataAboutTable(int nodeId, quint64 requestSeq)
{
    if (networkManager == nullptr) {
        networkManager = new QNetworkAccessManager(this);
    }
    QNetworkRequest request(QUrl(serverBaseUrl + "/table/get"));
    request.setRawHeader("token", token.toUtf8());
    request.setRawHeader("nodeId", QByteArray::number(nodeId));

    QNetworkReply *reply = networkManager->get(request);
    reply->setProperty("requestSeq", QVariant::fromValue(requestSeq));

    connect(reply, &QNetworkReply::finished, this, &TableFillerConnector::ReplyAboutTable);
}

void TableFillerConnector::ReplyAboutTable()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (reply == nullptr) {
        emit tableColumnsError(QStringLiteral("internal: sender is not QNetworkReply"));
        return;
    }

    auto cleanup = [&]() { reply->deleteLater(); };

    if (reply->error() != QNetworkReply::NoError) {
        emit tableColumnsError(QStringLiteral("network: %1").arg(reply->errorString()));
        cleanup();
        return;
    }

    const QByteArray payload = reply->readAll();
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        emit tableColumnsError(QStringLiteral("json: parse error (%1) at %2")
                                   .arg(parseErr.errorString())
                                   .arg(parseErr.offset));
        cleanup();
        return;
    }

    const QJsonObject root = doc.object();
    const bool ok = root.value(QStringLiteral("ok")).toBool(false);
    if (!ok) {
        emit tableColumnsError(QStringLiteral("server: ok=false"));
        cleanup();
        return;
    }

    const QJsonValue dataV = root.value(QStringLiteral("data"));
    if (!dataV.isObject()) {
        emit tableColumnsError(QStringLiteral("json: data is not object"));
        cleanup();
        return;
    }

    const QJsonObject data = dataV.toObject();
    const int nodeId = data.value(QStringLiteral("nodeId")).toInt(-1);
    const QString table = data.value(QStringLiteral("table")).toString();

    const QJsonValue colsV = data.value(QStringLiteral("columns"));
    if (!colsV.isArray()) {
        emit tableColumnsError(QStringLiteral("json: columns is not array"));
        cleanup();
        return;
    }

    const QJsonArray colsA = colsV.toArray();
    QVector<ColumnDescriptor> columns;
    columns.reserve(colsA.size());

    for (const auto &colV : colsA) {
        if (!colV.isObject()) {
            continue;
        }
        const QJsonObject colO = colV.toObject();
        const QString dbName = colO.value(QStringLiteral("name")).toString();
        /*
        if(dbName == QStringLiteral("id")) {
            continue;
        }
        */
        if(dbName == QStringLiteral("image_link_small") || dbName == QStringLiteral("image_small")) {
            continue;
        }
        const QString dbType = colO.value(QStringLiteral("type")).toString(); // Postgres data_type

        ColumnDescriptor d;
        d.dbName = dbName;  // Сохраняем исходное имя из DB
        d.title = displayTitleForColumn(table, dbName);
        // Сервер отдаёт булево: true если поле допускает NULL.
        // По умолчанию (если ключа нет) считаем nullable, чтобы не ужесточать поведение клиента.
        d.isNullable = colO.value(QStringLiteral("is_nullable")).toBool(true);

        // Приоритет важен: *_link_ должен победить *_.
        if (dbName.startsWith(QStringLiteral("image_link_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::ImageWithLink;
        } else if (dbName.startsWith(QStringLiteral("file_link_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::FileWithLink;
        } else if (dbName.startsWith(QStringLiteral("image_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::Image;
        } else if (dbName.startsWith(QStringLiteral("file_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::File;
        } else if (dbName.startsWith(QStringLiteral("folder_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::Folder;
        } else if (dbName.startsWith(QStringLiteral("link_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::Link;
        } else if (dbName.startsWith(QStringLiteral("delegate_butn"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::ButtonDelegate;
        } else if (dbName.startsWith(QStringLiteral("delegate_custom"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::CustomDelegate;
        } else {
            const QString t = dbType.toLower();
            if (t == QStringLiteral("smallint") || t == QStringLiteral("integer") || t == QStringLiteral("bigint")) {
                d.type = TableColumnType::Integer;
            } else if (t == QStringLiteral("numeric") || t == QStringLiteral("real") || t == QStringLiteral("double precision")) {
                d.type = TableColumnType::Double;
            } else if (t == QStringLiteral("date") || t.startsWith(QStringLiteral("timestamp")) || t.startsWith(QStringLiteral("time"))) {
                d.type = TableColumnType::Date;
            } else if (t == QStringLiteral("boolean")) {
                d.type = TableColumnType::Boolean;
            } else {
                d.type = TableColumnType::String;
            }
        }

        columns.push_back(std::move(d));
    }

/*
    // DEBUG: вывести все данные по columns и наглядно сгруппировать по типам
    {
        QMap<QString, QVector<int>> groups; // typeName -> indices in columns
        for (int i = 0; i < columns.size(); ++i) {
            groups[toString(columns[i].type)].push_back(i);
        }

        qDebug().noquote() << QStringLiteral("\n==================== TABLE COLUMNS DUMP ====================");
        qDebug().noquote() << QStringLiteral("nodeId=%1, table=\"%2\", columns=%3")
                                  .arg(nodeId)
                                  .arg(table)
                                  .arg(columns.size());

        for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
            qDebug().noquote() << QStringLiteral("------------------------------------------------------------");
            qDebug().noquote() << QStringLiteral("[%1] (%2)")
                                      .arg(it.key())
                                      .arg(it.value().size());
            for (const int idx : it.value()) {
                const ColumnDescriptor &c = columns[idx];
                qDebug().noquote()
                    << QStringLiteral("  #%1  db=\"%2\"  title=\"%3\"  default=%4")
                           .arg(idx, 3)
                           .arg(c.dbName)
                           .arg(c.title)
                           .arg(c.defaultValue.isValid() ? c.defaultValue.toString() : QStringLiteral("<invalid>"));
            }
        }
        qDebug().noquote() << QStringLiteral("------------------------------------------------------------");
        qDebug().noquote() << QStringLiteral("================== END TABLE COLUMNS DUMP ==================\n");
    }
*/

     const quint64 requestSeq = reply->property("requestSeq").toULongLong();
    emit tableColumnsReceived(nodeId, table, columns, requestSeq);
    cleanup();
}
