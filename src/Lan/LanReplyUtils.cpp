#include "Lan/LanReplyUtils.h"

QString extractShortBodyText(const QByteArray &body, int maxBytes)
{
    if (body.isEmpty() || body.size() >= maxBytes) {
        return QString();
    }
    return QString::fromUtf8(body).trimmed();
}

QString extractCommonServerErrorMessage(const QJsonObject &root)
{
    if (root.contains(QStringLiteral("error"))) {
        const auto errV = root.value(QStringLiteral("error"));
        if (errV.isString()) {
            return errV.toString().trimmed();
        }
        if (errV.isObject()) {
            const QJsonObject errObj = errV.toObject();
            const QString msg = errObj.value(QStringLiteral("message")).toString().trimmed();
            if (!msg.isEmpty()) {
                return msg;
            }
            const QString code = errObj.value(QStringLiteral("code")).toString().trimmed();
            if (!code.isEmpty()) {
                return code;
            }
        }
    }

    if (root.contains(QStringLiteral("success")) && !root.value(QStringLiteral("success")).toBool(true)) {
        QString msg = root.value(QStringLiteral("message")).toString().trimmed();
        if (msg.isEmpty()) {
            msg = root.value(QStringLiteral("reason")).toString().trimmed();
        }
        return msg;
    }

    if (root.contains(QStringLiteral("ok")) && !root.value(QStringLiteral("ok")).toBool(true)) {
        QString msg = root.value(QStringLiteral("message")).toString().trimmed();
        if (msg.isEmpty()) {
            msg = root.value(QStringLiteral("reason")).toString().trimmed();
        }
        return msg;
    }

    return QString();
}
