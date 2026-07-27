#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using ComponentTypeId = std::uint32_t;
using ComponentFieldId = std::uint32_t;

enum class ReflectedDataType { Boolean, Integer, Number, String, Vector2, Vector3, Vector4, Entity, AssetGuid, Enumeration, Object };
enum class SerializationPolicy { Persist, RuntimeOnly, Deprecated };
enum class EditorWidgetPolicy { Automatic, Hidden, Checkbox, Drag, Slider, Color, AssetPicker, EntityPicker, Multiline };

struct ComponentFieldMetadata
{
    ComponentFieldId id = 0;
    std::string name;
    std::string displayName;
    ReflectedDataType dataType = ReflectedDataType::Object;
    std::string defaultValue;
    double minimum = 0.0;
    double maximum = 0.0;
    double step = 0.0;
    std::string units;
    SerializationPolicy serialization = SerializationPolicy::Persist;
    EditorWidgetPolicy widget = EditorWidgetPolicy::Automatic;
    bool luaReadable = false;
    bool luaWritable = false;
    bool graphEligible = false;
    std::uint32_t versionIntroduced = 1;
    std::uint32_t versionDeprecated = 0;
};

struct ComponentMetadata
{
    ComponentTypeId id = 0;
    std::string stableGuid;
    std::string displayName;
    std::string category = "General";
    std::uint32_t schemaVersion = 1;
    bool serializable = true;
    bool scriptExposed = false;
    bool graphExposed = false;
    std::vector<ComponentFieldMetadata> fields;
};

inline ComponentFieldId HashComponentFieldName(const std::string_view componentName, const std::string_view fieldName)
{
    std::uint32_t hash = 2166136261u;
    for (const char ch : componentName) { hash ^= static_cast<unsigned char>(ch); hash *= 16777619u; }
    hash ^= static_cast<unsigned char>('.'); hash *= 16777619u;
    for (const char ch : fieldName) { hash ^= static_cast<unsigned char>(ch); hash *= 16777619u; }
    return hash == 0 ? 1 : hash;
}

inline std::string MakeStableComponentGuid(const std::string_view name)
{
    std::uint64_t high = 14695981039346656037ull;
    std::uint64_t low = 1099511628211ull;
    for (const char ch : name)
    {
        const auto byte = static_cast<unsigned char>(ch);
        high = (high ^ byte) * 1099511628211ull;
        low = (low ^ byte) * 14695981039346656037ull;
    }
    constexpr char digits[] = "0123456789abcdef";
    std::string result(36, '0');
    result[8] = '-'; result[13] = '-'; result[18] = '-'; result[23] = '-';
    std::uint64_t values[] = { high, low };
    std::size_t valueIndex = 0; int shift = 60;
    for (char& output : result)
    {
        if (output == '-') continue;
        output = digits[(values[valueIndex] >> shift) & 0x0f];
        shift -= 4;
        if (shift < 0) { ++valueIndex; shift = 60; }
    }
    return result;
}

inline ComponentTypeId HashComponentTypeName(const std::string_view name)
{
    std::uint32_t hash = 2166136261u;
    for (const char ch : name)
    {
        hash ^= static_cast<unsigned char>(ch);
        hash *= 16777619u;
    }
    return hash == 0 ? 1 : hash;
}


