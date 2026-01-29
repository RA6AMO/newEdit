#include "pageTable.h"

#include <QLineEdit>
#include <QSignalBlocker>
#include <QSpinBox>

static const int kAllowedRows[] = { 20, 50, 100 };
static constexpr int kAllowedRowsCount = int(sizeof(kAllowedRows) / sizeof(kAllowedRows[0]));

static int nearestAllowedRows(int v)
{
    int best = kAllowedRows[0];
    int bestDist = qAbs(v - best);
    for (int i = 1; i < kAllowedRowsCount; ++i) {
        const int candidate = kAllowedRows[i];
        const int dist = qAbs(v - candidate);
        if (dist < bestDist) {
            best = candidate;
            bestDist = dist;
        }
    }
    return best;
}

static int nextAllowedRows(int current, int dir)
{
    // dir: +1 (вверх), -1 (вниз)
    int idx = 0;
    for (int i = 0; i < kAllowedRowsCount; ++i) {
        if (kAllowedRows[i] == current) {
            idx = i;
            break;
        }
    }
    idx += (dir > 0) ? 1 : -1;
    if (idx < 0) idx = 0;
    if (idx >= kAllowedRowsCount) idx = kAllowedRowsCount - 1;
    return kAllowedRows[idx];
}

static int ceilDiv(qint64 a, int b)
{
    if (b <= 0) return 1;
    if (a <= 0) return 1;
    return int((a + b - 1) / b);
}

PageTable::PageTable(QSpinBox* spinBoxPages,
                     QSpinBox* spinBoxRow,
                     QLineEdit* lineEditSuit,
                     QObject* parent)
    : QObject(parent)
    , m_spinBoxPages(spinBoxPages)
    , m_spinBoxRow(spinBoxRow)
    , m_lineEditSuit(lineEditSuit)
{
    if (m_spinBoxPages) {
        connect(m_spinBoxPages, qOverload<int>(&QSpinBox::valueChanged),
                this, &PageTable::setPage);
    }
    if (m_spinBoxRow) {
        connect(m_spinBoxRow, qOverload<int>(&QSpinBox::valueChanged),
                this, &PageTable::setRowsPerPage);
    }

    // Инициализация UI текущими значениями спинбоксов (если заданы в .ui)
    if (m_spinBoxPages) {
        m_page = qMax(1, m_spinBoxPages->value());
    }
    if (m_spinBoxRow) {
        m_rowsPerPage = nearestAllowedRows(m_spinBoxRow->value());
    }

    recalcAndSyncUi(/*resetPageTo1*/ false);
}

void PageTable::setTotalCount(qint64 totalCount)
{
    if (totalCount < 0) totalCount = 0;
    if (m_totalCount == totalCount) {
        return;
    }
    m_totalCount = totalCount;

    // По требованиям: при смене total (сменили таблицу/фильтры) сбрасываемся на 1 страницу.
    recalcAndSyncUi(/*resetPageTo1*/ true);
}

void PageTable::setPage(int page)
{
    page = qMax(1, page);
    if (m_page == page) {
        return;
    }
    m_page = page;
    recalcAndSyncUi(/*resetPageTo1*/ false);
}

void PageTable::setRowsPerPage(int rowsPerPage)
{
    // Разрешённые значения: 20 / 50 / 100.
    int normalized = rowsPerPage;
    if (normalized != 20 && normalized != 50 && normalized != 100) {
        if (normalized > m_rowsPerPage) {
            normalized = nextAllowedRows(m_rowsPerPage, +1);
        } else if (normalized < m_rowsPerPage) {
            normalized = nextAllowedRows(m_rowsPerPage, -1);
        } else {
            normalized = nearestAllowedRows(normalized);
        }
    }

    if (m_rowsPerPage == normalized) {
        return;
    }
    m_rowsPerPage = normalized;
    recalcAndSyncUi(/*resetPageTo1*/ false);
}

void PageTable::resetToFirstPageAndEmitRange()
{
    // Нужен форс, потому что setPage(1) может early-return, если уже page==1.
    recalcAndSyncUi(/*resetPageTo1*/ true);
}

void PageTable::emitCurrentRange()
{
    emitRange();
}

void PageTable::recalcAndSyncUi(bool resetPageTo1)
{
    m_maxPages = ceilDiv(m_totalCount, m_rowsPerPage);
    if (m_maxPages < 1) m_maxPages = 1;

    if (resetPageTo1) {
        m_page = 1;
    }

    // Клампим page в диапазон.
    if (m_page < 1) m_page = 1;
    if (m_page > m_maxPages) m_page = m_maxPages;

    // Запрещаем рекурсивные сигналы при синхронизации виджетов.
    if (m_spinBoxPages) {
        QSignalBlocker b(m_spinBoxPages);
        m_spinBoxPages->setRange(1, m_maxPages);
        m_spinBoxPages->setValue(m_page);
    }
    if (m_spinBoxRow) {
        QSignalBlocker b(m_spinBoxRow);
        m_spinBoxRow->setKeyboardTracking(false);
        m_spinBoxRow->setRange(20, 100);
        m_spinBoxRow->setValue(m_rowsPerPage);
    }
    if (m_lineEditSuit) {
        m_lineEditSuit->setText(QString::number(m_totalCount));
    }

    emitRange();
}

void PageTable::emitRange()
{
    // offset/limit должны гарантировать, что offset+limit не превосходит totalCount.
    const qint64 offset64 = qint64(m_page - 1) * qint64(m_rowsPerPage);
    int offset = 0;
    int limit = 0;

    if (m_totalCount <= 0) {
        offset = 0;
        limit = 0;
    } else if (offset64 >= m_totalCount) {
        offset = int(qMax<qint64>(0, m_totalCount - 1)); // безопасный fallback
        limit = 0;
    } else {
        offset = int(offset64);
        const qint64 remaining = m_totalCount - offset64;
        limit = int(qMin<qint64>(m_rowsPerPage, remaining));
    }

    emit rangeChanged(offset, limit, m_page, m_rowsPerPage);
}
