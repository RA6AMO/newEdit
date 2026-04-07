#pragma once

#include <QDialog>
#include <QVariantMap>
#include <QVector>
#include <QtGlobal>

#include "Dialogs_for_row_add/ui_InterfaceCatalogLookupDialog.h"
#include "ValueDialogFactory.h"

class InterfaceCatalogLookupConnector;
class RemoteLookupTableModel;
class QModelIndex;

class InterfaceCatalogLookupDialog : public QDialog, private Ui::InterfaceCatalogLookupDialog
{
    Q_OBJECT

public:
    explicit InterfaceCatalogLookupDialog(QWidget *parent = nullptr);

    static EditResult edit(QWidget *parent,
                           const QString &fieldTitle,
                           const EditResult &initial,
                           bool canGoBack,
                           bool isLast);

private slots:
    void onBackClicked();
    void onCancelClicked();
    void onNextClicked();
    void onSearchClicked();
    void onPrevPageClicked();
    void onNextPageClicked();
    void onTableDoubleClicked(const QModelIndex &index);
    void onLookupReceived(const QVector<QVariantMap> &rows,
                          qint64 total,
                          int offset,
                          int limit,
                          quint64 requestSeq);
    void onLookupError(const QString &message, quint64 requestSeq);

private:
    void setupColumns();
    void applyInitial(const EditResult &initial);
    void requestPage(int offset);
    void setBusy(bool busy);
    void updatePagingUi();
    void updateSelectionUi();
    bool selectPreferredRow();
    qint64 selectedInterfaceId(bool *ok = nullptr) const;
    QString selectedInterfaceName() const;

private:
    InterfaceCatalogLookupConnector *m_lookupConnector = nullptr;
    RemoteLookupTableModel *m_tableModel = nullptr;
    quint64 m_activeRequestSeq = 0;
    quint64 m_nextRequestSeq = 1;
    qint64 m_totalRows = 0;
    int m_pageOffset = 0;
    int m_pageLimit = 50;
    qint64 m_preferredInterfaceId = 0;
    bool m_hasPreferredInterfaceId = false;
    bool m_busy = false;

    static constexpr int ResultPrev = 7001;
    static constexpr int ResultNext = 7002;
};
