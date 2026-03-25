#include "Domain/CutterTypeRegistry.h"

#include <QHash>
#include <QSet>

namespace {

constexpr int kMillingCatalogNodeId = 1;
constexpr int kSpecialMillingCatalogNodeId = 2;
constexpr int kMillsRootNodeId = kMillingCatalogNodeId;

const QVector<InstrumentCatalogRootEntry> kCatalogRoots = {
    { kMillingCatalogNodeId, QStringLiteral("milling_tool_catalog"), QStringLiteral("Стандартные фрезы") },
    { kSpecialMillingCatalogNodeId, QStringLiteral("special_milling_tool_catalog"), QStringLiteral("Специальные фрезы") },
};

const QVector<CutterTypeRegistryEntry> kEntries = {
    { 1001, kMillingCatalogNodeId, QStringLiteral("end_mills_catalog"), QStringLiteral("milling_tool_catalog"), QStringLiteral("end_mill"), QStringLiteral("Концевые"), QStringLiteral("Концевые"), { QStringLiteral("Концевые"), QStringLiteral("концевые"), QStringLiteral("Концевая"), QStringLiteral("концевая") } },
    { 1002, kMillingCatalogNodeId, QStringLiteral("ball_end_mills_catalog"), QStringLiteral("milling_tool_catalog"), QStringLiteral("ball_end_mill"), QStringLiteral("Шаровые"), QStringLiteral("Шаровые"), { QStringLiteral("Шаровые"), QStringLiteral("шаровые"), QStringLiteral("Шаровая"), QStringLiteral("шаровая") } },
    { 1003, kMillingCatalogNodeId, QStringLiteral("corner_radius_end_mills_catalog"), QStringLiteral("milling_tool_catalog"), QStringLiteral("corner_radius_end_mill"), QStringLiteral("Радиусные"), QStringLiteral("Радиусные"), { QStringLiteral("Радиусные"), QStringLiteral("радиусные"), QStringLiteral("Радиусная"), QStringLiteral("радиусная") } },
    { 1004, kMillingCatalogNodeId, QStringLiteral("face_mills_catalog"), QStringLiteral("milling_tool_catalog"), QStringLiteral("face_mill"), QStringLiteral("Торцевые"), QStringLiteral("Торцевые"), { QStringLiteral("Торцевые"), QStringLiteral("торцевые"), QStringLiteral("Торцевая"), QStringLiteral("торцевая") } },
    { 1005, kMillingCatalogNodeId, QStringLiteral("chamfer_mills_catalog"), QStringLiteral("milling_tool_catalog"), QStringLiteral("chamfer_mill"), QStringLiteral("Фасочные"), QStringLiteral("Фасочные"), { QStringLiteral("Фасочные"), QStringLiteral("фасочные"), QStringLiteral("Фасочная"), QStringLiteral("фасочная") } },
    { 2001, kSpecialMillingCatalogNodeId, QStringLiteral("disc_mills_catalog"), QStringLiteral("special_milling_tool_catalog"), QStringLiteral("disc_mill"), QStringLiteral("Дисковые"), QStringLiteral("Дисковые"), { QStringLiteral("Дисковые"), QStringLiteral("дисковые"), QStringLiteral("Дисковая"), QStringLiteral("дисковая") } },
    { 2002, kSpecialMillingCatalogNodeId, QStringLiteral("barrel_mills_catalog"), QStringLiteral("special_milling_tool_catalog"), QStringLiteral("barrel_mill"), QStringLiteral("Бочковые"), QStringLiteral("Бочковые"), { QStringLiteral("Бочковые"), QStringLiteral("бочковые"), QStringLiteral("Бочковая"), QStringLiteral("бочковая") } },
    { 2003, kSpecialMillingCatalogNodeId, QStringLiteral("mushroom_mills_catalog"), QStringLiteral("special_milling_tool_catalog"), QStringLiteral("mushroom_mill"), QStringLiteral("Грибковые"), QStringLiteral("Грибковые"), { QStringLiteral("Грибковые"), QStringLiteral("грибковые"), QStringLiteral("Грибковая"), QStringLiteral("грибковая") } },
    { 2004, kSpecialMillingCatalogNodeId, QStringLiteral("t_slot_mills_catalog"), QStringLiteral("special_milling_tool_catalog"), QStringLiteral("t_slot_mill"), QStringLiteral("Т-пазовые"), QStringLiteral("Т-пазовые"), { QStringLiteral("t-slot"), QStringLiteral("Т-пазовые"), QStringLiteral("т-пазовые"), QStringLiteral("Т-пазовая"), QStringLiteral("т-пазовая") } },
    { 2005, kSpecialMillingCatalogNodeId, QStringLiteral("woodruff_mills_catalog"), QStringLiteral("special_milling_tool_catalog"), QStringLiteral("woodruff_mill"), QStringLiteral("Шпоночные"), QStringLiteral("Шпоночные"), { QStringLiteral("woodruff"), QStringLiteral("Шпоночные"), QStringLiteral("шпоночные"), QStringLiteral("Шпоночная"), QStringLiteral("шпоночная") } },
    { 2006, kSpecialMillingCatalogNodeId, QStringLiteral("lollipop_mills_catalog"), QStringLiteral("special_milling_tool_catalog"), QStringLiteral("lollipop_mill"), QStringLiteral("Леденцовые"), QStringLiteral("Леденцовые"), { QStringLiteral("lollipop"), QStringLiteral("Леденцовые"), QStringLiteral("леденцовые"), QStringLiteral("Леденцовая"), QStringLiteral("леденцовая") } },
};

QString normalizeChoiceToken(QString value)
{
    return value.trimmed().toCaseFolded();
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

QVector<ChoiceOptionEntry> buildCutterTypeChoiceOptions()
{
    QVector<ChoiceOptionEntry> result;
    result.reserve(kEntries.size());

    QSet<QString> seenCanonicalValues;
    for (const CutterTypeRegistryEntry &entry : kEntries) {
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
    { QStringLiteral("cutter_type"), buildCutterTypeChoiceOptions() },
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
    return QString();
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

    return false;
}

QStringList allCutterTypeTitles()
{
    QStringList out;
    const QVector<ChoiceOptionEntry> options = singleChoiceOptionsForField(QStringLiteral("cutter_type"));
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

bool isConcreteCutterNode(const int nodeId)
{
    return findEntryByNodeId(nodeId) != nullptr;
}

QString cutterTypeForNode(const int nodeId)
{
    if (const CutterTypeRegistryEntry *entry = findEntryByNodeId(nodeId)) {
        return entry->dbValue;
    }
    return QString();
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
    return isConcreteCutterNode(nodeId);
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
    return kChoiceOptionsByField.value(fieldDbName.trimmed().toLower());
}

bool hasSingleChoiceOptionsForField(const QString &fieldDbName)
{
    return kChoiceOptionsByField.contains(fieldDbName.trimmed().toLower());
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
