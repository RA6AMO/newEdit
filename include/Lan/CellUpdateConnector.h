#pragma once
#include <QObject>
#include <QByteArray>
#include <QJsonObject>
#include <QPointer>
#include <QString>
#include <QVariant>
#include <QtGlobal>

#include "Table/TableColumnType.h"

class QNetworkAccessManager;
class QNetworkReply;
class QWidget;

struct CellUpdateDraft {
    QString table;
    quint64 rowId = 0;
    QString dbName;
    TableColumnType type = TableColumnType::String;
    bool isNullable = false;
    bool isNull = false;
    QVariant value;
    QVariant additionalValue;
    QString Link;
    QString Name;
};

class CellUpdateConnector : public QObject
{
    Q_OBJECT

public:
    explicit CellUpdateConnector(QObject *parent = nullptr);
    CellUpdateConnector(QString serverBaseUrl, QObject *parent = nullptr);
    ~CellUpdateConnector() override;

    void setUpdateEndpointPath(QString path);
    void setDialogParent(QWidget *parent);

public slots:
    void updateCell(const CellUpdateDraft &draft);

signals:
    void cellUpdateOk(quint64 rowId, const QString &dbName);
    void cellUpdateError(const QString &message);

private slots:
    void onUpdateCellFinished();

private:
    struct Attachment {
        QString dbName;
        QString role;
        QByteArray data;
        QString mimeType;
        QString filename;
    };

    struct CellUpdatePlan {
        QString table;
        quint64 rowId = 0;
        QString dbName;
        QJsonObject fields;
        QJsonObject types;
        QJsonObject meta;
        QVector<Attachment> attachments;
    };

    CellUpdatePlan buildCellUpdatePlanOrThrow(const CellUpdateDraft &draft);
    QNetworkReply* postUpdateCell(const CellUpdatePlan &plan);

private:
    QString m_serverBaseUrl;
    QString m_token;
    QString m_updateCellPath = QStringLiteral("/row/updateCell");
    QNetworkAccessManager *m_networkManager = nullptr;
    QPointer<QWidget> m_dialogParent;
};
