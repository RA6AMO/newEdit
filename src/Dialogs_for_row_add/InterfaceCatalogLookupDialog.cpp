#include "Dialogs_for_row_add/InterfaceCatalogLookupDialog.h"

#include "Dialogs_for_row_add/DialogUiUtils.h"
#include "Dialogs_for_row_add/RemoteLookupTableModel.h"
#include "Lan/InterfaceCatalogLookupConnector.h"

#include <QAbstractItemView>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMessageBox>

namespace {

QString effectiveLookupTitle(const QString &fieldTitle)
{
    const QString trimmed = fieldTitle.trimmed();
    return trimmed.isEmpty() ? QStringLiteral("Выбор интерфейса") : trimmed;
}

} // namespace

InterfaceCatalogLookupDialog::InterfaceCatalogLookupDialog(QWidget *parent)
    : QDialog(parent)
{
    setupUi(this);

    m_tableModel = new RemoteLookupTableModel(this);
    m_lookupConnector = new InterfaceCatalogLookupConnector(this);

    tableView->setModel(m_tableModel);
    tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView->setSelectionMode(QAbstractItemView::SingleSelection);
    tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableView->setAlternatingRowColors(true);
    tableView->setSortingEnabled(false);
    tableView->horizontalHeader()->setStretchLastSection(true);
    tableView->verticalHeader()->setVisible(false);

    setupColumns();
    updatePagingUi();
    updateSelectionUi();

    connect(BackBTN, &QPushButton::clicked, this, &InterfaceCatalogLookupDialog::onBackClicked);
    connect(CancelBTN, &QPushButton::clicked, this, &InterfaceCatalogLookupDialog::onCancelClicked);
    connect(NextBTN, &QPushButton::clicked, this, &InterfaceCatalogLookupDialog::onNextClicked);
    connect(SearchBTN, &QPushButton::clicked, this, &InterfaceCatalogLookupDialog::onSearchClicked);
    connect(PrevPageBTN, &QPushButton::clicked, this, &InterfaceCatalogLookupDialog::onPrevPageClicked);
    connect(NextPageBTN, &QPushButton::clicked, this, &InterfaceCatalogLookupDialog::onNextPageClicked);
    connect(tableView, &QTableView::doubleClicked, this, &InterfaceCatalogLookupDialog::onTableDoubleClicked);
    connect(m_lookupConnector, &InterfaceCatalogLookupConnector::lookupReceived,
            this, &InterfaceCatalogLookupDialog::onLookupReceived);
    connect(m_lookupConnector, &InterfaceCatalogLookupConnector::lookupError,
            this, &InterfaceCatalogLookupDialog::onLookupError);
    connect(tableView->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this]() {
        bool ok = false;
        const qint64 selectedId = selectedInterfaceId(&ok);
        if (ok) {
            m_preferredInterfaceId = selectedId;
            m_hasPreferredInterfaceId = true;
        }
        updateSelectionUi();
    });
}

