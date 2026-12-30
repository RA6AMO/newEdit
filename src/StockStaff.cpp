#include "StockWindow.h"

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QList>
#include <QMargins>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QStringList>
#include <QTableWidget>
#include <QTabWidget>
#include <QVariant>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>

#include <algorithm>

namespace {

struct StaffEmployee {
    qint64 id = 0;
    QString name;
    qint64 userId = 0;
};

struct StaffUser {
    qint64 id = 0;
    QString username;
};

struct StaffEditorResult {
    bool accepted = false;
    QString name;
    qint64 userId = 0;
};

qint64 jsonId(const QJsonValue &value)
{
    if (value.isDouble()) {
        return static_cast<qint64>(value.toDouble());
    }
    if (value.isString()) {
        bool ok = false;
        const qint64 parsed = value.toString().trimmed().toLongLong(&ok);
        return ok ? parsed : 0;
    }
    return 0;
}

QString normalizedSearchText(const QString &text)
{
    QString result = text.toCaseFolded();
    result.replace(QChar(0x0451), QChar(0x0435)); // ё -> е
    return result;
}

QVector<StaffEmployee> parseEmployees(const QJsonObject &data)
{
    QVector<StaffEmployee> employees;
    const QJsonArray array = data.value(QStringLiteral("employees")).toArray();
    employees.reserve(array.size());
    for (const QJsonValue &value : array) {
        if (!value.isObject()) {
            continue;
        }
        const QJsonObject object = value.toObject();
        StaffEmployee employee;
        employee.id = jsonId(object.value(QStringLiteral("id")));
        if (employee.id <= 0) {
            continue;
        }
        employee.name = object.value(QStringLiteral("name")).toString().trimmed();
        employee.userId = jsonId(object.value(QStringLiteral("user_id")));
        if (employee.userId < 0) {
            employee.userId = 0;
        }
        employees.push_back(employee);
    }
    return employees;
}

QVector<StaffUser> parseUsers(const QJsonArray &array)
{
    QVector<StaffUser> users;
    QSet<qint64> seenIds;
    users.reserve(array.size());
    for (const QJsonValue &value : array) {
        if (!value.isObject()) {
            continue;
        }
        const QJsonObject object = value.toObject();
        const qint64 id = jsonId(object.value(QStringLiteral("id")));
        if (id <= 0 || seenIds.contains(id)) {
            continue;
        }
        seenIds.insert(id);
        StaffUser user;
        user.id = id;
        user.username = object.value(QStringLiteral("username")).toString().trimmed();
        users.push_back(user);
    }
    std::sort(users.begin(), users.end(), [](const StaffUser &left, const StaffUser &right) {
        const int cmp = QString::localeAwareCompare(left.username.toCaseFolded(),
                                                    right.username.toCaseFolded());
        if (cmp != 0) {
            return cmp < 0;
        }
        if (left.username != right.username) {
            return left.username < right.username;
        }
        return left.id < right.id;
    });
    return users;
}

class EmployeeDialog : public QDialog
{
public:
    EmployeeDialog(QWidget *parent,
                   bool editMode,
                   const QString &initialName,
                   qint64 initialUserId,
                   const QVector<StaffUser> &users)
        : QDialog(parent)
    {
        setObjectName(QStringLiteral("employeeDialog"));
        setWindowTitle(editMode ? QStringLiteral("Редактирование сотрудника")
                                : QStringLiteral("Новый сотрудник"));
        setModal(true);
        setSizeGripEnabled(false);
        setAttribute(Qt::WA_StyledBackground, true);
        setMinimumWidth(420);

        auto *mainLayout = new QVBoxLayout(this);
        mainLayout->setContentsMargins(16, 14, 16, 12);
        mainLayout->setSpacing(10);

        auto *titleLabel = new QLabel(editMode ? QStringLiteral("Редактирование сотрудника")
                                               : QStringLiteral("Новый сотрудник"),
                                      this);
        titleLabel->setObjectName(QStringLiteral("employeeDialogTitle"));
        mainLayout->addWidget(titleLabel);

        auto *formLayout = new QFormLayout;
        formLayout->setContentsMargins(0, 0, 0, 0);
        formLayout->setSpacing(8);
        formLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        formLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

        m_nameEdit = new QLineEdit(this);
        m_nameEdit->setObjectName(QStringLiteral("employeeNameEdit"));
        m_nameEdit->setPlaceholderText(QStringLiteral("Фамилия Имя Отчество"));
        m_nameEdit->setAccessibleName(QStringLiteral("ФИО сотрудника"));
        m_nameEdit->setClearButtonEnabled(true);
        m_nameEdit->setMaxLength(255);
        m_nameEdit->setText(initialName);
        m_nameEdit->selectAll();

        m_userCombo = new QComboBox(this);
        m_userCombo->setObjectName(QStringLiteral("employeeUserCombo"));
        m_userCombo->setAccessibleName(QStringLiteral("Учётная запись пользователя"));
        m_userCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_userCombo->setMinimumContentsLength(22);
        m_userCombo->setMaxVisibleItems(12);
        m_userCombo->addItem(QStringLiteral("Без привязки"), QVariant::fromValue<qlonglong>(0));

        for (const StaffUser &user : users) {
            const QString label = user.username.isEmpty() ? QStringLiteral("Без имени")
                                                          : user.username;
            m_userCombo->addItem(label, QVariant::fromValue<qlonglong>(user.id));
            m_userCombo->setItemData(m_userCombo->count() - 1,
                                     QStringLiteral("Учётная запись: %1").arg(label),
                                     Qt::ToolTipRole);
        }

        if (initialUserId > 0) {
            int index = m_userCombo->findData(QVariant::fromValue<qlonglong>(initialUserId));
            if (index < 0) {
                m_userCombo->addItem(QStringLiteral("Учётная запись недоступна"),
                                     QVariant::fromValue<qlonglong>(initialUserId));
                index = m_userCombo->count() - 1;
                m_userCombo->setItemData(
                    index,
                    QStringLiteral("Текущая привязка сохранена, но учётная запись отсутствует в списке"),
                    Qt::ToolTipRole);
            }
            m_userCombo->setCurrentIndex(index);
        } else {
            m_userCombo->setCurrentIndex(0);
        }

        formLayout->addRow(QStringLiteral("ФИО:"), m_nameEdit);
        formLayout->addRow(QStringLiteral("Учётная запись:"), m_userCombo);
        mainLayout->addLayout(formLayout);

        auto *hintLabel = new QLabel(
            QStringLiteral("Необязательно. Привязка выполняется к учётной записи пользователя по логину (username)."),
            this);
        hintLabel->setObjectName(QStringLiteral("employeeHint"));
        hintLabel->setWordWrap(true);
        mainLayout->addWidget(hintLabel);

        m_errorLabel = new QLabel(this);
        m_errorLabel->setObjectName(QStringLiteral("employeeError"));
        m_errorLabel->setWordWrap(true);
        m_errorLabel->setVisible(false);
        mainLayout->addWidget(m_errorLabel);

        auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        buttonBox->setObjectName(QStringLiteral("employeeButtonBox"));
        auto *saveButton = buttonBox->button(QDialogButtonBox::Ok);
        if (saveButton) {
            saveButton->setObjectName(QStringLiteral("employeeSaveButton"));
            saveButton->setText(editMode ? QStringLiteral("Сохранить")
                                         : QStringLiteral("Добавить"));
            saveButton->setDefault(true);
            saveButton->setCursor(Qt::PointingHandCursor);
        }
        auto *cancelButton = buttonBox->button(QDialogButtonBox::Cancel);
        if (cancelButton) {
            cancelButton->setObjectName(QStringLiteral("employeeCancelButton"));
            cancelButton->setText(QStringLiteral("Отмена"));
            cancelButton->setCursor(Qt::PointingHandCursor);
        }
        mainLayout->addWidget(buttonBox);

        setStyleSheet(QStringLiteral(
            "QDialog#employeeDialog { background: #FFFFFF; }"
            "QLabel { color: #334155; }"
            "QLabel#employeeDialogTitle { color: #0F172A; font-size: 15px; font-weight: 600; }"
            "QLabel#employeeHint { color: #64748B; font-size: 11px; }"
            "QLabel#employeeError { color: #B91C1C; font-size: 11px; }"
            "QLineEdit#employeeNameEdit, QComboBox#employeeUserCombo {"
            " background: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 4px;"
            " padding: 4px 6px; min-height: 22px; color: #0F172A; }"
            "QLineEdit#employeeNameEdit:focus, QComboBox#employeeUserCombo:focus {"
            " border: 1px solid #2563EB; }"
            "QPushButton#employeeSaveButton {"
            " background: #1D4ED8; color: #FFFFFF; border: 1px solid #1D4ED8;"
            " border-radius: 4px; padding: 5px 14px; font-weight: 600; }"
            "QPushButton#employeeSaveButton:hover { background: #1E40AF; }"
            "QPushButton#employeeSaveButton:pressed { background: #1E3A8A; }"
            "QPushButton#employeeCancelButton {"
            " background: #FFFFFF; color: #334155; border: 1px solid #CBD5E1;"
            " border-radius: 4px; padding: 5px 14px; }"
            "QPushButton#employeeCancelButton:hover { background: #F1F5F9; }"));

        connect(m_nameEdit, &QLineEdit::textChanged, this, [this](const QString &) {
            if (m_errorLabel->isVisible()) {
                m_errorLabel->clear();
                m_errorLabel->setVisible(false);
            }
        });
        connect(buttonBox, &QDialogButtonBox::accepted, this, [this]() { accept(); });
        connect(buttonBox, &QDialogButtonBox::rejected, this, [this]() { reject(); });

        adjustSize();
    }

