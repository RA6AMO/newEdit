#include "Domain/CutterTypeRegistry.h"
#include "Table/TableColumnType.h"

#include <QHash>
#include <QSet>

namespace {

QString normalizeChoiceToken(QString value)
{
    return value.trimmed().toCaseFolded();
}

QString normalizeDbToken(QString value)
{
    return value.trimmed().toLower();
}

QString normalizeChoiceField(QString value)
{
    const QString normalizedField = normalizeDbToken(value);
    if (normalizedField == QStringLiteral("insert_object_type")) {
        return QStringLiteral("insert_type");
    }
    return normalizedField;
}

QString normalizeTableToken(QString value)
{
    value = value.trimmed().toLower();
    if (value.contains(QStringLiteral("."))) {
        value = value.section(QStringLiteral("."), -1);
    }
    return value;
}

QString legacyTableNameForNode(const int nodeId)
{
    const auto it = kTableNames.find(nodeId);
    if (it == kTableNames.end()) {
        return QString();
    }
    return QString::fromStdString(it->second);
}

constexpr int kMillingCatalogNodeId = 1;
constexpr int kSpecialMillingCatalogNodeId = 2;
constexpr int kDrillingCatalogNodeId = 7;
constexpr int kDrillingInsertCatalogNodeId = 17;
constexpr int kReamerCatalogNodeId = 8;
constexpr int kCountersinkCatalogNodeId = 9;
constexpr int kCounterboreCatalogNodeId = 10;
constexpr int kTapCatalogNodeId = 11;
constexpr int kTurningHolderCatalogNodeId = 12;
constexpr int kTurningInsertCatalogNodeId = 13;
constexpr int kThreadMillingCatalogNodeId = 14;
constexpr int kMillingInsertCatalogNodeId = 15;
constexpr int kThreadMillInsertCatalogNodeId = 16;
constexpr int kSpindleToolHolderCatalogNodeId = 21;
constexpr int kSpindleColletCatalogNodeId = 22;
constexpr int kSpindleArborCatalogNodeId = 23;
constexpr int kSpindleAdapterCatalogNodeId = 24;
constexpr int kMillsRootNodeId = kMillingCatalogNodeId;

struct TableScopedChoiceOptions
{
    QString tableName;
    QVector<ChoiceOptionEntry> options;
};

// Как расширять реестр новыми family:
// 1) Добавить root в kCatalogRoots (nodeId/base table/title/typeFieldDbName).
// 2) Добавить children в kEntries (nodeId/parent/table/base/typeField/canonical aliases).
// 3) Для enum-like полей без child-узлов — table-scoped опции в kChoiceOptionsByFieldAndTable;
//    для discriminator (например insert_type) без kEntries — см. fallback в buildTypeChoiceOptionsForNode.
// 4) При необходимости дополнить UI-лейблы колонок в TableFillerConnector.

QVector<ChoiceOptionEntry> findTableScopedChoiceOptions(const QString &fieldDbName,
                                                        const QString &tableName);
QVector<ChoiceOptionEntry> buildUnionChoiceOptionsForField(const QString &fieldDbName);
const QVector<InstrumentCatalogRootEntry> kCatalogRoots = {
    { kMillingCatalogNodeId,
      QStringLiteral("milling_tool_catalog"),
      QStringLiteral("Стандартные фрезы"),
      QStringLiteral("cutter_type") },
    { kSpecialMillingCatalogNodeId,
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("Специальные фрезы"),
      QStringLiteral("cutter_type") },
    { kMillingInsertCatalogNodeId,
      QStringLiteral("milling_insert_catalog"),
      QStringLiteral("Фрезерные пластины"),
      QStringLiteral("insert_type") },
    { kThreadMillingCatalogNodeId,
      QStringLiteral("thread_milling_tool_catalog"),
      QStringLiteral("Резьбофрезы"),
      QString() },
    { kThreadMillInsertCatalogNodeId,
      QStringLiteral("thread_mill_insert_catalog"),
      QStringLiteral("Пластины резьбофрез"),
      QStringLiteral("insert_type") },
    { kDrillingCatalogNodeId,
      QStringLiteral("drilling_tool_catalog"),
      QStringLiteral("Сверла"),
      QStringLiteral("drill_type") },
    { kDrillingInsertCatalogNodeId,
      QStringLiteral("drilling_insert_catalog"),
      QStringLiteral("Пластины для свёрл"),
      QStringLiteral("insert_type") },
    { kReamerCatalogNodeId,
      QStringLiteral("reamer_tool_catalog"),
      QStringLiteral("Развертки"),
      QStringLiteral("reamer_type") },
    { kCountersinkCatalogNodeId,
      QStringLiteral("countersink_tool_catalog"),
      QStringLiteral("Зенковки"),
      QStringLiteral("countersink_type") },
    { kCounterboreCatalogNodeId,
      QStringLiteral("counterbore_tool_catalog"),
      QStringLiteral("Зенкеры"),
      QString() },
    { kTapCatalogNodeId,
      QStringLiteral("tap_tool_catalog"),
      QStringLiteral("Метчики"),
      QStringLiteral("hole_type") },
    { kTurningHolderCatalogNodeId,
      QStringLiteral("turning_holder_catalog"),
      QStringLiteral("Токарные державки"),
      QStringLiteral("holder_type") },
    { kTurningInsertCatalogNodeId,
      QStringLiteral("turning_insert_catalog"),
      QStringLiteral("Токарные пластины"),
      QStringLiteral("insert_type") },
    { kSpindleToolHolderCatalogNodeId,
      QStringLiteral("spindle_tool_holder_catalog"),
      QStringLiteral("Инструментальная оснастка"),
      QStringLiteral("holder_type") },
    { kSpindleColletCatalogNodeId,
      QStringLiteral("spindle_collet_catalog"),
      QStringLiteral("Цанги"),
      QStringLiteral("collet_type") },
    { kSpindleArborCatalogNodeId,
      QStringLiteral("spindle_arbor_catalog"),
      QStringLiteral("Оправки"),
      QStringLiteral("arbor_type") },
    { kSpindleAdapterCatalogNodeId,
      QStringLiteral("spindle_adapter_catalog"),
      QStringLiteral("Адаптеры"),
      QStringLiteral("adapter_type") },
    { 18,
      QStringLiteral("tool_insert_compatibility_catalog"),
      QStringLiteral("Совместимость инструментов и пластин"),
      QString() },
};

const QVector<CutterTypeRegistryEntry> kEntries = {
    { 1001,
      kMillingCatalogNodeId,
      QStringLiteral("end_mills_catalog"),
      QStringLiteral("milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("end_mill"),
      QStringLiteral("Концевые"),
      QStringLiteral("Концевые"),
      { QStringLiteral("Концевая") } },
    { 1002,
      kMillingCatalogNodeId,
      QStringLiteral("ball_end_mills_catalog"),
      QStringLiteral("milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("ball_end_mill"),
      QStringLiteral("Шаровые"),
      QStringLiteral("Шаровые"),
      { QStringLiteral("Шаровая") } },
    { 1003,
      kMillingCatalogNodeId,
      QStringLiteral("corner_radius_end_mills_catalog"),
      QStringLiteral("milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("corner_radius_end_mill"),
      QStringLiteral("Радиусные"),
      QStringLiteral("Радиусные"),
      { QStringLiteral("Радиусная") } },
    { 1004,
      kMillingCatalogNodeId,
      QStringLiteral("face_mills_catalog"),
      QStringLiteral("milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("face_mill"),
      QStringLiteral("Торцевые"),
      QStringLiteral("Торцевые"),
      { QStringLiteral("Торцевая") } },
    { 1005,
      kMillingCatalogNodeId,
      QStringLiteral("chamfer_mills_catalog"),
      QStringLiteral("milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("chamfer_mill"),
      QStringLiteral("Фасочные"),
      QStringLiteral("Фасочные"),
      { QStringLiteral("Фасочная") } },
    { 2001,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("disc_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("disc_mill"),
      QStringLiteral("Дисковые"),
      QStringLiteral("Дисковые"),
      { QStringLiteral("Дисковая") } },
    { 2002,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("barrel_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("barrel_mill"),
      QStringLiteral("Бочковые"),
      QStringLiteral("Бочковые"),
      { QStringLiteral("Бочковая") } },
    { 2003,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("mushroom_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("mushroom_mill"),
      QStringLiteral("Грибковые"),
      QStringLiteral("Грибковые"),
      { QStringLiteral("Грибковая") } },
    { 2004,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("t_slot_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("t_slot_mill"),
      QStringLiteral("Т-пазовые"),
      QStringLiteral("Т-пазовые"),
      { QStringLiteral("t-slot"), QStringLiteral("Т-пазовая") } },
    { 2005,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("woodruff_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("woodruff_mill"),
      QStringLiteral("Шпоночные"),
      QStringLiteral("Шпоночные"),
      { QStringLiteral("woodruff"), QStringLiteral("Шпоночная") } },
    { 2006,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("lollipop_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("lollipop_mill"),
      QStringLiteral("Сферические"),
      QStringLiteral("Сферические"),
      { QStringLiteral("lollipop"), QStringLiteral("Сферическая") } },
    { 3001,
      kDrillingCatalogNodeId,
      QStringLiteral("twist_drills_catalog"),
      QStringLiteral("drilling_tool_catalog"),
      QStringLiteral("drill_type"),
      QStringLiteral("twist_drill"),
      QStringLiteral("Спиральные"),
      QStringLiteral("Спиральные"),
      { QStringLiteral("twist"), QStringLiteral("Спиральное") } },
    { 3002,
      kDrillingCatalogNodeId,
      QStringLiteral("spot_drills_catalog"),
      QStringLiteral("drilling_tool_catalog"),
      QStringLiteral("drill_type"),
      QStringLiteral("spot_drill"),
      QStringLiteral("Засверловочные"),
      QStringLiteral("Засверловочные"),
      { QStringLiteral("spotting_drill"),
        QStringLiteral("spot"),
        QStringLiteral("Засверловочное") } },
    { 3003,
      kDrillingCatalogNodeId,
      QStringLiteral("center_drills_catalog"),
      QStringLiteral("drilling_tool_catalog"),
      QStringLiteral("drill_type"),
      QStringLiteral("center_drill"),
      QStringLiteral("Центровочные"),
      QStringLiteral("Центровочные"),
      { QStringLiteral("centre_drill"),
        QStringLiteral("center"),
        QStringLiteral("centre"),
        QStringLiteral("Центровочное") } },
    { 3004,
      kDrillingCatalogNodeId,
      QStringLiteral("step_drills_catalog"),
      QStringLiteral("drilling_tool_catalog"),
      QStringLiteral("drill_type"),
      QStringLiteral("step_drill"),
      QStringLiteral("Ступенчатые"),
      QStringLiteral("Ступенчатые"),
      { QStringLiteral("step"), QStringLiteral("Ступенчатое") } },
    { 3005,
      kDrillingCatalogNodeId,
      QStringLiteral("gun_drills_catalog"),
      QStringLiteral("drilling_tool_catalog"),
      QStringLiteral("drill_type"),
      QStringLiteral("gun_drill"),
      QStringLiteral("Пушечные"),
      QStringLiteral("Пушечные"),
      { QStringLiteral("gundrill"),
        QStringLiteral("gun"),
        QStringLiteral("Пушечное"),
        QStringLiteral("Ружейные"),
        QStringLiteral("Ружейное") } },
    { 4001,
      kReamerCatalogNodeId,
      QStringLiteral("machine_reamers_catalog"),
      QStringLiteral("reamer_tool_catalog"),
      QStringLiteral("reamer_type"),
      QStringLiteral("machine_reamer"),
      QStringLiteral("Машинные"),
      QStringLiteral("Машинные"),
      { QStringLiteral("Machine Reamers"),
        QStringLiteral("machine reamers"),
        QStringLiteral("Machine Reamer"),
        QStringLiteral("machine reamer"),
        QStringLiteral("Машинная") } },
    { 4002,
      kReamerCatalogNodeId,
      QStringLiteral("hand_reamers_catalog"),
      QStringLiteral("reamer_tool_catalog"),
      QStringLiteral("reamer_type"),
      QStringLiteral("hand_reamer"),
      QStringLiteral("Ручные"),
      QStringLiteral("Ручные"),
      { QStringLiteral("Hand Reamers"),
        QStringLiteral("hand reamers"),
        QStringLiteral("Hand Reamer"),
        QStringLiteral("hand reamer"),
        QStringLiteral("Ручная") } },
    { 5001,
      kCountersinkCatalogNodeId,
      QStringLiteral("conical_countersinks_catalog"),
      QStringLiteral("countersink_tool_catalog"),
      QStringLiteral("countersink_type"),
      QStringLiteral("conical_countersink"),
      QStringLiteral("Конические"),
      QStringLiteral("Конические"),
      { QStringLiteral("Conical Countersinks"),
        QStringLiteral("conical countersinks"),
        QStringLiteral("Conical Countersink"),
        QStringLiteral("conical countersink"),
        QStringLiteral("Коническая") } },
    { 5002,
      kCountersinkCatalogNodeId,
      QStringLiteral("piloted_countersinks_catalog"),
      QStringLiteral("countersink_tool_catalog"),
      QStringLiteral("countersink_type"),
      QStringLiteral("piloted_countersink"),
      QStringLiteral("С направляющей"),
      QStringLiteral("С направляющей"),
      { QStringLiteral("Piloted Countersinks"),
        QStringLiteral("piloted countersinks"),
        QStringLiteral("Piloted Countersink"),
        QStringLiteral("piloted countersink"),
        QStringLiteral("с направляющей") } },
    { 5003,
      kCountersinkCatalogNodeId,
      QStringLiteral("back_countersinks_catalog"),
      QStringLiteral("countersink_tool_catalog"),
      QStringLiteral("countersink_type"),
      QStringLiteral("back_countersink"),
      QStringLiteral("Обратные"),
      QStringLiteral("Обратные"),
      { QStringLiteral("Back Countersinks"),
        QStringLiteral("back countersinks"),
        QStringLiteral("Back Countersink"),
        QStringLiteral("back countersink"),
        QStringLiteral("Обратная") } },
    { 7001,
      kTapCatalogNodeId,
      QStringLiteral("blind_hole_taps_catalog"),
      QStringLiteral("tap_tool_catalog"),
      QStringLiteral("hole_type"),
      QStringLiteral("blind"),
      QStringLiteral("Для глухих"),
      QStringLiteral("Для глухих"),
      { QStringLiteral("Blind"),
        QStringLiteral("blind hole"),
        QStringLiteral("Blind Hole"),
        QStringLiteral("для глухих") } },
    { 7002,
      kTapCatalogNodeId,
      QStringLiteral("through_hole_taps_catalog"),
      QStringLiteral("tap_tool_catalog"),
      QStringLiteral("hole_type"),
      QStringLiteral("through"),
      QStringLiteral("Для сквозных"),
      QStringLiteral("Для сквозных"),
      { QStringLiteral("Through"),
        QStringLiteral("through hole"),
        QStringLiteral("Through Hole"),
        QStringLiteral("для сквозных") } },
    { 7003,
      kTapCatalogNodeId,
      QStringLiteral("universal_taps_catalog"),
      QStringLiteral("tap_tool_catalog"),
      QStringLiteral("hole_type"),
      QStringLiteral("universal"),
      QStringLiteral("Универсальные"),
      QStringLiteral("Универсальные"),
      { QStringLiteral("Universal"),
        QStringLiteral("Универсальная"),
        QStringLiteral("универсальные"),
        QStringLiteral("универсальная") } },
    { 8001,
      kTurningHolderCatalogNodeId,
      QStringLiteral("external_turning_holders_catalog"),
      QStringLiteral("turning_holder_catalog"),
      QStringLiteral("holder_type"),
      QStringLiteral("external_turning_holder"),
      QStringLiteral("Наружные"),
      QStringLiteral("Наружные"),
      { QStringLiteral("external_turning"),
        QStringLiteral("external"),
        QStringLiteral("External Turning Holders"),
        QStringLiteral("external turning holders"),
        QStringLiteral("External Turning Holder"),
        QStringLiteral("external turning holder"),
        QStringLiteral("Наружный"),
        QStringLiteral("Наружная") } },
    { 8002,
      kTurningHolderCatalogNodeId,
      QStringLiteral("boring_bars_catalog"),
      QStringLiteral("turning_holder_catalog"),
      QStringLiteral("holder_type"),
      QStringLiteral("boring_bar"),
      QStringLiteral("Расточные"),
      QStringLiteral("Расточные"),
      { QStringLiteral("boring"),
        QStringLiteral("Boring Bars"),
        QStringLiteral("boring bars"),
        QStringLiteral("Boring Bar"),
        QStringLiteral("boring bar"),
        QStringLiteral("Расточной"),
        QStringLiteral("Расточная") } },
    { 8003,
      kTurningHolderCatalogNodeId,
      QStringLiteral("grooving_holders_catalog"),
      QStringLiteral("turning_holder_catalog"),
      QStringLiteral("holder_type"),
      QStringLiteral("grooving_holder"),
      QStringLiteral("Канавочные"),
      QStringLiteral("Канавочные"),
      { QStringLiteral("grooving"),
        QStringLiteral("groove"),
        QStringLiteral("Grooving Holders"),
        QStringLiteral("grooving holders"),
        QStringLiteral("Grooving Holder"),
        QStringLiteral("grooving holder"),
        QStringLiteral("Канавочный"),
        QStringLiteral("Канавочная") } },
    { 8004,
      kTurningHolderCatalogNodeId,
      QStringLiteral("parting_holders_catalog"),
      QStringLiteral("turning_holder_catalog"),
      QStringLiteral("holder_type"),
      QStringLiteral("parting_holder"),
      QStringLiteral("Отрезные"),
      QStringLiteral("Отрезные"),
      { QStringLiteral("parting"),
        QStringLiteral("cutoff"),
        QStringLiteral("cut_off"),
        QStringLiteral("Parting Holders"),
        QStringLiteral("parting holders"),
        QStringLiteral("Parting Holder"),
        QStringLiteral("parting holder"),
        QStringLiteral("Отрезной"),
        QStringLiteral("Отрезная") } },
    { 8005,
      kTurningHolderCatalogNodeId,
      QStringLiteral("threading_holders_catalog"),
      QStringLiteral("turning_holder_catalog"),
      QStringLiteral("holder_type"),
      QStringLiteral("threading_holder"),
      QStringLiteral("Резьбовые"),
      QStringLiteral("Резьбовые"),
      { QStringLiteral("threading"),
        QStringLiteral("thread_holder"),
        QStringLiteral("Threading Holders"),
        QStringLiteral("threading holders"),
        QStringLiteral("Threading Holder"),
        QStringLiteral("threading holder"),
        QStringLiteral("Резьбовой"),
        QStringLiteral("Резьбовая") } },
    { 8006,
      kTurningHolderCatalogNodeId,
      QStringLiteral("profiling_holders_catalog"),
      QStringLiteral("turning_holder_catalog"),
      QStringLiteral("holder_type"),
      QStringLiteral("profiling_holder"),
      QStringLiteral("Профильные"),
      QStringLiteral("Профильные"),
      { QStringLiteral("profiling"),
        QStringLiteral("profile"),
        QStringLiteral("Profiling Holders"),
        QStringLiteral("profiling holders"),
        QStringLiteral("Profiling Holder"),
        QStringLiteral("profiling holder"),
        QStringLiteral("Профильный"),
        QStringLiteral("Профильная") } },
    { 21001,
      kSpindleToolHolderCatalogNodeId,
      QStringLiteral("er_collet_chucks_catalog"),
      QStringLiteral("spindle_tool_holder_catalog"),
      QStringLiteral("holder_type"),
      QStringLiteral("er_collet_chuck"),
      QStringLiteral("ER-патроны"),
      QStringLiteral("ER-патроны"),
      { QStringLiteral("ER Collet Chucks"),
        QStringLiteral("er collet chucks"),
        QStringLiteral("ER Collet Chuck"),
        QStringLiteral("er collet chuck"),
        QStringLiteral("ER патроны"),
        QStringLiteral("er патроны"),
        QStringLiteral("ER цанговые патроны"),
        QStringLiteral("er цанговые патроны"),
        QStringLiteral("ER цанговый патрон"),
        QStringLiteral("er цанговый патрон") } },
    { 21002,
      kSpindleToolHolderCatalogNodeId,
      QStringLiteral("power_chucks_catalog"),
      QStringLiteral("spindle_tool_holder_catalog"),
      QStringLiteral("holder_type"),
      QStringLiteral("power_chuck"),
      QStringLiteral("Силовые патроны"),
      QStringLiteral("Силовые патроны"),
      { QStringLiteral("Power Chucks"),
        QStringLiteral("power chucks"),
        QStringLiteral("Power Chuck"),
        QStringLiteral("power chuck"),
        QStringLiteral("Силовой патрон"),
        QStringLiteral("силовой патрон") } },
    { 21003,
      kSpindleToolHolderCatalogNodeId,
      QStringLiteral("hydraulic_chucks_catalog"),
      QStringLiteral("spindle_tool_holder_catalog"),
      QStringLiteral("holder_type"),
      QStringLiteral("hydraulic_chuck"),
      QStringLiteral("Гидропатроны"),
      QStringLiteral("Гидропатроны"),
      { QStringLiteral("Hydraulic Chucks"),
        QStringLiteral("hydraulic chucks"),
        QStringLiteral("Hydraulic Chuck"),
        QStringLiteral("hydraulic chuck"),
        QStringLiteral("Гидропатрон"),
        QStringLiteral("гидропатрон") } },
    { 21004,
      kSpindleToolHolderCatalogNodeId,
      QStringLiteral("shrink_fit_holders_catalog"),
      QStringLiteral("spindle_tool_holder_catalog"),
      QStringLiteral("holder_type"),
      QStringLiteral("shrink_fit_holder"),
      QStringLiteral("Термопатроны"),
      QStringLiteral("Термопатроны"),
      { QStringLiteral("Shrink Fit Holders"),
        QStringLiteral("shrink fit holders"),
        QStringLiteral("Shrink Fit Holder"),
        QStringLiteral("shrink fit holder"),
        QStringLiteral("Термопатрон"),
        QStringLiteral("термопатрон") } },
    { 21005,
      kSpindleToolHolderCatalogNodeId,
      QStringLiteral("weldon_holders_catalog"),
      QStringLiteral("spindle_tool_holder_catalog"),
      QStringLiteral("holder_type"),
      QStringLiteral("weldon_holder"),
      QStringLiteral("Weldon оправки"),
      QStringLiteral("Weldon оправки"),
      { QStringLiteral("Weldon Holders"),
        QStringLiteral("weldon holders"),
        QStringLiteral("Weldon Holder"),
        QStringLiteral("weldon holder"),
        QStringLiteral("Weldon"),
        QStringLiteral("weldon"),
        QStringLiteral("Weldon оправка"),
        QStringLiteral("weldon оправка") } },
    { 22001,
      kSpindleColletCatalogNodeId,
      QStringLiteral("er_collets_catalog"),
      QStringLiteral("spindle_collet_catalog"),
      QStringLiteral("collet_type"),
      QStringLiteral("er_collet"),
      QStringLiteral("ER-цанги"),
      QStringLiteral("ER-цанги"),
      { QStringLiteral("ER Collets"),
        QStringLiteral("er collets"),
        QStringLiteral("ER Collet"),
        QStringLiteral("er collet"),
        QStringLiteral("ER-цанги"),
        QStringLiteral("er-цанги"),
        QStringLiteral("ER цанги"),
        QStringLiteral("er цанги"),
        QStringLiteral("ER цанга"),
        QStringLiteral("er цанга") } },
    { 22002,
      kSpindleColletCatalogNodeId,
      QStringLiteral("sealed_er_collets_catalog"),
      QStringLiteral("spindle_collet_catalog"),
      QStringLiteral("collet_type"),
      QStringLiteral("sealed_er_collet"),
      QStringLiteral("Герметичные ER-цанги"),
      QStringLiteral("Герметичные ER-цанги"),
      { QStringLiteral("Sealed ER Collets"),
        QStringLiteral("sealed er collets"),
        QStringLiteral("Sealed ER Collet"),
        QStringLiteral("sealed er collet"),
        QStringLiteral("Герметичные ER цанги"),
        QStringLiteral("герметичные er цанги"),
        QStringLiteral("Герметичная ER цанга"),
        QStringLiteral("герметичная er цанга") } },
    { 22003,
      kSpindleColletCatalogNodeId,
      QStringLiteral("tap_collets_catalog"),
      QStringLiteral("spindle_collet_catalog"),
      QStringLiteral("collet_type"),
      QStringLiteral("tap_collet"),
      QStringLiteral("Цанги для метчиков"),
      QStringLiteral("Цанги для метчиков"),
      { QStringLiteral("Tap Collets"),
        QStringLiteral("tap collets"),
        QStringLiteral("Tap Collet"),
        QStringLiteral("tap collet"),
        QStringLiteral("Tapping Collets"),
        QStringLiteral("tapping collets"),
        QStringLiteral("Tapping Collet"),
        QStringLiteral("tapping collet"),
        QStringLiteral("Цанги для метчиков"),
        QStringLiteral("цанги для метчиков"),
        QStringLiteral("Цанга для метчика"),
        QStringLiteral("цанга для метчика") } },
    { 23001,
      kSpindleArborCatalogNodeId,
      QStringLiteral("shell_mill_arbors_catalog"),
      QStringLiteral("spindle_arbor_catalog"),
      QStringLiteral("arbor_type"),
      QStringLiteral("shell_mill_arbor"),
      QStringLiteral("Оправки для насадных фрез"),
      QStringLiteral("Оправки для насадных фрез"),
      { QStringLiteral("Shell Mill Arbors"),
        QStringLiteral("shell mill arbors"),
        QStringLiteral("Shell Mill Arbor"),
        QStringLiteral("shell mill arbor"),
        QStringLiteral("Оправки для насадных фрез"),
        QStringLiteral("оправки для насадных фрез"),
        QStringLiteral("Оправка для насадной фрезы"),
        QStringLiteral("оправка для насадной фрезы") } },
    { 23002,
      kSpindleArborCatalogNodeId,
      QStringLiteral("face_mill_arbors_catalog"),
      QStringLiteral("spindle_arbor_catalog"),
      QStringLiteral("arbor_type"),
      QStringLiteral("face_mill_arbor"),
      QStringLiteral("Оправки для торцевых фрез"),
      QStringLiteral("Оправки для торцевых фрез"),
      { QStringLiteral("Face Mill Arbors"),
        QStringLiteral("face mill arbors"),
        QStringLiteral("Face Mill Arbor"),
        QStringLiteral("face mill arbor"),
        QStringLiteral("Оправки для торцевых фрез"),
        QStringLiteral("оправки для торцевых фрез"),
        QStringLiteral("Оправка для торцевой фрезы"),
        QStringLiteral("оправка для торцевой фрезы") } },
    { 23003,
      kSpindleArborCatalogNodeId,
      QStringLiteral("slitting_saw_arbors_catalog"),
      QStringLiteral("spindle_arbor_catalog"),
      QStringLiteral("arbor_type"),
      QStringLiteral("slitting_saw_arbor"),
      QStringLiteral("Оправки для прорезных пил"),
      QStringLiteral("Оправки для прорезных пил"),
      { QStringLiteral("Slitting Saw Arbors"),
        QStringLiteral("slitting saw arbors"),
        QStringLiteral("Slitting Saw Arbor"),
        QStringLiteral("slitting saw arbor"),
        QStringLiteral("Оправки для прорезных пил"),
        QStringLiteral("оправки для прорезных пил"),
        QStringLiteral("Оправка для прорезной пилы"),
        QStringLiteral("оправка для прорезной пилы") } },
    { 23004,
      kSpindleArborCatalogNodeId,
      QStringLiteral("disc_mill_arbors_catalog"),
      QStringLiteral("spindle_arbor_catalog"),
      QStringLiteral("arbor_type"),
      QStringLiteral("disc_mill_arbor"),
      QStringLiteral("Оправки для дисковых фрез"),
      QStringLiteral("Оправки для дисковых фрез"),
      { QStringLiteral("Disc Mill Arbors"),
        QStringLiteral("disc mill arbors"),
        QStringLiteral("Disc Mill Arbor"),
        QStringLiteral("disc mill arbor"),
        QStringLiteral("Оправки для дисковых фрез"),
        QStringLiteral("оправки для дисковых фрез"),
        QStringLiteral("Оправка для дисковой фрезы"),
        QStringLiteral("оправка для дисковой фрезы") } },
    { 24001,
      kSpindleAdapterCatalogNodeId,
      QStringLiteral("extensions_catalog"),
      QStringLiteral("spindle_adapter_catalog"),
      QStringLiteral("adapter_type"),
      QStringLiteral("extension"),
      QStringLiteral("Удлинители"),
      QStringLiteral("Удлинители"),
      { QStringLiteral("Extensions"),
        QStringLiteral("extensions"),
        QStringLiteral("Extension"),
        QStringLiteral("Удлинитель"),
        QStringLiteral("удлинители"),
        QStringLiteral("удлинитель") } },
    { 24002,
      kSpindleAdapterCatalogNodeId,
      QStringLiteral("reducing_adapters_catalog"),
      QStringLiteral("spindle_adapter_catalog"),
      QStringLiteral("adapter_type"),
      QStringLiteral("reducing_adapter"),
      QStringLiteral("Редукционные переходники"),
      QStringLiteral("Редукционные переходники"),
      { QStringLiteral("Reducing Adapters"),
        QStringLiteral("reducing adapters"),
        QStringLiteral("Reducing Adapter"),
        QStringLiteral("reducing adapter"),
        QStringLiteral("редукционные переходники"),
        QStringLiteral("Редукционный переходник"),
        QStringLiteral("редукционный переходник") } },
    { 24003,
      kSpindleAdapterCatalogNodeId,
      QStringLiteral("morse_sleeves_catalog"),
      QStringLiteral("spindle_adapter_catalog"),
      QStringLiteral("adapter_type"),
      QStringLiteral("morse_sleeve"),
      QStringLiteral("Втулки Морзе"),
      QStringLiteral("Втулки Морзе"),
      { QStringLiteral("Morse Sleeves"),
        QStringLiteral("morse sleeves"),
        QStringLiteral("Morse Sleeve"),
        QStringLiteral("morse sleeve"),
        QStringLiteral("втулки морзе"),
        QStringLiteral("Втулка Морзе"),
        QStringLiteral("втулка Морзе"),
        QStringLiteral("втулка морзе") } },
    { 24004,
      kSpindleAdapterCatalogNodeId,
      QStringLiteral("interface_to_interface_adapters_catalog"),
      QStringLiteral("spindle_adapter_catalog"),
      QStringLiteral("adapter_type"),
      QStringLiteral("interface_to_interface_adapter"),
      QStringLiteral("Переходники между интерфейсами"),
      QStringLiteral("Переходники между интерфейсами"),
      { QStringLiteral("Interface to Interface Adapters"),
        QStringLiteral("interface to interface adapters"),
        QStringLiteral("Interface to Interface Adapter"),
        QStringLiteral("interface to interface adapter"),
        QStringLiteral("переходники между интерфейсами"),
        QStringLiteral("Переходник между интерфейсами"),
        QStringLiteral("переходник между интерфейсами") } },
    { 24005,
      kSpindleAdapterCatalogNodeId,
      QStringLiteral("reduction_sleeves_catalog"),
      QStringLiteral("spindle_adapter_catalog"),
      QStringLiteral("adapter_type"),
      QStringLiteral("reduction_sleeve"),
      QStringLiteral("Редукционные втулки"),
      QStringLiteral("Редукционные втулки"),
      { QStringLiteral("Reduction Sleeves"),
        QStringLiteral("reduction sleeves"),
        QStringLiteral("Reduction Sleeve"),
        QStringLiteral("reduction sleeve"),
        QStringLiteral("редукционные втулки"),
        QStringLiteral("Редукционная втулка"),
        QStringLiteral("редукционная втулка") } },
    { 9001,
      kTurningInsertCatalogNodeId,
      QStringLiteral("turning_inserts_catalog"),
      QStringLiteral("turning_insert_catalog"),
      QStringLiteral("insert_type"),
      QStringLiteral("turning_insert"),
      QStringLiteral("Токарные"),
      QStringLiteral("Токарные"),
      { QStringLiteral("turning"),
        QStringLiteral("Turning Inserts"),
        QStringLiteral("turning inserts"),
        QStringLiteral("Turning Insert"),
        QStringLiteral("turning insert"),
        QStringLiteral("Токарный"),
        QStringLiteral("Токарная") } },
    { 9002,
      kTurningInsertCatalogNodeId,
      QStringLiteral("grooving_inserts_catalog"),
      QStringLiteral("turning_insert_catalog"),
      QStringLiteral("insert_type"),
      QStringLiteral("grooving_insert"),
      QStringLiteral("Канавочные"),
      QStringLiteral("Канавочные"),
      { QStringLiteral("grooving"),
        QStringLiteral("groove"),
        QStringLiteral("Grooving Inserts"),
        QStringLiteral("grooving inserts"),
        QStringLiteral("Grooving Insert"),
        QStringLiteral("grooving insert"),
        QStringLiteral("Канавочный"),
        QStringLiteral("Канавочная") } },
    { 9003,
      kTurningInsertCatalogNodeId,
      QStringLiteral("parting_inserts_catalog"),
      QStringLiteral("turning_insert_catalog"),
      QStringLiteral("insert_type"),
      QStringLiteral("parting_insert"),
      QStringLiteral("Отрезные"),
      QStringLiteral("Отрезные"),
      { QStringLiteral("parting"),
        QStringLiteral("cutoff"),
        QStringLiteral("cut_off"),
        QStringLiteral("Parting Inserts"),
        QStringLiteral("parting inserts"),
        QStringLiteral("Parting Insert"),
        QStringLiteral("parting insert"),
        QStringLiteral("Отрезной"),
        QStringLiteral("Отрезная") } },
    { 9004,
      kTurningInsertCatalogNodeId,
      QStringLiteral("threading_inserts_catalog"),
      QStringLiteral("turning_insert_catalog"),
      QStringLiteral("insert_type"),
      QStringLiteral("threading_insert"),
      QStringLiteral("Резьбовые"),
      QStringLiteral("Резьбовые"),
      { QStringLiteral("thread_insert"),
        QStringLiteral("threading"),
        QStringLiteral("Threading Inserts"),
        QStringLiteral("threading inserts"),
        QStringLiteral("Threading Insert"),
        QStringLiteral("threading insert"),
        QStringLiteral("Резьбовой"),
        QStringLiteral("Резьбовая") } },
};

const InstrumentCatalogRootEntry *findRootByNodeId(const int nodeId)
{
    for (const InstrumentCatalogRootEntry &entry : kCatalogRoots) {
        if (entry.nodeId == nodeId) {
            return &entry;
        }
    }
    return nullptr;
}

const InstrumentCatalogRootEntry *findRootByTableName(const QString &tableName)
{
    const QString normalizedTableName = normalizeTableToken(tableName);
    if (normalizedTableName.isEmpty()) {
        return nullptr;
    }

    for (const InstrumentCatalogRootEntry &entry : kCatalogRoots) {
        if (normalizeTableToken(entry.tableName) == normalizedTableName) {
            return &entry;
        }
    }
    return nullptr;
}

const CutterTypeRegistryEntry *findEntryByNodeId(const int nodeId)
{
    for (const CutterTypeRegistryEntry &entry : kEntries) {
        if (entry.nodeId == nodeId) {
            return &entry;
        }
    }
    return nullptr;
}

QString baseTableNameForNode(const int nodeId)
{
    if (const InstrumentCatalogRootEntry *root = findRootByNodeId(nodeId)) {
        return normalizeTableToken(root->tableName);
    }
    if (const CutterTypeRegistryEntry *entry = findEntryByNodeId(nodeId)) {
        return normalizeTableToken(entry->baseTableName);
    }
    return normalizeTableToken(legacyTableNameForNode(nodeId));
}

QString normalizeKnownTableName(const QString &tableName)
{
    const QString normalizedTableName = normalizeTableToken(tableName);
    if (normalizedTableName.isEmpty()) {
        return QString();
    }

    if (const InstrumentCatalogRootEntry *root = findRootByTableName(normalizedTableName)) {
        return normalizeTableToken(root->tableName);
    }

    for (const CutterTypeRegistryEntry &entry : kEntries) {
        if (normalizeTableToken(entry.tableName) == normalizedTableName
            || normalizeTableToken(entry.baseTableName) == normalizedTableName) {
            return normalizeTableToken(entry.baseTableName);
        }
    }

    return normalizedTableName;
}

QString resolveContextTableName(const int nodeId, const QString &tableName)
{
    const QString nodeTableName = baseTableNameForNode(nodeId);
    if (!nodeTableName.isEmpty()) {
        return nodeTableName;
    }
    return normalizeKnownTableName(tableName);
}

bool isTypeDiscriminatorField(const QString &fieldDbName)
{
    const QString normalizedField = normalizeChoiceField(fieldDbName);
    if (normalizedField.isEmpty()) {
        return false;
    }

    for (const InstrumentCatalogRootEntry &root : kCatalogRoots) {
        const QString normalizedTypeField = normalizeDbToken(root.typeFieldDbName);
        if (!normalizedTypeField.isEmpty() && normalizedTypeField == normalizedField) {
            return true;
        }
    }
    return false;
}

bool matchesChoiceOption(const ChoiceOptionEntry &option, const QString &value)
{
    const QString normalizedValue = normalizeChoiceToken(value);
    if (normalizedValue.isEmpty()) {
        return false;
    }

    if (normalizeChoiceToken(option.canonicalValue) == normalizedValue
        || normalizeChoiceToken(option.titleRu) == normalizedValue) {
        return true;
    }

    for (const QString &alias : option.aliases) {
        if (normalizeChoiceToken(alias) == normalizedValue) {
            return true;
        }
    }
    return false;
}

void appendUniqueChoiceOption(QVector<ChoiceOptionEntry> &out,
                              QSet<QString> &seenCanonicalValues,
                              const ChoiceOptionEntry &option)
{
    const QString normalizedCanonical = normalizeChoiceToken(option.canonicalValue);
    if (normalizedCanonical.isEmpty() || seenCanonicalValues.contains(normalizedCanonical)) {
        return;
    }

    out.push_back(option);
    seenCanonicalValues.insert(normalizedCanonical);
}

QVector<ChoiceOptionEntry> buildTypeChoiceOptionsForNode(const QString &fieldDbName, const int nodeId)
{
    const QString normalizedField = normalizeChoiceField(fieldDbName);
    if (!isTypeDiscriminatorField(normalizedField)) {
        return {};
    }

    QVector<ChoiceOptionEntry> result;
    result.reserve(kEntries.size());

    bool hasAnyForNode = false;
    QSet<QString> seenCanonicalValues;
    for (const CutterTypeRegistryEntry &entry : kEntries) {
        if (normalizeDbToken(entry.typeFieldDbName) != normalizedField) {
            continue;
        }

        bool shouldInclude = (nodeId == 0);
        if (nodeId != 0) {
            if (const InstrumentCatalogRootEntry *root = findRootByNodeId(nodeId)) {
                shouldInclude = (entry.parentNodeId == root->nodeId);
            } else {
                shouldInclude = (entry.nodeId == nodeId);
            }
        }
        if (!shouldInclude) {
            continue;
        }

        hasAnyForNode = true;
        ChoiceOptionEntry option;
        option.canonicalValue = entry.dbValue;
        option.titleRu = entry.titleRu;
        option.aliases = entry.aliases;
        option.showInSelector = true;
        appendUniqueChoiceOption(result, seenCanonicalValues, option);
    }

    if (!hasAnyForNode && nodeId != 0) {
        if (const InstrumentCatalogRootEntry *root = findRootByNodeId(nodeId)) {
            const QVector<ChoiceOptionEntry> scoped = findTableScopedChoiceOptions(normalizedField,
                                                                                   root->tableName);
            if (!scoped.isEmpty()) {
                return scoped;
            }
        }

        QVector<ChoiceOptionEntry> fallback = buildTypeChoiceOptionsForNode(normalizedField, 0);
        QSet<QString> fallbackSeenCanonicalValues;
        for (const ChoiceOptionEntry &option : fallback) {
            fallbackSeenCanonicalValues.insert(normalizeChoiceToken(option.canonicalValue));
        }
        const QVector<ChoiceOptionEntry> unionOptions = buildUnionChoiceOptionsForField(normalizedField);
        for (const ChoiceOptionEntry &option : unionOptions) {
            appendUniqueChoiceOption(fallback, fallbackSeenCanonicalValues, option);
        }
        return fallback;
    }

    return result;
}

QVector<ChoiceOptionEntry> buildTypeChoiceOptionsForTable(const QString &fieldDbName,
                                                          const QString &tableName)
{
    const QString normalizedField = normalizeChoiceField(fieldDbName);
    const QString normalizedTableName = normalizeKnownTableName(tableName);
    if (!isTypeDiscriminatorField(normalizedField) || normalizedTableName.isEmpty()) {
        return {};
    }

    if (const InstrumentCatalogRootEntry *root = findRootByTableName(normalizedTableName)) {
        if (normalizeDbToken(root->typeFieldDbName) == normalizedField) {
            const QVector<ChoiceOptionEntry> options = buildTypeChoiceOptionsForNode(normalizedField, root->nodeId);
            if (!options.isEmpty()) {
                return options;
            }
        }
    }

    QVector<ChoiceOptionEntry> result;
    QSet<QString> seenCanonicalValues;
    for (const CutterTypeRegistryEntry &entry : kEntries) {
        if (normalizeDbToken(entry.typeFieldDbName) != normalizedField) {
            continue;
        }
        if (normalizeTableToken(entry.baseTableName) != normalizedTableName) {
            continue;
        }

        ChoiceOptionEntry option;
        option.canonicalValue = entry.dbValue;
        option.titleRu = entry.titleRu;
        option.aliases = entry.aliases;
        option.showInSelector = true;
        appendUniqueChoiceOption(result, seenCanonicalValues, option);
    }
    return result;
}

const QHash<QString, QVector<ChoiceOptionEntry>> kChoiceOptionsByField = {
    { QStringLiteral("status"),
      {
          { QStringLiteral("черновик"), QStringLiteral("Черновик"), {}, true },
          { QStringLiteral("на согласовании"), QStringLiteral("На согласовании"), {}, true },
          { QStringLiteral("утвержден"), QStringLiteral("Утвержден"), {}, true },
          { QStringLiteral("архив"), QStringLiteral("Архив"), {}, true },
      } },
    { QStringLiteral("role"),
      {
          { QStringLiteral("in"), QStringLiteral("Вход"), { QStringLiteral("вход") }, true },
          { QStringLiteral("out"), QStringLiteral("Выход"), { QStringLiteral("выход") }, true },
      } },
    { QStringLiteral("owner_object_type"),
      {
          { QStringLiteral("milling_tool"), QStringLiteral("Фреза"), { QStringLiteral("фреза") }, true },
          { QStringLiteral("special_milling_tool"), QStringLiteral("Специальная фреза"), { QStringLiteral("специальная фреза") }, true },
          { QStringLiteral("drilling_tool"), QStringLiteral("Сверло"), { QStringLiteral("сверло") }, true },
          { QStringLiteral("thread_milling_tool"), QStringLiteral("Резьбофреза"), { QStringLiteral("резьбофреза") }, true },
          { QStringLiteral("reamer_tool"), QStringLiteral("Развертка"), { QStringLiteral("развертка") }, true },
          { QStringLiteral("countersink_tool"), QStringLiteral("Зенковка"), { QStringLiteral("зенковка") }, true },
          { QStringLiteral("counterbore_tool"), QStringLiteral("Зенкер"), { QStringLiteral("зенкер") }, true },
          { QStringLiteral("tap_tool"), QStringLiteral("Метчик"), { QStringLiteral("метчик") }, true },
          { QStringLiteral("spindle_tool_holder"),
            QStringLiteral("Инструментальная оснастка"),
            { QStringLiteral("шпиндельная оснастка"),
              QStringLiteral("инструментальная оснастка") },
            true },
          { QStringLiteral("spindle_collet"),
            QStringLiteral("Цанга"),
            { QStringLiteral("шпиндельная цанга"),
              QStringLiteral("шпиндельные цанги"),
              QStringLiteral("цанга"),
              QStringLiteral("цанги") },
            true },
          { QStringLiteral("spindle_arbor"),
            QStringLiteral("Оправка"),
            { QStringLiteral("шпиндельная оправка"),
              QStringLiteral("шпиндельные оправки"),
              QStringLiteral("оправка"),
              QStringLiteral("оправки") },
            true },
      } },
    { QStringLiteral("rotation_direction"),
      {
          { QStringLiteral("right"), QStringLiteral("Правое"), { QStringLiteral("правое"), QStringLiteral("право") }, true },
          { QStringLiteral("left"), QStringLiteral("Левое"), { QStringLiteral("левое"), QStringLiteral("лево") }, true },
          { QStringLiteral("neutral"), QStringLiteral("Нейтральное"), { QStringLiteral("нейтральное"), QStringLiteral("нейтрально") }, false },
      } },
    { QStringLiteral("tool_construction"),
      {
          { QStringLiteral("solid"), QStringLiteral("Монолит"), {}, true },
          { QStringLiteral("indexable"), QStringLiteral("Со сменными пластинами"), {}, true },
      } },
    { QStringLiteral("mounting_type"),
      {
          { QStringLiteral("shank"), QStringLiteral("Хвостовик"), {}, true },
          { QStringLiteral("arbor"), QStringLiteral("Оправка"), {}, true },
          { QStringLiteral("shell_mill_arbor"), QStringLiteral("Насадная оправка"), {}, true },
          { QStringLiteral("modular"), QStringLiteral("Модульная"), {}, true },
      } },
    { QStringLiteral("insert_role"),
      {
          { QStringLiteral("main"), QStringLiteral("Основная"), { QStringLiteral("основная") }, true },
          { QStringLiteral("wiper"), QStringLiteral("Вайпер"), { QStringLiteral("вайпер") }, true },
          { QStringLiteral("corner"), QStringLiteral("Угловая"), { QStringLiteral("угловая") }, true },
          { QStringLiteral("center"), QStringLiteral("Центральная"), { QStringLiteral("центральная") }, true },
          { QStringLiteral("other"), QStringLiteral("Другая"), { QStringLiteral("другая") }, true },
      } },
};

const QHash<QString, QVector<TableScopedChoiceOptions>> kChoiceOptionsByFieldAndTable = {
    { QStringLiteral("insert_type"),
      {
          {
              QStringLiteral("tool_insert_compatibility_catalog"),
              {
                  { QStringLiteral("turning_insert"),
                    QStringLiteral("Токарные пластины"),
                    { QStringLiteral("turning"),
                      QStringLiteral("Turning Inserts"),
                      QStringLiteral("turning inserts"),
                      QStringLiteral("Turning Insert"),
                      QStringLiteral("turning insert"),
                      QStringLiteral("Токарные"),
                      QStringLiteral("токарные"),
                      QStringLiteral("Токарная пластина"),
                      QStringLiteral("токарная пластина"),
                      QStringLiteral("Токарные пластины"),
                      QStringLiteral("токарные пластины") },
                    true },
                  { QStringLiteral("milling_insert"),
                    QStringLiteral("Фрезерные пластины"),
                    { QStringLiteral("milling"),
                      QStringLiteral("Milling Inserts"),
                      QStringLiteral("milling inserts"),
                      QStringLiteral("Milling Insert"),
                      QStringLiteral("milling insert"),
                      QStringLiteral("Фрезерные"),
                      QStringLiteral("фрезерные"),
                      QStringLiteral("Фрезерная пластина"),
                      QStringLiteral("фрезерная пластина"),
                      QStringLiteral("Фрезерные пластины"),
                      QStringLiteral("фрезерные пластины") },
                    true },
                  { QStringLiteral("special_insert"),
                    QStringLiteral("Специальные пластины"),
                    { QStringLiteral("special"),
                      QStringLiteral("Special Inserts"),
                      QStringLiteral("special inserts"),
                      QStringLiteral("Special Insert"),
                      QStringLiteral("special insert"),
                      QStringLiteral("Специальные"),
                      QStringLiteral("специальные"),
                      QStringLiteral("Специальная пластина"),
                      QStringLiteral("специальная пластина"),
                      QStringLiteral("Специальные пластины"),
                      QStringLiteral("специальные пластины") },
                    true },
                  { QStringLiteral("drilling_insert"),
                    QStringLiteral("Сверловые пластины"),
                    { QStringLiteral("drill_insert"),
                      QStringLiteral("indexable_drill_insert"),
                      QStringLiteral("indexable_drill"),
                      QStringLiteral("Drilling Inserts"),
                      QStringLiteral("drilling inserts"),
                      QStringLiteral("Drilling Insert"),
                      QStringLiteral("drilling insert"),
                      QStringLiteral("Пластины для свёрл"),
                      QStringLiteral("пластины для свёрл"),
                      QStringLiteral("Пластины для сверл"),
                      QStringLiteral("пластины для сверл"),
                      QStringLiteral("Пластина для сверла"),
                      QStringLiteral("пластина для сверла"),
                      QStringLiteral("Сверловая пластина"),
                      QStringLiteral("сверловая пластина"),
                      QStringLiteral("Сверловые пластины"),
                      QStringLiteral("сверловые пластины") },
                    true },
              },
          },
          {
              QStringLiteral("milling_insert_catalog"),
              {
                  { QStringLiteral("milling_insert"),
                    QStringLiteral("Фрезерные"),
                    { QStringLiteral("milling"),
                      QStringLiteral("Milling Inserts"),
                      QStringLiteral("milling inserts"),
                      QStringLiteral("Milling Insert"),
                      QStringLiteral("milling insert"),
                      QStringLiteral("Фрезерные пластины"),
                      QStringLiteral("фрезерные пластины"),
                      QStringLiteral("Фрезерная пластина"),
                      QStringLiteral("фрезерная пластина") },
                    true },
                  { QStringLiteral("face_milling_insert"),
                    QStringLiteral("Торцевые"),
                    { QStringLiteral("face_milling"),
                      QStringLiteral("face"),
                      QStringLiteral("Face Milling Inserts"),
                      QStringLiteral("face milling inserts"),
                      QStringLiteral("Face Milling Insert"),
                      QStringLiteral("face milling insert"),
                      QStringLiteral("Торцевые"),
                      QStringLiteral("торцевые"),
                      QStringLiteral("Торцевая"),
                      QStringLiteral("торцевая") },
                    true },
                  { QStringLiteral("shoulder_milling_insert"),
                    QStringLiteral("Контурные"),
                    { QStringLiteral("shoulder_milling"),
                      QStringLiteral("shoulder"),
                      QStringLiteral("contour"),
                      QStringLiteral("Shoulder Milling Inserts"),
                      QStringLiteral("shoulder milling inserts"),
                      QStringLiteral("Shoulder Milling Insert"),
                      QStringLiteral("shoulder milling insert"),
                      QStringLiteral("Контурные"),
                      QStringLiteral("контурные"),
                      QStringLiteral("Контурная"),
                      QStringLiteral("контурная") },
                    true },
                  { QStringLiteral("high_feed_insert"),
                    QStringLiteral("Высокоподача"),
                    { QStringLiteral("high_feed"),
                      QStringLiteral("highfeed"),
                      QStringLiteral("High Feed Inserts"),
                      QStringLiteral("high feed inserts"),
                      QStringLiteral("High Feed Insert"),
                      QStringLiteral("high feed insert"),
                      QStringLiteral("Высокоподача"),
                      QStringLiteral("высокоподача") },
                    true },
                  { QStringLiteral("chamfer_milling_insert"),
                    QStringLiteral("Фасочные"),
                    { QStringLiteral("chamfer_milling"),
                      QStringLiteral("chamfer"),
                      QStringLiteral("Chamfer Milling Inserts"),
                      QStringLiteral("chamfer milling inserts"),
                      QStringLiteral("Chamfer Milling Insert"),
                      QStringLiteral("chamfer milling insert"),
                      QStringLiteral("Фасочные"),
                      QStringLiteral("фасочные"),
                      QStringLiteral("Фасочная"),
                      QStringLiteral("фасочная") },
                    true },
              },
          },
          {
              QStringLiteral("thread_mill_insert_catalog"),
              {
                  { QStringLiteral("thread_mill_insert"),
                    QStringLiteral("Пластины резьбофрез"),
                    { QStringLiteral("thread_mill"),
                      QStringLiteral("thread_insert_mill"),
                      QStringLiteral("Thread Mill Inserts"),
                      QStringLiteral("thread mill inserts"),
                      QStringLiteral("Thread Mill Insert"),
                      QStringLiteral("thread mill insert"),
                      QStringLiteral("Пластины резьбофрез"),
                      QStringLiteral("пластины резьбофрез"),
                      QStringLiteral("Пластина резьбофрезы"),
                      QStringLiteral("пластина резьбофрезы") },
                    true },
                  { QStringLiteral("internal_thread_mill_insert"),
                    QStringLiteral("Внутренняя резьба"),
                    { QStringLiteral("internal_thread_mill"),
                      QStringLiteral("Internal Thread Mill Inserts"),
                      QStringLiteral("internal thread mill inserts"),
                      QStringLiteral("Internal Thread Mill Insert"),
                      QStringLiteral("internal thread mill insert"),
                      QStringLiteral("Внутренняя резьба"),
                      QStringLiteral("внутренняя резьба"),
                      QStringLiteral("Для внутренней резьбы"),
                      QStringLiteral("для внутренней резьбы") },
                    true },
                  { QStringLiteral("external_thread_mill_insert"),
                    QStringLiteral("Наружная резьба"),
                    { QStringLiteral("external_thread_mill"),
                      QStringLiteral("External Thread Mill Inserts"),
                      QStringLiteral("external thread mill inserts"),
                      QStringLiteral("External Thread Mill Insert"),
                      QStringLiteral("external thread mill insert"),
                      QStringLiteral("Наружная резьба"),
                      QStringLiteral("наружная резьба"),
                      QStringLiteral("Для наружной резьбы"),
                      QStringLiteral("для наружной резьбы") },
                    true },
                  { QStringLiteral("universal_thread_mill_insert"),
                    QStringLiteral("Универсальные"),
                    { QStringLiteral("universal_thread_mill"),
                      QStringLiteral("Universal Thread Mill Inserts"),
                      QStringLiteral("universal thread mill inserts"),
                      QStringLiteral("Universal Thread Mill Insert"),
                      QStringLiteral("universal thread mill insert"),
                      QStringLiteral("Универсальные"),
                      QStringLiteral("универсальные"),
                      QStringLiteral("Универсальная"),
                      QStringLiteral("универсальная") },
                    true },
                  { QStringLiteral("taper_thread_mill_insert"),
                    QStringLiteral("Коническая резьба"),
                    { QStringLiteral("taper_thread_mill"),
                      QStringLiteral("taper_thread"),
                      QStringLiteral("Taper Thread Mill Inserts"),
                      QStringLiteral("taper thread mill inserts"),
                      QStringLiteral("Taper Thread Mill Insert"),
                      QStringLiteral("taper thread mill insert"),
                      QStringLiteral("Коническая резьба"),
                      QStringLiteral("коническая резьба"),
                      QStringLiteral("Конические"),
                      QStringLiteral("конические"),
                      QStringLiteral("Коническая"),
                      QStringLiteral("коническая") },
                    true },
              },
          },
          {
              QStringLiteral("drilling_insert_catalog"),
              {
                  { QStringLiteral("drilling_insert"),
                    QStringLiteral("Сверловая пластина"),
                    { QStringLiteral("drill_insert"),
                      QStringLiteral("indexable_drill_insert"),
                      QStringLiteral("indexable_drill"),
                      QStringLiteral("Drilling Inserts"),
                      QStringLiteral("drilling inserts"),
                      QStringLiteral("Drilling Insert"),
                      QStringLiteral("drilling insert"),
                      QStringLiteral("Пластины для свёрл"),
                      QStringLiteral("пластины для свёрл"),
                      QStringLiteral("Пластины для сверл"),
                      QStringLiteral("пластины для сверл"),
                      QStringLiteral("Пластина для сверла"),
                      QStringLiteral("пластина для сверла"),
                      QStringLiteral("Сверловые пластины"),
                      QStringLiteral("сверловые пластины"),
                      QStringLiteral("Сверловая пластина"),
                      QStringLiteral("сверловая пластина") },
                    true },
              },
          },
      } },
    { QStringLiteral("reamer_profile"),
      {
          {
              QStringLiteral("reamer_tool_catalog"),
              {
                  { QStringLiteral("straight"), QStringLiteral("Цилиндрическая"), {}, true },
                  { QStringLiteral("taper"), QStringLiteral("Коническая"), {}, true },
              },
          },
      } },
    { QStringLiteral("flute_type"),
      {
          {
              QStringLiteral("reamer_tool_catalog"),
              {
                  { QStringLiteral("straight"), QStringLiteral("Прямые канавки"), {}, true },
                  { QStringLiteral("spiral"), QStringLiteral("Спиральные канавки"), {}, true },
              },
          },
          {
              QStringLiteral("tap_tool_catalog"),
              {
                  { QStringLiteral("straight"), QStringLiteral("Прямые канавки"), {}, true },
                  { QStringLiteral("spiral"), QStringLiteral("Спиральные канавки"), {}, true },
                  { QStringLiteral("spiral_point"), QStringLiteral("С выводом стружки вперед"), {}, true },
                  { QStringLiteral("none"), QStringLiteral("Без канавок"), {}, true },
              },
          },
      } },
    { QStringLiteral("counterbore_type"),
      {
          {
              QStringLiteral("counterbore_tool_catalog"),
              {
                  { QStringLiteral("counterbore"),
                    QStringLiteral("Обычный"),
                    { QStringLiteral("Без направляющей") },
                    true },
                  { QStringLiteral("piloted_counterbore"),
                    QStringLiteral("С направляющей"),
                    { QStringLiteral("Сменная направляющая") },
                    true },
              },
          },
      } },
    { QStringLiteral("thread_mill_type"),
      {
          {
              QStringLiteral("thread_milling_tool_catalog"),
              {
                  { QStringLiteral("thread_mill"),
                    QStringLiteral("Резьбофреза"),
                    { QStringLiteral("Thread Mills"),
                      QStringLiteral("thread mills"),
                      QStringLiteral("Thread Mill"),
                      QStringLiteral("thread mill"),
                      QStringLiteral("Резьбофрезы"),
                      QStringLiteral("резьбофрезы"),
                      QStringLiteral("Резьбофреза"),
                      QStringLiteral("резьбофреза") },
                    true },
              },
          },
      } },
    { QStringLiteral("tap_type"),
      {
          {
              QStringLiteral("tap_tool_catalog"),
              {
                  { QStringLiteral("cutting_tap"), QStringLiteral("Режущий"), {}, true },
                  { QStringLiteral("forming_tap"), QStringLiteral("Формовочный"), {}, true },
              },
          },
      } },
    { QStringLiteral("thread_standard_family"),
      {
          {
              QStringLiteral("tap_tool_catalog"),
              {
                  { QStringLiteral("metric"), QStringLiteral("Метрическая"), {}, true },
                  { QStringLiteral("inch_un"), QStringLiteral("Дюймовая UN"), {}, true },
                  { QStringLiteral("pipe_g"), QStringLiteral("Трубная G"), {}, true },
                  { QStringLiteral("pipe_rc"), QStringLiteral("Трубная Rc"), {}, true },
                  { QStringLiteral("npt"), QStringLiteral("NPT"), {}, true },
              },
          },
          {
              QStringLiteral("thread_milling_tool_catalog"),
              {
                  { QStringLiteral("metric"), QStringLiteral("Метрическая"), {}, true },
                  { QStringLiteral("inch_un"), QStringLiteral("Дюймовая UN"), {}, true },
                  { QStringLiteral("pipe_g"), QStringLiteral("Трубная G"), {}, true },
                  { QStringLiteral("pipe_rc"), QStringLiteral("Трубная Rc"), {}, true },
                  { QStringLiteral("npt"), QStringLiteral("NPT"), {}, true },
              },
          },
          {
              QStringLiteral("thread_mill_insert_catalog"),
              {
                  { QStringLiteral("metric"), QStringLiteral("Метрическая"), {}, true },
                  { QStringLiteral("inch_un"), QStringLiteral("Дюймовая UN"), {}, true },
                  { QStringLiteral("pipe_g"), QStringLiteral("Трубная G"), {}, true },
                  { QStringLiteral("pipe_rc"), QStringLiteral("Трубная Rc"), {}, true },
                  { QStringLiteral("npt"), QStringLiteral("NPT"), {}, true },
              },
          },
      } },
    { QStringLiteral("thread_form"),
      {
          {
              QStringLiteral("tap_tool_catalog"),
              {
                  { QStringLiteral("straight"), QStringLiteral("Цилиндрическая"), {}, true },
                  { QStringLiteral("taper"), QStringLiteral("Коническая"), {}, true },
              },
          },
          {
              QStringLiteral("thread_milling_tool_catalog"),
              {
                  { QStringLiteral("straight"), QStringLiteral("Цилиндрическая"), {}, true },
                  { QStringLiteral("taper"), QStringLiteral("Коническая"), {}, true },
              },
          },
          {
              QStringLiteral("thread_mill_insert_catalog"),
              {
                  { QStringLiteral("straight"), QStringLiteral("Цилиндрическая"), {}, true },
                  { QStringLiteral("taper"), QStringLiteral("Коническая"), {}, true },
              },
          },
      } },
    { QStringLiteral("thread_direction"),
      {
          {
              QStringLiteral("tap_tool_catalog"),
              {
                  { QStringLiteral("right"), QStringLiteral("Правая"), {}, true },
                  { QStringLiteral("left"), QStringLiteral("Левая"), {}, true },
              },
          },
          {
              QStringLiteral("thread_milling_tool_catalog"),
              {
                  { QStringLiteral("right"), QStringLiteral("Правая"), {}, true },
                  { QStringLiteral("left"), QStringLiteral("Левая"), {}, true },
              },
          },
          {
              QStringLiteral("thread_mill_insert_catalog"),
              {
                  { QStringLiteral("right"), QStringLiteral("Правая"), {}, true },
                  { QStringLiteral("left"), QStringLiteral("Левая"), {}, true },
              },
          },
      } },
    { QStringLiteral("rotation_direction"),
      {
          {
              QStringLiteral("thread_milling_tool_catalog"),
              {
                  { QStringLiteral("right"),
                    QStringLiteral("Правое"),
                    { QStringLiteral("правое"), QStringLiteral("право") },
                    true },
                  { QStringLiteral("left"),
                    QStringLiteral("Левое"),
                    { QStringLiteral("левое"), QStringLiteral("лево") },
                    true },
                  { QStringLiteral("neutral"),
                    QStringLiteral("Нейтральное"),
                    { QStringLiteral("нейтральное"), QStringLiteral("нейтрально") },
                    true },
              },
          },
      } },
    { QStringLiteral("application_group"),
      {
          {
              QStringLiteral("turning_insert_catalog"),
              {
                  { QStringLiteral("P"),
                    QStringLiteral("P (Сталь)"),
                    { QStringLiteral("Сталь"), QStringLiteral("Steel") },
                    true },
                  { QStringLiteral("M"),
                    QStringLiteral("M (Нержавеющая сталь)"),
                    { QStringLiteral("Нержавеющая сталь"),
                      QStringLiteral("Stainless steel"),
                      QStringLiteral("Stainless") },
                    true },
                  { QStringLiteral("K"),
                    QStringLiteral("K (Чугун)"),
                    { QStringLiteral("Чугун"), QStringLiteral("Cast iron") },
                    true },
                  { QStringLiteral("N"),
                    QStringLiteral("N (Цветные металлы)"),
                    { QStringLiteral("Цветные металлы"),
                      QStringLiteral("Non-ferrous metals"),
                      QStringLiteral("Non-ferrous") },
                    true },
                  { QStringLiteral("S"),
                    QStringLiteral("S (Жаропрочные сплавы)"),
                    { QStringLiteral("Жаропрочные сплавы"),
                      QStringLiteral("Heat-resistant alloys"),
                      QStringLiteral("Superalloys") },
                    true },
                  { QStringLiteral("H"),
                    QStringLiteral("H (Закаленные материалы)"),
                    { QStringLiteral("Закаленные материалы"),
                      QStringLiteral("Hardened materials"),
                      QStringLiteral("Hardened") },
                    true },
              },
          },
          {
              QStringLiteral("milling_insert_catalog"),
              {
                  { QStringLiteral("P"),
                    QStringLiteral("P (Сталь)"),
                    { QStringLiteral("p"),
                      QStringLiteral("Сталь"),
                      QStringLiteral("Steel") },
                    true },
                  { QStringLiteral("M"),
                    QStringLiteral("M (Нержавеющая сталь)"),
                    { QStringLiteral("m"),
                      QStringLiteral("Нержавеющая сталь"),
                      QStringLiteral("Stainless steel"),
                      QStringLiteral("Stainless") },
                    true },
                  { QStringLiteral("K"),
                    QStringLiteral("K (Чугун)"),
                    { QStringLiteral("k"),
                      QStringLiteral("Чугун"),
                      QStringLiteral("Cast iron") },
                    true },
                  { QStringLiteral("N"),
                    QStringLiteral("N (Цветные металлы)"),
                    { QStringLiteral("n"),
                      QStringLiteral("Цветные металлы"),
                      QStringLiteral("Non-ferrous metals"),
                      QStringLiteral("Non-ferrous") },
                    true },
                  { QStringLiteral("S"),
                    QStringLiteral("S (Жаропрочные сплавы)"),
                    { QStringLiteral("s"),
                      QStringLiteral("Жаропрочные сплавы"),
                      QStringLiteral("Heat-resistant alloys"),
                      QStringLiteral("Superalloys") },
                    true },
                  { QStringLiteral("H"),
                    QStringLiteral("H (Закаленные материалы)"),
                    { QStringLiteral("h"),
                      QStringLiteral("Закаленные материалы"),
                      QStringLiteral("Hardened materials"),
                      QStringLiteral("Hardened") },
                    true },
              },
          },
          {
              QStringLiteral("thread_mill_insert_catalog"),
              {
                  { QStringLiteral("P"),
                    QStringLiteral("P (Сталь)"),
                    { QStringLiteral("p"),
                      QStringLiteral("Сталь"),
                      QStringLiteral("Steel") },
                    true },
                  { QStringLiteral("M"),
                    QStringLiteral("M (Нержавеющая сталь)"),
                    { QStringLiteral("m"),
                      QStringLiteral("Нержавеющая сталь"),
                      QStringLiteral("Stainless steel"),
                      QStringLiteral("Stainless") },
                    true },
                  { QStringLiteral("K"),
                    QStringLiteral("K (Чугун)"),
                    { QStringLiteral("k"),
                      QStringLiteral("Чугун"),
                      QStringLiteral("Cast iron") },
                    true },
                  { QStringLiteral("N"),
                    QStringLiteral("N (Цветные металлы)"),
                    { QStringLiteral("n"),
                      QStringLiteral("Цветные металлы"),
                      QStringLiteral("Non-ferrous metals"),
                      QStringLiteral("Non-ferrous") },
                    true },
                  { QStringLiteral("S"),
                    QStringLiteral("S (Жаропрочные сплавы)"),
                    { QStringLiteral("s"),
                      QStringLiteral("Жаропрочные сплавы"),
                      QStringLiteral("Heat-resistant alloys"),
                      QStringLiteral("Superalloys") },
                    true },
                  { QStringLiteral("H"),
                    QStringLiteral("H (Закаленные материалы)"),
                    { QStringLiteral("h"),
                      QStringLiteral("Закаленные материалы"),
                      QStringLiteral("Hardened materials"),
                      QStringLiteral("Hardened") },
                    true },
              },
          },
          {
              QStringLiteral("drilling_insert_catalog"),
              {
                  { QStringLiteral("P"),
                    QStringLiteral("P (Сталь)"),
                    { QStringLiteral("p"),
                      QStringLiteral("Сталь"),
                      QStringLiteral("Steel") },
                    true },
                  { QStringLiteral("M"),
                    QStringLiteral("M (Нержавеющая сталь)"),
                    { QStringLiteral("m"),
                      QStringLiteral("Нержавеющая сталь"),
                      QStringLiteral("Stainless steel"),
                      QStringLiteral("Stainless") },
                    true },
                  { QStringLiteral("K"),
                    QStringLiteral("K (Чугун)"),
                    { QStringLiteral("k"),
                      QStringLiteral("Чугун"),
                      QStringLiteral("Cast iron") },
                    true },
                  { QStringLiteral("N"),
                    QStringLiteral("N (Цветные металлы)"),
                    { QStringLiteral("n"),
                      QStringLiteral("Цветные металлы"),
                      QStringLiteral("Non-ferrous metals"),
                      QStringLiteral("Non-ferrous") },
                    true },
                  { QStringLiteral("S"),
                    QStringLiteral("S (Жаропрочные сплавы)"),
                    { QStringLiteral("s"),
                      QStringLiteral("Жаропрочные сплавы"),
                      QStringLiteral("Heat-resistant alloys"),
                      QStringLiteral("Superalloys") },
                    true },
                  { QStringLiteral("H"),
                    QStringLiteral("H (Закаленные материалы)"),
                    { QStringLiteral("h"),
                      QStringLiteral("Закаленные материалы"),
                      QStringLiteral("Hardened materials"),
                      QStringLiteral("Hardened") },
                    true },
              },
          },
      } },
    { QStringLiteral("mounting_type"),
      {
          {
              QStringLiteral("turning_holder_catalog"),
              {
                  { QStringLiteral("square_shank"), QStringLiteral("Квадратный хвостовик"), {}, true },
                  { QStringLiteral("cylindrical_shank"), QStringLiteral("Цилиндрический хвостовик"), {}, true },
                  { QStringLiteral("capto"), QStringLiteral("Capto"), {}, true },
                  { QStringLiteral("vdi"), QStringLiteral("VDI"), {}, true },
                  { QStringLiteral("hsk_t"), QStringLiteral("HSK-T"), {}, true },
                  { QStringLiteral("modular"),
                    QStringLiteral("Модульная система"),
                    { QStringLiteral("Модульная") },
                    true },
              },
          },
      } },
    { QStringLiteral("clamping_system"),
      {
          {
              QStringLiteral("turning_holder_catalog"),
              {
                  { QStringLiteral("top_clamp"), QStringLiteral("Верхний прижим"), {}, true },
                  { QStringLiteral("lever_lock"), QStringLiteral("Рычажный зажим"), {}, true },
                  { QStringLiteral("screw_clamp"), QStringLiteral("Винтовой зажим"), {}, true },
                  { QStringLiteral("pin_lock"), QStringLiteral("Штифтовой зажим"), {}, true },
                  { QStringLiteral("wedge_clamp"), QStringLiteral("Клиновой зажим"), {}, true },
                  { QStringLiteral("cartridge"),
                    QStringLiteral("Картриджная система"),
                    { QStringLiteral("Картридж") },
                    true },
              },
          },
      } },
    { QStringLiteral("hand"),
      {
          {
              QStringLiteral("turning_holder_catalog"),
              {
                  { QStringLiteral("right"),
                    QStringLiteral("Правый"),
                    { QStringLiteral("Правая"), QStringLiteral("Правое") },
                    true },
                  { QStringLiteral("left"),
                    QStringLiteral("Левый"),
                    { QStringLiteral("Левая"), QStringLiteral("Левое") },
                    true },
                  { QStringLiteral("neutral"),
                    QStringLiteral("Нейтральный"),
                    { QStringLiteral("Нейтральная"), QStringLiteral("Нейтральное") },
                    true },
              },
          },
      } },
    { QStringLiteral("internal_external"),
      {
          {
              QStringLiteral("turning_holder_catalog"),
              {
                  { QStringLiteral("external"),
                    QStringLiteral("Для наружной обработки"),
                    { QStringLiteral("Наружная"),
                      QStringLiteral("Наружный"),
                      QStringLiteral("Для наружной") },
                    true },
                  { QStringLiteral("internal"),
                    QStringLiteral("Для внутренней обработки"),
                    { QStringLiteral("Внутренняя"),
                      QStringLiteral("Внутренний"),
                      QStringLiteral("Для внутренней") },
                    true },
              },
          },
          {
              QStringLiteral("turning_insert_catalog"),
              {
                  { QStringLiteral("external"),
                    QStringLiteral("Для наружной обработки"),
                    { QStringLiteral("Наружная"),
                      QStringLiteral("Наружный"),
                      QStringLiteral("Для наружной") },
                    true },
                  { QStringLiteral("internal"),
                    QStringLiteral("Для внутренней обработки"),
                    { QStringLiteral("Внутренняя"),
                      QStringLiteral("Внутренний"),
                      QStringLiteral("Для внутренней") },
                    true },
              },
          },
          {
              QStringLiteral("thread_milling_tool_catalog"),
              {
                  { QStringLiteral("external"),
                    QStringLiteral("Наружная резьба"),
                    { QStringLiteral("Наружная"),
                      QStringLiteral("Наружный"),
                      QStringLiteral("Для наружной") },
                    true },
                  { QStringLiteral("internal"),
                    QStringLiteral("Внутренняя резьба"),
                    { QStringLiteral("Внутренняя"),
                      QStringLiteral("Внутренний"),
                      QStringLiteral("Для внутренней") },
                    true },
                  { QStringLiteral("universal"),
                    QStringLiteral("Универсальная"),
                    { QStringLiteral("Универсальный"),
                      QStringLiteral("Для внутренней и наружной") },
                    true },
              },
          },
          {
              QStringLiteral("thread_mill_insert_catalog"),
              {
                  { QStringLiteral("external"),
                    QStringLiteral("Наружная резьба"),
                    { QStringLiteral("Наружная"),
                      QStringLiteral("Наружный"),
                      QStringLiteral("Для наружной") },
                    true },
                  { QStringLiteral("internal"),
                    QStringLiteral("Внутренняя резьба"),
                    { QStringLiteral("Внутренняя"),
                      QStringLiteral("Внутренний"),
                      QStringLiteral("Для внутренней") },
                    true },
                  { QStringLiteral("universal"),
                    QStringLiteral("Универсальная"),
                    { QStringLiteral("Универсальный"),
                      QStringLiteral("Для внутренней и наружной") },
                    true },
              },
          },
      } },
    { QStringLiteral("thread_profile"),
      {
          {
              QStringLiteral("turning_insert_catalog"),
              {
                  { QStringLiteral("metric_60"),
                    QStringLiteral("Метрическая 60°"),
                    { QStringLiteral("metric"), QStringLiteral("Метрическая") },
                    true },
                  { QStringLiteral("unified_60"),
                    QStringLiteral("Унифицированная дюймовая 60° (UN)"),
                    { QStringLiteral("unified"),
                      QStringLiteral("UN"),
                      QStringLiteral("Unified") },
                    true },
                  { QStringLiteral("whitworth_55"),
                    QStringLiteral("Уитворта 55°"),
                    { QStringLiteral("Whitworth"), QStringLiteral("Витворта") },
                    true },
                  { QStringLiteral("trapezoidal"),
                    QStringLiteral("Трапецеидальная (Tr)"),
                    { QStringLiteral("Tr"), QStringLiteral("Trapezoidal") },
                    true },
                  { QStringLiteral("acme"),
                    QStringLiteral("Трапецеидальная Acme"),
                    { QStringLiteral("Acme") },
                    true },
              },
          },
          {
              QStringLiteral("thread_milling_tool_catalog"),
              {
                  { QStringLiteral("metric_60"),
                    QStringLiteral("Метрическая 60°"),
                    { QStringLiteral("metric"), QStringLiteral("Метрическая") },
                    true },
                  { QStringLiteral("unified_60"),
                    QStringLiteral("Унифицированная дюймовая 60° (UN)"),
                    { QStringLiteral("unified"),
                      QStringLiteral("UN"),
                      QStringLiteral("Unified") },
                    true },
                  { QStringLiteral("whitworth_55"),
                    QStringLiteral("Уитворта 55°"),
                    { QStringLiteral("Whitworth"), QStringLiteral("Витворта") },
                    true },
                  { QStringLiteral("trapezoidal"),
                    QStringLiteral("Трапецеидальная (Tr)"),
                    { QStringLiteral("Tr"), QStringLiteral("Trapezoidal") },
                    true },
                  { QStringLiteral("acme"),
                    QStringLiteral("Трапецеидальная Acme"),
                    { QStringLiteral("Acme") },
                    true },
              },
          },
          {
              QStringLiteral("thread_mill_insert_catalog"),
              {
                  { QStringLiteral("metric_60"),
                    QStringLiteral("Метрическая 60°"),
                    { QStringLiteral("metric"), QStringLiteral("Метрическая") },
                    true },
                  { QStringLiteral("unified_60"),
                    QStringLiteral("Унифицированная дюймовая 60° (UN)"),
                    { QStringLiteral("unified"),
                      QStringLiteral("UN"),
                      QStringLiteral("Unified") },
                    true },
                  { QStringLiteral("whitworth_55"),
                    QStringLiteral("Уитворта 55°"),
                    { QStringLiteral("Whitworth"), QStringLiteral("Витворта") },
                    true },
                  { QStringLiteral("trapezoidal"),
                    QStringLiteral("Трапецеидальная (Tr)"),
                    { QStringLiteral("Tr"), QStringLiteral("Trapezoidal") },
                    true },
                  { QStringLiteral("acme"),
                    QStringLiteral("Трапецеидальная Acme"),
                    { QStringLiteral("Acme") },
                    true },
              },
          },
      } },
};

QVector<ChoiceOptionEntry> findTableScopedChoiceOptions(const QString &fieldDbName,
                                                        const QString &tableName)
{
    const QString normalizedField = normalizeChoiceField(fieldDbName);
    const QString normalizedTableName = normalizeKnownTableName(tableName);
    if (normalizedField.isEmpty() || normalizedTableName.isEmpty()) {
        return {};
    }

    const auto fieldIt = kChoiceOptionsByFieldAndTable.constFind(normalizedField);
    if (fieldIt == kChoiceOptionsByFieldAndTable.cend()) {
        return {};
    }

    for (const TableScopedChoiceOptions &entry : fieldIt.value()) {
        if (normalizeTableToken(entry.tableName) == normalizedTableName) {
            return entry.options;
        }
    }
    return {};
}

QVector<ChoiceOptionEntry> buildUnionChoiceOptionsForField(const QString &fieldDbName)
{
    const QString normalizedField = normalizeChoiceField(fieldDbName);
    QVector<ChoiceOptionEntry> result;
    QSet<QString> seenCanonicalValues;

    const auto fieldIt = kChoiceOptionsByFieldAndTable.constFind(normalizedField);
    if (fieldIt == kChoiceOptionsByFieldAndTable.cend()) {
        return result;
    }

    for (const TableScopedChoiceOptions &entry : fieldIt.value()) {
        for (const ChoiceOptionEntry &option : entry.options) {
            appendUniqueChoiceOption(result, seenCanonicalValues, option);
        }
    }
    return result;
}

QVector<ChoiceOptionEntry> resolveChoiceOptions(const QString &fieldDbName,
                                                const int nodeId,
                                                const QString &tableName)
{
    const QString normalizedField = normalizeChoiceField(fieldDbName);
    if (normalizedField.isEmpty()) {
        return {};
    }

    const QString resolvedTableName = resolveContextTableName(nodeId, tableName);
    if (isTypeDiscriminatorField(normalizedField)) {
        if (nodeId > 0) {
            const QVector<ChoiceOptionEntry> nodeOptions = buildTypeChoiceOptionsForNode(normalizedField, nodeId);
            if (!nodeOptions.isEmpty()) {
                return nodeOptions;
            }
        }
        if (!resolvedTableName.isEmpty()) {
            const QVector<ChoiceOptionEntry> tableOptions = buildTypeChoiceOptionsForTable(normalizedField, resolvedTableName);
            if (!tableOptions.isEmpty()) {
                return tableOptions;
            }
        }
        return buildTypeChoiceOptionsForNode(normalizedField, 0);
    }

    if (!resolvedTableName.isEmpty()) {
        const QVector<ChoiceOptionEntry> tableOptions = findTableScopedChoiceOptions(normalizedField, resolvedTableName);
        if (!tableOptions.isEmpty()) {
            return tableOptions;
        }
    }

    const QVector<ChoiceOptionEntry> globalOptions = kChoiceOptionsByField.value(normalizedField);
    if (!globalOptions.isEmpty()) {
        return globalOptions;
    }

    return buildUnionChoiceOptionsForField(normalizedField);
}

} // namespace

int millingCatalogNodeId()
{
    return kMillingCatalogNodeId;
}

int specialMillingCatalogNodeId()
{
    return kSpecialMillingCatalogNodeId;
}

int drillingCatalogNodeId()
{
    return kDrillingCatalogNodeId;
}

int millsRootNodeId()
{
    return kMillsRootNodeId;
}

const QVector<InstrumentCatalogRootEntry> &instrumentCatalogRootEntries()
{
    return kCatalogRoots;
}

const QVector<CutterTypeRegistryEntry> &cutterTypeRegistryEntries()
{
    return kEntries;
}

QString expectedTableNameForNode(const int nodeId)
{
    if (const InstrumentCatalogRootEntry *root = findRootByNodeId(nodeId)) {
        return root->tableName;
    }
    if (const CutterTypeRegistryEntry *entry = findEntryByNodeId(nodeId)) {
        return entry->baseTableName;
    }
    return legacyTableNameForNode(nodeId);
}

bool doesNodeAcceptTableName(const int nodeId, const QString &tableName)
{
    const QString normalized = tableName.trimmed().toLower();
    if (normalized.isEmpty()) {
        return false;
    }

    if (const InstrumentCatalogRootEntry *root = findRootByNodeId(nodeId)) {
        return root->tableName == normalized;
    }

    if (const CutterTypeRegistryEntry *entry = findEntryByNodeId(nodeId)) {
        return entry->baseTableName == normalized || entry->tableName == normalized;
    }

    return legacyTableNameForNode(nodeId) == normalized;
}

QStringList allCutterTypeTitles()
{
    return allTypeTitlesForField(QStringLiteral("cutter_type"));
}

QStringList allTypeTitlesForField(const QString &fieldDbName,
                                  const int nodeId,
                                  const QString &tableName)
{
    QStringList out;
    const QVector<ChoiceOptionEntry> options = singleChoiceOptionsForField(fieldDbName, nodeId, tableName);
    out.reserve(options.size());
    for (const ChoiceOptionEntry &option : options) {
        out.push_back(option.titleRu);
    }
    return out;
}

bool isMillsRootNode(const int nodeId)
{
    return nodeId == kMillsRootNodeId;
}

bool isConcreteInstrumentNode(const int nodeId)
{
    return findEntryByNodeId(nodeId) != nullptr;
}

QString activeTypeFieldForNode(const int nodeId)
{
    if (const CutterTypeRegistryEntry *entry = findEntryByNodeId(nodeId)) {
        return entry->typeFieldDbName;
    }
    if (const InstrumentCatalogRootEntry *root = findRootByNodeId(nodeId)) {
        return root->typeFieldDbName;
    }
    return QString();
}

QString canonicalTypeValueForNode(const int nodeId)
{
    if (const CutterTypeRegistryEntry *entry = findEntryByNodeId(nodeId)) {
        return entry->dbValue;
    }
    return QString();
}

bool shouldHideTypeFieldForNode(const int nodeId, const QString &fieldDbName)
{
    if (!isConcreteInstrumentNode(nodeId)) {
        return false;
    }
    return normalizeDbToken(activeTypeFieldForNode(nodeId)) == normalizeDbToken(fieldDbName);
}

QString autoTypeFieldValueForNode(const int nodeId, const QString &fieldDbName)
{
    if (!shouldHideTypeFieldForNode(nodeId, fieldDbName)) {
        return QString();
    }
    return canonicalTypeValueForNode(nodeId);
}

bool isConcreteCutterNode(const int nodeId)
{
    const CutterTypeRegistryEntry *entry = findEntryByNodeId(nodeId);
    return entry != nullptr && normalizeDbToken(entry->typeFieldDbName) == QStringLiteral("cutter_type");
}

QString cutterTypeForNode(const int nodeId)
{
    return autoTypeFieldValueForNode(nodeId, QStringLiteral("cutter_type"));
}

QString cutterTreeTitleForNode(const int nodeId)
{
    if (const CutterTypeRegistryEntry *entry = findEntryByNodeId(nodeId)) {
        return entry->treeTitleRu;
    }
    return QString();
}

bool shouldHideCutterTypeForNode(const int nodeId)
{
    return shouldHideTypeFieldForNode(nodeId, QStringLiteral("cutter_type"));
}

bool isKnownInstrumentTableName(const QString &tableName)
{
    const QString normalized = tableName.trimmed().toLower();
    if (normalized.isEmpty()) {
        return false;
    }

    for (const InstrumentCatalogRootEntry &root : kCatalogRoots) {
        if (root.tableName == normalized) {
            return true;
        }
    }

    for (const CutterTypeRegistryEntry &entry : kEntries) {
        if (entry.tableName == normalized || entry.baseTableName == normalized) {
            return true;
        }
    }

    return false;
}

bool isKnownMillingTableName(const QString &tableName)
{
    return isKnownInstrumentTableName(tableName);
}

QVector<ChoiceOptionEntry> singleChoiceOptionsForField(const QString &fieldDbName,
                                                       const int nodeId,
                                                       const QString &tableName)
{
    return resolveChoiceOptions(fieldDbName, nodeId, tableName);
}

bool hasSingleChoiceOptionsForField(const QString &fieldDbName,
                                    const int nodeId,
                                    const QString &tableName)
{
    return !singleChoiceOptionsForField(fieldDbName, nodeId, tableName).isEmpty();
}

QString canonicalChoiceValueForField(const QString &fieldDbName,
                                     const QString &value,
                                     const int nodeId,
                                     const QString &tableName)
{
    const QVector<ChoiceOptionEntry> options = singleChoiceOptionsForField(fieldDbName, nodeId, tableName);
    for (const ChoiceOptionEntry &option : options) {
        if (matchesChoiceOption(option, value)) {
            return option.canonicalValue;
        }
    }
    return value.trimmed();
}

QString displayLabelForChoiceFieldValue(const QString &fieldDbName,
                                        const QString &value,
                                        const int nodeId,
                                        const QString &tableName)
{
    const QVector<ChoiceOptionEntry> options = singleChoiceOptionsForField(fieldDbName, nodeId, tableName);
    for (const ChoiceOptionEntry &option : options) {
        if (matchesChoiceOption(option, value)) {
            return option.titleRu;
        }
    }
    return value.trimmed();
}
