#include "TableFillerConnector.h"


namespace {
QString buildServerBaseUrl()
{
    // SERVER_ADDRESS / SERVER_PORT - строковые литералы из adressConfig.h
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}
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

void TableFillerConnector::requestDataAboutTable(int nodeId)
{
    if (networkManager == nullptr) {
        networkManager = new QNetworkAccessManager(this);
    }
    QNetworkRequest request(QUrl(serverBaseUrl + "/table/get"));
    request.setRawHeader("token", token.toUtf8());
    request.setRawHeader("nodeId", QByteArray::number(nodeId));

    QNetworkReply *reply = networkManager->get(request);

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
        const QString name = colO.value(QStringLiteral("name")).toString();
        const QString dbType = colO.value(QStringLiteral("type")).toString(); // Postgres data_type

        ColumnDescriptor d;
        d.title = name;

        // Приоритет важен: image_link_ должен победить image_.
        if (name.startsWith(QStringLiteral("image_link_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::ImageWithLink;
        } else if (name.startsWith(QStringLiteral("image_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::Image;
        } else if (name.startsWith(QStringLiteral("delegate_butn"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::ButtonDelegate;
        } else if (name.startsWith(QStringLiteral("delegate_custom"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::CustomDelegate;
        } else {
            const QString t = dbType.toLower();
            if (t == QStringLiteral("smallint") || t == QStringLiteral("integer") || t == QStringLiteral("bigint")) {
                d.type = TableColumnType::Integer;
            } else if (t == QStringLiteral("numeric") || t == QStringLiteral("real") || t == QStringLiteral("double precision")) {
                d.type = TableColumnType::Double;
            } else if (t == QStringLiteral("date") || t.startsWith(QStringLiteral("timestamp")) || t.startsWith(QStringLiteral("time"))) {
                d.type = TableColumnType::Date;
            } else {
                d.type = TableColumnType::String;
            }
        }

        columns.push_back(std::move(d));
    }

    emit tableColumnsReceived(nodeId, table, columns);
    cleanup();
}
