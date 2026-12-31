#include "TableFillerConnector.h"

#include <algorithm>
#include <QHash>
#include <QMap>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>
#include "Domain/CutterTypeRegistry.h"
#include "adressConfig.h"

namespace {
QString buildServerBaseUrl()
{
    // SERVER_ADDRESS / SERVER_PORT - строковые литералы из adressConfig.h
    return QStringLiteral("http://") + QStringLiteral(SERVER_ADDRESS) + QStringLiteral(":") + QStringLiteral(SERVER_PORT);
}

QString displayTitleForColumn(const QString &table, const QString &dbName)
{
    const QString fullTableName = table.trimmed().toLower();
    const QString normalizedTableName = fullTableName.contains(QStringLiteral("."))
        ? fullTableName.section(QStringLiteral("."), -1)
        : fullTableName;

    const bool isKnownTable = isKnownInstrumentTableName(normalizedTableName) || std::any_of(
        kTableNames.cbegin(),
        kTableNames.cend(),
        [&normalizedTableName](const auto &entry) {
            const QString knownTableName = QString::fromStdString(entry.second).toLower();
            return normalizedTableName == knownTableName;
        });

    if (!isKnownTable) {
        return dbName;
    }

    const QString key = dbName.toLower();

    static const QHash<QString, QString> millingRu = {
        { QStringLiteral("global_id"), QStringLiteral("ID") },
        { QStringLiteral("id"), QStringLiteral("Локальный ID") },
        { QStringLiteral("name"), QStringLiteral("Наименование") },
        { QStringLiteral("cutter_type"), QStringLiteral("Тип фрезы") },
        { QStringLiteral("thread_mill_type"), QStringLiteral("Тип резьбофрезы") },
        { QStringLiteral("drill_type"), QStringLiteral("Тип сверла") },
        { QStringLiteral("reamer_type"), QStringLiteral("Тип развертки") },
        { QStringLiteral("reamer_profile"), QStringLiteral("Профиль развертки") },
        { QStringLiteral("countersink_type"), QStringLiteral("Тип зенковки") },
        { QStringLiteral("counterbore_type"), QStringLiteral("Тип зенкера") },
        { QStringLiteral("tap_type"), QStringLiteral("Тип метчика") },
        { QStringLiteral("holder_type"), QStringLiteral("Тип державки") },
        { QStringLiteral("collet_type"), QStringLiteral("Тип цанги") },
        { QStringLiteral("arbor_type"), QStringLiteral("Тип оправки") },
        { QStringLiteral("adapter_type"), QStringLiteral("Тип адаптера") },
        { QStringLiteral("insert_type"), QStringLiteral("Тип пластины") },
        { QStringLiteral("hole_type"), QStringLiteral("Тип отверстия") },
        { QStringLiteral("thread_standard_family"), QStringLiteral("Стандарт резьбы") },
        { QStringLiteral("thread_designation"), QStringLiteral("Обозначение резьбы") },
        { QStringLiteral("thread_form"), QStringLiteral("Форма резьбы") },
        { QStringLiteral("thread_direction"), QStringLiteral("Направление резьбы") },
        { QStringLiteral("thread_profile"), QStringLiteral("Профиль резьбы") },
        { QStringLiteral("child_type_id"), QStringLiteral("Тип инструмента") },
        { QStringLiteral("brand_id"), QStringLiteral("Бренд") },
        { QStringLiteral("manufacturer_code"), QStringLiteral("Артикул производителя") },
        { QStringLiteral("shank_type_id"), QStringLiteral("Тип хвостовика") },
        { QStringLiteral("coolant_through"), QStringLiteral("СОЖ через инструмент") },
        { QStringLiteral("max_rpm"), QStringLiteral("Макс. частота вращения, об/мин") },
        { QStringLiteral("runout_um"), QStringLiteral("Биение, мкм") },
        { QStringLiteral("shank_diameter_mm"), QStringLiteral("Диаметр хвостовика, мм") },
        { QStringLiteral("shank_height_mm"), QStringLiteral("Высота хвостовика, мм") },
        { QStringLiteral("shank_width_mm"), QStringLiteral("Ширина хвостовика, мм") },
        { QStringLiteral("overall_length_mm"), QStringLiteral("Общая длина, мм") },
        { QStringLiteral("gauge_length_mm"), QStringLiteral("Длина по калибру, мм") },
        { QStringLiteral("body_diameter_mm"), QStringLiteral("Диаметр корпуса, мм") },
        { QStringLiteral("mounting_diameter_mm"), QStringLiteral("Посадочный диаметр, мм") },
        { QStringLiteral("clamping_length_mm"), QStringLiteral("Длина зажима, мм") },
        { QStringLiteral("overhang_length_mm"), QStringLiteral("Длина вылета, мм") },
        { QStringLiteral("extension_length_mm"), QStringLiteral("Длина удлинения, мм") },
        { QStringLiteral("arbor_length_mm"), QStringLiteral("Длина оправки, мм") },
        { QStringLiteral("cutting_diameter_mm"), QStringLiteral("Режущий диаметр, мм") },
        { QStringLiteral("flute_length_mm"), QStringLiteral("Длина режущей части, мм") },
        { QStringLiteral("flute_type"), QStringLiteral("Тип канавок") },
        { QStringLiteral("flute_count"), QStringLiteral("Количество канавок") },
        { QStringLiteral("tooth_count"), QStringLiteral("Количество зубьев") },
        { QStringLiteral("corner_radius_mm"), QStringLiteral("Радиус на углу, мм") },
        { QStringLiteral("taper_angle_deg"), QStringLiteral("Угол конусности, град") },
        { QStringLiteral("point_angle_deg"), QStringLiteral("Угол при вершине, град") },
        { QStringLiteral("max_drilling_depth_xd"), QStringLiteral("Макс. глубина сверления, xD") },
        { QStringLiteral("approach_angle_deg"), QStringLiteral("Угол подхода, град") },
        { QStringLiteral("pilot_diameter_mm"), QStringLiteral("Диаметр пилота, мм") },
        { QStringLiteral("pilot_length_mm"), QStringLiteral("Длина пилота, мм") },
        { QStringLiteral("countersink_angle_deg"), QStringLiteral("Угол зенковки, град") },
        { QStringLiteral("max_countersink_diameter_mm"), QStringLiteral("Макс. диаметр зенковки, мм") },
        { QStringLiteral("min_diameter_mm"), QStringLiteral("Мин. диаметр, мм") },
        { QStringLiteral("step_increment_mm"), QStringLiteral("Шаг ступени, мм") },
        { QStringLiteral("step_count"), QStringLiteral("Количество ступеней") },
        { QStringLiteral("lead_length_mm"), QStringLiteral("Длина заходной части, мм") },
        { QStringLiteral("reaming_allowance_mm"), QStringLiteral("Припуск на развертывание, мм") },
        { QStringLiteral("reamer_tolerance"), QStringLiteral("Поле допуска") },
        { QStringLiteral("cutting_depth_mm"), QStringLiteral("Глубина обработки, мм") },
        { QStringLiteral("bottom_type"), QStringLiteral("Форма дна") },
        { QStringLiteral("thread_diameter_mm"), QStringLiteral("Диаметр резьбы, мм") },
        { QStringLiteral("thread_pitch_mm"), QStringLiteral("Шаг резьбы, мм") },
        { QStringLiteral("thread_pitch_min_mm"), QStringLiteral("Мин. шаг резьбы, мм") },
        { QStringLiteral("thread_pitch_max_mm"), QStringLiteral("Макс. шаг резьбы, мм") },
        { QStringLiteral("lead_thread_count"), QStringLiteral("Количество заходных ниток") },
        { QStringLiteral("thread_diameter_min_mm"), QStringLiteral("Мин. диаметр резьбы, мм") },
        { QStringLiteral("thread_diameter_max_mm"), QStringLiteral("Макс. диаметр резьбы, мм") },
        { QStringLiteral("thread_length_mm"), QStringLiteral("Длина резьбовой части, мм") },
        { QStringLiteral("nominal_clamping_diameter_mm"), QStringLiteral("Номинальный диаметр зажима, мм") },
        { QStringLiteral("clamping_diameter_min_mm"), QStringLiteral("Мин. диаметр зажима, мм") },
        { QStringLiteral("clamping_diameter_max_mm"), QStringLiteral("Макс. диаметр зажима, мм") },
        { QStringLiteral("collapse_range_mm"), QStringLiteral("Диапазон сжатия, мм") },
        { QStringLiteral("square_size_mm"), QStringLiteral("Размер квадрата, мм") },
        { QStringLiteral("tap_square_size_mm"), QStringLiteral("Размер квадрата под метчик, мм") },
        { QStringLiteral("flutes_count"), QStringLiteral("Количество зубьев (Z)") },
        { QStringLiteral("collet_series"), QStringLiteral("Серия цанги") },
        { QStringLiteral("nut_type"), QStringLiteral("Тип гайки") },
        { QStringLiteral("sealing_capable"), QStringLiteral("Возможна герметизация") },
        { QStringLiteral("torque_capacity_nm"), QStringLiteral("Крутящий момент, Нм") },
        { QStringLiteral("slim_design"), QStringLiteral("Тонкое исполнение") },
        { QStringLiteral("anti_pullout"), QStringLiteral("Защита от вытягивания") },
        { QStringLiteral("set_screw_count"), QStringLiteral("Количество прижимных винтов") },
        { QStringLiteral("drive_key_count"), QStringLiteral("Количество шпонок") },
        { QStringLiteral("drive_key_width_mm"), QStringLiteral("Ширина шпонки, мм") },
        { QStringLiteral("qty_on_stock"), QStringLiteral("Кол-во на складе, шт") },
        { QStringLiteral("qty_in_use"), QStringLiteral("Кол-во в работе, шт") },
        { QStringLiteral("notes"), QStringLiteral("Примечания") },
        { QStringLiteral("image_exists"), QStringLiteral("Изображение") },
        { QStringLiteral("is_deleted"), QStringLiteral("Удалена") },
        { QStringLiteral("deleted_at"), QStringLiteral("Время удаления") },
        { QStringLiteral("application_group"), QStringLiteral("Группа применения ISO") },
        { QStringLiteral("cutting_materials"), QStringLiteral("Обрабатываемые материалы") },
        { QStringLiteral("chipbreaker_code"), QStringLiteral("Код стружколома") },
        { QStringLiteral("coating"), QStringLiteral("Покрытие") },
        { QStringLiteral("internal_external"), QStringLiteral("Применение") },
        { QStringLiteral("shape_code"), QStringLiteral("Код формы") },
        { QStringLiteral("relief_angle_code"), QStringLiteral("Код заднего угла") },
        { QStringLiteral("tolerance_code"), QStringLiteral("Код допуска") },
        { QStringLiteral("size_code"), QStringLiteral("Код размера") },
        { QStringLiteral("thickness_code"), QStringLiteral("Код толщины") },
        { QStringLiteral("nose_radius_code"), QStringLiteral("Код радиуса при вершине") },
        { QStringLiteral("tool_material"), QStringLiteral("Материал инструмента") },
        { QStringLiteral("tool_construction"), QStringLiteral("Конструкция фрезы") },
        { QStringLiteral("mounting_type"), QStringLiteral("Тип крепления/посадки") },
        { QStringLiteral("clamping_system"), QStringLiteral("Система зажима") },
        { QStringLiteral("hand"), QStringLiteral("Исполнение") },
        { QStringLiteral("rotation_direction"), QStringLiteral("Направление вращения") },
        { QStringLiteral("helix_angle_deg"), QStringLiteral("Угол наклона винтовой линии, град") },
        { QStringLiteral("teeth_count"), QStringLiteral("Количество зубьев (Z)") },
        { QStringLiteral("max_ramp_angle_deg"), QStringLiteral("Макс. угол наклонного врезания, град") },
        { QStringLiteral("inserts_milling"), QStringLiteral("Пластины для фрезерования") },
        { QStringLiteral("cutting_width_mm"), QStringLiteral("Ширина реза, мм") },
        { QStringLiteral("max_cut_depth_mm"), QStringLiteral("Макс. глубина реза, мм") },
        { QStringLiteral("cutting_edge_length_mm"), QStringLiteral("Длина режущей кромки, мм") },
        { QStringLiteral("nose_radius_mm"), QStringLiteral("Радиус при вершине, мм") },
        { QStringLiteral("inscribed_circle_mm"), QStringLiteral("Диаметр вписанной окружности, мм") },
        { QStringLiteral("insert_thickness_mm"), QStringLiteral("Толщина пластины, мм") },
        { QStringLiteral("arbor_hole_diameter_mm"), QStringLiteral("Диаметр посадочного отверстия, мм") },
        { QStringLiteral("hub_diameter_mm"), QStringLiteral("Диаметр ступицы, мм") },
        { QStringLiteral("barrel_radius_mm"), QStringLiteral("Радиус бочкообразной части, мм") },
        { QStringLiteral("effective_radius_mm"), QStringLiteral("Эффективный радиус, мм") },
        { QStringLiteral("profile_height_mm"), QStringLiteral("Высота профиля, мм") },
        { QStringLiteral("contact_width_mm"), QStringLiteral("Ширина контакта, мм") },
        { QStringLiteral("head_diameter_mm"), QStringLiteral("Диаметр головки, мм") },
        { QStringLiteral("neck_diameter_mm"), QStringLiteral("Диаметр обнижения, мм") },
        { QStringLiteral("neck_length_mm"), QStringLiteral("Длина обнижения, мм") },
        { QStringLiteral("reach_length_mm"), QStringLiteral("Длина вылета, мм") },
        { QStringLiteral("max_reach_mm"), QStringLiteral("Макс. вылет, мм") },
        { QStringLiteral("undercut_depth_mm"), QStringLiteral("Глубина подрезки, мм") },
        { QStringLiteral("insert_interface_code"), QStringLiteral("Код посадки под пластину") },
        { QStringLiteral("bar_diameter_mm"), QStringLiteral("Диаметр оправки, мм") },
        { QStringLiteral("min_bore_diameter_mm"), QStringLiteral("Мин. диаметр расточки, мм") },
        { QStringLiteral("holder_head_width_mm"), QStringLiteral("Ширина головки державки, мм") },
        { QStringLiteral("iso_code"), QStringLiteral("ISO-код") },
        { QStringLiteral("full_profile"), QStringLiteral("Полный профиль") },
        { QStringLiteral("image_main"), QStringLiteral("Основное изображение") },
        { QStringLiteral("compatible_insert_total_count"), QStringLiteral("Совместимые пластины") },
        { QStringLiteral("compatible_tool_total_count"), QStringLiteral("Совместимый инструмент") },
        { QStringLiteral("created_at"), QStringLiteral("Создана") },
        { QStringLiteral("updated_at"), QStringLiteral("Обновлена") },
    };

    static const QHash<QString, QString> detailsRu = {
        { QStringLiteral("id"), QStringLiteral("Локальный ID") },
        { QStringLiteral("global_id"), QStringLiteral("Глобальный ID") },
        { QStringLiteral("part_number"), QStringLiteral("Обозначение детали") },
        { QStringLiteral("name"), QStringLiteral("Наименование") },
        { QStringLiteral("description"), QStringLiteral("Описание") },
        { QStringLiteral("weight_kg"), QStringLiteral("Масса, кг") },
        { QStringLiteral("length_mm"), QStringLiteral("Длина, мм") },
        { QStringLiteral("width_mm"), QStringLiteral("Ширина, мм") },
        { QStringLiteral("height_mm"), QStringLiteral("Высота, мм") },
        { QStringLiteral("blank_type"), QStringLiteral("Тип заготовки") },
        { QStringLiteral("material"), QStringLiteral("Материал детали") },
        { QStringLiteral("surface_treatment"), QStringLiteral("Покрытие") },
        { QStringLiteral("hardness"), QStringLiteral("Твердость") },
        { QStringLiteral("manufacturer"), QStringLiteral("Производитель") },
        { QStringLiteral("supplier"), QStringLiteral("Поставщик") },
        { QStringLiteral("notes"), QStringLiteral("Примечания") },
        { QStringLiteral("image_preview"), QStringLiteral("Превью изображения") },
        { QStringLiteral("blueprint_details_count"), QStringLiteral("Количество чертежей") },
        { QStringLiteral("tech_process_count"), QStringLiteral("Количество техпроцессов") },
        { QStringLiteral("is_deleted"), QStringLiteral("Удалена") },
        { QStringLiteral("deleted_at"), QStringLiteral("Время удаления") },
        { QStringLiteral("created_at"), QStringLiteral("Создана") },
        { QStringLiteral("updated_at"), QStringLiteral("Обновлена") },
    };

    static const QHash<QString, QString> blueprintDetailsRu = {
        { QStringLiteral("id"), QStringLiteral("Локальный ID") },
        { QStringLiteral("global_id"), QStringLiteral("Глобальный ID записи") },
        { QStringLiteral("detail_id"), QStringLiteral("Локальный ID детали") },
        { QStringLiteral("detail_global_id"), QStringLiteral("Глобальный ID детали") },
        { QStringLiteral("blue_code"), QStringLiteral("Код чертежа") },
        { QStringLiteral("blue_name"), QStringLiteral("Наименование чертежа") },
        { QStringLiteral("revision"), QStringLiteral("Ревизия") },
        { QStringLiteral("blueprint_version_num"), QStringLiteral("Номер версии чертежа") },
        { QStringLiteral("status"), QStringLiteral("Статус") },
        { QStringLiteral("bucket"), QStringLiteral("Хранилище (bucket)") },
        { QStringLiteral("object_key"), QStringLiteral("Ключ объекта") },
        { QStringLiteral("filename_original"), QStringLiteral("Исходное имя файла") },
        { QStringLiteral("mime_type"), QStringLiteral("MIME-тип") },
        { QStringLiteral("size_bytes"), QStringLiteral("Размер файла, байт") },
        { QStringLiteral("effective_from"), QStringLiteral("Действует с") },
        { QStringLiteral("effective_to"), QStringLiteral("Действует до") },
        { QStringLiteral("notes"), QStringLiteral("Примечания") },
        { QStringLiteral("is_deleted"), QStringLiteral("Удалена") },
        { QStringLiteral("deleted_at"), QStringLiteral("Время удаления") },
        { QStringLiteral("created_at"), QStringLiteral("Создана") },
        { QStringLiteral("updated_at"), QStringLiteral("Обновлена") },
    };

    static const QHash<QString, QString> techProcessCatalogRu = {
        { QStringLiteral("id"), QStringLiteral("Локальный ID") },
        { QStringLiteral("global_id"), QStringLiteral("Глобальный ID") },
        { QStringLiteral("detail_id"), QStringLiteral("Локальный ID детали") },
        { QStringLiteral("detail_global_id"), QStringLiteral("Глобальный ID детали") },
        { QStringLiteral("process_code"), QStringLiteral("Код техпроцесса") },
        { QStringLiteral("name"), QStringLiteral("Наименование") },
        { QStringLiteral("process_kind"), QStringLiteral("Вид техпроцесса") },
        { QStringLiteral("status"), QStringLiteral("Статус") },
        { QStringLiteral("notes"), QStringLiteral("Примечания") },
        { QStringLiteral("version_of_process"), QStringLiteral("Количество версий") },
        { QStringLiteral("is_deleted"), QStringLiteral("Удалена") },
        { QStringLiteral("deleted_at"), QStringLiteral("Время удаления") },
        { QStringLiteral("created_at"), QStringLiteral("Создана") },
        { QStringLiteral("updated_at"), QStringLiteral("Обновлена") },
    };

    static const QHash<QString, QString> techProcessVersionsRu = {
        { QStringLiteral("id"), QStringLiteral("Локальный ID") },
        { QStringLiteral("techc_process_id"), QStringLiteral("ID техпроцесса") },
        { QStringLiteral("versionname_num"), QStringLiteral("Номер версии") },
        { QStringLiteral("revision"), QStringLiteral("Ревизия") },
        { QStringLiteral("status"), QStringLiteral("Статус") },
        { QStringLiteral("change_reason"), QStringLiteral("Причина изменения") },
        { QStringLiteral("change_summary"), QStringLiteral("Краткое описание изменения") },
        { QStringLiteral("effective_from"), QStringLiteral("Действует с") },
        { QStringLiteral("effective_to"), QStringLiteral("Действует до") },
        { QStringLiteral("approved_by"), QStringLiteral("Утвердил") },
        { QStringLiteral("approved_at"), QStringLiteral("Дата утверждения") },
        { QStringLiteral("notes"), QStringLiteral("Примечания") },
        { QStringLiteral("is_deleted"), QStringLiteral("Удалена") },
        { QStringLiteral("deleted_at"), QStringLiteral("Время удаления") },
        { QStringLiteral("created_at"), QStringLiteral("Создана") },
        { QStringLiteral("updated_at"), QStringLiteral("Обновлена") },
        { QStringLiteral("file_version_quantity"), QStringLiteral("Количество Файлов в версии")}
    };

    static const QHash<QString, QString> toolInsertCompatibilityRu = {
        { QStringLiteral("id"), QStringLiteral("Локальный ID") },
        { QStringLiteral("tool_global_id"), QStringLiteral("Глобальный ID инструмента/державки") },
        { QStringLiteral("insert_global_id"), QStringLiteral("Глобальный ID пластины") },
        { QStringLiteral("tool_object_type"), QStringLiteral("Тип инструмента") },
        { QStringLiteral("insert_object_type"), QStringLiteral("Тип пластины") },
        { QStringLiteral("insert_role"), QStringLiteral("Роль пластины") },
        { QStringLiteral("seat_code"), QStringLiteral("Код кармана/посадки") },
        { QStringLiteral("positions_count"), QStringLiteral("Количество позиций") },
        { QStringLiteral("is_preferred"), QStringLiteral("Предпочтительная совместимость") },
        { QStringLiteral("compatibility_source"), QStringLiteral("Источник совместимости") },
        { QStringLiteral("notes"), QStringLiteral("Примечания") },
        { QStringLiteral("is_deleted"), QStringLiteral("Удалена") },
        { QStringLiteral("deleted_at"), QStringLiteral("Время удаления") },
        { QStringLiteral("created_at"), QStringLiteral("Создана") },
        { QStringLiteral("updated_at"), QStringLiteral("Обновлена") },
    };

    static const QHash<QString, QString> interfaceCatalogRu = {
        { QStringLiteral("id"), QStringLiteral("Локальный ID") },
        { QStringLiteral("name"), QStringLiteral("Наименование интерфейса") },
        { QStringLiteral("description"), QStringLiteral("Описание") },
        { QStringLiteral("is_deleted"), QStringLiteral("Удалена") },
        { QStringLiteral("deleted_at"), QStringLiteral("Время удаления") },
        { QStringLiteral("created_at"), QStringLiteral("Создана") },
        { QStringLiteral("updated_at"), QStringLiteral("Обновлена") },
    };

    static const QHash<QString, QString> objectInterfaceBindingRu = {
        { QStringLiteral("id"), QStringLiteral("Локальный ID") },
        { QStringLiteral("owner_global_id"), QStringLiteral("Глобальный ID объекта") },
        { QStringLiteral("owner_object_type"), QStringLiteral("Тип объекта") },
        { QStringLiteral("owner_name"), QStringLiteral("Наименование объекта") },
        { QStringLiteral("interface_id"), QStringLiteral("Локальный ID интерфейса") },
        { QStringLiteral("interface_name"), QStringLiteral("Наименование интерфейса") },
        { QStringLiteral("role"), QStringLiteral("Роль интерфейса") },
        { QStringLiteral("is_primary"), QStringLiteral("Основной") },
        { QStringLiteral("notes"), QStringLiteral("Примечания") },
        { QStringLiteral("is_deleted"), QStringLiteral("Удалена") },
        { QStringLiteral("deleted_at"), QStringLiteral("Время удаления") },
        { QStringLiteral("created_at"), QStringLiteral("Создана") },
        { QStringLiteral("updated_at"), QStringLiteral("Обновлена") },
    };

    const QHash<QString, QString> *ruMap = nullptr;
    if (normalizedTableName == QStringLiteral("tool_insert_compatibility_catalog")) {
        ruMap = &toolInsertCompatibilityRu;
    } else if (normalizedTableName == QStringLiteral("interface_catalog")) {
        ruMap = &interfaceCatalogRu;
    } else if (normalizedTableName == QStringLiteral("object_interface_binding")) {
        ruMap = &objectInterfaceBindingRu;
    } else if (isKnownInstrumentTableName(normalizedTableName)) {
        ruMap = &millingRu;
    } else if (normalizedTableName == QStringLiteral("details_catalog")) {
        ruMap = &detailsRu;
    } else if (normalizedTableName == QStringLiteral("blueprint_details")) {
        ruMap = &blueprintDetailsRu;
    } else if (normalizedTableName == QStringLiteral("tech_process_catalog")) {
        ruMap = &techProcessCatalogRu;
    } else if (normalizedTableName == QStringLiteral("tech_process_versions")) {
        ruMap = &techProcessVersionsRu;
    }

    if (ruMap == nullptr) {
        return dbName;
    }

    const auto it = ruMap->constFind(key);
    return (it == ruMap->cend()) ? dbName : *it;
}

} // namespace

