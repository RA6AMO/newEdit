
#pragma once

#include <QString>
#include <QMessageBox>

// Простой хелпер для показa QMessageBox с разными текстами для Debug/Release.
// - parent всегда nullptr (по договорённости)
// - в Release, если releaseText пустой, используем debugText (fallback)
class MsgDialog
{
public:
    enum class Type {
        Notification, // QMessageBox::information
        Warning,      // QMessageBox::warning
        Error         // QMessageBox::critical
    };

    static void show(const QString &debugText,
                     const QString &releaseText,
                     Type type)
    {
#ifdef QT_DEBUG
        const QString text = debugText;
#else
        const QString text = releaseText.isEmpty() ? debugText : releaseText;
#endif

        const QString title = titleFor(type);

        switch (type) {
        case Type::Notification:
            QMessageBox::information(nullptr, title, text, QMessageBox::Ok);
            return;
        case Type::Warning:
            QMessageBox::warning(nullptr, title, text, QMessageBox::Ok);
            return;
        case Type::Error:
            QMessageBox::critical(nullptr, title, text, QMessageBox::Ok);
            return;
        }
    }

private:
    static QString titleFor(Type type)
    {
        switch (type) {
        case Type::Notification: return QStringLiteral("Сообщение");
        case Type::Warning:      return QStringLiteral("Предупреждение");
        case Type::Error:        return QStringLiteral("Ошибка");
        }
        return QStringLiteral("Сообщение");
    }
};
