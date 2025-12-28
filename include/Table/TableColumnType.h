#pragma once

#include <QString>
#include <QVariant>

enum class TableColumnType
{
    Integer,
    String,
    Double,
    Boolean,
    Date,
    Image,
    ImageWithLink,
    File,
    FileWithLink,
    Folder,
    Link,
    ButtonDelegate,
    CustomDelegate,
};

struct ColumnDescriptor
{
    QString title;
    QString dbName;  // Исходное имя столбца из DB/сервера
    TableColumnType type = TableColumnType::String;
    QVariant defaultValue;
};
