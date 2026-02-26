#pragma once

#include <QObject>
#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QPointer>
#include <QSharedPointer>
#include <QString>
#include <QVector>
#include <QtGlobal>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"
#include "Lan/NewRowDraft.h"
#include "Table/TableColumnType.h"

class BlueprintUploadConnector;
class TechProcessFilesUploadConnector;
class QNetworkAccessManager;
class QNetworkReply;
class QWidget;

class RowAddConnector : public QObject
{
    Q_OBJECT

public:
    enum class FieldPayloadKind { Simple, Complex };
    Q_ENUM(FieldPayloadKind)

    explicit RowAddConnector(QObject *parent = nullptr);
    RowAddConnector(QString serverBaseUrl, QObject *parent = nullptr);
    ~RowAddConnector() override;

    void setAddEndpointPath(QString path);
    void setDialogParent(QWidget *parent);
    bool stageTechProcessFilesPending(const QString &correlationId,
                                      const QString &table,
                                      const QString &dbName,
                                      const QVector<FileEntry> &files,
                                      qint64 totalBytes);
    void discardTechProcessFilesPending(const QString &correlationId);

public slots:
    void sendNewRow(const NewRowDraft &draft);

signals:
    void rowAddError(QString message);
    void rowAdd(quint64 rowId);
    void blueprintUploadBusyChanged(bool busy);
    void blueprintUploadProgress(qint64 sent, qint64 total);
    void techProcessFilesUploadBusyChanged(bool busy);
    void techProcessFilesUploadProgress(qint64 sent, qint64 total);

public:
    struct ValidationIssue {
        QString dbName;
        QString message;
    };

private slots:
    void onAddFinished();
    void onBlueprintUploadStarted(const QString &correlationId);
    void onBlueprintUploadProgress(const QString &correlationId, qint64 sent, qint64 total);
    void onBlueprintUploadFinished(const QString &correlationId, bool success, const QString &errorText);
    void onTechProcessFilesUploadStarted(const QString &correlationId);
    void onTechProcessFilesUploadProgress(const QString &correlationId, qint64 sent, qint64 total);
    void onTechProcessFilesUploadFinished(const QString &correlationId, bool success, const QString &errorText);

private:
    struct Attachment {
        QString dbName;
        QString role;
        QByteArray data;
        QString mimeType;
        QString filename;
    };

    struct RowSendPlan {
        QString table;
        QHash<QString, FieldPayloadKind> kindByDbName;
        QJsonObject simpleFields;
        QJsonObject types;
        QJsonObject meta;
        QHash<QString, QString> blueprintCorrelationByDbName;
        QHash<QString, QString> techProcessFilesCorrelationByDbName;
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
    QNetworkReply *postWholeRow(const RowSendPlan &plan);
    void emitAggregatedBlueprintUploadProgress();
    void emitAggregatedTechProcessFilesUploadProgress();

private:
    QString m_serverBaseUrl;
    QString m_token;
    QString m_createPath = QStringLiteral("/row/addRow");

    QNetworkAccessManager *m_networkManager = nullptr;
    BlueprintUploadConnector *m_blueprintUploadConnector = nullptr;
    TechProcessFilesUploadConnector *m_techProcessFilesUploadConnector = nullptr;

    QHash<QNetworkReply *, QSharedPointer<RowSendPlan>> m_addRow;
    QHash<QString, PendingBlueprintDraft> m_pendingBlueprintDrafts;
    QHash<QString, qint64> m_uploadSentByCorrelation;
    QHash<QString, qint64> m_uploadTotalByCorrelation;
    int m_activeBlueprintUploads = 0;
    QHash<QString, qint64> m_tpUploadSentByCorrelation;
    QHash<QString, qint64> m_tpUploadTotalByCorrelation;
    int m_activeTechProcessFileUploads = 0;

    QPointer<QWidget> m_dialogParent;
};
