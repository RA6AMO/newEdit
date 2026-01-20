#pragma once

#include <QJsonDocument>
#include <QString>

class JsonFileLogger
{
public:
    static void write(const QJsonDocument &doc, const QString &prefix);
};