TableFillerConnector::TableFillerConnector(QObject *parent)
    : QObject(parent),
      serverBaseUrl(buildServerBaseUrl()),
      networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    token = settings.value(TOKEN_KEY).toString();
}


TableFillerConnector::TableFillerConnector(QString serverBaseUrl,QObject *parent)
    : QObject(parent),
      serverBaseUrl(std::move(serverBaseUrl)),
      networkManager(new QNetworkAccessManager(this))
{
    QSettings settings("App", "Client");
    token = settings.value(TOKEN_KEY).toString();
}

TableFillerConnector::~TableFillerConnector()
{

}

void TableFillerConnector::requestDataAboutTable(int nodeId, quint64 requestSeq)
{
    if (networkManager == nullptr) {
        networkManager = new QNetworkAccessManager(this);
    }
    QNetworkRequest request(QUrl(serverBaseUrl + "/table/get"));
    request.setRawHeader("token", token.toUtf8());
    request.setRawHeader("nodeId", QByteArray::number(nodeId));

    const quint64 requestGeneration = ++m_requestGeneration;
    QNetworkReply *reply = networkManager->get(request);
    reply->setProperty("requestSeq", QVariant::fromValue(requestSeq));
    reply->setProperty("nodeId", nodeId);
    reply->setProperty("requestGeneration", QVariant::fromValue(requestGeneration));

    connect(reply, &QNetworkReply::finished, this, &TableFillerConnector::ReplyAboutTable);
}

