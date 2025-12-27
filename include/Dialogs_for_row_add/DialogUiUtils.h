#pragma once

#include <QDialog>
#include <QPushButton>
#include <QString>

namespace DialogUiUtils {

inline void applyFieldTitle(QDialog* dlg, const QString& fieldTitle)
{
    if (!dlg) return;
    const QString t = fieldTitle.trimmed();
    if (!t.isEmpty()) {
        dlg->setWindowTitle(t);
    }
}

inline void configureNavButtons(QPushButton* backBtn,
                                QPushButton* nextBtn,
                                bool canGoBack,
                                bool isLast,
                                const QString& nextText = QStringLiteral("Добавить"),
                                const QString& lastText = QStringLiteral("Готово"))
{
    if (backBtn) {
        backBtn->setEnabled(canGoBack);
        backBtn->setVisible(canGoBack);
    }
    if (nextBtn) {
        nextBtn->setText(isLast ? lastText : nextText);
    }
}

} // namespace DialogUiUtils
