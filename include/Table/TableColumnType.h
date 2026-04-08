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
    {17, "drilling_insert_catalog"},
    {18, "tool_insert_compatibility_catalog"},
    {19, "interface_catalog"},
    {20, "object_interface_binding"},
    {21, "spindle_tool_holder_catalog"},
    {22, "spindle_collet_catalog"},
    {23, "spindle_arbor_catalog"},
    {24, "spindle_adapter_catalog"},
    {8, "reamer_tool_catalog"},
    {9, "countersink_tool_catalog"},
    {10, "counterbore_tool_catalog"},
    {11, "tap_tool_catalog"},
    {12, "turning_holder_catalog"},
    {13, "turning_insert_catalog"},
    {14, "thread_milling_tool_catalog"},
    {16, "thread_mill_insert_catalog"},
    {15, "milling_insert_catalog"},
    {15001, "milling_insert_catalog"},
    {15002, "milling_insert_catalog"},
    {15003, "milling_insert_catalog"},
    {15004, "milling_insert_catalog"},
    {15005, "milling_insert_catalog"},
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
    {4001, "reamer_tool_catalog"},
    {4002, "reamer_tool_catalog"},
    {5001, "countersink_tool_catalog"},
    {5002, "countersink_tool_catalog"},
    {5003, "countersink_tool_catalog"},
    {7001, "tap_tool_catalog"},
    {7002, "tap_tool_catalog"},
    {7003, "tap_tool_catalog"},
    {8001, "turning_holder_catalog"},
    {8002, "turning_holder_catalog"},
    {8003, "turning_holder_catalog"},
    {8004, "turning_holder_catalog"},
    {8005, "turning_holder_catalog"},
    {8006, "turning_holder_catalog"},
    {21001, "spindle_tool_holder_catalog"},
    {21002, "spindle_tool_holder_catalog"},
    {21003, "spindle_tool_holder_catalog"},
    {21004, "spindle_tool_holder_catalog"},
    {21005, "spindle_tool_holder_catalog"},
    {22001, "spindle_collet_catalog"},
    {22002, "spindle_collet_catalog"},
    {22003, "spindle_collet_catalog"},
    {23001, "spindle_arbor_catalog"},
    {23002, "spindle_arbor_catalog"},
    {23003, "spindle_arbor_catalog"},
    {23004, "spindle_arbor_catalog"},
    {24001, "spindle_adapter_catalog"},
    {24002, "spindle_adapter_catalog"},
    {24003, "spindle_adapter_catalog"},
    {24004, "spindle_adapter_catalog"},
    {24005, "spindle_adapter_catalog"},
    {9001, "turning_insert_catalog"},
    {9002, "turning_insert_catalog"},
    {9003, "turning_insert_catalog"},
    {9004, "turning_insert_catalog"},
    {3, "details_catalog"},
    {4, "blueprint_details"},
    {5, "tech_process_catalog"},
    {6, "tech_process_versions"}
};