void TableFillerConnector::ReplyAboutTable()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (reply == nullptr) {
        emit tableColumnsError(QStringLiteral("internal: sender is not QNetworkReply"));
        return;
    }

    auto cleanup = [&]() { reply->deleteLater(); };

    const quint64 requestGeneration = reply->property("requestGeneration").toULongLong();
    if (requestGeneration != m_requestGeneration) {
        // Устаревший ответ/ошибка по ранее запрошенной структуре.
        cleanup();
        return;
    }
    const int requestedNodeId = reply->property("nodeId").toInt();

    if (reply->error() != QNetworkReply::NoError) {
        emit tableColumnsError(QStringLiteral("network: %1").arg(reply->errorString()));
        cleanup();
        return;
    }

    const QByteArray payload = reply->readAll();
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        emit tableColumnsError(QStringLiteral("json: parse error (%1) at %2")
                                    .arg(parseErr.errorString())
                                    .arg(parseErr.offset));
        cleanup();
        return;
    }

    //JsonFileLogger::write(doc, QStringLiteral("TableFillerConnector_reply"));

    const QJsonObject root = doc.object();
    const bool ok = root.value(QStringLiteral("ok")).toBool(false);
    if (!ok) {
        emit tableColumnsError(QStringLiteral("server: ok=false"));
        cleanup();
        return;
    }

    const QJsonValue dataV = root.value(QStringLiteral("data"));
    if (!dataV.isObject()) {
        emit tableColumnsError(QStringLiteral("json: data is not object"));
        cleanup();
        return;
    }

    const QJsonObject data = dataV.toObject();
    const int responseNodeId = data.value(QStringLiteral("nodeId")).toInt(-1);
    if (responseNodeId > 0 && requestedNodeId > 0 && responseNodeId != requestedNodeId) {
        emit tableColumnsError(
            QStringLiteral("nodeId mismatch: requested=%1, response=%2")
                .arg(requestedNodeId)
                .arg(responseNodeId)
        );
        cleanup();
        return;
    }
    const int nodeId = responseNodeId > 0 ? responseNodeId : requestedNodeId;
    const QString table = data.value(QStringLiteral("table")).toString();

    const QJsonValue colsV = data.value(QStringLiteral("columns"));
    if (!colsV.isArray()) {
        emit tableColumnsError(QStringLiteral("json: columns is not array"));
        cleanup();
        return;
    }

    const QJsonArray colsA = colsV.toArray();
    QVector<ColumnDescriptor> columns;
    columns.reserve(colsA.size());

    for (const auto &colV : colsA) {
        if (!colV.isObject()) {
            continue;
        }
        const QJsonObject colO = colV.toObject();
        const QString dbName = colO.value(QStringLiteral("name")).toString();
        /*
        if(dbName == QStringLiteral("id")) {
            continue;
        }
        */
        if(dbName == QStringLiteral("image_link_small") || dbName == QStringLiteral("image_small")) {
            continue;
        }
        const QString dbType = colO.value(QStringLiteral("type")).toString(); // Postgres data_type

        ColumnDescriptor d;
        d.dbName = dbName;  // Сохраняем исходное имя из DB
        d.title = displayTitleForColumn(table, dbName);
        // Сервер отдаёт булево: true если поле допускает NULL.
        // По умолчанию (если ключа нет) считаем nullable, чтобы не ужесточать поведение клиента.
        d.isNullable = colO.value(QStringLiteral("is_nullable")).toBool(true);

        // Приоритет важен: более специфичные префиксы должны проверяться раньше.
        if (dbName.startsWith(QStringLiteral("image_link_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::Image;
        } else if (dbName.startsWith(QStringLiteral("file_link_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::FileWithLink;
        } else if (dbName.startsWith(QStringLiteral("image_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::Image;
        } else if (dbName.startsWith(QStringLiteral("file_version_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::File;
        } else if (dbName.startsWith(QStringLiteral("folder_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::Folder;
        } else if (dbName.startsWith(QStringLiteral("link_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::Link;
        } else if (dbName.startsWith(QStringLiteral("delegate_butn"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::ButtonDelegate;
        } else if (dbName == QStringLiteral("compatible_insert_total_count")
                   || dbName == QStringLiteral("compatible_tool_total_count")) {
            d.type = TableColumnType::CustomDelegate;
        } else if (dbName.startsWith(QStringLiteral("delegate_custom"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::CustomDelegate;
        } else if (dbName.startsWith(QStringLiteral("blueprint_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::Blueprint;
        } else if (dbName.startsWith(QStringLiteral("tech_process_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::TechProcess;
        } else if (dbName.startsWith(QStringLiteral("version_"), Qt::CaseInsensitive)) {
            d.type = TableColumnType::Version;
        } else {
            const QString t = dbType.toLower();
            if (t == QStringLiteral("smallint") || t == QStringLiteral("integer") || t == QStringLiteral("bigint")) {
                d.type = TableColumnType::Integer;
            } else if (t == QStringLiteral("numeric") || t == QStringLiteral("real") || t == QStringLiteral("double precision")) {
                d.type = TableColumnType::Double;
            } else if (t == QStringLiteral("date") || t.startsWith(QStringLiteral("timestamp")) || t.startsWith(QStringLiteral("time"))) {
                d.type = TableColumnType::Date;
            } else if (t == QStringLiteral("boolean")) {
                d.type = TableColumnType::Boolean;
            } else {
                d.type = TableColumnType::String;
            }
        }

        columns.push_back(std::move(d));
    }

    /*
    if (!hasGlobalId) {
        ColumnDescriptor d;
        d.dbName = QStringLiteral("global_id");
        d.title = displayTitleForColumn(table, d.dbName);
        d.type = TableColumnType::Integer;
        d.isNullable = true;
        columns.push_back(std::move(d));
    }
*/
     const quint64 requestSeq = reply->property("requestSeq").toULongLong();
    emit tableColumnsReceived(nodeId, table, columns, requestSeq);
    cleanup();
}