EditResult InterfaceCatalogLookupDialog::edit(QWidget *parent,
                                              const QString &fieldTitle,
                                              const EditResult &initial,
                                              bool canGoBack,
                                              bool isLast)
{
    InterfaceCatalogLookupDialog dlg(parent);
    DialogUiUtils::applyFieldTitle(&dlg, effectiveLookupTitle(fieldTitle));
    DialogUiUtils::configureNavButtons(dlg.BackBTN,
                                       dlg.NextBTN,
                                       canGoBack,
                                       isLast,
                                       QStringLiteral("Выбрать"),
                                       QStringLiteral("Выбрать"));
    dlg.applyInitial(initial);
    dlg.requestPage(0);

    const int result = dlg.exec();

    EditResult editResult;
    editResult.itsNullable = initial.itsNullable;
    editResult.itsNull = false;

    if (result == ResultPrev) {
        editResult.nav = EditNav::Prev;
    } else if (result == ResultNext) {
        bool ok = false;
        const qint64 interfaceId = dlg.selectedInterfaceId(&ok);
        if (!ok || interfaceId <= 0) {
            editResult.nav = EditNav::Cancel;
            return editResult;
        }
        editResult.nav = EditNav::Next;
        editResult.setScalarPayload(QVariant::fromValue(interfaceId));
        editResult.Name = dlg.selectedInterfaceName();
    } else {
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}

void InterfaceCatalogLookupDialog::onBackClicked()
{
    done(ResultPrev);
}

void InterfaceCatalogLookupDialog::onCancelClicked()
{
    reject();
}

void InterfaceCatalogLookupDialog::onNextClicked()
{
    bool ok = false;
    const qint64 interfaceId = selectedInterfaceId(&ok);
    if (!ok || interfaceId <= 0) {
        QMessageBox::warning(this,
                             QStringLiteral("Ошибка"),
                             QStringLiteral("Выберите интерфейс из списка."));
        return;
    }
    done(ResultNext);
}

void InterfaceCatalogLookupDialog::onSearchClicked()
{
    requestPage(0);
}

void InterfaceCatalogLookupDialog::onPrevPageClicked()
{
    if (m_busy || m_pageOffset <= 0) {
        return;
    }
    requestPage(qMax(0, m_pageOffset - m_pageLimit));
}

void InterfaceCatalogLookupDialog::onNextPageClicked()
{
    if (m_busy || (m_pageOffset + m_pageLimit) >= m_totalRows) {
        return;
    }
    requestPage(m_pageOffset + m_pageLimit);
}

void InterfaceCatalogLookupDialog::onTableDoubleClicked(const QModelIndex &index)
{
    if (!index.isValid()) {
        return;
    }
    tableView->selectRow(index.row());
    onNextClicked();
}

void InterfaceCatalogLookupDialog::onLookupReceived(const QVector<QVariantMap> &rows,
                                                    qint64 total,
                                                    int offset,
                                                    int limit,
                                                    quint64 requestSeq)
{
    if (requestSeq != m_activeRequestSeq) {
        return;
    }

    m_totalRows = qMax<qint64>(0, total);
    m_pageOffset = qMax(0, offset);
    m_pageLimit = qMax(1, limit);
    m_tableModel->setRows(rows);

    if (!selectPreferredRow() && m_tableModel->rowCount() > 0) {
        tableView->selectRow(0);
    }

    setBusy(false);
}

void InterfaceCatalogLookupDialog::onLookupError(const QString &message, quint64 requestSeq)
{
    if (requestSeq != m_activeRequestSeq) {
        return;
    }

    setBusy(false);
    StatusLabel->setText(message.trimmed().isEmpty()
                             ? QStringLiteral("Не удалось загрузить список интерфейсов.")
                             : message);
    QMessageBox::warning(this,
                         QStringLiteral("Ошибка"),
                         StatusLabel->text());
}

void InterfaceCatalogLookupDialog::setupColumns()
{
    QVector<RemoteLookupColumnSpec> columns = {
        { QStringLiteral("id"), QStringLiteral("ID"), 90, Qt::AlignCenter },
        { QStringLiteral("name"), QStringLiteral("Наименование"), 240, Qt::AlignLeft | Qt::AlignVCenter },
        { QStringLiteral("description"), QStringLiteral("Описание"), -1, Qt::AlignLeft | Qt::AlignVCenter }
    };
    m_tableModel->setColumns(columns);

    auto *header = tableView->horizontalHeader();
    header->setSectionResizeMode(0, QHeaderView::Fixed);
    header->setSectionResizeMode(1, QHeaderView::Interactive);
    header->setSectionResizeMode(2, QHeaderView::Stretch);
    tableView->setColumnWidth(0, columns[0].width);
    tableView->setColumnWidth(1, columns[1].width);
}

void InterfaceCatalogLookupDialog::applyInitial(const EditResult &initial)
{
    const auto initialValue = initial.effectiveValue();
    if (initialValue && initialValue->isValid()) {
        bool ok = false;
        const qint64 interfaceId = initialValue->toLongLong(&ok);
        if (ok && interfaceId > 0) {
            m_preferredInterfaceId = interfaceId;
            m_hasPreferredInterfaceId = true;
        }
    }

    const QString initialName = initial.effectiveName().trimmed();
    if (!initialName.isEmpty()) {
        SearchEdit->setText(initialName);
    }
}

void InterfaceCatalogLookupDialog::requestPage(int offset)
{
    if (!m_lookupConnector) {
        return;
    }

    m_pageOffset = qMax(0, offset);
    m_activeRequestSeq = m_nextRequestSeq++;
    setBusy(true);
    m_lookupConnector->requestLookup(SearchEdit->text().trimmed(),
                                     m_pageOffset,
                                     m_pageLimit,
                                     m_activeRequestSeq);
}

void InterfaceCatalogLookupDialog::setBusy(bool busy)
{
    m_busy = busy;
    if (busy) {
        StatusLabel->setText(QStringLiteral("Загрузка данных..."));
    } else if (m_tableModel->rowCount() == 0) {
        StatusLabel->setText(QStringLiteral("Ничего не найдено."));
    } else {
        StatusLabel->setText(QStringLiteral("Выберите интерфейс из списка."));
    }

    updatePagingUi();
    updateSelectionUi();
}

void InterfaceCatalogLookupDialog::updatePagingUi()
{
    const int rowCount = m_tableModel ? m_tableModel->rowCount() : 0;
    if (rowCount <= 0) {
        PageInfoLabel->setText(QStringLiteral("Показано 0 из %1").arg(m_totalRows));
    } else {
        const int from = m_pageOffset + 1;
        const int to = m_pageOffset + rowCount;
        PageInfoLabel->setText(QStringLiteral("Показано %1-%2 из %3").arg(from).arg(to).arg(m_totalRows));
    }

    PrevPageBTN->setEnabled(!m_busy && m_pageOffset > 0);
    NextPageBTN->setEnabled(!m_busy && (m_pageOffset + rowCount) < m_totalRows);
    SearchBTN->setEnabled(!m_busy);
}

void InterfaceCatalogLookupDialog::updateSelectionUi()
{
    bool ok = false;
    const qint64 interfaceId = selectedInterfaceId(&ok);
    Q_UNUSED(interfaceId);
    NextBTN->setEnabled(!m_busy && ok);
}

bool InterfaceCatalogLookupDialog::selectPreferredRow()
{
    if (!m_tableModel || !m_hasPreferredInterfaceId) {
        return false;
    }

    for (int row = 0; row < m_tableModel->rowCount(); ++row) {
        bool ok = false;
        const qint64 rowId = m_tableModel->valueAt(row, QStringLiteral("id")).toLongLong(&ok);
        if (ok && rowId == m_preferredInterfaceId) {
            tableView->selectRow(row);
            tableView->scrollTo(m_tableModel->index(row, 0));
            return true;
        }
    }

    return false;
}

qint64 InterfaceCatalogLookupDialog::selectedInterfaceId(bool *ok) const
{
    if (ok) {
        *ok = false;
    }
    if (!tableView || !tableView->selectionModel() || !m_tableModel) {
        return 0;
    }

    QModelIndex selectedIndex;
    const QModelIndexList selectedRows = tableView->selectionModel()->selectedRows();
    if (!selectedRows.isEmpty()) {
        selectedIndex = selectedRows.constFirst();
    } else {
        selectedIndex = tableView->selectionModel()->currentIndex();
    }
    if (!selectedIndex.isValid()) {
        return 0;
    }

    bool localOk = false;
    const qint64 interfaceId = m_tableModel->valueAt(selectedIndex.row(), QStringLiteral("id")).toLongLong(&localOk);
    if (!localOk || interfaceId <= 0) {
        return 0;
    }

    if (ok) {
        *ok = true;
    }
    return interfaceId;
}

QString InterfaceCatalogLookupDialog::selectedInterfaceName() const
{
    if (!tableView || !tableView->selectionModel() || !m_tableModel) {
        return {};
    }

    const QModelIndexList selectedRows = tableView->selectionModel()->selectedRows();
    if (selectedRows.isEmpty()) {
        return {};
    }

    return m_tableModel->valueAt(selectedRows.constFirst().row(), QStringLiteral("name")).toString().trimmed();
}
