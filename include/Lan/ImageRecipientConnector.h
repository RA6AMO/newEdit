#pragma once

#include <QObject>
#include <QHash>
#include <QSet>
#include <QImage>
#include <QString>
#include <QVector>

#include "Table/TableColumnType.h"

class QNetworkAccessManager;
class QNetworkReply;

class ImageRecipientConnector : public QObject
{
    Q_OBJECT

public:
    // Удобный конструктор: сам соберёт serverBaseUrl из SERVER_ADDRESS/SERVER_PORT и прочитает token из QSettings(TOKEN_KEY).
    explicit ImageRecipientConnector(QObject *parent = nullptr);
    ImageRecipientConnector(QString serverBaseUrl, QObject *parent = nullptr);
    ~ImageRecipientConnector() override;

    // Можно переопределить путь эндпоинта без пересборки клиента.
    // По умолчанию: "/table/images/get"
    void setEndpointPath(QString path);

public slots:
    // Запрашивает одно изображение: rowId + dbName.
    // small: параметр, который приходит из места вызова (в вашем случае: true).
    void requestImage(int nodeId, quint64 rowId, const QString &dbName, ImageRequestReason reason, bool small);

signals:
    // Пока результат никуда не кладём — это “крючок” для будущей обработки.
    void imageReceived(int nodeId, quint64 rowId, bool small, quint64 requestSeq);
    void imagesReceived(int nodeId, bool small, quint64 requestSeq);
    void imagesError(const QString &message);

    // Основной сигнал: одна бинарная часть (одно изображение из image_* слота).
    // dbName — имя колонки (image_...)
    // fileExtension — расширение из заголовка X-File-Extension (pdf, png и т.д.), может быть пустым
    void imagePartReceived(int nodeId,
                           quint64 rowId,
                           bool small,
                           const QString &dbName,
                           const QString &reason,
                           const QImage &image,
                           const QString &fileExtension,
                           quint64 requestSeq);

private slots:
    void onFinished();

private:
    QString m_serverBaseUrl;
    QString m_token;
    QString m_path = QStringLiteral("/table/images/get");

    QNetworkAccessManager *m_networkManager = nullptr;

    // requestSeq: защита от “устаревших” ответов при быстрой пагинации.
    quint64 m_requestSeq = 0;

    // In-flight дедупликация: если тот же запрос уже выполняется — второй не шлём.
    QSet<QString> m_inFlightKeys;

    // Привязка reply -> key (чтобы убирать ключ из in-flight на finished).
    QHash<QNetworkReply*, QString> m_keyByReply;

    // Последний seq для конкретного key (nodeId+small+rowId+dbName+reason).
    QHash<QString, quint64> m_latestSeqByKey;
};
