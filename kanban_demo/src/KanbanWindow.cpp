#include "KanbanWindow.h"

#include "BoardColumn.h"
#include "DetailPanel.h"
#include "NewBatchDialog.h"
#include "ReasonDialog.h"
#include "SummaryDialog.h"
#include "Theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QGraphicsDropShadowEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace
{
constexpr int kPanelWidth = 430;
} // namespace

KpiCard::KpiCard(const QString &label, const QColor &accent, QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("Kpi"));
    setMinimumHeight(98);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 14, 18, 14);
    layout->setSpacing(6);

    auto *top = new QHBoxLayout;
    top->setSpacing(8);
    auto *dot = new QLabel(this);
    dot->setFixedSize(8, 8);
    dot->setStyleSheet(QStringLiteral("background:%1;border-radius:4px;").arg(accent.name()));
    auto *caption = new QLabel(label, this);
    caption->setObjectName(QStringLiteral("KpiLabel"));
    top->addWidget(dot);
    top->addWidget(caption);
    top->addStretch();

    m_value = new QLabel(QStringLiteral("0"), this);
    m_value->setObjectName(QStringLiteral("KpiValue"));
    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("KpiHint"));

    layout->addLayout(top);
    layout->addWidget(m_value);
    layout->addWidget(m_hint);
}

void KpiCard::setValue(const QString &value, const QString &hint)
{
    m_value->setText(value);
    m_hint->setText(hint);
}

KanbanWindow::KanbanWindow(QWidget *parent)
    : QMainWindow(parent)
{
    m_parts = Demo::makeParts();
    buildUi();
    refresh();

    setWindowTitle(QStringLiteral("Внедрение деталей · демо-доска"));
    setMinimumSize(1280, 800);

    if (QScreen *screen = QGuiApplication::primaryScreen())
    {
        const QRect available = screen->availableGeometry();
        const QSize desired(qMin(1680, available.width() - 40),
                            qMin(980, available.height() - 60));
        resize(desired);
        move(available.x() + (available.width() - width()) / 2,
             available.y() + (available.height() - height()) / 2);
    }
    else
    {
        resize(1680, 980);
    }
}

