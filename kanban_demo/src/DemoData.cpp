#include "DemoData.h"

#include <algorithm>

namespace
{
const QString kTech = QStringLiteral("Технолог");
const QString kProg = QStringLiteral("Программист ЧПУ");
const QString kDes = QStringLiteral("Конструктор");
const QString kShop = QStringLiteral("Цех");

Part makePart(int id,
              const QString &name,
              const QString &code,
              const QString &order,
              const QString &customer,
              const QStringList &route,
              int stage,
              int sinceDays,
              int dueInDays,
              int batchQty,
              const QString &blocker = QString(),
              bool rework = false,
              const QString &reworkReason = QString())
{
    Part p;
    p.id = id;
    p.name = name;
    p.code = code;
    p.batch = QStringLiteral("П-%1").arg(2600 + id);
    p.batchQty = batchQty;
    p.sampleQty = 1;
    p.order = order;
    p.customer = customer;
    p.route = route;
    p.stage = stage;
    p.blocker = blocker;
    p.rework = rework;
    p.reworkReason = reworkReason;
    p.stageSince = QDate::currentDate().addDays(-sinceDays);
    p.due = QDate::currentDate().addDays(dueInDays);

    for (int i = 0; i < route.size(); ++i)
    {
        TrackState state = TrackState::Waiting;
        if (i < stage)
            state = TrackState::Done;
        else if (i == stage)
            state = TrackState::Active;
        p.tracks.insert(route.at(i), state);
    }

    if (!blocker.isEmpty() && stage < route.size())
        p.tracks[route.at(stage)] = TrackState::Blocked;

    if (stage < route.size())
    {
        p.ownerRole = Demo::roleForStage(route.at(stage));
        p.owner = Demo::userNameForRole(p.ownerRole);
    }

    const QDate since = p.stageSince;
    if (stage == route.size())
    {
        p.history.append({since, QStringLiteral("Партия внедрена в производство")});
    }
    else if (stage > 0)
    {
        p.history.append({since, QStringLiteral("Передано на этап «%1»").arg(route.at(stage))});
        p.history.append({since.addDays(-2),
                          QStringLiteral("Завершён этап «%1»").arg(route.at(stage - 1))});
    }
    else
    {
        p.history.append({since, QStringLiteral("Партия создана")});
    }

    p.history.append({since.addDays(-7),
                      QStringLiteral("Заявка создана · %1").arg(customer)});

    if (!blocker.isEmpty())
        p.history.append({QDate::currentDate().addDays(-2),
                          QStringLiteral("Блокер: %1").arg(blocker)});

    if (rework && !reworkReason.isEmpty())
        p.history.append({QDate::currentDate().addDays(-2),
                          QStringLiteral("Возврат на доработку: %1").arg(reworkReason)});

    std::sort(p.history.begin(), p.history.end(),
              [](const QPair<QDate, QString> &a, const QPair<QDate, QString> &b) {
                  return a.first > b.first;
              });

    return p;
}

} // namespace

