#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>

QString extractShortBodyText(const QByteArray &body, int maxBytes);
QString extractCommonServerErrorMessage(const QJsonObject &root);
