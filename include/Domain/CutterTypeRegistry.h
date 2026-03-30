#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

struct InstrumentCatalogRootEntry
{
    int nodeId = 0;
    QString tableName;
    QString treeTitleRu;
    QString typeFieldDbName; // discriminator-поле family (например cutter_type/drill_type)
};

struct ChoiceOptionEntry
{
    QString canonicalValue;
    QString titleRu;
    QStringList aliases;
    bool showInSelector = true;
};

struct CutterTypeRegistryEntry
{
    int nodeId = 0;
    int parentNodeId = 0;
    QString tableName;
    QString baseTableName;
    QString typeFieldDbName; // discriminator-поле узла
    QString dbValue;
    QString titleRu;
    QString treeTitleRu;
    QStringList aliases;
};

int millingCatalogNodeId();
int specialMillingCatalogNodeId();
int drillingCatalogNodeId();
int millsRootNodeId();
const QVector<InstrumentCatalogRootEntry> &instrumentCatalogRootEntries();
const QVector<CutterTypeRegistryEntry> &cutterTypeRegistryEntries();
QString expectedTableNameForNode(int nodeId);
bool doesNodeAcceptTableName(int nodeId, const QString &tableName);
QStringList allCutterTypeTitles();
QStringList allTypeTitlesForField(const QString &fieldDbName,
                                  int nodeId = 0,
                                  const QString &tableName = QString());
bool isMillsRootNode(int nodeId);
bool isConcreteInstrumentNode(int nodeId);
QString activeTypeFieldForNode(int nodeId);
QString canonicalTypeValueForNode(int nodeId);
bool shouldHideTypeFieldForNode(int nodeId, const QString &fieldDbName);
QString autoTypeFieldValueForNode(int nodeId, const QString &fieldDbName);
bool isConcreteCutterNode(int nodeId);
QString cutterTypeForNode(int nodeId);
QString cutterTreeTitleForNode(int nodeId);
bool shouldHideCutterTypeForNode(int nodeId);
bool isKnownInstrumentTableName(const QString &tableName);
bool isKnownMillingTableName(const QString &tableName);
QVector<ChoiceOptionEntry> singleChoiceOptionsForField(const QString &fieldDbName,
                                                       int nodeId = 0,
                                                       const QString &tableName = QString());
bool hasSingleChoiceOptionsForField(const QString &fieldDbName,
                                    int nodeId = 0,
                                    const QString &tableName = QString());
QString canonicalChoiceValueForField(const QString &fieldDbName,
                                     const QString &value,
                                     int nodeId = 0,
                                     const QString &tableName = QString());
QString displayLabelForChoiceFieldValue(const QString &fieldDbName,
                                        const QString &value,
                                        int nodeId = 0,
                                        const QString &tableName = QString());