namespace Demo
{

QString userNameForRole(const QString &role)
{
    if (role == QStringLiteral("Технолог"))
        return QStringLiteral("Иванов А.С.");
    if (role == QStringLiteral("Программист ЧПУ"))
        return QStringLiteral("Петров Д.В.");
    if (role == QStringLiteral("Конструктор"))
        return QStringLiteral("Смирнова Е.А.");
    if (role == QStringLiteral("Мастер") || role == QStringLiteral("Цех"))
        return QStringLiteral("Кузнецов М.И.");
    if (role == QStringLiteral("Начальник цеха"))
        return QStringLiteral("Волков С.П.");
    return QStringLiteral("—");
}

QString roleForStage(const QString &stageKey)
{
    if (stageKey == QStringLiteral("Цех"))
        return QStringLiteral("Мастер");
    return stageKey;
}

int stageForRole(const QString &role)
{
    if (role == QStringLiteral("Технолог"))
        return 0;
    if (role == QStringLiteral("Программист ЧПУ"))
        return 1;
    if (role == QStringLiteral("Конструктор"))
        return 2;
    if (role == QStringLiteral("Мастер") || role == QStringLiteral("Начальник цеха"))
        return 3;
    return 0;
}

QString shortName(const QString &fullName)
{
    const QStringList parts = fullName.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return QStringLiteral("?");
    QString initials;
    initials += parts.first().left(1);
    if (parts.size() > 1)
        initials += parts.at(1).left(1);
    return initials.toUpper();
}

int columnOf(const Part &part)
{
    if (part.stage >= part.route.size())
        return Stages.size() - 1;
    return Stages.indexOf(part.route.at(part.stage));
}

QString routeLabel(const Part &part)
{
    QStringList letters;
    for (const QString &key : part.route)
    {
        const int index = TrackKeys.indexOf(key);
        letters << (index >= 0 ? TrackLetters.at(index) : key.left(1));
    }
    return letters.join(QStringLiteral(" → "));
}

QVector<Part> makeParts()
{
    const QStringList full{kTech, kProg, kDes, kShop};
    const QStringList noDesigner{kTech, kProg, kShop};
    const QStringList tpAndProgram{kTech, kProg};
    const QStringList tpOnly{kTech};
    const QStringList programAndShop{kProg, kShop};

    QVector<Part> parts;

    parts << makePart(1, QStringLiteral("Корпус подшипника"), QStringLiteral("КР-204.01.015"),
                      QStringLiteral("№ 2026-114"), QStringLiteral("ГПЗ-4"), full, 2, 12, 6, 12,
                      QStringLiteral("Нет оснастки для расточки посадочных мест"));
    parts << makePart(2, QStringLiteral("Вал шпинделя"), QStringLiteral("ВШ-77.02.003"),
                      QStringLiteral("№ 2026-118"), QStringLiteral("АО «Гидромаш»"), noDesigner,
                      1, 3, 4, 6, QString(),
                      true, QStringLiteral("На серии возникли трудности — доработка программы"));
    parts << makePart(3, QStringLiteral("Гильза"), QStringLiteral("ГЛ-33.02.011"),
                      QStringLiteral("№ 2026-119"), QStringLiteral("Завод «Красный Октябрь»"),
                      tpAndProgram, 1, 2, 3, 4);
    parts << makePart(4, QStringLiteral("Шестерня коническая"), QStringLiteral("ШК-88.04.101"),
                      QStringLiteral("№ 2026-111"), QStringLiteral("АО «Гидромаш»"), noDesigner,
                      1, 16, -2, 10,
                      QStringLiteral("Ждём материал 40Х, поставка задерживается"));
    parts << makePart(5, QStringLiteral("Плита основания"), QStringLiteral("ПЛ-02.01.001"),
                      QStringLiteral("№ 2026-120"), QStringLiteral("ГПЗ-4"), tpOnly, 0, 3, 10, 2);
    parts << makePart(6, QStringLiteral("Стакан"), QStringLiteral("СТ-21.05.027"),
                      QStringLiteral("№ 2026-122"), QStringLiteral("ГПЗ-4"), tpAndProgram, 0, 2, 12, 3);
    parts << makePart(7, QStringLiteral("Рычаг"), QStringLiteral("РЧ-55.03.019"),
                      QStringLiteral("№ 2026-116"), QStringLiteral("АО «Гидромаш»"), full, 2, 9, 5, 8);
    parts << makePart(8, QStringLiteral("Ось"), QStringLiteral("ОС-14.01.008"),
                      QStringLiteral("№ 2026-108"), QStringLiteral("АО «Гидромаш»"), noDesigner,
                      2, 11, -1, 15, QStringLiteral("Очередь на термообработку"));
    parts << makePart(9, QStringLiteral("Втулка направляющая"), QStringLiteral("ВН-45.01.022"),
                      QStringLiteral("№ 2026-104"), QStringLiteral("ГПЗ-4"), programAndShop, 0, 3, 2, 30);
    parts << makePart(10, QStringLiteral("Фланец переходной"), QStringLiteral("ФП-31.05.012"),
                      QStringLiteral("№ 2026-109"), QStringLiteral("ГПЗ-4"), full, 3, 8, 2, 20);
    parts << makePart(11, QStringLiteral("Кольцо стопорное"), QStringLiteral("КС-07.06.044"),
                      QStringLiteral("№ 2026-101"), QStringLiteral("ГПЗ-4"), programAndShop, 2, 3, -3, 40);
    parts << makePart(12, QStringLiteral("Кронштейн"), QStringLiteral("КР-19.02.034"),
                      QStringLiteral("№ 2026-117"), QStringLiteral("Завод «Красный Октябрь»"),
                      noDesigner, 2, 5, 8, 25);
    parts << makePart(13, QStringLiteral("Втулка бронзовая"), QStringLiteral("ВБ-09.04.016"),
                      QStringLiteral("№ 2026-115"), QStringLiteral("Завод «Красный Октябрь»"),
                      tpAndProgram, 0, 6, 7, 5);
    parts << makePart(14, QStringLiteral("Крышка уплотнения"), QStringLiteral("КУ-12.03.007"),
                      QStringLiteral("№ 2026-121"), QStringLiteral("Завод «Красный Октябрь»"),
                      tpOnly, 1, 1, 9, 1);

    return parts;
}

QStringList reasonsFor(const Part &part, int targetColumn, bool isReturn)
{
    Q_UNUSED(part);
    QStringList reasons;

    if (targetColumn >= Stages.size() - 1)
    {
        reasons << QStringLiteral("Серия изготовлена, замечаний нет")
                << QStringLiteral("Партия принята ОТК")
                << QStringLiteral("Деталь внедрена, партия закрыта");
        return reasons;
    }

    const QString target = Stages.at(targetColumn);

    if (isReturn)
    {
        if (target == kProg)
            reasons << QStringLiteral("На серии возникли трудности — доработка программы")
                    << QStringLiteral("Ошибка в управляющей программе")
                    << QStringLiteral("Не проходит по режимам обработки");
        else if (target == kTech)
            reasons << QStringLiteral("Ошибка в техпроцессе")
                    << QStringLiteral("Не тот материал или режимы обработки");
        else if (target == kDes)
            reasons << QStringLiteral("Оснастка не подходит")
                    << QStringLiteral("Нужно доработать конструкцию");
        else
            reasons << QStringLiteral("Возврат на доработку");
    }
    else
    {
        if (target == kTech)
            reasons << QStringLiteral("Нужен техпроцесс")
                    << QStringLiteral("Нужна корректировка техпроцесса");
        else if (target == kProg)
            reasons << QStringLiteral("ТП готов — нужна управляющая программа")
                    << QStringLiteral("Нужна новая УП после корректировки ТП");
        else if (target == kDes)
            reasons << QStringLiteral("Нужна оснастка")
                    << QStringLiteral("Нужен чертёж или доработка конструкции");
        else if (target == kShop)
            reasons << QStringLiteral("Программист внедрил — цеху осталось изготовить серию")
                    << QStringLiteral("УП и оснастка готовы — изготовление серии")
                    << QStringLiteral("Нужна опытная партия");
        reasons << QStringLiteral("Этап выполнен, передаю дальше");
    }

    return reasons;
}

QVector<QPair<QString, QStringList>> routePresets()
{
    return {
        {QStringLiteral("Полный цикл (Т → П → К → Ц)"), {kTech, kProg, kDes, kShop}},
        {QStringLiteral("Без конструктора (Т → П → Ц)"), {kTech, kProg, kShop}},
        {QStringLiteral("Только ТП и УП (Т → П)"), {kTech, kProg}},
        {QStringLiteral("Только техпроцесс"), {kTech}},
        {QStringLiteral("УП и цех (П → Ц)"), {kProg, kShop}}
    };
}

} // namespace Demo
