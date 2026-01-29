#pragma once

#include <QObject>
#include <QtGlobal>

class QSpinBox;
class QLineEdit;

// Контроллер пагинации: хранит page/rowsPerPage/totalCount и синхронизирует виджеты.
// Инварианты:
// - page всегда в диапазоне [1..maxPages]
// - maxPages = (totalCount <= 0) ? 1 : ceil(totalCount / rowsPerPage)
class PageTable : public QObject
{
    Q_OBJECT
public:
    explicit PageTable(QSpinBox* spinBoxPages,
                       QSpinBox* spinBoxRow,
                       QLineEdit* lineEditSuit,
                       QObject* parent = nullptr);

    void setTotalCount(qint64 totalCount);
    qint64 totalCount() const { return m_totalCount; }

    int page() const { return m_page; }
    int rowsPerPage() const { return m_rowsPerPage; }
    int maxPages() const { return m_maxPages; }

signals:
    // offset/limit — параметры для запроса на сервер.
    void rangeChanged(int offset, int limit, int page, int rowsPerPage);

public slots:
    void setPage(int page);
    void setRowsPerPage(int rowsPerPage);

    // Форсирует page=1 и всегда эмитит rangeChanged (даже если уже page=1).
    void resetToFirstPageAndEmitRange();
    // Просто эмитит текущий rangeChanged (без изменения состояния).
    void emitCurrentRange();

private:
    void recalcAndSyncUi(bool resetPageTo1);
    void emitRange();

private:
    QSpinBox* m_spinBoxPages = nullptr; // не владеем
    QSpinBox* m_spinBoxRow   = nullptr; // не владеем
    QLineEdit* m_lineEditSuit = nullptr; // не владеем

    qint64 m_totalCount = 0;
    int m_page = 1;
    int m_rowsPerPage = 50;
    int m_maxPages = 1;
};
