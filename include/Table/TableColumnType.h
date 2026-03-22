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
    {1001, "end_mills_catalog"},
    {1002, "ball_end_mills_catalog"},
    {1003, "corner_radius_end_mills_catalog"},
    {1004, "face_mills_catalog"},
    {1005, "chamfer_mills_catalog"},
    {3, "details_catalog"},
    {4, "blueprint_details"},
    {5, "tech_process_catalog"},
    {6, "tech_process_versions"}
};
