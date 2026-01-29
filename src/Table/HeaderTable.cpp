// src/Table/HeaderTable.cpp
#include "HeaderTable.h"

#include <QAbstractItemModel>
#include <QAction>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QVariant>
#include <QVBoxLayout>


namespace {
struct ColumnTypeOption
{
    QString label;
    TableColumnType type;
};

QVector<ColumnTypeOption> availableColumnTypeOptions()
{
    return {
        {QStringLiteral("Целое число"), TableColumnType::Integer},
        {QStringLiteral("Строка"), TableColumnType::String},
        {QStringLiteral("Число с плавающей точкой"), TableColumnType::Double},
        {QStringLiteral("Дата"), TableColumnType::Date},
        {QStringLiteral("Изображение"), TableColumnType::Image},
        {QStringLiteral("Изображение с ссылкой"), TableColumnType::ImageWithLink},
        {QStringLiteral("Файл"), TableColumnType::File},
        {QStringLiteral("Файл с ссылкой"), TableColumnType::FileWithLink},
        {QStringLiteral("Папка"), TableColumnType::Folder},
        {QStringLiteral("Ссылка"), TableColumnType::Link},
        {QStringLiteral("Кнопка-делегат"), TableColumnType::ButtonDelegate},
        {QStringLiteral("Пользовательский делегат"), TableColumnType::CustomDelegate}
    };
}
} // namespace

CustomHeaderView::CustomHeaderView(Qt::Orientation orientation, QWidget *parent)
    : QHeaderView(orientation, parent), m_contextMenuIndex(-1), m_addToRight(false)
{
    // Можно настроить поведение заголовка
    setSectionsClickable(false);  // Разрешить клики
    setSectionsMovable(false);    // Запретить перемещение столбцов
    setStretchLastSection(false);  // Не растягивать последний столбец

    // Создаем контекстное меню
    m_contextMenu = new QMenu(this);

    m_addAction = m_contextMenu->addAction("Добавить");
    m_deleteAction = m_contextMenu->addAction("Удалить");
    m_renameAction = m_contextMenu->addAction("Переименовать");

    // Подключаем слоты
    connect(m_addAction, &QAction::triggered, this, &CustomHeaderView::onAdd);
    connect(m_deleteAction, &QAction::triggered, this, &CustomHeaderView::onDelete);
    connect(m_renameAction, &QAction::triggered, this, &CustomHeaderView::onRename);
}

CustomHeaderView::~CustomHeaderView()
{
}

void CustomHeaderView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        // logicalIndexAt() возвращает индекс столбца по позиции клика
        int logicalIndex = logicalIndexAt(event->pos());
        if (logicalIndex >= 0) {
            qDebug() << "Клик по заголовку столбца:" << logicalIndex;

            // Можно получить текст заголовка из модели
            QAbstractItemModel *model = this->model();
            if (model) {
                QVariant headerText = model->headerData(logicalIndex, orientation(), Qt::DisplayRole);
                qDebug() << "Текст заголовка:" << headerText.toString();
            }

            emit headerColumnClicked(logicalIndex);
        }
    }

    // Важно вызвать базовую реализацию для стандартного поведения
    QHeaderView::mousePressEvent(event);
}

void CustomHeaderView::contextMenuEvent(QContextMenuEvent *event)
{
    //в разработке
    /*
    // Определяем индекс столбца, по которому кликнули
    int logicalIndex = logicalIndexAt(event->pos());

    if (logicalIndex >= 0) {
        m_contextMenuIndex = logicalIndex;

        // Определяем, в какой части столбца кликнули (левая или правая половина)
        int sectionPos = sectionPosition(logicalIndex);
        int size = sectionSize(logicalIndex);  // Переименовали переменную
        int clickX = event->pos().x();
        m_addToRight = (clickX - sectionPos) > (size / 2);  // Используем новое имя

        // Показываем контекстное меню
        m_contextMenu->exec(event->globalPos());
    }
    */
}

