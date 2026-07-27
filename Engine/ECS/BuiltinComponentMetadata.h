#pragma once

#include "ComponentMetadata.h"
#include <string>
#include <string_view>

namespace BuiltinComponentMetadata
{
    inline ComponentFieldMetadata Field(const std::string_view component, const std::string_view name,
        const ReflectedDataType type, const std::string_view defaultValue,
        const EditorWidgetPolicy widget = EditorWidgetPolicy::Automatic, const bool scriptWritable = false)
    {
        ComponentFieldMetadata field;
        field.id = HashComponentFieldName(component, name);
        field.name = std::string(name);
        field.displayName = std::string(name);
        field.dataType = type;
        field.defaultValue = std::string(defaultValue);
        field.widget = widget;
        field.luaReadable = scriptWritable;
        field.luaWritable = scriptWritable;
        field.graphEligible = scriptWritable;
        return field;
    }

    inline ComponentMetadata Create(const std::string_view name)
    {
        ComponentMetadata metadata;
        metadata.id = HashComponentTypeName(name);
        metadata.stableGuid = MakeStableComponentGuid(name);
        metadata.displayName = std::string(name);

        if (name == "TransformComponent")
        {
            metadata.category = "Core";
            metadata.scriptExposed = true;
            metadata.graphExposed = true;
            metadata.fields = {
                Field(name, "position", ReflectedDataType::Vector3, "0,0,0", EditorWidgetPolicy::Drag, true),
                Field(name, "rotation", ReflectedDataType::Vector3, "0,0,0", EditorWidgetPolicy::Drag, true),
                Field(name, "scale", ReflectedDataType::Vector3, "1,1,1", EditorWidgetPolicy::Drag, true)
            };
        }
        else if (name == "MeshComponent")
        {
            metadata.category = "Rendering";
            metadata.fields = { Field(name, "meshPath", ReflectedDataType::AssetGuid, "", EditorWidgetPolicy::AssetPicker) };
        }
        else if (name == "MaterialComponent")
        {
            metadata.category = "Rendering";
            metadata.fields = {
                Field(name, "materialPath", ReflectedDataType::AssetGuid, "", EditorWidgetPolicy::AssetPicker),
                Field(name, "baseColor", ReflectedDataType::Vector4, "1,1,1,1", EditorWidgetPolicy::Color),
                Field(name, "metallic", ReflectedDataType::Number, "0", EditorWidgetPolicy::Slider),
                Field(name, "roughness", ReflectedDataType::Number, "0.5", EditorWidgetPolicy::Slider)
            };
            metadata.fields[2].minimum = 0.0; metadata.fields[2].maximum = 1.0; metadata.fields[2].step = 0.01;
            metadata.fields[3].minimum = 0.0; metadata.fields[3].maximum = 1.0; metadata.fields[3].step = 0.01;
        }
        else if (name == "ScriptComponent")
        {
            metadata.category = "Scripting";
            metadata.scriptExposed = true;
            metadata.graphExposed = true;
            metadata.schemaVersion = 2;
            metadata.fields = {
                Field(name, "ScriptPath", ReflectedDataType::AssetGuid, "", EditorWidgetPolicy::AssetPicker),
                Field(name, "VisualGraphPath", ReflectedDataType::AssetGuid, "", EditorWidgetPolicy::AssetPicker),
                Field(name, "PackageMode", ReflectedDataType::Enumeration, "Source"),
                Field(name, "PreserveStateOnReload", ReflectedDataType::Boolean, "true", EditorWidgetPolicy::Checkbox),
                Field(name, "Enabled", ReflectedDataType::Boolean, "true", EditorWidgetPolicy::Checkbox, true)
            };
        }
        else if (name == "PhysicsComponent")
        {
            metadata.category = "Physics";
            metadata.fields = {
                Field(name, "enabled", ReflectedDataType::Boolean, "true", EditorWidgetPolicy::Checkbox, true),
                Field(name, "mass", ReflectedDataType::Number, "1", EditorWidgetPolicy::Drag, true)
            };
            metadata.fields[1].minimum = 0.0;
            metadata.fields[1].step = 0.1;
            metadata.fields[1].units = "kg";
        }
        else if (name == "AudioSourceComponent")
        {
            metadata.category = "Audio";
            metadata.fields = { Field(name, "path", ReflectedDataType::AssetGuid, "", EditorWidgetPolicy::AssetPicker) };
        }
        else if (name == "TagComponent")
        {
            metadata.category = "Core";
            metadata.fields = { Field(name, "tag", ReflectedDataType::String, "") };
        }

        return metadata;
    }
}
