#pragma once

#include <QString>
#include <QVariant>

#include <unordered_map>

enum class TableColumnType
{
    Integer,
    String,
    Double,
    Boolean,
    Date,
    Image,
    File,
    FileWithLink,
    Folder,
    Link,
    ButtonDelegate,
    CustomDelegate,
    Blueprint,
    TechProcess,
    Version
};

enum class ImageRequestReason
{
    ForDrawingInTable,
    ForDrawForModalWindow,
    ForCopyToClipboard,
};

struct ColumnDescriptor
{
    QString title;
    QString dbName;  // Исходное имя столбца из DB/сервера
    TableColumnType type = TableColumnType::String;
    bool isNullable = false; // Сервер: columns[].is_nullable (true если поле допускает NULL)
    QVariant defaultValue;
};

inline const std::unordered_map<int, std::string> kTableNames = {
    {1, "milling_tool_catalog"},
    {2, "special_milling_tool_catalog"},
    {7, "drilling_tool_catalog"},
    {1001, "milling_tool_catalog"},
    {1002, "milling_tool_catalog"},
    {1003, "milling_tool_catalog"},
    {1004, "milling_tool_catalog"},
    {1005, "milling_tool_catalog"},
    {2001, "special_milling_tool_catalog"},
    {2002, "special_milling_tool_catalog"},
    {2003, "special_milling_tool_catalog"},
    {2004, "special_milling_tool_catalog"},
    {2005, "special_milling_tool_catalog"},
    {2006, "special_milling_tool_catalog"},
    {3001, "drilling_tool_catalog"},
    {3002, "drilling_tool_catalog"},
    {3003, "drilling_tool_catalog"},
    {3004, "drilling_tool_catalog"},
    {3005, "drilling_tool_catalog"},
    {3, "details_catalog"},
    {4, "blueprint_details"},
    {5, "tech_process_catalog"},
    {6, "tech_process_versions"}
};
