#include "MainWind.h"

#include "pageTable.h"

#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QRegularExpression>
#include <QRegularExpressionValidator>

int MainWindow::s_openWindows = 0;

MainWindow::MainWindow(apiConnection* apiConnectionPTR, QMainWindow *parent)
    : QMainWindow(parent), apiConnectionPTR(apiConnectionPTR)
{
    setupUi(this);

    if (lineEditID) {
        auto *idValidator = new QRegularExpressionValidator(QRegularExpression(QStringLiteral("^[0-9]*$")), lineEditID);
        lineEditID->setValidator(idValidator);
        lineEditID->setPlaceholderText(QStringLiteral("ID"));
        lineEditID->clear();
    }

    ++s_openWindows;
    isPrimaryWindow = (s_openWindows == 1);

    // `treeWidget` уже создан из .ui и по факту является `LTreeWidget` (см. MainWindow.ui).
    // НЕ создаём второй LTreeWidget (иначе он будет ребёнком treeWidget и может привести к double-delete).
    Ltree = treeWidget;

    // TableInteract создаётся с parent = this, Qt автоматически удалит его при разрушении MainWindow
    tableInteract = new TableInteract(tableView,this);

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
                    infoLabel->setStyleSheet(QStringLiteral("color:#b00020;"));
                } else {
                    infoLabel->setStyleSheet(QString());
                }
            });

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

MainWindow::~MainWindow()
{
    if (s_openWindows > 0) {
        --s_openWindows;
    }
}

apiConnection* MainWindow::getApiConnection() const
{
    return apiConnectionPTR;
}
