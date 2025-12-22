#pragma once
#include <QHeaderView>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QMenu>
#include <QInputDialog>
#include <QDebug>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QVector>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QPushButton>

enum class TableColumnType
{
    Integer,
    String,
    Double,
    Date,
    Image,
    ImageWithLink,
    File,
    FileWithLink,
    Folder,
    Link,
    ButtonDelegate,
    CustomDelegate
};

class CustomHeaderView : public QHeaderView
{
    Q_OBJECT
public:
    CustomHeaderView(Qt::Orientation orientation, QWidget *parent = nullptr);
    ~CustomHeaderView();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;

signals:
    void headerColumnClicked(int logicalIndex);
    // Сигналы для контекстного меню
    void headerAddRequested(int logicalIndex, bool addToRight, TableColumnType type, const QString &name);  // индекс, направление и параметры столбца
    void headerDeleteRequested(int logicalIndex);  // индекс столбца
    void headerRenameRequested(int logicalIndex, const QString &newName);  // индекс и новое имя

private slots:
    void onAdd();
    void onDelete();
    void onRename();

private:
    int m_contextMenuIndex;  // индекс столбца, по которому вызвали меню
    bool m_addToRight;  // направление добавления (false=слева, true=справа)
    QMenu *m_contextMenu;
    QAction *m_addAction;
    QAction *m_deleteAction;
    QAction *m_renameAction;
};

class RowHeaderView : public QHeaderView
{
    Q_OBJECT
public:
    RowHeaderView(Qt::Orientation orientation, QWidget *parent = nullptr);
    ~RowHeaderView();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;

signals:
    void rowAddRequested();                  // запрос на добавление строки по индексу
    void rowDeleteRequested(int logicalIndex);              // индекс строки
    void rowHeaderClicked(int logicalIndex);                // клик по заголовку строки

private slots:
    void onAdd();
    void onDelete();

private:
    int m_contextMenuIndex;  // индекс строки, по которой вызвали меню
    QMenu *m_contextMenu;
    QAction *m_addAction;
    QAction *m_deleteAction;
};
