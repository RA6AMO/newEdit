#pragma once

#include <QDate>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

// Состояние отдела по конкретной партии.
enum class TrackState { Waiting, Active, Done, Blocked };

// Карточка = партия деталей. Технолог, программист и конструктор
// отрабатывают одну деталь (образец), цех изготавливает серию.
struct Part
{
    int id = 0;
    QString name;        // «Корпус подшипника»
    QString code;        // шифр / обозначение
    QString batch;       // номер партии
    int batchQty = 1;    // штук в партии
    int sampleQty = 1;   // сколько деталей внедряем (обычно одна)
    QString order;       // номер заказа
    QString customer;    // заказчик

    QVector<QString> route;   // нужные этапы по порядку, подмножество TrackKeys
    int stage = 0;            // индекс в route; stage == route.size() -> внедрено

    QString owner;       // ответственный на текущем этапе
    QString ownerRole;   // его роль
    QDate due;           // срок
    QDate stageSince;    // с какой даты стоит на текущем этапе

    QMap<QString, TrackState> tracks;  // отметки только по этапам маршрута
    QString blocker;                   // причина блокировки (пусто = нет)
    bool rework = false;               // возвращена на доработку
    QString reworkReason;
    QVector<QPair<QDate, QString>> history;  // новые сверху
};

namespace Demo
{
inline const QStringList Stages = {
    QStringLiteral("Технолог"),
    QStringLiteral("Программист ЧПУ"),
    QStringLiteral("Конструктор"),
    QStringLiteral("Цех"),
    QStringLiteral("Внедрено")
};

inline const QStringList Roles = {
    QStringLiteral("Технолог"),
    QStringLiteral("Программист ЧПУ"),
    QStringLiteral("Конструктор"),
    QStringLiteral("Мастер"),
    QStringLiteral("Начальник цеха")
};

// Отделы, которые отмечаются внутри карточки.
inline const QStringList TrackKeys = {
    QStringLiteral("Технолог"),
    QStringLiteral("Программист ЧПУ"),
    QStringLiteral("Конструктор"),
    QStringLiteral("Цех")
};

inline const QStringList TrackLetters = {
    QStringLiteral("Т"), QStringLiteral("П"), QStringLiteral("К"), QStringLiteral("Ц")
};

inline const QString PartMime = QStringLiteral("application/x-workshop-part");

QString userNameForRole(const QString &role);
QString roleForStage(const QString &stageKey);
int stageForRole(const QString &role);
QString shortName(const QString &fullName);

int columnOf(const Part &part);        // индекс колонки доски 0..4
QString routeLabel(const Part &part);  // «Т → П → Ц»

QVector<Part> makeParts();

// Готовые причины для перемещения карточки.
QStringList reasonsFor(const Part &part, int targetColumn, bool isReturn);

// Шаблоны маршрута: название + набор этапов.
QVector<QPair<QString, QStringList>> routePresets();
}
