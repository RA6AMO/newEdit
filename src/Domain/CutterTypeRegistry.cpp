#include "Domain/CutterTypeRegistry.h"

namespace {

constexpr int kMillingCatalogNodeId = 1;
constexpr int kMillsRootNodeId = 1001;

const QVector<CutterTypeRegistryEntry> kEntries = {
    { 1002, kMillingCatalogNodeId, QStringLiteral("end_mills_catalog"), QStringLiteral("Концевые"), QStringLiteral("Концевые"), QStringLiteral("Концевые") },
    { 1003, kMillingCatalogNodeId, QStringLiteral("ball_end_mills_catalog"), QStringLiteral("Шаровые"), QStringLiteral("Шаровые"), QStringLiteral("Шаровые") },
    { 1004, kMillingCatalogNodeId, QStringLiteral("corner_radius_end_mills_catalog"), QStringLiteral("Радиусные"), QStringLiteral("Радиусные"), QStringLiteral("Радиусные") },
    { 1005, kMillingCatalogNodeId, QStringLiteral("face_mills_catalog"), QStringLiteral("Торцевые"), QStringLiteral("Торцевые"), QStringLiteral("Торцевые") },
    { 1006, kMillingCatalogNodeId, QStringLiteral("slot_mills_catalog"), QStringLiteral("Пазовые"), QStringLiteral("Пазовые"), QStringLiteral("Пазовые") },
    { 1007, kMillingCatalogNodeId, QStringLiteral("chamfer_mills_catalog"), QStringLiteral("Фасочные"), QStringLiteral("Фасочные"), QStringLiteral("Фасочные") },
    { 1008, kMillingCatalogNodeId, QStringLiteral("taper_mills_catalog"), QStringLiteral("Конические"), QStringLiteral("Конические"), QStringLiteral("Конические") },
};

} // namespace

int millingCatalogNodeId()
{
    return kMillingCatalogNodeId;
}

int millsRootNodeId()
{
    return kMillsRootNodeId;
}

const QVector<CutterTypeRegistryEntry> &cutterTypeRegistryEntries()
{
    return kEntries;
}

QStringList allCutterTypeTitles()
{
    QStringList out;
    out.reserve(kEntries.size());
    for (const CutterTypeRegistryEntry &entry : kEntries) {
        out.push_back(entry.titleRu);
    }
    return out;
}

bool isMillsRootNode(const int nodeId)
{
    return nodeId == kMillsRootNodeId;
}

bool isConcreteCutterNode(const int nodeId)
{
    for (const CutterTypeRegistryEntry &entry : kEntries) {
        if (entry.nodeId == nodeId) {
            return true;
        }
    }
    return false;
}

QString cutterTypeForNode(const int nodeId)
{
    for (const CutterTypeRegistryEntry &entry : kEntries) {
        if (entry.nodeId == nodeId) {
            return entry.dbValue;
        }
    }
    return QString();
}

QString cutterTreeTitleForNode(const int nodeId)
{
    for (const CutterTypeRegistryEntry &entry : kEntries) {
        if (entry.nodeId == nodeId) {
            return entry.treeTitleRu;
        }
    }
    return QString();
}

bool shouldHideCutterTypeForNode(const int nodeId)
{
    return isConcreteCutterNode(nodeId);
}

bool isKnownMillingTableName(const QString &tableName)
{
    const QString normalized = tableName.trimmed().toLower();
    if (normalized == QStringLiteral("mills_catalog")) {
        return true;
    }

    for (const CutterTypeRegistryEntry &entry : kEntries) {
        if (entry.tableName == normalized) {
            return true;
        }
    }
    return false;
}
