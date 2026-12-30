#include "StockWindow.h"
#include "MainWind.h"

#include "pageTable.h"
#include "KanbanWindow.h"
#include "Theme.h"
#include "WorkshopStyle.h"

#include <QAbstractItemView>
#include <QAction>
#include <QPushButton>
#include <QCloseEvent>
#include <QHeaderView>
#include <QLineEdit>
#include <QLabel>
#include <QGuiApplication>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressBar>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSize>
#include <QSplitter>
#include <QStatusBar>
#include <QTreeWidgetItem>
#include <QTreeWidgetItemIterator>

namespace {

WorkshopStyle::Icon treeIconKind(const QTreeWidgetItem *item)
{
    if (!item) {
        return WorkshopStyle::Icon::TreeDocument;
    }

    const QString text = item->text(0);
    const auto has = [&text](const QString &needle) {
        return text.contains(needle, Qt::CaseInsensitive);
    };

    if (has(QStringLiteral("Чертеж"))) {
        return WorkshopStyle::Icon::TreeDrawing;
    }
    if (has(QStringLiteral("Техпроцесс")) || has(QStringLiteral("Версии"))) {
        return WorkshopStyle::Icon::TreeDocument;
    }
    if (has(QStringLiteral("Детал"))) {
        return WorkshopStyle::Icon::TreePart;
    }
    if (has(QStringLiteral("Инструмент")) || has(QStringLiteral("Токарн"))) {
        return WorkshopStyle::Icon::TreeTool;
    }
    if (has(QStringLiteral("Оснастк"))) {
        return WorkshopStyle::Icon::TreeFolder;
    }
    if (has(QStringLiteral("Интерфейс")) || has(QStringLiteral("Связ"))) {
        return WorkshopStyle::Icon::TreeLink;
    }
    if (item->childCount() > 0) {
        return WorkshopStyle::Icon::TreeFolder;
    }

    QString context;
    for (const QTreeWidgetItem *parent = item->parent(); parent; parent = parent->parent()) {
        context += QLatin1Char(' ');
        context += parent->text(0);
    }
    if (context.contains(QStringLiteral("Инструмент"), Qt::CaseInsensitive)
        || context.contains(QStringLiteral("Токарн"), Qt::CaseInsensitive)
        || context.contains(QStringLiteral("Оснастк"), Qt::CaseInsensitive)) {
        return WorkshopStyle::Icon::TreeTool;
    }
    return WorkshopStyle::Icon::TreeDocument;
}

void applyTreeIcons(QTreeWidget *tree)
{
    if (!tree) {
        return;
    }
    for (QTreeWidgetItemIterator it(tree); *it; ++it) {
        QTreeWidgetItem *item = *it;
        if (!item) {
            continue;
        }
        item->setIcon(0, WorkshopStyle::icon(treeIconKind(item)));
    }
}

} // namespace

int MainWindow::s_openWindows = 0;

