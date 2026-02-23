#pragma once

#include <QObject>
#include <QHash>

class QNetworkAccessManager;
class QNetworkReply;
class QWidget;

class BlueprintRecipientConnector : public QObject
{
    Q_OBJECT
public:
    explicit BlueprintRecipientConnector(QObject *parent = nullptr);
    BlueprintRecipientConnector(QString serverBaseUrl, QObject *parent = nullptr);
    ~BlueprintRecipientConnector() override;

    void setEndpointPath(QString path);
    void setDialogParent(QWidget *parent);

public slots:
    void requestMainBlueprint(qint64 globalId, bool detail = true,
                              const QString &savePath = QString(), bool copy = false,
                              qint64 blueprintGlobalId = 0, bool isSpecificDrawing = false);

signals:
    void downloadBusyChanged(bool busy);
    void downloadProgress(qint64 received, qint64 total);
    void downloadFinished(const QString &localPath, qint64 globalId);
    void downloadError(const QString &message, qint64 globalId);

private slots:
    void onFinished();

private:
    void updateBusyState(bool nowBusy);
    QString extractFilename(QNetworkReply *reply, qint64 globalId) const;
    QString extensionFromContentType(const QByteArray &contentType) const;

    QString m_serverBaseUrl;
    QString m_token;
    QString m_path = QStringLiteral("/blueprint/get");
    QNetworkAccessManager *m_networkManager = nullptr;
    QHash<QNetworkReply *, qint64> m_inFlightReplies;
    bool m_isBusy = false;
    QWidget *m_dialogParent = nullptr;
};
