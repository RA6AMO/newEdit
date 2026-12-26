#pragma once

#include <QDialog>
#include <QVector>

#include "DemoData.h"

// Сводка для руководства: сколько где стоит, где просрочки и блокеры.
class SummaryDialog : public QDialog
{
public:
    explicit SummaryDialog(const QVector<Part> &parts, QWidget *parent = nullptr);

private:
    QVector<Part> m_parts;
};
