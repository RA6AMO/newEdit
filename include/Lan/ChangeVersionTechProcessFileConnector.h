#pragma once

#include <QVector>
#include <QObject>
#include <QString>
#include <QtGlobal>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"

class QNetworkAccessManager;

class ChangeVersionTechProcessFileConnector : public QObject
{
    Q_OBJECT

public:
    explicit ChangeVersionTechProcessFileConnector(QObject *parent = nullptr);
    ChangeVersionTechProcessFileConnector(QString serverBaseUrl, QObject *parent = nullptr);
    ~ChangeVersionTechProcessFileConnector() override;

    void setEndpointPath(QString path);
    void setApplyDeltaEndpointPath(QString path);

public slots:
    void requestChangeVersionById(quint64 id, const QString &intent = QStringLiteral("edit"));
    void applyVersionFilesDelta(quint64 versionId,
                                const QVector<QString> &deleteFileIds,
                                const QVector<FileEntry> &addFiles);

signals:
    void changeVersionOk(quint64 id);
    void changeVersionFilesLoaded(quint64 versionId, const QVector<FileEntry> &files, const QString &intent);
    void changeVersionError(const QString &message);
    void versionFilesDeltaUploadStarted(quint64 versionId);
    void versionFilesDeltaUploadProgress(quint64 versionId, qint64 sent, qint64 total);
    void versionFilesDeltaUploadFinished(quint64 versionId, bool success, const QString &errorText);

private slots:
    void onReplyFinished();

private:
    QString m_serverBaseUrl;
    QString m_token;
    QString m_endpointPath = QStringLiteral("/tech_process_files/change_version");
    QString m_applyDeltaEndpointPath = QStringLiteral("/tech_process_files/change_version/apply_delta");
    QNetworkAccessManager *m_networkManager = nullptr;
};
