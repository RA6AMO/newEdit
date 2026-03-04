#pragma once

#include <QObject>
#include <QVector>

#include "Dialogs_for_row_add/FilesAdd/FileEntry.h"

class QNetworkAccessManager;
class QNetworkReply;
class QWidget;

class TechProcessFilesDownloadConnector : public QObject
{
    Q_OBJECT
public:
    explicit TechProcessFilesDownloadConnector(QObject *parent = nullptr);
    TechProcessFilesDownloadConnector(QString serverBaseUrl, QObject *parent = nullptr);
    ~TechProcessFilesDownloadConnector() override;

    void setEndpointPath(QString path);
    void setDialogParent(QWidget *parent);

public slots:
    void downloadFiles(const QVector<FileEntry> &files, const QString &saveDir);

signals:
    void downloadBusyChanged(bool busy);
    void downloadProgress(qint64 received, qint64 total);
    void downloadFinished(const QString &summary);
    void downloadError(const QString &message);

private slots:
    void onFinished();

private:
    void updateBusyState(bool nowBusy);
    void startNextDownload();

    QString m_serverBaseUrl;
    QString m_token;
    QString m_path = QStringLiteral("/tech_process_files/download");
    QNetworkAccessManager *m_networkManager = nullptr;
    QWidget *m_dialogParent = nullptr;
    bool m_isBusy = false;

    QVector<FileEntry> m_pendingFiles;
    QString m_saveDir;
    int m_currentIndex = 0;
    qint64 m_totalBytesReceived = 0;
    qint64 m_totalBytesExpected = 0;
    int m_successCount = 0;
    QNetworkReply *m_currentReply = nullptr;
};