    QString employeeName() const
    {
        return m_nameEdit->text().trimmed();
    }

    qint64 selectedUserId() const
    {
        return m_userCombo->currentData().toLongLong();
    }

    void accept() override
    {
        if (employeeName().isEmpty()) {
            m_errorLabel->setText(QStringLiteral("Укажите ФИО сотрудника."));
            m_errorLabel->setVisible(true);
            m_nameEdit->setFocus();
            return;
        }
        QDialog::accept();
    }

private:
    QLineEdit *m_nameEdit = nullptr;
    QComboBox *m_userCombo = nullptr;
    QLabel *m_errorLabel = nullptr;
};

StaffEditorResult runEmployeeDialog(QWidget *parent,
                                    bool editMode,
                                    const QString &initialName,
                                    qint64 initialUserId,
                                    const QVector<StaffUser> &users)
{
    EmployeeDialog dialog(parent, editMode, initialName, initialUserId, users);
    StaffEditorResult result;
    if (dialog.exec() == QDialog::Accepted) {
        result.accepted = true;
        result.name = dialog.employeeName();
        result.userId = dialog.selectedUserId();
    }
    return result;
}

template <typename SendFn>
void openEmployeeEditor(QWidget *parent,
                        const QJsonObject &data,
                        qint64 employeeId,
                        SendFn &&sendFn)
{
    bool editMode = false;
    QString initialName;
    qint64 initialUserId = 0;
    qint64 requestId = 0;

    if (employeeId > 0) {
        bool found = false;
        const QVector<StaffEmployee> employees = parseEmployees(data);
        for (const StaffEmployee &employee : employees) {
            if (employee.id == employeeId) {
                found = true;
                initialName = employee.name;
                initialUserId = employee.userId;
                requestId = employee.id;
                break;
            }
        }
        if (!found) {
            return;
        }
        editMode = true;
    }

    const QVector<StaffUser> users = parseUsers(data.value(QStringLiteral("users")).toArray());
    const StaffEditorResult result =
        runEmployeeDialog(parent, editMode, initialName, initialUserId, users);
    if (!result.accepted) {
        return;
    }

    QJsonObject request;
    request.insert(QStringLiteral("action"), QStringLiteral("employee"));
    request.insert(QStringLiteral("name"), result.name);
    request.insert(QStringLiteral("id"), requestId);
    request.insert(QStringLiteral("user_id"), result.userId);
    sendFn(request);
}

QWidget *findStaffRoot(QVBoxLayout *staffLayout, QWidget *owner)
{
    if (staffLayout) {
        for (int i = 0; i < staffLayout->count(); ++i) {
            QLayoutItem *layoutItem = staffLayout->itemAt(i);
            QWidget *widget = layoutItem ? layoutItem->widget() : nullptr;
            if (widget && widget->objectName() == QStringLiteral("staffRoot")) {
                return widget;
            }
        }
    }
    if (owner) {
        return owner->findChild<QWidget *>(QStringLiteral("staffRoot"));
    }
    return nullptr;
}

void styleStaffRoot(QWidget *root)
{
    root->setAttribute(Qt::WA_StyledBackground, true);
    root->setStyleSheet(QStringLiteral(
        "QWidget#staffRoot { background: #FFFFFF; }"
        "QLabel#staffTitle { color: #0F172A; font-size: 15px; font-weight: 600; }"
        "QLabel#staffSubtitle { color: #64748B; font-size: 12px; }"
        "QLineEdit#staffSearchEdit {"
        " background: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 4px;"
        " padding: 4px 8px; min-height: 22px; color: #0F172A; }"
        "QLineEdit#staffSearchEdit:focus { border: 1px solid #2563EB; }"
        "QPushButton#staffAddButton {"
        " background: #1D4ED8; color: #FFFFFF; border: 1px solid #1D4ED8;"
        " border-radius: 4px; padding: 5px 12px; font-weight: 600; }"
        "QPushButton#staffAddButton:hover { background: #1E40AF; }"
        "QPushButton#staffAddButton:pressed { background: #1E3A8A; }"
        "QTableWidget#staffTable {"
        " background: #FFFFFF; alternate-background-color: #F8FAFC;"
        " border: 1px solid #CBD5E1; gridline-color: #E2E8F0; color: #0F172A;"
        " selection-background-color: #DBEAFE; selection-color: #0F172A; outline: 0; }"
        "QTableWidget#staffTable::item { padding: 2px 6px; }"
        "QTableWidget#staffTable::item:selected { background: #DBEAFE; color: #0F172A; }"
        "QHeaderView::section {"
        " background: #F1F5F9; color: #334155; border: 0;"
        " border-right: 1px solid #E2E8F0; border-bottom: 1px solid #CBD5E1;"
        " padding: 4px 6px; font-weight: 600; }"
        "QPushButton#staffEditButton {"
        " background: #FFFFFF; color: #1D4ED8; border: 1px solid #BFDBFE;"
        " border-radius: 3px; padding: 2px 8px; }"
        "QPushButton#staffEditButton:hover { background: #EFF6FF; border-color: #60A5FA; }"
        "QPushButton#staffEditButton:pressed { background: #DBEAFE; }"
        "QWidget#staffActionCell { background: transparent; }"
        "QLabel#staffStatusLabel { color: #64748B; font-size: 11px; }"
        "QLabel#staffHintLabel { color: #94A3B8; font-size: 11px; }"));
}

} // namespace