MainWindow::MainWindow(apiConnection* apiConnectionPTR, QMainWindow *parent)
    : QMainWindow(parent), apiConnectionPTR(apiConnectionPTR)
{
    WorkshopStyle::applyToApplication();
    setupUi(this);
    auto *stock = new QPushButton(tr("Склад и оснастка"),this);
    horizontalLayout_3->insertWidget(2,stock);
    connect(stock,&QPushButton::clicked,this,[this]{ StockWindow::openFor(this); });

    if (menuBar() && menuBar()->actions().isEmpty()) {
        menuBar()->hide();
    }
    if (statusBar()) {
        statusBar()->setSizeGripEnabled(true);
        statusBar()->setFixedHeight(24);
    }

    if (gridLayout_2) {
        gridLayout_2->setContentsMargins(8, 8, 8, 6);
        gridLayout_2->setSpacing(6);
        // Верхняя панель и прогрессбар должны оставаться по высоте содержимого,
        // а всё лишнее пространство должно уходить в центральный splitter.
        gridLayout_2->setRowStretch(0, 0);
        gridLayout_2->setRowStretch(1, 1);
        gridLayout_2->setRowStretch(2, 0);
    }
    if (gridLayout) {
        gridLayout->setContentsMargins(0, 0, 0, 0);
        gridLayout->setSpacing(6);
    }
    if (horizontalLayout_3) {
        horizontalLayout_3->setContentsMargins(8, 6, 8, 6);
        horizontalLayout_3->setSpacing(6);
    }
    if (horizontalLayout) {
        horizontalLayout->setContentsMargins(0, 0, 0, 0);
        horizontalLayout->setSpacing(6);
    }
    if (horizontalLayout_4) {
        horizontalLayout_4->setContentsMargins(0, 0, 0, 0);
        horizontalLayout_4->setSpacing(0);
    }

    const auto prepareToolButton = [](QPushButton *button, WorkshopStyle::Icon iconKind) {
        if (!button) {
            return;
        }
        button->setIcon(WorkshopStyle::icon(iconKind));
        button->setIconSize(QSize(16, 16));
        button->setCursor(Qt::PointingHandCursor);
    };
    prepareToolButton(addItem, WorkshopStyle::Icon::Add);
    prepareToolButton(addFilters, WorkshopStyle::Icon::Filter);
    prepareToolButton(findByIDButton, WorkshopStyle::Icon::Search);
    prepareToolButton(OpenOtherWindBttn, WorkshopStyle::Icon::OpenWindow);

    if (auto *mainSplitter = findChild<QSplitter *>(QStringLiteral("splitter_2"))) {
        mainSplitter->setChildrenCollapsible(false);
        mainSplitter->setHandleWidth(5);
        mainSplitter->setSizes({250, qMax(1, width() - 250)});
    }
    m_progressBarMain = findChild<QProgressBar *>(QStringLiteral("progressBarMain"));
    resetBlueprintUploadUi();

    if (lineEditID) {
        auto *idValidator = new QRegularExpressionValidator(QRegularExpression(QStringLiteral("^[0-9]*$")), lineEditID);
        lineEditID->setValidator(idValidator);
        lineEditID->setPlaceholderText(QStringLiteral("ID"));
        lineEditID->setAlignment(Qt::AlignCenter);
        lineEditID->setToolTip(QStringLiteral("Введите ID записи и нажмите Enter"));
        lineEditID->clear();
    }
    if (lineEditSuit) {
        lineEditSuit->setAlignment(Qt::AlignCenter);
    }
    if (spinBoxPages) {
        spinBoxPages->setAlignment(Qt::AlignCenter);
    }
    if (spinBoxRow) {
        spinBoxRow->setAlignment(Qt::AlignCenter);
    }

    ++s_openWindows;
    isPrimaryWindow = (s_openWindows == 1);

    // `treeWidget` уже создан из .ui и по факту является `LTreeWidget` (см. MainWindow.ui).
    // НЕ создаём второй LTreeWidget (иначе он будет ребёнком treeWidget и может привести к double-delete).
    Ltree = treeWidget;
    if (treeWidget) {
        treeWidget->setIconSize(QSize(16, 16));
        treeWidget->setUniformRowHeights(true);
        treeWidget->setIndentation(16);
        treeWidget->setAnimated(false);
        applyTreeIcons(treeWidget);
    }

    // TableInteract создаётся с parent = this, Qt автоматически удалит его при разрушении MainWindow
    tableInteract = new TableInteract(tableView,this);
    if (tableView) {
        tableView->setAlternatingRowColors(true);
        tableView->setShowGrid(true);
        tableView->setIconSize(QSize(18, 18));
        tableView->setCornerButtonEnabled(false);
        tableView->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        if (QHeaderView *verticalHeader = tableView->verticalHeader()) {
            verticalHeader->setDefaultSectionSize(28);
            verticalHeader->setMinimumSectionSize(24);
        }
        if (QHeaderView *horizontalHeader = tableView->horizontalHeader()) {
            horizontalHeader->setMinimumSectionSize(48);
            horizontalHeader->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        }
    }

    // Контроллер пагинации (страница/строк на странице/подходящих всего).
    pageTable = new PageTable(spinBoxPages, spinBoxRow, lineEditSuit, this);

    connect(Ltree, &LTreeWidget::itemClicked, tableInteract, &TableInteract::tableInitializer);
    connect(addItem, &QPushButton::clicked, tableInteract, &TableInteract::addRowFromButton);
    connect(addFilters, &QPushButton::clicked, tableInteract, &TableInteract::showFiltersDlg);
    if (findByIDButton && lineEditID) {
        connect(findByIDButton, &QPushButton::clicked, this, [this]() {
            if (!tableInteract) {
                return;
            }
            tableInteract->findByIdRequested(lineEditID->text());
        });
        connect(lineEditID, &QLineEdit::returnPressed, this, [this]() {
            if (!tableInteract) {
                return;
            }
            tableInteract->findByIdRequested(lineEditID->text());
        });
    }
    if (auto* openOtherWindowButton = findChild<QPushButton*>("OpenOtherWindBttn")) {
        if (!isPrimaryWindow) {
            openOtherWindowButton->hide();
        } else {
            connect(openOtherWindowButton, &QPushButton::clicked, this, &MainWindow::openAdditionalWindow);
        }
    }
    connect(tableInteract, &TableInteract::requestOpenDrillDownWindow,
            this, &MainWindow::openDrillDownWindow);

    // PageTable -> TableInteract: когда меняется страница/лимит, запрашиваем нужный диапазон.
    connect(pageTable, &PageTable::rangeChanged,
            tableInteract, &TableInteract::onRangeChanged);

    // TableInteract -> PageTable: когда сервер прислал totalCount, обновляем UI и пересчитываем maxPages.
    connect(tableInteract, &TableInteract::totalCountChanged,
            pageTable, &PageTable::setTotalCount);

    // TableInteract -> PageTable: управление эмиссией rangeChanged (вариант B).
    connect(tableInteract, &TableInteract::requestResetToFirstPage,
            pageTable, &PageTable::resetToFirstPageAndEmitRange);
    connect(tableInteract, &TableInteract::requestEmitCurrentRange,
            pageTable, &PageTable::emitCurrentRange);

    connect(tableInteract, &TableInteract::infoMessageChanged, this,
            [this](const QString &message, bool isError) {
                QLabel *infoLabel = findChild<QLabel *>(QStringLiteral("label_for_info"));
                if (!infoLabel) {
                    return;
                }
                infoLabel->setText(message);
                if (isError) {
                    infoLabel->setStyleSheet(QStringLiteral("color:#B42318; font-weight:600;"));
                } else {
                    infoLabel->setStyleSheet(QString());
                }
            });
    connect(tableInteract, &TableInteract::blueprintUploadBusyChanged,
            this, &MainWindow::setBlueprintUploadBusy);
    connect(tableInteract, &TableInteract::blueprintUploadProgress,
            this, &MainWindow::updateBlueprintUploadProgress);
    connect(tableInteract, &TableInteract::techProcessFilesUploadBusyChanged,
            this, &MainWindow::setTechProcessFilesUploadBusy);
    connect(tableInteract, &TableInteract::techProcessFilesUploadProgress,
            this, &MainWindow::updateTechProcessFilesUploadProgress);
    connect(tableInteract, &TableInteract::techProcessFilesEditUploadBusyChanged,
            this, &MainWindow::setTechProcessFilesEditUploadBusy);
    connect(tableInteract, &TableInteract::techProcessFilesEditUploadProgress,
            this, &MainWindow::updateTechProcessFilesEditUploadProgress);
    connect(tableInteract, &TableInteract::blueprintDownloadBusyChanged,
            this, &MainWindow::setBlueprintDownloadBusy);
    connect(tableInteract, &TableInteract::blueprintDownloadProgress,
            this, &MainWindow::updateBlueprintDownloadProgress);
    connect(tableInteract, &TableInteract::techProcessFilesDownloadBusyChanged,
            this, &MainWindow::setTechProcessFilesDownloadBusy);
    connect(tableInteract, &TableInteract::techProcessFilesDownloadProgress,
            this, &MainWindow::updateTechProcessFilesDownloadProgress);
    connect(tableInteract, &TableInteract::blueprintUpdateUploadBusyChanged,
            this, &MainWindow::setBlueprintUpdateUploadBusy);
    connect(tableInteract, &TableInteract::blueprintUpdateUploadProgress,
            this, &MainWindow::updateBlueprintUpdateUploadProgress);

}