void CustomHeaderView::onAdd()
{
    if (m_contextMenuIndex < 0) {
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Добавить столбец"));

    QVBoxLayout *mainLayout = new QVBoxLayout(&dialog);
    QFormLayout *formLayout = new QFormLayout();

    QLineEdit *nameEdit = new QLineEdit(&dialog);
    nameEdit->setPlaceholderText(QStringLiteral("Название столбца"));
    formLayout->addRow(QStringLiteral("Название:"), nameEdit);

    QComboBox *typeCombo = new QComboBox(&dialog);
    const auto options = availableColumnTypeOptions();
    for (const auto &option : options) {
        typeCombo->addItem(option.label, QVariant::fromValue(static_cast<int>(option.type)));
    }
    formLayout->addRow(QStringLiteral("Тип данных:"), typeCombo);

    mainLayout->addLayout(formLayout);

    QDialogButtonBox *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    mainLayout->addWidget(buttonBox);

    connect(buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    QString columnName = nameEdit->text().trimmed();
    if (columnName.isEmpty()) {
        columnName = QStringLiteral("Новый столбец");
    }

    QVariant selectedData = typeCombo->currentData();
    TableColumnType selectedType = selectedData.isValid()
                                       ? static_cast<TableColumnType>(selectedData.toInt())
                                       : TableColumnType::String;

    emit headerAddRequested(m_contextMenuIndex, m_addToRight, selectedType, columnName);
}

void CustomHeaderView::onDelete()
{
    if (m_contextMenuIndex >= 0) {
        emit headerDeleteRequested(m_contextMenuIndex);
    }
}

void CustomHeaderView::onRename()
{
    if (m_contextMenuIndex >= 0) {
        QAbstractItemModel *model = this->model();
        QString currentName;

        // Получаем текущее имя заголовка
        if (model) {
            QVariant headerText = model->headerData(m_contextMenuIndex, orientation(), Qt::DisplayRole);
            currentName = headerText.toString();
        }

        // Показываем диалог ввода
        bool ok;
        QString newName = QInputDialog::getText(
            this,
            "Переименовать заголовок",
            "Введите новое имя:",
            QLineEdit::Normal,
            currentName,
            &ok
        );

        if (ok && !newName.isEmpty()) {
            emit headerRenameRequested(m_contextMenuIndex, newName);
        }
    }
}

// RowHeaderView (вертикальный заголовок строк)
RowHeaderView::RowHeaderView(Qt::Orientation orientation, QWidget *parent)
    : QHeaderView(orientation, parent), m_contextMenuIndex(-1)
{
    setSectionsClickable(true);
    setSectionsMovable(false);
    setStretchLastSection(false);

    m_contextMenu = new QMenu(this);
    m_addAction = m_contextMenu->addAction("Добавить");
    m_deleteAction = m_contextMenu->addAction("Удалить");

    connect(m_addAction, &QAction::triggered, this, &RowHeaderView::onAdd);
    connect(m_deleteAction, &QAction::triggered, this, &RowHeaderView::onDelete);
}

RowHeaderView::~RowHeaderView()
{
}

void RowHeaderView::mousePressEvent(QMouseEvent *event)
{
    /*в разработке
    if (event->button() == Qt::LeftButton) {
        int logicalIndex = logicalIndexAt(event->pos());
        if (logicalIndex >= 0) {
            qDebug() << "Клик по заголовку строки:" << logicalIndex;
            emit rowHeaderClicked(logicalIndex);
            QAbstractItemModel *model = this->model();
            if (model) {
                QVariant headerText = model->headerData(logicalIndex, orientation(), Qt::DisplayRole);
                qDebug() << "Текст заголовка строки:" << headerText.toString();
            }
        }
    }
    */
    QHeaderView::mousePressEvent(event);
}

void RowHeaderView::contextMenuEvent(QContextMenuEvent *event)
{
    int logicalIndex = logicalIndexAt(event->pos());
    if (logicalIndex >= 0) {
        m_contextMenuIndex = logicalIndex;

        m_contextMenu->exec(event->globalPos());
    }
}

void RowHeaderView::onAdd()
{

    emit rowAddRequested();

}

void RowHeaderView::onDelete()
{
    if (m_contextMenuIndex >= 0) {
        QMessageBox msgBox(
            QMessageBox::Question,
            QStringLiteral("Подтверждение"),
            QStringLiteral("Вы уверены что хотите удалить элемент?"),
            QMessageBox::NoButton,
            this
        );
        QPushButton *yesBtn = msgBox.addButton(QStringLiteral("Да"), QMessageBox::AcceptRole);
        QPushButton *cancelBtn = msgBox.addButton(QStringLiteral("Отмена"), QMessageBox::RejectRole);
        msgBox.setDefaultButton(cancelBtn);

        msgBox.exec();
        if (msgBox.clickedButton() == yesBtn) {
            emit rowDeleteRequested(m_contextMenuIndex);
        }
    }
}