void StockWindow::buildStaff()
{
    if (findStaffRoot(staffLayout, this)) {
        return;
    }

    auto *root = new QWidget;
    root->setObjectName(QStringLiteral("staffRoot"));
    auto *rootLayout = new QVBoxLayout(root);
    rootLayout->setSpacing(8);
    const QMargins outerMargins = staffLayout->contentsMargins();
    const bool hasOuterMargins =
        (outerMargins.left() + outerMargins.top() + outerMargins.right() + outerMargins.bottom()) > 0;
    const int margin = hasOuterMargins ? 0 : 8;
    rootLayout->setContentsMargins(margin, margin, margin, margin);

    auto *headerLayout = new QHBoxLayout;
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(8);
    auto *titleColumn = new QVBoxLayout;
    titleColumn->setContentsMargins(0, 0, 0, 0);
    titleColumn->setSpacing(1);
    auto *titleLabel = new QLabel(QStringLiteral("Сотрудники"), root);
    titleLabel->setObjectName(QStringLiteral("staffTitle"));
    auto *subtitleLabel =
        new QLabel(QStringLiteral("Справочник ФИО и привязка к учётным записям"), root);
    subtitleLabel->setObjectName(QStringLiteral("staffSubtitle"));
    titleColumn->addWidget(titleLabel);
    titleColumn->addWidget(subtitleLabel);
    headerLayout->addLayout(titleColumn);
    headerLayout->addStretch(1);
    rootLayout->addLayout(headerLayout);

    auto *toolbarLayout = new QHBoxLayout;
    toolbarLayout->setContentsMargins(0, 0, 0, 0);
    toolbarLayout->setSpacing(8);

    auto *searchEdit = new QLineEdit(root);
    searchEdit->setObjectName(QStringLiteral("staffSearchEdit"));
    searchEdit->setPlaceholderText(QStringLiteral("Поиск по ФИО или учётной записи"));
    searchEdit->setAccessibleName(QStringLiteral("Поиск сотрудников"));
    searchEdit->setToolTip(QStringLiteral("Введите часть ФИО или логина учётной записи"));
    searchEdit->setClearButtonEnabled(true);
    searchEdit->setMaxLength(200);

    auto *addButton = new QPushButton(QStringLiteral("Добавить сотрудника"), root);
    addButton->setObjectName(QStringLiteral("staffAddButton"));
    addButton->setCursor(Qt::PointingHandCursor);
    addButton->setAutoDefault(false);
    addButton->setToolTip(QStringLiteral("Создать нового сотрудника"));

    toolbarLayout->addWidget(searchEdit, 1);
    toolbarLayout->addWidget(addButton, 0);
    rootLayout->addLayout(toolbarLayout);

    auto *table = new QTableWidget(root);
    table->setObjectName(QStringLiteral("staffTable"));
    table->setColumnCount(3);
    table->setHorizontalHeaderLabels(
        {QStringLiteral("ФИО"), QStringLiteral("Учётная запись"), QStringLiteral("Действия")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->setShowGrid(true);
    table->setWordWrap(false);
    table->setTextElideMode(Qt::ElideRight);
    table->setSortingEnabled(false);
    table->setCornerButtonEnabled(false);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setTabKeyNavigation(false);
    table->setFocusPolicy(Qt::StrongFocus);

    if (QHeaderView *header = table->horizontalHeader()) {
        header->setStretchLastSection(false);
        header->setMinimumSectionSize(64);
        header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        header->setHighlightSections(false);
        header->setSectionResizeMode(0, QHeaderView::Stretch);
        header->setSectionResizeMode(1, QHeaderView::Interactive);
        header->resizeSection(1, 190);
        header->setSectionResizeMode(2, QHeaderView::Fixed);
        header->resizeSection(2, 104);
    }
    if (QHeaderView *verticalHeader = table->verticalHeader()) {
        verticalHeader->setVisible(false);
        verticalHeader->setDefaultSectionSize(30);
        verticalHeader->setSectionResizeMode(QHeaderView::Fixed);
    }
    rootLayout->addWidget(table, 1);

    auto *footerLayout = new QHBoxLayout;
    footerLayout->setContentsMargins(0, 0, 0, 0);
    footerLayout->setSpacing(8);
    auto *statusLabel = new QLabel(root);
    statusLabel->setObjectName(QStringLiteral("staffStatusLabel"));
    auto *hintLabel =
        new QLabel(QStringLiteral("Двойной щелчок по строке — редактирование"), root);
    hintLabel->setObjectName(QStringLiteral("staffHintLabel"));
    footerLayout->addWidget(statusLabel);
    footerLayout->addStretch(1);
    footerLayout->addWidget(hintLabel);
    rootLayout->addLayout(footerLayout);

    styleStaffRoot(root);
    staffLayout->addWidget(root);

    connect(searchEdit, &QLineEdit::textChanged, this,
            [this](const QString &) { renderStaff(); });
    connect(addButton, &QPushButton::clicked, this, [this]() {
        openEmployeeEditor(this, data, 0,
                           [this](const QJsonObject &request) { send(request); });
    });
    connect(table, &QTableWidget::cellDoubleClicked, this,
            [this, table](int row, int column) {
                if (column == 2) {
                    return;
                }
                QTableWidgetItem *item = table->item(row, 0);
                if (!item) {
                    return;
                }
                const qint64 employeeId = item->data(Qt::UserRole).toLongLong();
                if (employeeId <= 0) {
                    return;
                }
                openEmployeeEditor(this, data, employeeId,
                                   [this](const QJsonObject &request) { send(request); });
            });

    renderStaff();
}

void StockWindow::renderStaff()
{
    if (!findStaffRoot(staffLayout, this)) {
        buildStaff();
    }
    QWidget *root = findStaffRoot(staffLayout, this);
    if (!root) {
        return;
    }

    auto *searchEdit = root->findChild<QLineEdit *>(QStringLiteral("staffSearchEdit"));
    auto *table = root->findChild<QTableWidget *>(QStringLiteral("staffTable"));
    auto *statusLabel = root->findChild<QLabel *>(QStringLiteral("staffStatusLabel"));
    if (!table) {
        return;
    }

    const QJsonArray usersArray = data.value(QStringLiteral("users")).toArray();
    QHash<qint64, QString> usernamesById;
    for (const QJsonValue &value : usersArray) {
        if (!value.isObject()) {
            continue;
        }
        const QJsonObject object = value.toObject();
        const qint64 userId = jsonId(object.value(QStringLiteral("id")));
        if (userId <= 0 || usernamesById.contains(userId)) {
            continue;
        }
        usernamesById.insert(userId,
                             object.value(QStringLiteral("username")).toString().trimmed());
    }

    const QVector<StaffEmployee> allEmployees = parseEmployees(data);
    const int totalCount = allEmployees.size();

    QStringList tokens;
    if (searchEdit) {
        const QString query = normalizedSearchText(searchEdit->text()).trimmed();
        if (!query.isEmpty()) {
            tokens = query.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        }
    }

    struct DisplayRow {
        StaffEmployee employee;
        QString accountText;
        bool hasAccount = false;
        bool missingAccount = false;
        QString username;
    };

    QVector<DisplayRow> rows;
    rows.reserve(allEmployees.size());
    for (const StaffEmployee &employee : allEmployees) {
        DisplayRow row;
        row.employee = employee;
        if (employee.userId > 0) {
            const auto it = usernamesById.constFind(employee.userId);
            if (it != usernamesById.constEnd()) {
                row.hasAccount = true;
                row.username = it.value();
                row.accountText = row.username.isEmpty() ? QStringLiteral("Без логина")
                                                        : row.username;
            } else {
                row.missingAccount = true;
                row.accountText = QStringLiteral("Не найдена");
            }
        } else {
            row.accountText = QStringLiteral("Не привязана");
        }

        if (!tokens.isEmpty()) {
            QString haystack = normalizedSearchText(employee.name);
            if (row.hasAccount) {
                haystack += QLatin1Char(' ');
                haystack += normalizedSearchText(row.username);
            }
            bool matches = true;
            for (const QString &token : tokens) {
                if (!haystack.contains(token)) {
                    matches = false;
                    break;
                }
            }
            if (!matches) {
                continue;
            }
        }
        rows.push_back(row);
    }

    std::sort(rows.begin(), rows.end(), [](const DisplayRow &left, const DisplayRow &right) {
        const int cmp = QString::localeAwareCompare(
            left.employee.name.toCaseFolded(), right.employee.name.toCaseFolded());
        if (cmp != 0) {
            return cmp < 0;
        }
        if (left.employee.name != right.employee.name) {
            return left.employee.name < right.employee.name;
        }
        return left.employee.id < right.employee.id;
    });

    qint64 selectedId = 0;
    const QList<QTableWidgetItem *> selectedItems = table->selectedItems();
    if (!selectedItems.isEmpty()) {
        const int selectedRow = selectedItems.first()->row();
        if (QTableWidgetItem *firstItem = table->item(selectedRow, 0)) {
            selectedId = firstItem->data(Qt::UserRole).toLongLong();
        }
    } else if (table->currentRow() >= 0) {
        if (QTableWidgetItem *currentItem = table->item(table->currentRow(), 0)) {
            selectedId = currentItem->data(Qt::UserRole).toLongLong();
        }
    }
    const int previousScroll = table->verticalScrollBar()->value();

    {
        const QSignalBlocker blocker(table);
        table->setUpdatesEnabled(false);
        table->setRowCount(0);
        table->setRowCount(rows.size());

        for (int rowIndex = 0; rowIndex < rows.size(); ++rowIndex) {
            const DisplayRow &row = rows.at(rowIndex);

            auto *nameItem = new QTableWidgetItem(
                row.employee.name.isEmpty() ? QStringLiteral("Без имени") : row.employee.name);
            nameItem->setData(Qt::UserRole, row.employee.id);
            nameItem->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
            nameItem->setToolTip(row.employee.name.isEmpty()
                                     ? QStringLiteral("ФИО не указано")
                                     : row.employee.name);
            table->setItem(rowIndex, 0, nameItem);

            auto *accountItem = new QTableWidgetItem(row.accountText);
            accountItem->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
            if (row.hasAccount) {
                accountItem->setForeground(QBrush(QColor(QStringLiteral("#0F172A"))));
                accountItem->setToolTip(
                    QStringLiteral("Учётная запись: %1").arg(row.accountText));
            } else if (row.missingAccount) {
                accountItem->setForeground(QBrush(QColor(QStringLiteral("#B45309"))));
                accountItem->setToolTip(
                    QStringLiteral("Учётная запись отсутствует в справочнике пользователей"));
            } else {
                accountItem->setForeground(QBrush(QColor(QStringLiteral("#64748B"))));
                accountItem->setToolTip(QStringLiteral("Учётная запись не привязана"));
            }
            table->setItem(rowIndex, 1, accountItem);

            auto *actionCell = new QWidget(table);
            actionCell->setObjectName(QStringLiteral("staffActionCell"));
            auto *actionLayout = new QHBoxLayout(actionCell);
            actionLayout->setContentsMargins(4, 2, 4, 2);
            actionLayout->setSpacing(0);
            auto *editButton = new QPushButton(QStringLiteral("Изменить"), actionCell);
            editButton->setObjectName(QStringLiteral("staffEditButton"));
            editButton->setCursor(Qt::PointingHandCursor);
            editButton->setAutoDefault(false);
            editButton->setFixedHeight(22);
            editButton->setToolTip(
                QStringLiteral("Редактировать ФИО и привязку учётной записи"));
            actionLayout->addWidget(editButton);
            table->setCellWidget(rowIndex, 2, actionCell);

            const qint64 employeeId = row.employee.id;
            connect(editButton, &QPushButton::clicked, this, [this, employeeId]() {
                openEmployeeEditor(this, data, employeeId,
                                   [this](const QJsonObject &request) { send(request); });
            });
        }

        if (selectedId > 0) {
            for (int rowIndex = 0; rowIndex < table->rowCount(); ++rowIndex) {
                QTableWidgetItem *item = table->item(rowIndex, 0);
                if (item && item->data(Qt::UserRole).toLongLong() == selectedId) {
                    table->setCurrentCell(rowIndex, 0,
                                          QItemSelectionModel::ClearAndSelect
                                              | QItemSelectionModel::Rows);
                    break;
                }
            }
        }

        table->setUpdatesEnabled(true);
    }

    table->verticalScrollBar()->setValue(
        qMin(previousScroll, table->verticalScrollBar()->maximum()));

    if (statusLabel) {
        if (totalCount == 0) {
            statusLabel->setText(
                QStringLiteral("Список сотрудников пуст. Нажмите «Добавить сотрудника»."));
        } else if (rows.isEmpty()) {
            statusLabel->setText(
                QStringLiteral("Сотрудники не найдены (всего: %1)").arg(totalCount));
        } else if (rows.size() == totalCount) {
            statusLabel->setText(QStringLiteral("Сотрудников: %1").arg(totalCount));
        } else {
            statusLabel->setText(
                QStringLiteral("Показано: %1 из %2").arg(rows.size()).arg(totalCount));
        }
    }
}
