#pragma once
#include <QObject>
#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>
#include <QSharedPointer>
#include <QString>
#include <QVariantMap>
#include <QVector>
#include <QtGlobal>

#include "Table/TableColumnType.h"
#include "Table/FilterDialog.h"

class BlueprintUploadConnector;
class QNetworkAccessManager;
class QNetworkReply;
class QWidget;

struct NewRowDraft {
    QString table;
    QVariantMap fields;                 // dbName -> QVariant (int/double/string/url/date/...)
    QVariantMap additionalFields;       // dbName -> QVariant (int/double/string/url/date/...)
    QHash<QString,TableColumnType> Types; // dbName -> type
    QHash<QString, QString> LinkOpt; // dbName -> url
    QHash<QString, QString> NameOpt;  // dbName -> bytes (png/jpg/...)
    QHash<QString, QString> filesPathOpt;  // dbName -> bytes
    QHash<QString, QString> blueprintCorrelationIds; // dbName -> correlationId

};


class RowFillerConnector : public QObject
{
    Q_OBJECT

public:
    enum class FieldPayloadKind { Simple, Complex };
    Q_ENUM(FieldPayloadKind)

    // Удобный конструктор: сам соберёт serverBaseUrl из SERVER_ADDRESS/SERVER_PORT и прочитает token из QSettings(TOKEN_KEY).
    explicit RowFillerConnector(QObject *parent = nullptr);
    RowFillerConnector(QString serverBaseUrl, QObject *parent = nullptr);
    ~RowFillerConnector() override;

    // Можно переопределить пути эндпоинтов без пересборки клиента.
    // По умолчанию:
    // - create: "/row/create"
    // - upload: "/row/upload"
    void setAddEndpointPath(QString path);

    // Устанавливает parent-виджет для диалогов ошибок (QMessageBox).
    void setDialogParent(QWidget *parent);

    // Передаём ожидаемый порядок колонок (по dbName) для сборки строк из JSON rows.
    // Также сохраняем ожидаемые nodeId/tableName для проверки совместимости ответа.
    void setExpectedColumns(int nodeId, const QVector<ColumnDescriptor> &columns);

public slots:
    // Главный метод: провалидирует NewRowDraft, затем отправит 2 запросами:
    // 1) create (JSON) -> rowId
    // 2) upload (multipart) -> image + image_small (и др. вложения в будущем)
    void sendNewRow(const NewRowDraft &draft);
    void requestDataAboutData(int nodeId,
                              const QVector<FilterDialog::FilterSpec> &filters,
                              int offset,
                              int limit,
                              const QString &sortBy,
                              const QString &sortDir,
                              quint64 requestSeq);

signals:

    void rowAddError(QString message);
    // Полный успех
    void rowAdd(quint64 rowId);

    // Готовые строки в порядке columns(dbName), total/offset/limit из ответа сервера.
    void tableDataReceived(int nodeId,
                           const QVector<QVector<QVariant>> &rows,
                           qint64 total,
                           int offset,
                           int limit,
                           quint64 requestSeq);
    void tableDataError(const QString &message);

public:
    struct ValidationIssue {
        QString dbName;   // может быть пустым для “общих” ошибок
        QString message;
    };

private slots:
    void onAddFinished();
    void ReplyAboutData();
    void onBlueprintUploadFinished(const QString &correlationId, bool success, const QString &errorText);

private:
    struct Attachment {
        QString dbName;     // имя колонки
        QString role;       // "image" / "image_small" / "file" / ...
        QByteArray data;    // бинарные данные
        QString mimeType;   // например "image/png"
        QString filename;   // имя файла для Content-Disposition
    };

    struct RowSendPlan {
        QString table;
        QHash<QString, FieldPayloadKind> kindByDbName; // требуемый пользователем “параметр” разделения по полям
        QJsonObject simpleFields;
        QJsonObject types;
        QJsonObject meta;
        QHash<QString, QString> blueprintCorrelationByDbName; // dbName -> correlationId

        QVector<Attachment> attachments;
    };

    struct PendingBlueprintDraft {
        QString table;
        QString dbName;
        QVariantMap draft;
        QString filePath;
    };


private:
    RowSendPlan buildPlanOrThrow(const NewRowDraft &draft);

    QNetworkReply* postWholeRow(const RowSendPlan &plan);

private:
    QString m_serverBaseUrl;
    QString m_token;
    QString m_createPath = QStringLiteral("/row/addRow");

    QNetworkAccessManager *m_networkManager = nullptr;
    BlueprintUploadConnector *m_blueprintUploadConnector = nullptr;

    // Привязка планов к конкретным reply (чтобы поддерживать несколько параллельных отправок).
    QHash<QNetworkReply*, QSharedPointer<RowSendPlan>> m_addRow;
    QHash<QString, PendingBlueprintDraft> m_pendingBlueprintDrafts; // correlationId -> payload

    // Parent-виджет для диалогов ошибок (QMessageBox).
    QPointer<QWidget> m_dialogParent;

    // Контекст для парсинга /table/data/get
    int m_expectedNodeId = -1;
    QString m_expectedTableName;
    QVector<QString> m_dbNameOrder;

};
