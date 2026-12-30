#include "Domain/ClientValueValidation.h"

#include "Domain/CutterTypeRegistry.h"

#include <QHash>
#include <QMetaType>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>

#include <cmath>
#include <limits>

namespace {

enum class LowerBoundMode
{
    None,
    NonNegative,
    Positive
};

enum class EnumRuleKind
{
    None,
    ChoiceRegistry,
    TableTypeRegistry
};

struct FieldRule
{
    bool required = false;
    LowerBoundMode integerLowerBound = LowerBoundMode::None;
    LowerBoundMode doubleLowerBound = LowerBoundMode::None;
    int scale = -1;
    EnumRuleKind enumRule = EnumRuleKind::None;
    bool softSqlPatternCheck = false;
};

QString normalizeDbToken(QString value)
{
    return value.trimmed().toLower();
}

QString normalizeChoiceToken(QString value)
{
    return value.trimmed().toCaseFolded();
}

QString normalizeRuleTableName(QString tableName)
{
    QString normalized = tableName.trimmed().toLower();
    if (normalized.contains(QStringLiteral("."))) {
        normalized = normalized.section(QStringLiteral("."), -1);
    }

    for (const CutterTypeRegistryEntry &entry : cutterTypeRegistryEntries()) {
        if (normalizeDbToken(entry.tableName) == normalized
            || normalizeDbToken(entry.baseTableName) == normalized) {
            return normalizeDbToken(entry.baseTableName);
        }
    }

    return normalized;
}

bool isSupportedInstrumentTable(const QString &normalizedTableName)
{
    return normalizedTableName == QStringLiteral("drilling_tool_catalog")
        || normalizedTableName == QStringLiteral("reamer_tool_catalog")
        || normalizedTableName == QStringLiteral("countersink_tool_catalog")
        || normalizedTableName == QStringLiteral("counterbore_tool_catalog")
        || normalizedTableName == QStringLiteral("tap_tool_catalog")
        || normalizedTableName == QStringLiteral("thread_milling_tool_catalog")
        || normalizedTableName == QStringLiteral("turning_holder_catalog")
        || normalizedTableName == QStringLiteral("turning_insert_catalog")
        || normalizedTableName == QStringLiteral("milling_insert_catalog")
        || normalizedTableName == QStringLiteral("thread_mill_insert_catalog")
        || normalizedTableName == QStringLiteral("drilling_insert_catalog")
        || normalizedTableName == QStringLiteral("spindle_tool_holder_catalog")
        || normalizedTableName == QStringLiteral("spindle_collet_catalog")
        || normalizedTableName == QStringLiteral("spindle_arbor_catalog")
        || normalizedTableName == QStringLiteral("spindle_adapter_catalog")
        || normalizedTableName == QStringLiteral("special_milling_tool_catalog")
        || normalizedTableName == QStringLiteral("milling_tool_catalog");
}

FieldRule positiveIntegerRule()
{
    FieldRule rule;
    rule.integerLowerBound = LowerBoundMode::Positive;
    return rule;
}

FieldRule nonNegativeIntegerRule()
{
    FieldRule rule;
    rule.integerLowerBound = LowerBoundMode::NonNegative;
    return rule;
}

FieldRule positiveDoubleRule()
{
    FieldRule rule;
    rule.doubleLowerBound = LowerBoundMode::Positive;
    rule.scale = 3;
    return rule;
}

FieldRule nonNegativeDoubleRule()
{
    FieldRule rule;
    rule.doubleLowerBound = LowerBoundMode::NonNegative;
    rule.scale = 3;
    return rule;
}

FieldRule scaledDoubleRule()
{
    FieldRule rule;
    rule.scale = 3;
    return rule;
}

FieldRule requiredChoiceRule(const EnumRuleKind kind)
{
    FieldRule rule;
    rule.required = true;
    rule.enumRule = kind;
    return rule;
}

FieldRule optionalChoiceRule(const EnumRuleKind kind)
{
    FieldRule rule;
    rule.enumRule = kind;
    return rule;
}

FieldRule requiredTextRule()
{
    FieldRule rule;
    rule.required = true;
    return rule;
}

QHash<QString, FieldRule> buildDrillingRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("drill_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("tool_construction"), requiredChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("mounting_type"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("rotation_direction"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("flute_count"), positiveIntegerRule());
    rules.insert(QStringLiteral("step_count"), positiveIntegerRule());
    rules.insert(QStringLiteral("shank_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("flute_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("point_angle_deg"), positiveDoubleRule());
    rules.insert(QStringLiteral("helix_angle_deg"), positiveDoubleRule());
    rules.insert(QStringLiteral("max_drilling_depth_xd"), positiveDoubleRule());
    rules.insert(QStringLiteral("pilot_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("pilot_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("countersink_angle_deg"), positiveDoubleRule());
    rules.insert(QStringLiteral("min_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("step_increment_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("neck_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("neck_length_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildSpecialMillingRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("cutter_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("tool_construction"), requiredChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("mounting_type"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("rotation_direction"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("teeth_count"), positiveIntegerRule());
    rules.insert(QStringLiteral("corner_radius_mm"), nonNegativeDoubleRule());
    rules.insert(QStringLiteral("shank_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("flute_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("taper_angle_deg"), positiveDoubleRule());
    rules.insert(QStringLiteral("max_ramp_angle_deg"), positiveDoubleRule());
    rules.insert(QStringLiteral("helix_angle_deg"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_width_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("arbor_hole_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("hub_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("barrel_radius_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("effective_radius_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("profile_height_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("contact_width_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("head_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("neck_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("neck_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("reach_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("undercut_depth_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildMillingRules()
{
    QHash<QString, FieldRule> rules;

    rules.insert(QStringLiteral("cutter_type"), requiredTextRule());
    rules.insert(QStringLiteral("tool_construction"), requiredTextRule());
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("corner_radius_mm"), scaledDoubleRule());
    rules.insert(QStringLiteral("shank_diameter_mm"), scaledDoubleRule());
    rules.insert(QStringLiteral("overall_length_mm"), scaledDoubleRule());
    rules.insert(QStringLiteral("cutting_diameter_mm"), scaledDoubleRule());
    rules.insert(QStringLiteral("flute_length_mm"), scaledDoubleRule());
    rules.insert(QStringLiteral("taper_angle_deg"), scaledDoubleRule());
    rules.insert(QStringLiteral("max_ramp_angle_deg"), scaledDoubleRule());
    rules.insert(QStringLiteral("helix_angle_deg"), scaledDoubleRule());
    rules.insert(QStringLiteral("neck_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("neck_length_mm"), positiveDoubleRule());

    return rules;
}

QHash<QString, FieldRule> buildReamerRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("name"), requiredTextRule());
    rules.insert(QStringLiteral("reamer_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("reamer_profile"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("flute_type"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("mounting_type"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("rotation_direction"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("tooth_count"), positiveIntegerRule());
    rules.insert(QStringLiteral("shank_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("flute_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("lead_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("reaming_allowance_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("neck_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("neck_length_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildCountersinkRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("name"), requiredTextRule());
    rules.insert(QStringLiteral("countersink_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("mounting_type"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("rotation_direction"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("flute_count"), positiveIntegerRule());
    rules.insert(QStringLiteral("shank_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("flute_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("countersink_angle_deg"), positiveDoubleRule());
    rules.insert(QStringLiteral("pilot_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("pilot_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("max_countersink_diameter_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildCounterboreRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("name"), requiredTextRule());
    rules.insert(QStringLiteral("counterbore_type"), requiredChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("mounting_type"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("rotation_direction"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("flute_count"), positiveIntegerRule());
    rules.insert(QStringLiteral("shank_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("flute_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("pilot_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("pilot_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_depth_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildTapRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("name"), requiredTextRule());
    rules.insert(QStringLiteral("tap_type"), requiredChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_standard_family"), requiredChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_designation"), requiredTextRule());
    rules.insert(QStringLiteral("hole_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("thread_form"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_direction"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("flute_type"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("mounting_type"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("rotation_direction"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("lead_thread_count"), positiveIntegerRule());
    rules.insert(QStringLiteral("shank_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("flute_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_pitch_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("square_size_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildThreadMillingRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("thread_mill_type"), requiredChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("tool_construction"), requiredChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_standard_family"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_profile"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_form"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_direction"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("mounting_type"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("rotation_direction"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("internal_external"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("teeth_count"), positiveIntegerRule());
    rules.insert(QStringLiteral("shank_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("flute_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("neck_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("neck_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("reach_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("helix_angle_deg"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_pitch_min_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_pitch_max_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_diameter_min_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_diameter_max_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_length_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildTurningHolderRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("holder_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("mounting_type"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("clamping_system"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("hand"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("internal_external"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("overhang_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("shank_height_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("shank_width_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("shank_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("approach_angle_deg"), positiveDoubleRule());
    rules.insert(QStringLiteral("bar_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("min_bore_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("max_reach_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_width_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("max_cut_depth_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("holder_head_width_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildSpindleToolHolderRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("holder_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("set_screw_count"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("max_rpm"), positiveDoubleRule());
    rules.insert(QStringLiteral("runout_um"), nonNegativeDoubleRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("gauge_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("body_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("clamping_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("nominal_clamping_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("clamping_diameter_min_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("clamping_diameter_max_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("torque_capacity_nm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildSpindleColletRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("collet_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("body_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("clamping_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("nominal_clamping_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("clamping_diameter_min_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("clamping_diameter_max_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("collapse_range_mm"), nonNegativeDoubleRule());
    rules.insert(QStringLiteral("tap_square_size_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildSpindleArborRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("arbor_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("drive_key_count"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("body_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("mounting_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("arbor_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("pilot_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("pilot_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("drive_key_width_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildSpindleAdapterRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("adapter_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("max_rpm"), positiveDoubleRule());
    rules.insert(QStringLiteral("runout_um"), nonNegativeDoubleRule());
    rules.insert(QStringLiteral("overall_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("gauge_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("body_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("extension_length_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildTurningInsertRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("insert_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("application_group"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("internal_external"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_profile"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("inscribed_circle_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("insert_thickness_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_edge_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("nose_radius_mm"), nonNegativeDoubleRule());
    rules.insert(QStringLiteral("cutting_width_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("max_cut_depth_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_pitch_min_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_pitch_max_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildMillingInsertRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("insert_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("application_group"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("inscribed_circle_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("insert_thickness_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_edge_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("nose_radius_mm"), nonNegativeDoubleRule());
    rules.insert(QStringLiteral("cutting_width_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("max_cut_depth_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildDrillingInsertRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("insert_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("application_group"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("rotation_direction"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("inscribed_circle_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("insert_thickness_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_edge_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("nose_radius_mm"), nonNegativeDoubleRule());
    rules.insert(QStringLiteral("cutting_width_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("max_cut_depth_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("point_angle_deg"), positiveDoubleRule());
    rules.insert(QStringLiteral("helix_angle_deg"), positiveDoubleRule());
    rules.insert(QStringLiteral("flute_count"), positiveIntegerRule());
    rules.insert(QStringLiteral("max_drilling_depth_xd"), positiveDoubleRule());
    rules.insert(QStringLiteral("pilot_diameter_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("pilot_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("countersink_angle_deg"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildThreadMillInsertRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("insert_type"), requiredChoiceRule(EnumRuleKind::TableTypeRegistry));
    rules.insert(QStringLiteral("application_group"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_standard_family"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_profile"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_form"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("thread_direction"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("internal_external"), optionalChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("qty_on_stock"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("qty_in_use"), nonNegativeIntegerRule());
    rules.insert(QStringLiteral("inscribed_circle_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("insert_thickness_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("cutting_edge_length_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("nose_radius_mm"), nonNegativeDoubleRule());
    rules.insert(QStringLiteral("cutting_width_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("max_cut_depth_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_pitch_min_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_pitch_max_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_diameter_min_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_diameter_max_mm"), positiveDoubleRule());
    rules.insert(QStringLiteral("thread_length_mm"), positiveDoubleRule());
    return rules;
}

QHash<QString, FieldRule> buildInterfaceCatalogRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("name"), requiredTextRule());
    return rules;
}

QHash<QString, FieldRule> buildObjectInterfaceBindingRules()
{
    QHash<QString, FieldRule> rules;
    rules.insert(QStringLiteral("owner_global_id"), positiveIntegerRule());
    rules.insert(QStringLiteral("owner_object_type"), requiredChoiceRule(EnumRuleKind::ChoiceRegistry));
    rules.insert(QStringLiteral("interface_id"), positiveIntegerRule());
    rules.insert(QStringLiteral("role"), requiredChoiceRule(EnumRuleKind::ChoiceRegistry));
    return rules;
}

const QHash<QString, QHash<QString, FieldRule>> kRulesByTable = []() {
    QHash<QString, QHash<QString, FieldRule>> rules;
    rules.insert(QStringLiteral("drilling_tool_catalog"), buildDrillingRules());
    rules.insert(QStringLiteral("reamer_tool_catalog"), buildReamerRules());
    rules.insert(QStringLiteral("countersink_tool_catalog"), buildCountersinkRules());
    rules.insert(QStringLiteral("counterbore_tool_catalog"), buildCounterboreRules());
    rules.insert(QStringLiteral("tap_tool_catalog"), buildTapRules());
    rules.insert(QStringLiteral("thread_milling_tool_catalog"), buildThreadMillingRules());
    rules.insert(QStringLiteral("turning_holder_catalog"), buildTurningHolderRules());
    rules.insert(QStringLiteral("spindle_tool_holder_catalog"), buildSpindleToolHolderRules());
    rules.insert(QStringLiteral("spindle_collet_catalog"), buildSpindleColletRules());
    rules.insert(QStringLiteral("spindle_arbor_catalog"), buildSpindleArborRules());
    rules.insert(QStringLiteral("spindle_adapter_catalog"), buildSpindleAdapterRules());
    rules.insert(QStringLiteral("turning_insert_catalog"), buildTurningInsertRules());
    rules.insert(QStringLiteral("milling_insert_catalog"), buildMillingInsertRules());
    rules.insert(QStringLiteral("thread_mill_insert_catalog"), buildThreadMillInsertRules());
    rules.insert(QStringLiteral("drilling_insert_catalog"), buildDrillingInsertRules());
    rules.insert(QStringLiteral("special_milling_tool_catalog"), buildSpecialMillingRules());
    rules.insert(QStringLiteral("milling_tool_catalog"), buildMillingRules());
    rules.insert(QStringLiteral("interface_catalog"), buildInterfaceCatalogRules());
    rules.insert(QStringLiteral("object_interface_binding"), buildObjectInterfaceBindingRules());
    return rules;
}();

ValidationResult makeSuccess(const std::optional<QVariant> &normalizedValue = std::nullopt)
{
    ValidationResult result;
    result.ok = true;
    result.normalizedValue = normalizedValue;
    return result;
}

ValidationResult makeFailure(const QString &message)
{
    ValidationResult result;
    result.ok = false;
    result.message = message;
    return result;
}

QStringList collectAllowedLabels(const QVector<ChoiceOptionEntry> &options)
{
    QStringList labels;
    QSet<QString> seen;

    for (const ChoiceOptionEntry &option : options) {
        const QString label = option.titleRu.trimmed().isEmpty()
                                  ? option.canonicalValue.trimmed()
                                  : option.titleRu.trimmed();
        const QString normalizedLabel = normalizeChoiceToken(label);
        if (normalizedLabel.isEmpty() || seen.contains(normalizedLabel)) {
            continue;
        }
        labels.push_back(label);
        seen.insert(normalizedLabel);
    }

    return labels;
}

QVector<ChoiceOptionEntry> resolveAllowedChoices(
    const ValidationContext &context,
    const QString &normalizedTableName,
    const FieldRule &rule)
{
    if (rule.enumRule == EnumRuleKind::None) {
        return {};
    }

    return singleChoiceOptionsForField(context.dbName, context.currentNodeId, normalizedTableName);
}

bool isIntegerTypeId(const int typeId)
{
    return typeId == QMetaType::Int
        || typeId == QMetaType::UInt
        || typeId == QMetaType::LongLong
        || typeId == QMetaType::ULongLong
        || typeId == QMetaType::Short
        || typeId == QMetaType::UShort
        || typeId == QMetaType::Char
        || typeId == QMetaType::SChar
        || typeId == QMetaType::UChar;
}

std::optional<qint64> tryParseStrictInteger(const QVariant &value)
{
    const int typeId = value.typeId();
    if (isIntegerTypeId(typeId)) {
        bool ok = false;
        const qint64 parsed = value.toLongLong(&ok);
        if (ok) {
            return parsed;
        }
        return std::nullopt;
    }

    if (typeId == QMetaType::Double || typeId == QMetaType::Float) {
        bool ok = false;
        const double parsed = value.toDouble(&ok);
        if (!ok || !std::isfinite(parsed) || std::round(parsed) != parsed) {
            return std::nullopt;
        }
        if (parsed < static_cast<double>(std::numeric_limits<qint64>::lowest())
            || parsed > static_cast<double>(std::numeric_limits<qint64>::max())) {
            return std::nullopt;
        }
        return static_cast<qint64>(parsed);
    }

    if (typeId == QMetaType::QString) {
        static const QRegularExpression kIntegerPattern(QStringLiteral(R"(^-?\d+$)"));
        const QString text = value.toString().trimmed();
        if (!kIntegerPattern.match(text).hasMatch()) {
            return std::nullopt;
        }

        bool ok = false;
        const qint64 parsed = text.toLongLong(&ok);
        if (ok) {
            return parsed;
        }
    }

    bool ok = false;
    const qint64 parsed = value.toLongLong(&ok);
    if (!ok) {
        return std::nullopt;
    }
    return parsed;
}

bool violatesLowerBound(const qint64 value, const LowerBoundMode mode)
{
    switch (mode) {
    case LowerBoundMode::None:
        return false;
    case LowerBoundMode::NonNegative:
        return value < 0;
    case LowerBoundMode::Positive:
        return value <= 0;
    }
    return false;
}

bool violatesLowerBound(const double value, const LowerBoundMode mode)
{
    switch (mode) {
    case LowerBoundMode::None:
        return false;
    case LowerBoundMode::NonNegative:
        return value < 0.0;
    case LowerBoundMode::Positive:
        return value <= 0.0;
    }
    return false;
}

QString lowerBoundMessage(const LowerBoundMode mode)
{
    switch (mode) {
    case LowerBoundMode::None:
        return QString();
    case LowerBoundMode::NonNegative:
        return QStringLiteral("Значение должно быть больше или равно 0.");
    case LowerBoundMode::Positive:
        return QStringLiteral("Значение должно быть больше 0.");
    }
    return QString();
}

double roundToScale(const double value, const int scale)
{
    if (scale < 0) {
        return value;
    }

    const double factor = std::pow(10.0, static_cast<double>(scale));
    return std::round(value * factor) / factor;
}

bool containsSuspiciousSqlPattern(const QString &text)
{
    const QString folded = text.toCaseFolded();
    static const QStringList kRawTokens = {
        QStringLiteral("--"),
        QStringLiteral("/*"),
        QStringLiteral("*/"),
        QStringLiteral(";")
    };

    for (const QString &token : kRawTokens) {
        if (folded.contains(token)) {
            return true;
        }
    }

    static const QRegularExpression kSqlPhrasePattern(
        QStringLiteral(
            R"((\bunion\s+all\s+select\b)|(\bunion\s+select\b)|(\bdrop\s+table\b)|(\bdelete\s+from\b)|(\binsert\s+into\b)|(\bupdate\s+\w+\s+set\b)|(\bor\s+1\s*=\s*1\b)|(\bxp_[a-z0-9_]+\b))"),
        QRegularExpression::CaseInsensitiveOption);

    return kSqlPhrasePattern.match(text).hasMatch();
}

FieldRule resolveRule(const QString &normalizedTableName, const QString &normalizedDbName)
{
    const auto tableIt = kRulesByTable.constFind(normalizedTableName);
    if (tableIt == kRulesByTable.cend()) {
        return {};
    }

    const auto fieldIt = tableIt->constFind(normalizedDbName);
    return (fieldIt == tableIt->cend()) ? FieldRule{} : *fieldIt;
}

ValidationResult validateStringValue(
    const ValidationContext &context,
    const QString &normalizedTableName,
    const FieldRule &rule,
    const QVariant &value)
{
    const QString trimmedText = value.toString().trimmed();
    if (rule.required && trimmedText.isEmpty()) {
        return makeFailure(QStringLiteral("Поле обязательно для заполнения."));
    }

    if (rule.enumRule != EnumRuleKind::None) {
        const QVector<ChoiceOptionEntry> options = resolveAllowedChoices(context, normalizedTableName, rule);
        if (options.isEmpty()) {
            return makeFailure(QStringLiteral("Не удалось определить допустимые значения для поля."));
        }

        const QString canonicalValue = canonicalChoiceValueForField(
            context.dbName,
            trimmedText,
            context.currentNodeId,
            normalizedTableName);
        const QString normalizedCanonical = normalizeChoiceToken(canonicalValue);
        bool allowed = false;
        for (const ChoiceOptionEntry &option : options) {
            if (normalizeChoiceToken(option.canonicalValue) == normalizedCanonical) {
                allowed = true;
                break;
            }
        }

        if (!allowed) {
            const QString allowedValues = collectAllowedLabels(options).join(QStringLiteral(", "));
            return makeFailure(
                allowedValues.isEmpty()
                    ? QStringLiteral("Значение не входит в допустимый список.")
                    : QStringLiteral("Значение не входит в допустимый список. Допустимые значения: %1.")
                          .arg(allowedValues));
        }

        return makeSuccess(QVariant::fromValue(canonicalValue.trimmed()));
    }

    if (rule.softSqlPatternCheck && !trimmedText.isEmpty() && containsSuspiciousSqlPattern(trimmedText)) {
        return makeFailure(
            QStringLiteral("Строка содержит подозрительные SQL-конструкции. Уберите комментарии, ';' и SQL-ключевые фразы."));
    }

    return makeSuccess(QVariant::fromValue(trimmedText));
}

ValidationResult validateIntegerValue(const FieldRule &rule, const QVariant &value)
{
    const auto parsed = tryParseStrictInteger(value);
    if (!parsed.has_value()) {
        return makeFailure(QStringLiteral("Ожидалось целое число."));
    }

    if (violatesLowerBound(*parsed, rule.integerLowerBound)) {
        return makeFailure(lowerBoundMessage(rule.integerLowerBound));
    }

    return makeSuccess(QVariant::fromValue(*parsed));
}

ValidationResult validateDoubleValue(const FieldRule &rule, const QVariant &value)
{
    bool ok = false;
    double parsed = value.toDouble(&ok);
    if (!ok || !std::isfinite(parsed)) {
        return makeFailure(QStringLiteral("Ожидалось число."));
    }

    parsed = roundToScale(parsed, rule.scale);
    if (violatesLowerBound(parsed, rule.doubleLowerBound)) {
        return makeFailure(lowerBoundMessage(rule.doubleLowerBound));
    }

    return makeSuccess(QVariant::fromValue(parsed));
}

} // namespace

ValidationResult validateAndNormalize(const ValidationContext &context, const QVariant &value, const bool isNull)
{
    const QString normalizedTableName = normalizeRuleTableName(context.table);
    const QString normalizedDbName = normalizeDbToken(context.dbName);

    FieldRule rule = resolveRule(normalizedTableName, normalizedDbName);
    const bool shouldApplyDefaultStringSqlFilter =
        isSupportedInstrumentTable(normalizedTableName)
        && context.type == TableColumnType::String
        && rule.enumRule == EnumRuleKind::None
        && !rule.softSqlPatternCheck;

    if (shouldApplyDefaultStringSqlFilter) {
        rule.softSqlPatternCheck = true;
    }

    const bool hasStringSpecificValidation =
        rule.required || rule.enumRule != EnumRuleKind::None || rule.softSqlPatternCheck;

    const bool isEffectivelyNull = isNull || !value.isValid() || value.isNull();
    if (isEffectivelyNull) {
        if (!context.isNullable || rule.required) {
            return makeFailure(QStringLiteral("Поле обязательно для заполнения."));
        }
        return makeSuccess();
    }

    switch (context.type) {
    case TableColumnType::String:
    case TableColumnType::Folder:
    case TableColumnType::Link:
    case TableColumnType::FileWithLink:
        if (!hasStringSpecificValidation) {
            return makeSuccess(value);
        }
        return validateStringValue(context, normalizedTableName, rule, value);

    case TableColumnType::Integer:
        return validateIntegerValue(rule, value);

    case TableColumnType::Double:
        return validateDoubleValue(rule, value);

    case TableColumnType::Boolean:
    case TableColumnType::Date:
    case TableColumnType::Image:
    case TableColumnType::File:
    case TableColumnType::ButtonDelegate:
    case TableColumnType::CustomDelegate:
    case TableColumnType::Blueprint:
    case TableColumnType::TechProcess:
    case TableColumnType::Version:
        return makeSuccess(value);
    }

    return makeSuccess(value);
}
