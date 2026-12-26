#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QPixmap>
#include <QTimer>

#include "KanbanWindow.h"
#include "NewBatchDialog.h"
#include "Theme.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setStyle(QStringLiteral("Fusion"));

    QFont appFont(QStringLiteral("Segoe UI"));
    appFont.setPointSizeF(10.0);
    app.setFont(appFont);

    app.setStyleSheet(Theme::styleSheet());

    // Режим автоскриншота для проверки вида без ручного захвата экрана:
    //   kanban_demo.exe --screenshot out.png [--part 7] [--role "Цех"] [--only-mine]
    QString shotPath;
    QString role;
    QString reasonSpec;
    QString addStageSpec;
    int partId = -1;
    bool onlyMine = false;
    bool take = false;
    bool summary = false;
    bool newBatch = false;

    const QStringList args = app.arguments();
    for (int i = 1; i < args.size(); ++i)
    {
        const QString arg = args.at(i);
        if (arg == QStringLiteral("--screenshot") && i + 1 < args.size())
            shotPath = args.at(++i);
        else if (arg == QStringLiteral("--part") && i + 1 < args.size())
            partId = args.at(++i).toInt();
        else if (arg == QStringLiteral("--role") && i + 1 < args.size())
            role = args.at(++i);
        else if (arg == QStringLiteral("--only-mine"))
            onlyMine = true;
        else if (arg == QStringLiteral("--take"))
            take = true;
        else if (arg == QStringLiteral("--summary"))
            summary = true;
        else if (arg == QStringLiteral("--new"))
            newBatch = true;
        else if (arg == QStringLiteral("--reason") && i + 1 < args.size())
            reasonSpec = args.at(++i);
        else if (arg == QStringLiteral("--addstage") && i + 1 < args.size())
            addStageSpec = args.at(++i);
    }

    KanbanWindow window;
    window.show();

    if (!shotPath.isEmpty() && newBatch)
    {
        QTimer::singleShot(500, &window, [&window, shotPath]() {
            auto *dialog = new NewBatchDialog(&window);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            dialog->show();
            QTimer::singleShot(600, dialog, [dialog, shotPath]() {
                const QString dir = QFileInfo(shotPath).absolutePath();
                QDir().mkpath(dir);
                dialog->grab().save(shotPath);
                QCoreApplication::quit();
            });
        });
    }
    else if (!shotPath.isEmpty() && summary)
    {
        QTimer::singleShot(500, &window, [&window, shotPath]() { window.demoSummary(shotPath); });
    }
    else if (!shotPath.isEmpty() && !reasonSpec.isEmpty())
    {
        const QStringList fields = reasonSpec.split(QLatin1Char(':'));
        if (fields.size() == 2)
        {
            const int id = fields.at(0).toInt();
            const int column = fields.at(1).toInt();
            QTimer::singleShot(500, &window, [&window, id, column, shotPath]() {
                window.demoReason(id, column, shotPath);
            });
        }
    }
    else if (!shotPath.isEmpty())
    {
        QTimer::singleShot(700, &app, [&window, &role, onlyMine, partId, take, addStageSpec, shotPath]() {
            if (!role.isEmpty())
                window.selectRole(role);
            window.setOnlyMine(onlyMine);
            if (partId > 0)
                window.openPartById(partId);
            if (take && partId > 0)
                window.demoTakeWork(partId);
            if (!addStageSpec.isEmpty())
            {
                const int separator = addStageSpec.indexOf(QLatin1Char(':'));
                if (separator > 0)
                {
                    const int id = addStageSpec.left(separator).toInt();
                    const QString stage = addStageSpec.mid(separator + 1);
                    window.demoAddStage(id, stage);
                }
            }

            QTimer::singleShot(650, &window, [&window, shotPath]() {
                const QString dir = QFileInfo(shotPath).absolutePath();
                QDir().mkpath(dir);
                window.grab().save(shotPath);
                QCoreApplication::quit();
            });
        });
    }

    return app.exec();
}
