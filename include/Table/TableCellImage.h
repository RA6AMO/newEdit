#pragma once

#include <QImage>
#include <QMetaType>
#include <QString>

// Данные для ячейки Image/ImageWithLink (вариант A: один QVariant на ячейку).
// Важно: делегат НЕ хранит состояние — всё лежит в модели.
struct TableCellImage
{
    QImage image;      // preview (small), максимум ~256px по max(w,h)
    QString linkUrl;   // опционально (для ImageWithLink)
    QString linkName;  // опционально (для ImageWithLink)
};

Q_DECLARE_METATYPE(TableCellImage)
