#include "Lan/TableDataConnector.h"

#include "Domain/CutterTypeRegistry.h"
#include "Lan/FilterSerialization.h"
#include "Lan/LanReplyUtils.h"
#include "Helps/msgDialog.h"
#include "adressConfig.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

namespace {
QString buildServerBaseUrl()
{
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}
} // namespace

TableDataConnector::TableDataConnector(QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(buildServerBaseUrl()),
      m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

TableDataConnector::TableDataConnector(QString serverBaseUrl, QObject *parent)
    : QObject(parent),
      m_serverBaseUrl(std::move(serverBaseUrl)),
      m_networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    m_token = settings.value(TOKEN_KEY).toString();
}

TableDataConnector::~TableDataConnector() = default;

void TableDataConnector::setExpectedColumns(int nodeId, const QVector<ColumnDescriptor> &columns)
{
    m_expectedNodeId = nodeId;
    m_dbNameOrder.clear();
    m_dbNameOrder.reserve(columns.size());
    for (const auto &c : columns) {
        m_dbNameOrder.push_back(c.dbName);
    }

    m_expectedTableName = expectedTableNameForNode(nodeId);
    if (m_expectedTableName.isEmpty()) {
        const auto it = kTableNames.find(nodeId);
        if (it != kTableNames.end()) {
            m_expectedTableName = QString::fromStdString(it->second);
        }
    }
    ++m_structureGeneration;
}

void TableDataConnector::invalidatePendingRequests()
{
    ++m_requestGeneration;
}

void TableDataConnector::requestDataAboutData(int nodeId,
                                              const QVector<FilterDialog::FilterSpec> &filters,
                                              int offset,
                                              int limit,
                                              const QString &sortBy,
                                              const QString &sortDir,
                                              quint64 requestSeq)
{
    if (!m_networkManager) {
        m_networkManager = new QNetworkAccessManager(this);
    }
    const quint64 requestGeneration = ++m_requestGeneration;
    if (m_token.isEmpty()) {
        emit tableDataError(QStringLiteral("auth: token is empty"));
        return;
    }

    QUrl requestUrl(m_serverBaseUrl + QStringLiteral("/table/data/get"));
    QUrlQuery urlQuery;
    urlQuery.addQueryItem(QStringLiteral("nodeId"), QString::number(nodeId));
    urlQuery.addQueryItem(QStringLiteral("offset"), QString::number(qMax(0, offset)));
    urlQuery.addQueryItem(QStringLiteral("limit"), QString::number(qMax(0, limit)));
    urlQuery.addQueryItem(QStringLiteral("sortBy"), sortBy.isEmpty() ? QStringLiteral("id") : sortBy);

    const QString normalizedSortDir = (sortDir.compare(QStringLiteral("desc"), Qt::CaseInsensitive) == 0)
                                          ? QStringLiteral("desc")
                                          : QStringLiteral("asc");
    urlQuery.addQueryItem(QStringLiteral("sortDir"), normalizedSortDir);

    const QString filtersJson = serializeFiltersToCompactJson(filters);
    if (!filtersJson.isEmpty()) {
        urlQuery.addQueryItem(QStringLiteral("filters"), filtersJson);
    }

    requestUrl.setQuery(urlQuery);

    QNetworkRequest request(requestUrl);
    request.setRawHeader("token", m_token.toUtf8());

    QNetworkReply *reply = m_networkManager->get(request);
    reply->setProperty("requestSeq", QVariant::fromValue(requestSeq));
    reply->setProperty("nodeId", nodeId);
    reply->setProperty("requestGeneration", QVariant::fromValue(requestGeneration));
    reply->setProperty("structureGeneration", QVariant::fromValue(m_structureGeneration));
    reply->setProperty("expectedNodeId", m_expectedNodeId);
    reply->setProperty("expectedTableName", m_expectedTableName);
    QStringList expectedDbNames;
    for (const QString &dbName : m_dbNameOrder) {
        expectedDbNames.push_back(dbName);
    }
    reply->setProperty("expectedDbNameOrder", expectedDbNames);

    connect(reply, &QNetworkReply::finished, this, &TableDataConnector::onReplyAboutData);
}

