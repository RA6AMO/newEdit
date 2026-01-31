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

enum class ImageRequestReason
{
    ForDrawingInTable,
    ForDrawForModalWindow,
};

struct ColumnDescriptor
{
    QString title;
    QString dbName;  // Исходное имя столбца из DB/сервера
    TableColumnType type = TableColumnType::String;
    bool isNullable = false; // Сервер: columns[].is_nullable (true если поле допускает NULL)
    QVariant defaultValue;
};

inline const std::vector<std::string> kTableNames = {
    "milling_tool_catalog",
};
