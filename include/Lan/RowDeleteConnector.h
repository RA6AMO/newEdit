#pragma once
#include <QObject>
#include <QPointer>
#include <QString>
#include <QtGlobal>

class QNetworkAccessManager;
class QNetworkReply;
class QWidget;

class RowDeleteConnector : public QObject
{
    Q_OBJECT

public:
    explicit RowDeleteConnector(QObject *parent = nullptr);
    RowDeleteConnector(QString serverBaseUrl, QObject *parent = nullptr);
    ~RowDeleteConnector() override;

    void setDeleteEndpointPath(QString path);
    void setRestoreEndpointPath(QString path);
    void setDialogParent(QWidget *parent);

public slots:
    void deleteRow(const QString &table, quint64 rowId);
    void restoreRow(const QString &table, quint64 rowId);

signals:
    void rowDeleteOk(quint64 rowId);
    void rowDeleteError(const QString &message);
    void rowRestoreOk(quint64 rowId);
    void rowRestoreError(const QString &message);

private slots:
    void onDeleteFinished();
    void onRestoreFinished();

private:
    QString m_serverBaseUrl;
    QString m_token;
    QString m_deletePath = QStringLiteral("/row/delete");
    QString m_restorePath = QStringLiteral("/row/restore");
    QNetworkAccessManager *m_networkManager = nullptr;
    QPointer<QWidget> m_dialogParent;
};
