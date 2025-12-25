#pragma once
#include <QObject>
#include <QHash>
#include <QVariantMap>
#include <QString>
#include <QJsonObject>
#include <QSharedPointer>
#include <QNetworkAccessManager>
#include <QNetworkReply>

#include "Table/TableColumnType.h"

struct NewRowDraft {
    QString table;
    QVariantMap fields;                 // dbName -> QVariant (int/double/string/url/date/...)
    QVariantMap additionalFields;       // dbName -> QVariant (int/double/string/url/date/...)
    QHash<QString,TableColumnType> Types; // dbName -> type
    QHash<QString, QString> LinkOpt; // dbName -> url
    QHash<QString, QString> NameOpt;  // dbName -> bytes (png/jpg/...)
    QHash<QString, QString> filesPathOpt;  // dbName -> bytes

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
    void setCreateEndpointPath(QString path);
    void setUploadEndpointPath(QString path);

public slots:
    // Главный метод: провалидирует NewRowDraft, затем отправит 2 запросами:
    // 1) create (JSON) -> rowId
    // 2) upload (multipart) -> image + image_small (и др. вложения в будущем)
    void sendNewRow(const NewRowDraft &draft);

signals:
    // Успешно создана строка (после endpoint1). Даже если upload потом упадёт, этот сигнал уже будет.
    void rowCreated(quint64 rowId);
    // Полный успех: create + upload (если вложений нет, это эквивалентно rowCreated).
    void rowSent(quint64 rowId);
    // Ошибка на любом этапе (валидация/сеть/json/server).
    void rowSendError(const QString &message);

public:
    struct ValidationIssue {
        QString dbName;   // может быть пустым для “общих” ошибок
        QString message;
    };

private slots:
    void onCreateFinished();
    void onUploadFinished();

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
        // то, что уходит в create-endpoint:
        QJsonObject simpleFields;
        QJsonObject types;
        QJsonObject meta;
        // то, что уходит в upload-endpoint:
        QVector<Attachment> attachments;
    };

private:
    RowSendPlan buildPlanOrThrow(const NewRowDraft &draft);

    QNetworkReply* postCreate(const RowSendPlan &plan);
    QNetworkReply* postUpload(quint64 rowId, const RowSendPlan &plan);

private:
    QString m_serverBaseUrl;
    QString m_token;
    QString m_createPath = QStringLiteral("/row/create");
    QString m_uploadPath = QStringLiteral("/row/upload");

    QNetworkAccessManager *m_networkManager = nullptr;

    // Привязка планов к конкретным reply (чтобы поддерживать несколько параллельных отправок).
    QHash<QNetworkReply*, QSharedPointer<RowSendPlan>> m_createPlans;
    QHash<QNetworkReply*, QSharedPointer<RowSendPlan>> m_uploadPlans;
};
