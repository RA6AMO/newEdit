#include "Domain/CutterTypeRegistry.h"
#include "Table/TableColumnType.h"

#include <QHash>
#include <QSet>

namespace {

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
constexpr int kMillsRootNodeId = kMillingCatalogNodeId;

// Как расширять реестр новыми family:
// 1) Добавить root в kCatalogRoots (nodeId/base table/title/typeFieldDbName).
// 2) Добавить children в kEntries (nodeId/parent/table/base/typeField/canonical aliases).
// 3) При необходимости дополнить UI-лейблы колонок в TableFillerConnector.
const QVector<InstrumentCatalogRootEntry> kCatalogRoots = {
    { kMillingCatalogNodeId,
      QStringLiteral("milling_tool_catalog"),
      QStringLiteral("Стандартные фрезы"),
      QStringLiteral("cutter_type") },
    { kSpecialMillingCatalogNodeId,
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("Специальные фрезы"),
      QStringLiteral("cutter_type") },
    { kDrillingCatalogNodeId,
      QStringLiteral("drilling_tool_catalog"),
      QStringLiteral("Сверла"),
      QStringLiteral("drill_type") },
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
      { QStringLiteral("Концевые"),
        QStringLiteral("концевые"),
        QStringLiteral("Концевая"),
        QStringLiteral("концевая") } },
    { 1002,
      kMillingCatalogNodeId,
      QStringLiteral("ball_end_mills_catalog"),
      QStringLiteral("milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("ball_end_mill"),
      QStringLiteral("Шаровые"),
      QStringLiteral("Шаровые"),
      { QStringLiteral("Шаровые"),
        QStringLiteral("шаровые"),
        QStringLiteral("Шаровая"),
        QStringLiteral("шаровая") } },
    { 1003,
      kMillingCatalogNodeId,
      QStringLiteral("corner_radius_end_mills_catalog"),
      QStringLiteral("milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("corner_radius_end_mill"),
      QStringLiteral("Радиусные"),
      QStringLiteral("Радиусные"),
      { QStringLiteral("Радиусные"),
        QStringLiteral("радиусные"),
        QStringLiteral("Радиусная"),
        QStringLiteral("радиусная") } },
    { 1004,
      kMillingCatalogNodeId,
      QStringLiteral("face_mills_catalog"),
      QStringLiteral("milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("face_mill"),
      QStringLiteral("Торцевые"),
      QStringLiteral("Торцевые"),
      { QStringLiteral("Торцевые"),
        QStringLiteral("торцевые"),
        QStringLiteral("Торцевая"),
        QStringLiteral("торцевая") } },
    { 1005,
      kMillingCatalogNodeId,
      QStringLiteral("chamfer_mills_catalog"),
      QStringLiteral("milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("chamfer_mill"),
      QStringLiteral("Фасочные"),
      QStringLiteral("Фасочные"),
      { QStringLiteral("Фасочные"),
        QStringLiteral("фасочные"),
        QStringLiteral("Фасочная"),
        QStringLiteral("фасочная") } },
    { 2001,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("disc_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("disc_mill"),
      QStringLiteral("Дисковые"),
      QStringLiteral("Дисковые"),
      { QStringLiteral("Дисковые"),
        QStringLiteral("дисковые"),
        QStringLiteral("Дисковая"),
        QStringLiteral("дисковая") } },
    { 2002,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("barrel_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("barrel_mill"),
      QStringLiteral("Бочковые"),
      QStringLiteral("Бочковые"),
      { QStringLiteral("Бочковые"),
        QStringLiteral("бочковые"),
        QStringLiteral("Бочковая"),
        QStringLiteral("бочковая") } },
    { 2003,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("mushroom_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("mushroom_mill"),
      QStringLiteral("Грибковые"),
      QStringLiteral("Грибковые"),
      { QStringLiteral("Грибковые"),
        QStringLiteral("грибковые"),
        QStringLiteral("Грибковая"),
        QStringLiteral("грибковая") } },
    { 2004,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("t_slot_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("t_slot_mill"),
      QStringLiteral("Т-пазовые"),
      QStringLiteral("Т-пазовые"),
      { QStringLiteral("t-slot"),
        QStringLiteral("Т-пазовые"),
        QStringLiteral("т-пазовые"),
        QStringLiteral("Т-пазовая"),
        QStringLiteral("т-пазовая") } },
    { 2005,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("woodruff_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("woodruff_mill"),
      QStringLiteral("Шпоночные"),
      QStringLiteral("Шпоночные"),
      { QStringLiteral("woodruff"),
        QStringLiteral("Шпоночные"),
        QStringLiteral("шпоночные"),
        QStringLiteral("Шпоночная"),
        QStringLiteral("шпоночная") } },
    { 2006,
      kSpecialMillingCatalogNodeId,
      QStringLiteral("lollipop_mills_catalog"),
      QStringLiteral("special_milling_tool_catalog"),
      QStringLiteral("cutter_type"),
      QStringLiteral("lollipop_mill"),
      QStringLiteral("Леденцовые"),
      QStringLiteral("Леденцовые"),
      { QStringLiteral("lollipop"),
        QStringLiteral("Леденцовые"),
        QStringLiteral("леденцовые"),
        QStringLiteral("Леденцовая"),
        QStringLiteral("леденцовая") } },
    { 3001,
      kDrillingCatalogNodeId,
      QStringLiteral("twist_drills_catalog"),
      QStringLiteral("drilling_tool_catalog"),
      QStringLiteral("drill_type"),
      QStringLiteral("twist_drill"),
      QStringLiteral("Спиральные"),
      QStringLiteral("Спиральные"),
      { QStringLiteral("twist"),
        QStringLiteral("Спиральные"),
        QStringLiteral("спиральные"),
        QStringLiteral("Спиральное"),
        QStringLiteral("спиральное") } },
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
        QStringLiteral("Засверловочные"),
        QStringLiteral("засверловочные"),
        QStringLiteral("Засверловочное"),
        QStringLiteral("засверловочное") } },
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
        QStringLiteral("Центровочные"),
        QStringLiteral("центровочные"),
        QStringLiteral("Центровочное"),
        QStringLiteral("центровочное") } },
    { 3004,
      kDrillingCatalogNodeId,
      QStringLiteral("step_drills_catalog"),
      QStringLiteral("drilling_tool_catalog"),
      QStringLiteral("drill_type"),
      QStringLiteral("step_drill"),
      QStringLiteral("Ступенчатые"),
      QStringLiteral("Ступенчатые"),
      { QStringLiteral("step"),
        QStringLiteral("Ступенчатые"),
        QStringLiteral("ступенчатые"),
        QStringLiteral("Ступенчатое"),
        QStringLiteral("ступенчатое") } },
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
        QStringLiteral("Пушечные"),
        QStringLiteral("пушечные"),
        QStringLiteral("Пушечное"),
        QStringLiteral("пушечное"),
        QStringLiteral("Ружейные"),
        QStringLiteral("ружейные"),
        QStringLiteral("Ружейное"),
        QStringLiteral("ружейное") } },
};

QString normalizeChoiceToken(QString value)
{
    return value.trimmed().toCaseFolded();
}

QString normalizeDbToken(QString value)
{
    return value.trimmed().toLower();
}

const InstrumentCatalogRootEntry *findRootByNodeId(const int nodeId)
{
    for (const InstrumentCatalogRootEntry &entry : kCatalogRoots) {
        if (entry.nodeId == nodeId) {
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

bool isTypeDiscriminatorField(const QString &fieldDbName)
{
    const QString normalizedField = normalizeDbToken(fieldDbName);
    if (normalizedField.isEmpty()) {
        return false;
    }

    for (const InstrumentCatalogRootEntry &root : kCatalogRoots) {
        if (normalizeDbToken(root.typeFieldDbName) == normalizedField) {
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

QVector<ChoiceOptionEntry> buildTypeChoiceOptionsForNode(const QString &fieldDbName, const int nodeId)
{
    const QString normalizedField = normalizeDbToken(fieldDbName);
    if (!isTypeDiscriminatorField(normalizedField)) {
        return {};
    }

    QVector<ChoiceOptionEntry> result;
    result.reserve(kEntries.size());

    auto shouldIncludeEntry = [normalizedField, nodeId](const CutterTypeRegistryEntry &entry) {
        if (normalizeDbToken(entry.typeFieldDbName) != normalizedField) {
            return false;
        }
        if (nodeId == 0) {
            return true;
        }

        if (const InstrumentCatalogRootEntry *root = findRootByNodeId(nodeId)) {
            return entry.parentNodeId == root->nodeId;
        }

        return entry.nodeId == nodeId;
    };

    bool hasAnyForNode = false;
    QSet<QString> seenCanonicalValues;
    for (const CutterTypeRegistryEntry &entry : kEntries) {
        if (!shouldIncludeEntry(entry)) {
            continue;
        }
        hasAnyForNode = true;
        const QString normalizedCanonical = normalizeChoiceToken(entry.dbValue);
        if (seenCanonicalValues.contains(normalizedCanonical)) {
            continue;
        }

        ChoiceOptionEntry option;
        option.canonicalValue = entry.dbValue;
        option.titleRu = entry.titleRu;
        option.aliases = entry.aliases;
        option.showInSelector = true;
        result.push_back(std::move(option));
        seenCanonicalValues.insert(normalizedCanonical);
    }

    if (!hasAnyForNode && nodeId != 0) {
        return buildTypeChoiceOptionsForNode(normalizedField, 0);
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
};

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

QStringList allTypeTitlesForField(const QString &fieldDbName)
{
    QStringList out;
    const QVector<ChoiceOptionEntry> options = singleChoiceOptionsForField(fieldDbName);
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

QVector<ChoiceOptionEntry> singleChoiceOptionsForField(const QString &fieldDbName)
{
    const QString normalizedField = normalizeDbToken(fieldDbName);
    if (isTypeDiscriminatorField(normalizedField)) {
        return buildTypeChoiceOptionsForNode(normalizedField, 0);
    }
    return kChoiceOptionsByField.value(normalizedField);
}

QVector<ChoiceOptionEntry> singleChoiceOptionsForField(const QString &fieldDbName, const int nodeId)
{
    const QString normalizedField = normalizeDbToken(fieldDbName);
    if (isTypeDiscriminatorField(normalizedField)) {
        return buildTypeChoiceOptionsForNode(normalizedField, nodeId);
    }
    return singleChoiceOptionsForField(normalizedField);
}

bool hasSingleChoiceOptionsForField(const QString &fieldDbName)
{
    const QString normalizedField = normalizeDbToken(fieldDbName);
    return isTypeDiscriminatorField(normalizedField) || kChoiceOptionsByField.contains(normalizedField);
}

QString canonicalChoiceValueForField(const QString &fieldDbName, const QString &value)
{
    const QVector<ChoiceOptionEntry> options = singleChoiceOptionsForField(fieldDbName);
    for (const ChoiceOptionEntry &option : options) {
        if (matchesChoiceOption(option, value)) {
            return option.canonicalValue;
        }
    }
    return value.trimmed();
}

QString displayLabelForChoiceFieldValue(const QString &fieldDbName, const QString &value)
{
    const QVector<ChoiceOptionEntry> options = singleChoiceOptionsForField(fieldDbName);
    for (const ChoiceOptionEntry &option : options) {
        if (matchesChoiceOption(option, value)) {
            return option.titleRu;
        }
    }
    return value.trimmed();
}