void TableDataConnector::onReplyAboutData()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) {
        emit tableDataError(QStringLiteral("internal: sender is not QNetworkReply"));
        return;
    }
    reply->deleteLater();

    const quint64 requestGeneration = reply->property("requestGeneration").toULongLong();
    if (requestGeneration != m_requestGeneration) {
        // Устаревший ответ/ошибка по заменённому запросу.
        return;
    }
    const quint64 structureGeneration = reply->property("structureGeneration").toULongLong();
    if (structureGeneration != m_structureGeneration) {
        // За время запроса сменилась структура/колонки таблицы.
        return;
    }

    const int nodeId = reply->property("nodeId").toInt();
    const quint64 requestSeq = reply->property("requestSeq").toULongLong();
    const int expectedNodeId = reply->property("expectedNodeId").toInt();
    const QString expectedTableName = reply->property("expectedTableName").toString();
    const QStringList expectedDbNames = reply->property("expectedDbNameOrder").toStringList();

    auto fail = [&](const QString &debugText, const QString &releaseText = QString()) {
        const QString msg = releaseText.isEmpty() ? debugText : releaseText;
        emit tableDataError(msg);
        qWarning() << "[TableDataConnector] tableData:" << debugText;
        MsgDialog::show(debugText, releaseText, MsgDialog::Type::Error);
    };

    if (reply->error() != QNetworkReply::NoError) {
        fail(QStringLiteral("Ошибка сети: %1").arg(reply->errorString()),
             QStringLiteral("Ошибка сети"));
        return;
    }

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpStatus != 0 && (httpStatus < 200 || httpStatus >= 300)) {
        const QString reasonPhrase = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
        const QByteArray body = reply->readAll();
        const QString bodyText = extractShortBodyText(body, 1024);
        const QString dbg = bodyText.isEmpty()
                                ? QStringLiteral("HTTP %1: %2").arg(httpStatus).arg(reasonPhrase)
                                : QStringLiteral("HTTP %1: %2\n%3").arg(httpStatus).arg(reasonPhrase, bodyText);
        fail(dbg, QStringLiteral("Ошибка сервера"));
        return;
    }

    const QByteArray payload = reply->readAll();
    if (payload.isEmpty()) {
        fail(QStringLiteral("Пустой ответ от сервера"), QStringLiteral("Пустой ответ от сервера"));
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        fail(QStringLiteral("Ошибка JSON: %1 (offset %2)")
                 .arg(parseError.errorString())
                 .arg(parseError.offset),
             QStringLiteral("Некорректный ответ сервера"));
        return;
    }
    if (!doc.isObject()) {
        fail(QStringLiteral("Ошибка JSON: ожидался объект"), QStringLiteral("Некорректный ответ сервера"));
        return;
    }

    const QJsonObject root = doc.object();
    const QString commonError = extractCommonServerErrorMessage(root);
    if (!commonError.isEmpty()) {
        fail(commonError, QStringLiteral("Ошибка сервера"));
        return;
    }

    if (!root.contains(QStringLiteral("ok"))) {
        fail(QStringLiteral("Ответ сервера без поля ok"), QStringLiteral("Некорректный ответ сервера"));
        return;
    }

    const QJsonObject dataObj = root.value(QStringLiteral("data")).toObject();
    if (dataObj.isEmpty()) {
        fail(QStringLiteral("Ответ сервера: отсутствует объект data"), QStringLiteral("Некорректный ответ сервера"));
        return;
    }

    const int dataNodeId = dataObj.value(QStringLiteral("nodeId")).toInt(0);
    const QString dataTable = dataObj.value(QStringLiteral("table")).toString();

    QString expectedTable = expectedTableNameForNode(nodeId);
    if (expectedTable.isEmpty()) {
        const auto it = kTableNames.find(nodeId);
        if (it != kTableNames.end()) {
            expectedTable = QString::fromStdString(it->second);
        }
    }

    if (dataNodeId != 0 && dataNodeId != nodeId) {
        fail(QStringLiteral("Несовпадение nodeId: запрос=%1, ответ=%2").arg(nodeId).arg(dataNodeId),
             QStringLiteral("Ошибка сервера"));
        return;
    }
    if (!expectedTable.isEmpty() && !dataTable.isEmpty() && !doesNodeAcceptTableName(nodeId, dataTable)) {
        fail(QStringLiteral("Несовпадение table: ожидалось=%1, пришло=%2").arg(expectedTable, dataTable),
             QStringLiteral("Ошибка сервера"));
        return;
    }
    if (!expectedTableName.isEmpty()
        && !dataTable.isEmpty()
        && !doesNodeAcceptTableName(expectedNodeId, dataTable)) {
        fail(QStringLiteral("Несовпадение table (клиентский контекст): ожидалось=%1, пришло=%2")
                 .arg(expectedTableName, dataTable),
             QStringLiteral("Ошибка сервера"));
        return;
    }

    const qint64 total = static_cast<qint64>(dataObj.value(QStringLiteral("total")).toDouble(0.0));
    const int offset = dataObj.value(QStringLiteral("offset")).toInt(0);
    const int limit = dataObj.value(QStringLiteral("limit")).toInt(0);

    if (expectedDbNames.isEmpty()) {
        fail(QStringLiteral("TableDataConnector: порядок колонок не задан (setExpectedColumns)"),
             QStringLiteral("Ошибка клиента: не заданы колонки"));
        return;
    }

    const QJsonValue rowsV = dataObj.value(QStringLiteral("rows"));
    if (!rowsV.isArray()) {
        fail(QStringLiteral("Ответ сервера: data.rows не массив"), QStringLiteral("Некорректный ответ сервера"));
        return;
    }

    const QJsonArray rowsA = rowsV.toArray();
    QVector<QVector<QVariant>> rows;
    rows.reserve(rowsA.size());

    for (const QJsonValue &rv : rowsA) {
        if (!rv.isObject()) {
            fail(QStringLiteral("Ответ сервера: элемент rows не объект"), QStringLiteral("Некорректный ответ сервера"));
            return;
        }
        const QJsonObject rowObj = rv.toObject();

        QVector<QVariant> row;
        row.reserve(expectedDbNames.size());
        for (const QString &dbName : expectedDbNames) {
            const QJsonValue v = rowObj.value(dbName);
            row.push_back(v.isUndefined() ? QVariant() : v.toVariant());
        }
        rows.push_back(std::move(row));
    }

    emit tableDataReceived(nodeId, rows, total, offset, limit, requestSeq);
}
