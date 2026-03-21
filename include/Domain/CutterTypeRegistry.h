#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

struct CutterTypeRegistryEntry
{
    int nodeId = 0;
    int parentNodeId = 0;
    QString tableName;
    QString dbValue;
    QString titleRu;
    QString treeTitleRu;
};

int millingCatalogNodeId();
int millsRootNodeId();
const QVector<CutterTypeRegistryEntry> &cutterTypeRegistryEntries();
QStringList allCutterTypeTitles();
bool isMillsRootNode(int nodeId);
bool isConcreteCutterNode(int nodeId);
QString cutterTypeForNode(int nodeId);
QString cutterTreeTitleForNode(int nodeId);
bool shouldHideCutterTypeForNode(int nodeId);
bool isKnownMillingTableName(const QString &tableName);
