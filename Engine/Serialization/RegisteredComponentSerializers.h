#pragma once

#include "../Components/TagComponent.h"
#include "../ECS/ComponentManager.h"
#include "../TransformSystem.h"
#include <nlohmann/json.hpp>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

class RegisteredComponentSerializers
{
public:
    using WriteCallback = std::function<void(Entity, const ComponentManager&, nlohmann::json&)>;
    using ReadCallback = std::function<bool(Entity, ComponentManager&, const nlohmann::json&)>;

    struct Entry
    {
        std::string key;
        std::string stableTypeGuid;
        std::uint32_t version = 1;
        WriteCallback write;
        ReadCallback read;
    };

    void Register(Entry entry)
    {
        m_Entries.insert_or_assign(entry.key, std::move(entry));
    }

    void WriteAll(const Entity entity, const ComponentManager& components, nlohmann::json& output) const
    {
        for (const auto& [key, serializer] : m_Entries)
        {
            (void)key;
            serializer.write(entity, components, output);
        }
    }

    void ReadAll(const Entity entity, ComponentManager& components, const nlohmann::json& input) const
    {
        for (const auto& [key, serializer] : m_Entries)
        {
            const auto value = input.find(key);
            if (value != input.end() && !serializer.read(entity, components, *value))
            {
                std::cerr << "[Serialization] Invalid registered component payload: " << key << "\n";
            }
        }
    }

    [[nodiscard]] std::vector<Entry> Entries() const
    {
        std::vector<Entry> result;
        result.reserve(m_Entries.size());
        for (const auto& [key, entry] : m_Entries) { (void)key; result.push_back(entry); }
        return result;
    }

    static const RegisteredComponentSerializers& Builtins()
    {
        static const RegisteredComponentSerializers serializers = [] {
            RegisteredComponentSerializers value;
            value.Register({
                "tag", MakeStableComponentGuid("TagComponent"), 1,
                [](const Entity entity, const ComponentManager& components, nlohmann::json& output) {
                    if (components.HasComponent<TagComponent>(entity))
                        output["tag"] = components.GetComponent<TagComponent>(entity).tag;
                },
                [](const Entity entity, ComponentManager& components, const nlohmann::json& input) {
                    if (!input.is_string()) return false;
                    const std::string tagValue = input.get<std::string>();
                    if (!tagValue.empty()) components.AddComponent(entity, TagComponent{ tagValue });
                    return true;
                }
            });
            value.Register({
                "transform", MakeStableComponentGuid("TransformComponent"), 1,
                [](const Entity entity, const ComponentManager& components, nlohmann::json& output) {
                    if (!components.HasComponent<TransformComponent>(entity)) return;
                    const auto& transform = components.GetComponent<TransformComponent>(entity);
                    output["transform"] = {
                        { "position", { transform.position.x, transform.position.y, transform.position.z } },
                        { "rotation", { transform.rotation.x, transform.rotation.y, transform.rotation.z } },
                        { "scale", { transform.scale.x, transform.scale.y, transform.scale.z } }
                    };
                },
                [](const Entity entity, ComponentManager& components, const nlohmann::json& input) {
                    const auto validVector = [&](const char* key) {
                        return input.contains(key) && input[key].is_array() && input[key].size() >= 3;
                    };
                    if (!input.is_object() || !validVector("position") || !validVector("rotation") || !validVector("scale")) return false;
                    TransformComponent transform;
                    transform.position = { input["position"][0], input["position"][1], input["position"][2] };
                    transform.rotation = { input["rotation"][0], input["rotation"][1], input["rotation"][2] };
                    transform.scale = { input["scale"][0], input["scale"][1], input["scale"][2] };
                    components.AddComponent(entity, transform);
                    return true;
                }
            });
            return value;
        }();
        return serializers;
    }

private:
    std::map<std::string, Entry> m_Entries;
};