void MainWindow::inicialiseTable()
{
    tableInteract->tableInitializer(1);
}

void MainWindow::openAdditionalWindow()
{
    if (!isPrimaryWindow) {
        return;
    }
    if (s_openWindows >= MAX_WINDOWS) {
        return;
    }

    auto* window = new MainWindow(apiConnectionPTR, nullptr);
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->show();
    window->inicialiseTable();
}

void MainWindow::openKanbanWindow()
{
    static QPointer<KanbanWindow> kanbanWindow;

    if (!kanbanWindow) {
        kanbanWindow = new KanbanWindow(this);
        kanbanWindow->setAttribute(Qt::WA_DeleteOnClose);
        kanbanWindow->setStyleSheet(Theme::styleSheet());
    }

    kanbanWindow->show();
    kanbanWindow->setWindowState(kanbanWindow->windowState() & ~Qt::WindowMinimized);
    kanbanWindow->raise();
    kanbanWindow->activateWindow();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    const auto boards = findChildren<KanbanWindow *>();
    for (KanbanWindow *board : boards) {
        board->close();
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::openDrillDownWindow(const DrillDownRequest &request)
{
    if (!request.openInNewWindow) {
        if (tableInteract) {
            tableInteract->executeDrillDown(request);
        }
        return;
    }
    if (s_openWindows >= MAX_WINDOWS) {
        QMessageBox::information(this,
                                 QStringLiteral("Информация"),
                                 QStringLiteral("Открыто максимум окон"),
                                 QMessageBox::Ok);
        return;
    }

    auto *window = new MainWindow(apiConnectionPTR, nullptr);
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->show();
    if (window->tableInteract) {
        window->tableInteract->executeDrillDown(request);
    }
}

MainWindow::~MainWindow()
{
    resetBlueprintUploadUi();
    if (s_openWindows > 0) {
        --s_openWindows;
    }
}

apiConnection* MainWindow::getApiConnection() const
{
    return apiConnectionPTR;
}

void MainWindow::setBlueprintUploadBusy(bool busy)
{
    m_blueprintUploadBusy = busy;

    if (m_blueprintUploadBusy
        || m_techProcessFilesUploadBusy
        || m_techProcessFilesEditUploadBusy
        || m_blueprintDownloadBusy
        || m_techProcessFilesDownloadBusy
        || m_blueprintUpdateUploadBusy) {
        if (m_progressBarMain) {
            m_progressBarMain->show();
        }
        if (!m_blueprintUploadBusyCursorOwned) {
            QGuiApplication::setOverrideCursor(Qt::BusyCursor);
            m_blueprintUploadBusyCursorOwned = true;
        }
        return;
    }

    resetBlueprintUploadUi();
}

void MainWindow::setTechProcessFilesUploadBusy(bool busy)
{
    m_techProcessFilesUploadBusy = busy;
    setBlueprintUploadBusy(m_blueprintUploadBusy);
}

void MainWindow::setTechProcessFilesEditUploadBusy(bool busy)
{
    m_techProcessFilesEditUploadBusy = busy;
    setBlueprintUploadBusy(m_blueprintUploadBusy);
}

void MainWindow::setBlueprintDownloadBusy(bool busy)
{
    m_blueprintDownloadBusy = busy;
    setBlueprintUploadBusy(m_blueprintUploadBusy);
}

void MainWindow::setTechProcessFilesDownloadBusy(bool busy)
{
    m_techProcessFilesDownloadBusy = busy;
    setBlueprintUploadBusy(m_blueprintUploadBusy);
}

void MainWindow::setBlueprintUpdateUploadBusy(bool busy)
{
    m_blueprintUpdateUploadBusy = busy;
    setBlueprintUploadBusy(m_blueprintUploadBusy);
}

void MainWindow::updateBlueprintUploadProgress(qint64 sent, qint64 total)
{
    if (!m_progressBarMain) {
        return;
    }

    m_progressBarMain->show();
    if (total <= 0) {
        m_progressBarMain->setRange(0, 0);
        return;
    }

    qint64 safeSent = sent;
    if (safeSent < 0) {
        safeSent = 0;
    } else if (safeSent > total) {
        safeSent = total;
    }

    m_progressBarMain->setRange(0, 100);
    m_progressBarMain->setValue(static_cast<int>((safeSent * 100) / total));
}

void MainWindow::updateBlueprintDownloadProgress(qint64 sent, qint64 total)
{
    updateBlueprintUploadProgress(sent, total);
}

void MainWindow::updateTechProcessFilesDownloadProgress(qint64 received, qint64 total)
{
    updateBlueprintUploadProgress(received, total);
}

void MainWindow::updateTechProcessFilesUploadProgress(qint64 sent, qint64 total)
{
    updateBlueprintUploadProgress(sent, total);
}

void MainWindow::updateTechProcessFilesEditUploadProgress(qint64 sent, qint64 total)
{
    updateBlueprintUploadProgress(sent, total);
}

void MainWindow::updateBlueprintUpdateUploadProgress(qint64 sent, qint64 total)
{
    updateBlueprintUploadProgress(sent, total);
}

void MainWindow::resetBlueprintUploadUi()
{
    m_blueprintUploadBusy = false;
    m_techProcessFilesUploadBusy = false;
    m_techProcessFilesEditUploadBusy = false;
    m_blueprintDownloadBusy = false;
    m_techProcessFilesDownloadBusy = false;
    m_blueprintUpdateUploadBusy = false;

    if (m_progressBarMain) {
        m_progressBarMain->setRange(0, 100);
        m_progressBarMain->setValue(0);
        m_progressBarMain->hide();
    }

    if (m_blueprintUploadBusyCursorOwned) {
        QGuiApplication::restoreOverrideCursor();
        m_blueprintUploadBusyCursorOwned = false;
    }
}