void KanbanWindow::buildUi()
{
    m_root = new QWidget(this);
    m_root->setObjectName(QStringLiteral("Root"));
    setCentralWidget(m_root);

    auto *outer = new QVBoxLayout(m_root);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // ── Шапка ────────────────────────────────────────────────────────────
    auto *header = new QWidget(m_root);
    header->setObjectName(QStringLiteral("Header"));
    header->setFixedHeight(kHeaderHeight);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(24, 0, 24, 0);
    headerLayout->setSpacing(14);

    auto *logo = new QLabel(QStringLiteral("БЗ"), header);
    logo->setObjectName(QStringLiteral("Logo"));
    logo->setFixedSize(42, 42);
    logo->setAlignment(Qt::AlignCenter);

    auto *titles = new QVBoxLayout;
    titles->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("Внедрение деталей"), header);
    title->setObjectName(QStringLiteral("HeaderTitle"));
    auto *subtitle = new QLabel(
        QStringLiteral("Единая доска: технологи · программисты ЧПУ · конструкторы · цех"), header);
    subtitle->setObjectName(QStringLiteral("HeaderSub"));
    titles->addWidget(title);
    titles->addWidget(subtitle);

    auto *badge = new QLabel(QStringLiteral("ДЕМО · данные не сохраняются"), header);
    badge->setObjectName(QStringLiteral("DemoBadge"));

    auto *help = new QPushButton(QStringLiteral("Как это работает"), header);
    help->setObjectName(QStringLiteral("HeaderBtn"));
    help->setCursor(Qt::PointingHandCursor);

    connect(help, &QPushButton::clicked, this, [this]() {
        QMessageBox::information(
            this, QStringLiteral("Как читать доску"),
            QStringLiteral(
                "Карточка — это партия деталей, колонка — стадия её внедрения.\n\n"
                "Внутри карточки отметки только тех отделов, которые нужны по маршруту:\n"
                "Т — технолог, П — программист ЧПУ, К — конструктор, Ц — цех.\n"
                "Зелёная — готово, синяя — в работе, серая — ещё не начинали, "
                "красная — блокер.\n\n"
                "Число справа сверху — сколько дней партия стоит на текущем этапе. "
                "Больше 7 дней подсвечивается красным.\n\n"
                "При передаче карточки нужно выбрать причину из готового списка "
                "или вписать свою. Возврат назад помечается «доработкой».\n\n"
                "Кнопка «Сводка руководителя» показывает, сколько партий где стоит, "
                "где просрочки и блокеры.\n\n"
                "Кнопка «+ Новая партия» заводит партию: реквизиты, размер, срок "
                "и галочки этапов маршрута (можно выбрать шаблон).\n\n"
                "Если в маршруте не хватает этапа, в панели партии есть "
                "«+ Добавить этап» — он встанет после текущего."));
    });

    auto *summary = new QPushButton(QStringLiteral("Сводка руководителя"), header);
    summary->setObjectName(QStringLiteral("HeaderPrimary"));
    summary->setCursor(Qt::PointingHandCursor);
    connect(summary, &QPushButton::clicked, this, [this]() {
        SummaryDialog dialog(m_parts, this);
        dialog.exec();
    });

    auto *newBatch = new QPushButton(QStringLiteral("+ Новая партия"), header);
    newBatch->setObjectName(QStringLiteral("HeaderBtn"));
    newBatch->setCursor(Qt::PointingHandCursor);
    connect(newBatch, &QPushButton::clicked, this, &KanbanWindow::createBatch);

    headerLayout->addWidget(logo);
    headerLayout->addLayout(titles);
    headerLayout->addStretch();
    headerLayout->addWidget(newBatch);
    headerLayout->addWidget(summary);
    headerLayout->addWidget(help);
    headerLayout->addWidget(badge);
    outer->addWidget(header);

    // ── Контент ──────────────────────────────────────────────────────────
    auto *content = new QWidget(m_root);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(24, 18, 24, 14);
    contentLayout->setSpacing(14);

    auto *kpiRow = new QHBoxLayout;
    kpiRow->setSpacing(14);
    m_kpiWork = new KpiCard(QStringLiteral("В РАБОТЕ"), Theme::Indigo, content);
    m_kpiLate = new KpiCard(QStringLiteral("ПРОСРОЧЕНО"), Theme::Danger, content);
    m_kpiBlocked = new KpiCard(QStringLiteral("С БЛОКЕРОМ"), Theme::Warn, content);
    m_kpiDone = new KpiCard(QStringLiteral("ВНЕДРЕНО"), Theme::Success, content);
    kpiRow->addWidget(m_kpiWork, 1);
    kpiRow->addWidget(m_kpiLate, 1);
    kpiRow->addWidget(m_kpiBlocked, 1);
    kpiRow->addWidget(m_kpiDone, 1);
    contentLayout->addLayout(kpiRow);

    auto *toolbar = new QHBoxLayout;
    toolbar->setSpacing(10);

    m_hint = new QLabel(
        QStringLiteral("Перетащите карточку между колонками · клик открывает партию"), content);
    m_hint->setObjectName(QStringLiteral("Hint"));

    m_search = new QLineEdit(content);
    m_search->setObjectName(QStringLiteral("Search"));
    m_search->setPlaceholderText(QStringLiteral("Поиск: партия, шифр, заказ"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(255);

    m_role = new QComboBox(content);
    m_role->setFixedWidth(225);
    m_role->setCursor(Qt::PointingHandCursor);
    for (const QString &role : Demo::Roles)
        m_role->addItem(QStringLiteral("%1 · %2").arg(role, Demo::userNameForRole(role)), role);

    m_onlyMine = new QCheckBox(QStringLiteral("Только мои"), content);
    m_onlyMine->setCursor(Qt::PointingHandCursor);

    toolbar->addWidget(m_hint);
    toolbar->addStretch();
    toolbar->addWidget(m_search);
    toolbar->addWidget(m_role);
    toolbar->addWidget(m_onlyMine);
    contentLayout->addLayout(toolbar);

    auto *boardScroll = new QScrollArea(content);
    boardScroll->setWidgetResizable(true);
    boardScroll->setFrameShape(QFrame::NoFrame);
    boardScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    boardScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    boardScroll->setStyleSheet(QStringLiteral("QScrollArea{background:transparent;border:none;}"));

    auto *board = new QWidget;
    board->setMinimumWidth(5 * 300 + 4 * 14);
    auto *boardLayout = new QHBoxLayout(board);
    boardLayout->setContentsMargins(0, 0, 0, 0);
    boardLayout->setSpacing(14);
    boardLayout->addStretch(1);

    for (int stage = 0; stage < Demo::Stages.size(); ++stage)
    {
        auto *column = new BoardColumn(stage, Demo::Stages.at(stage), Theme::stageColor(stage), board);
        connect(column, &BoardColumn::partClicked, this, &KanbanWindow::openPart);
        connect(column, &BoardColumn::partDropped, this, [this](int id, int newStage) {
            QTimer::singleShot(0, this, [this, id, newStage]() { movePart(id, newStage); });
        });
        m_columns.append(column);
        boardLayout->addWidget(column);
    }
    boardLayout->addStretch(1);
    boardScroll->setWidget(board);
    contentLayout->addWidget(boardScroll, 1);

    auto *footer = new QLabel(
        QStringLiteral("Демонстрационные данные · сервер не подключён · "
                       "Т — технолог, П — программист, К — конструктор, Ц — цех"),
        content);
    footer->setObjectName(QStringLiteral("Hint"));
    contentLayout->addWidget(footer);

    outer->addWidget(content, 1);

    // ── Панель детали ────────────────────────────────────────────────────
    m_panel = new DetailPanel(m_root);
    m_panel->hide();
    auto *shadow = new QGraphicsDropShadowEffect(m_panel);
    shadow->setBlurRadius(38);
    shadow->setOffset(-10, 0);
    shadow->setColor(QColor(15, 23, 42, 60));
    m_panel->setGraphicsEffect(shadow);

    connect(m_panel, &DetailPanel::closed, this, &KanbanWindow::closePanel);
    connect(m_panel, &DetailPanel::takeWork, this, &KanbanWindow::takeWork);
    connect(m_panel, &DetailPanel::blockerRequested, this, &KanbanWindow::requestBlocker);
    connect(m_panel, &DetailPanel::clearBlockerRequested, this, &KanbanWindow::clearBlocker);
    connect(m_panel, &DetailPanel::addStageRequested, this, &KanbanWindow::addStage);

    connect(m_search, &QLineEdit::textChanged, this, [this]() { refresh(); });
    connect(m_role, &QComboBox::currentIndexChanged, this, [this]() { refresh(); });
    connect(m_onlyMine, &QCheckBox::toggled, this, [this]() { refresh(); });

    auto *escape = new QShortcut(QKeySequence::Cancel, this);
    connect(escape, &QShortcut::activated, this, &KanbanWindow::closePanel);
}

void KanbanWindow::selectRole(const QString &role)
{
    const int index = m_role->findData(role);
    if (index >= 0)
        m_role->setCurrentIndex(index);
}

void KanbanWindow::setOnlyMine(bool enabled)
{
    m_onlyMine->setChecked(enabled);
}

void KanbanWindow::openPartById(int id)
{
    openPart(id);
}

void KanbanWindow::demoTakeWork(int id)
{
    takeWork(id);
}

void KanbanWindow::demoAddStage(int id, const QString &stage)
{
    addStage(id, stage);
}

void KanbanWindow::demoSummary(const QString &shotPath)
{
    auto *dialog = new SummaryDialog(m_parts, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();

    QTimer::singleShot(650, dialog, [dialog, shotPath]() {
        QDir().mkpath(QFileInfo(shotPath).absolutePath());
        dialog->grab().save(shotPath);
        QCoreApplication::quit();
    });
}

void KanbanWindow::demoReason(int id, int targetColumn, const QString &shotPath)
{
    Part *part = findPart(id);
    if (!part)
        return;

    const bool isReturn = targetColumn < Demo::columnOf(*part);
    auto *dialog = new ReasonDialog(*part, targetColumn, isReturn,
                                    Demo::reasonsFor(*part, targetColumn, isReturn), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();

    QTimer::singleShot(600, dialog, [dialog, shotPath]() {
        QDir().mkpath(QFileInfo(shotPath).absolutePath());
        dialog->grab().save(shotPath);
        QCoreApplication::quit();
    });
}

QString KanbanWindow::currentRole() const
{
    const QString role = m_role->currentData().toString();
    return role.isEmpty() ? Demo::Roles.first() : role;
}

int KanbanWindow::mineStage() const
{
    return Demo::stageForRole(currentRole());
}

bool KanbanWindow::isMine(const Part &part) const
{
    return part.stage < part.route.size() && Demo::columnOf(part) == mineStage();
}

bool KanbanWindow::matches(const Part &part) const
{
    const QString query = m_search->text().trimmed();
    if (query.isEmpty())
        return true;
    return part.name.contains(query, Qt::CaseInsensitive)
        || part.code.contains(query, Qt::CaseInsensitive)
        || part.order.contains(query, Qt::CaseInsensitive)
        || part.customer.contains(query, Qt::CaseInsensitive);
}

Part *KanbanWindow::findPart(int id)
{
    for (Part &part : m_parts)
        if (part.id == id)
            return &part;
    return nullptr;
}

void KanbanWindow::refresh()
{
    const bool onlyMine = m_onlyMine->isChecked();
    const int myStage = mineStage();

    if (m_hint)
    {
        m_hint->setText(
            onlyMine
                ? QStringLiteral("Показаны только ваши партии · снимите «Только мои», "
                                 "чтобы увидеть всю доску")
                : QStringLiteral("Перетащите карточку между колонками · клик открывает партию"));
    }

    const QString emptyText = onlyMine ? QStringLiteral("Нет моих партий")
                                       : QStringLiteral("Нет деталей");

    for (int stage = 0; stage < m_columns.size(); ++stage)
    {
        QVector<Part> visible;
        for (const Part &part : m_parts)
        {
            if (Demo::columnOf(part) != stage)
                continue;
            if (!matches(part))
                continue;
            if (onlyMine && !isMine(part))
                continue;
            visible.append(part);
        }

        // Самые «застрявшие» — сверху.
        std::sort(visible.begin(), visible.end(), [](const Part &a, const Part &b) {
            return a.stageSince < b.stageSince;
        });

        m_columns.at(stage)->setCards(visible, myStage, emptyText);
    }

    updateKpi();
}

void KanbanWindow::updateKpi()
{
    const QDate today = QDate::currentDate();
    int work = 0;
    int late = 0;
    int blocked = 0;
    int done = 0;

    for (const Part &part : m_parts)
    {
        if (part.stage >= part.route.size())
        {
            ++done;
            continue;
        }
        ++work;
        if (part.due < today)
            ++late;
        if (!part.blocker.isEmpty())
            ++blocked;
    }

    m_kpiWork->setValue(QString::number(work),
                        QStringLiteral("%1 из %2 партий · по заводу").arg(work).arg(m_parts.size()));
    m_kpiLate->setValue(QString::number(late), QStringLiteral("срок уже прошёл"));
    m_kpiBlocked->setValue(QString::number(blocked), QStringLiteral("мешают движению"));
    m_kpiDone->setValue(QString::number(done), QStringLiteral("за текущий месяц"));
}

void KanbanWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (m_panel && m_panel->isVisible())
        positionPanel(false);
}

void KanbanWindow::positionPanel(bool animate)
{
    if (!m_panel)
        return;

    const int width = m_root->width();
    const int height = m_root->height();
    const QPoint target(width - kPanelWidth, kHeaderHeight);

    m_panel->resize(kPanelWidth, qMax(320, height - kHeaderHeight));

    const bool wasHidden = !m_panel->isVisible();
    if (wasHidden)
    {
        m_panel->move(width, kHeaderHeight);
        m_panel->show();
        m_panel->raise();
    }

    if (m_panelAnimation)
    {
        m_panelAnimation->stop();
        m_panelAnimation->deleteLater();
        m_panelAnimation = nullptr;
    }

    if (!animate)
    {
        m_panel->move(target);
        return;
    }

    m_panelAnimation = new QPropertyAnimation(m_panel, "pos", this);
    m_panelAnimation->setDuration(240);
    m_panelAnimation->setEasingCurve(QEasingCurve::OutCubic);
    m_panelAnimation->setStartValue(m_panel->pos());
    m_panelAnimation->setEndValue(target);
    m_panelAnimation->start();
}

void KanbanWindow::openPart(int id)
{
    Part *part = findPart(id);
    if (!part)
        return;

    m_openPartId = id;
    m_panel->showPart(*part, currentRole());
    positionPanel(true);
}

void KanbanWindow::closePanel()
{
    if (!m_panel || !m_panel->isVisible())
        return;

    m_openPartId = -1;

    if (m_panelAnimation)
    {
        m_panelAnimation->stop();
        m_panelAnimation->deleteLater();
        m_panelAnimation = nullptr;
    }

    m_panelAnimation = new QPropertyAnimation(m_panel, "pos", this);
    m_panelAnimation->setDuration(200);
    m_panelAnimation->setEasingCurve(QEasingCurve::InCubic);
    m_panelAnimation->setStartValue(m_panel->pos());
    m_panelAnimation->setEndValue(QPoint(m_root->width(), kHeaderHeight));
    connect(m_panelAnimation, &QPropertyAnimation::finished, m_panel, [this]() {
        if (m_openPartId < 0)
            m_panel->hide();
    });
    m_panelAnimation->start();
}

void KanbanWindow::movePart(int id, int targetColumn)
{
    Part *part = findPart(id);
    if (!part)
        return;

    const int currentColumn = Demo::columnOf(*part);
    if (currentColumn == targetColumn)
        return;

    if (targetColumn < Demo::Stages.size() - 1
        && !part->route.contains(Demo::Stages.at(targetColumn)))
    {
        toast(QStringLiteral("Этап «%1» не входит в маршрут этой партии")
                  .arg(Demo::Stages.at(targetColumn)));
        return;
    }

    const bool isReturn = targetColumn < currentColumn;
    const QStringList reasons = Demo::reasonsFor(*part, targetColumn, isReturn);

    ReasonDialog dialog(*part, targetColumn, isReturn, reasons, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    applyMove(id, targetColumn, dialog.reason(), dialog.comment());
}

void KanbanWindow::applyMove(int id, int targetColumn, const QString &reason, const QString &comment)
{
    Part *part = findPart(id);
    if (!part)
        return;

    const QDate today = QDate::currentDate();
    const int currentColumn = Demo::columnOf(*part);
    const bool wasDone = (part->stage >= part->route.size());
    const QString fromName = wasDone ? QStringLiteral("Внедрено")
                                     : part->route.value(part->stage);
    const QString toName = (targetColumn >= Demo::Stages.size() - 1)
                               ? QStringLiteral("Внедрено")
                               : Demo::Stages.value(targetColumn);
    const bool isReturn = targetColumn < currentColumn;

    QString commentSuffix;
    if (!comment.isEmpty())
        commentSuffix = QStringLiteral(" · комментарий: %1").arg(comment);

    if (targetColumn >= Demo::Stages.size() - 1)
    {
        part->stage = part->route.size();
        for (const QString &key : part->route)
            part->tracks[key] = TrackState::Done;
        part->blocker.clear();
        part->rework = false;
        part->reworkReason.clear();
        part->owner.clear();
        part->ownerRole.clear();
        part->stageSince = today;
        part->history.prepend({today, QStringLiteral("Внедрено · причина: %1%2")
                                          .arg(reason, commentSuffix)});
        toast(QStringLiteral("«%1» внедрена в производство").arg(part->name));
    }
    else
    {
        const int newIndex = part->route.indexOf(Demo::Stages.value(targetColumn));
        if (newIndex < 0)
            return;

        part->stage = newIndex;
        part->stageSince = today;
        part->rework = isReturn;
        part->reworkReason = isReturn ? reason : QString();
        if (!isReturn)
            part->blocker.clear();

        for (int i = 0; i < part->route.size(); ++i)
        {
            const QString key = part->route.at(i);
            if (i < newIndex)
                part->tracks[key] = TrackState::Done;
            else if (i == newIndex)
                part->tracks[key] = part->blocker.isEmpty() ? TrackState::Active
                                                            : TrackState::Blocked;
            else
                part->tracks[key] = TrackState::Waiting;
        }

        part->ownerRole = Demo::roleForStage(part->route.at(newIndex));
        part->owner = Demo::userNameForRole(part->ownerRole);

        const QString verb = isReturn ? QStringLiteral("Возврат") : QStringLiteral("Передано");
        part->history.prepend({today, QStringLiteral("%1: «%2» → «%3» · причина: %4%5")
                                          .arg(verb, fromName, toName, reason, commentSuffix)});

        toast(isReturn ? QStringLiteral("«%1» возвращена: %2").arg(part->name, reason)
                       : QStringLiteral("«%1» → «%2»").arg(part->name, toName));
    }

    refresh();

    if (m_openPartId == id && m_panel->isVisible())
        m_panel->showPart(*findPart(id), currentRole());
}

void KanbanWindow::createBatch()
{
    NewBatchDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const QStringList route = dialog.route();
    if (route.isEmpty())
        return;

    int nextId = 1;
    for (const Part &existing : m_parts)
        nextId = qMax(nextId, existing.id + 1);

    Part part;
    part.id = nextId;
    part.name = dialog.partName();
    part.code = dialog.code();
    part.batch = QStringLiteral("П-%1").arg(2600 + nextId);
    part.batchQty = dialog.quantity();
    part.sampleQty = 1;
    part.order = dialog.order();
    part.customer = dialog.customer();
    part.route = route;
    part.stage = 0;
    part.stageSince = QDate::currentDate();
    part.due = dialog.due();
    part.ownerRole = Demo::roleForStage(route.first());
    part.owner = Demo::userNameForRole(part.ownerRole);

    for (int i = 0; i < route.size(); ++i)
        part.tracks.insert(route.at(i), i == 0 ? TrackState::Active : TrackState::Waiting);

    part.history.append({QDate::currentDate(),
                         QStringLiteral("Партия создана · маршрут %1").arg(Demo::routeLabel(part))});
    part.history.append({QDate::currentDate(),
                         QStringLiteral("Заявка создана · %1").arg(part.customer)});

    m_parts.append(part);
    refresh();
    openPart(part.id);
    toast(QStringLiteral("«%1» создана · этап «%2»").arg(part.name, route.first()));
}

void KanbanWindow::addStage(int id, const QString &stage)
{
    Part *part = findPart(id);
    if (!part || part->stage >= part->route.size())
        return;
    if (!Demo::TrackKeys.contains(stage) || part->route.contains(stage))
        return;

    const QString currentKey = part->route.at(part->stage);
    if (Demo::TrackKeys.indexOf(stage) <= Demo::TrackKeys.indexOf(currentKey))
        return;

    part->route.append(stage);
    std::sort(part->route.begin(), part->route.end(), [](const QString &a, const QString &b) {
        return Demo::TrackKeys.indexOf(a) < Demo::TrackKeys.indexOf(b);
    });

    part->stage = part->route.indexOf(currentKey);
    for (int i = 0; i < part->route.size(); ++i)
    {
        const QString key = part->route.at(i);
        if (i < part->stage)
            part->tracks[key] = TrackState::Done;
        else if (i == part->stage)
            part->tracks[key] = part->blocker.isEmpty() ? TrackState::Active
                                                        : TrackState::Blocked;
        else
            part->tracks[key] = TrackState::Waiting;
    }

    part->history.prepend({QDate::currentDate(),
                           QStringLiteral("Добавлен этап «%1» · маршрут %2")
                               .arg(stage, Demo::routeLabel(*part))});

    refresh();
    if (m_openPartId == id)
        m_panel->showPart(*part, currentRole());
    toast(QStringLiteral("Этап «%1» добавлен в маршрут").arg(stage));
}

void KanbanWindow::takeWork(int id)
{
    Part *part = findPart(id);
    if (!part || part->stage >= part->route.size())
        return;
    if (Demo::columnOf(*part) != mineStage())
        return;

    const QDate today = QDate::currentDate();
    part->ownerRole = currentRole();
    part->owner = Demo::userNameForRole(part->ownerRole);
    part->stageSince = today;

    const QString key = part->route.value(part->stage);
    if (part->tracks.value(key) == TrackState::Waiting)
        part->tracks[key] = part->blocker.isEmpty() ? TrackState::Active : TrackState::Blocked;

    part->history.prepend(
        {today, QStringLiteral("Взято в работу · %1").arg(part->owner)});

    refresh();
    if (m_openPartId == id)
        m_panel->showPart(*part, currentRole());
    toast(QStringLiteral("Партия закреплена за вами"));
}

void KanbanWindow::requestBlocker(int id)
{
    Part *part = findPart(id);
    if (!part || part->stage >= part->route.size())
        return;

    bool ok = false;
    const QString reason = QInputDialog::getText(this, QStringLiteral("Блокер"),
                                                 QStringLiteral("Что мешает движению детали?"),
                                                 QLineEdit::Normal,
                                                 QStringLiteral("Нет оснастки"), &ok)
                               .trimmed();
    if (!ok || reason.isEmpty())
        return;

    part->blocker = reason;
    const QString key = part->route.value(part->stage);
    part->tracks[key] = TrackState::Blocked;
    part->history.prepend({QDate::currentDate(), QStringLiteral("Блокер: %1").arg(reason)});

    refresh();
    if (m_openPartId == id)
        m_panel->showPart(*part, currentRole());
    toast(QStringLiteral("Блокер зафиксирован — карточка подсвечена"));
}

void KanbanWindow::clearBlocker(int id)
{
    Part *part = findPart(id);
    if (!part || part->blocker.isEmpty())
        return;

    part->blocker.clear();
    const QString key = part->route.value(part->stage);
    if (part->tracks.value(key) == TrackState::Blocked)
        part->tracks[key] = TrackState::Active;
    part->history.prepend({QDate::currentDate(), QStringLiteral("Блокер снят")});

    refresh();
    if (m_openPartId == id)
        m_panel->showPart(*part, currentRole());
    toast(QStringLiteral("Блокер снят"));
}

void KanbanWindow::toast(const QString &text)
{
    if (!m_toast)
    {
        m_toast = new QLabel(m_root);
        m_toast->setObjectName(QStringLiteral("Toast"));
        m_toast->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_toast->hide();

        m_toastTimer = new QTimer(this);
        m_toastTimer->setSingleShot(true);
        connect(m_toastTimer, &QTimer::timeout, this, [this]() {
            if (m_toast)
                m_toast->hide();
        });
    }

    m_toast->setText(text);
    m_toast->adjustSize();
    m_toast->move((m_root->width() - m_toast->width()) / 2,
                  m_root->height() - m_toast->height() - 26);
    m_toast->show();
    m_toast->raise();
    m_toastTimer->start(2600);
}
