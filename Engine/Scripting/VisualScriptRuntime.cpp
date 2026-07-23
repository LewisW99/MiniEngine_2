#include "pch.h"
#include "VisualScriptRuntime.h"

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include "../Components/ParticleEffectComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include "../EditorConsole.h"
#include "../EventBus.h"
#include "../ProjectContext.h"
#include "../TransformSystem.h"

using json = nlohmann::json;

namespace
{
    std::filesystem::path ResolveGraphPath(const std::string& graphPath)
    {
        return ProjectContext::ResolveAssetPath(std::filesystem::path(graphPath));
    }

    bool LoadGraph(const std::string& graphPath, json& graphOut, std::string& errorOut)
    {
        if (graphPath.empty())
        {
            errorOut = "Visual graph path is empty.";
            return false;
        }

        const std::filesystem::path fullPath = ResolveGraphPath(graphPath);
        std::ifstream file(fullPath);
        if (!file.is_open())
        {
            errorOut = "Visual graph not found: " + fullPath.generic_string();
            return false;
        }

        graphOut = json::parse(file, nullptr, false);
        if (graphOut.is_discarded() || !graphOut.is_object())
        {
            errorOut = "Visual graph JSON is invalid: " + fullPath.generic_string();
            return false;
        }

        return true;
    }

    json FindActionsForEvent(const json& graph, const std::string& eventName)
    {
        const auto eventsIt = graph.find("events");
        if (eventsIt != graph.end() && eventsIt->is_object())
        {
            const auto eventIt = eventsIt->find(eventName);
            if (eventIt != eventsIt->end() && eventIt->is_array())
            {
                return *eventIt;
            }
        }

        json actions = json::array();
        const auto nodesIt = graph.find("nodes");
        if (nodesIt != graph.end() && nodesIt->is_array())
        {
            for (const auto& node : *nodesIt)
            {
                if (!node.is_object() || node.value("event", "") != eventName)
                {
                    continue;
                }

                const auto actionIt = node.find("action");
                if (actionIt != node.end() && actionIt->is_object())
                {
                    actions.push_back(*actionIt);
                }
            }
        }

        return actions;
    }

    glm::vec3 ReadVec3(const json& value, const glm::vec3& fallback)
    {
        if (!value.is_array() || value.size() < 3)
        {
            return fallback;
        }

        return {
            value[0].is_number() ? value[0].get<float>() : fallback.x,
            value[1].is_number() ? value[1].get<float>() : fallback.y,
            value[2].is_number() ? value[2].get<float>() : fallback.z
        };
    }

    bool ExecuteAction(
        const json& action,
        const Entity entity,
        const float dt,
        EntityManager* entities,
        ComponentManager* components,
        std::string& errorOut)
    {
        if (!action.is_object())
        {
            errorOut = "Visual action entry is not an object.";
            return false;
        }

        const std::string type = action.value("type", "");
        if (type == "Log")
        {
            EditorConsole::Log("[VisualScript] " + action.value("message", "Log"));
            return true;
        }

        if (type == "Translate")
        {
            if (entities == nullptr || components == nullptr ||
                !entities->IsAlive(entity) ||
                !components->HasComponent<TransformComponent>(entity))
            {
                errorOut = "Translate action needs a live entity with TransformComponent.";
                return false;
            }

            const glm::vec3 delta = ReadVec3(action.value("delta", json::array()), {});
            const bool scaleByDeltaTime = action.value("deltaTime", true);
            auto& transform = components->GetComponent<TransformComponent>(entity);
            const float scale = scaleByDeltaTime ? dt : 1.0f;
            transform.position.x += delta.x * scale;
            transform.position.y += delta.y * scale;
            transform.position.z += delta.z * scale;
            return true;
        }

        if (type == "PublishEvent")
        {
            const std::string eventName = action.value("name", "");
            if (eventName.empty())
            {
                errorOut = "PublishEvent action needs a name.";
                return false;
            }

            EventBus::Publish({
                eventName,
                entity.id,
                entity.generation,
                action.value("message", ""),
                action.value("payload", "")
                });
            return true;
        }

        if (type == "LoadScene")
        {
            const std::string sceneName = action.value("scene", "");
            const int buildIndex = action.value("buildIndex", -1);
            if (!sceneName.empty())
            {
                EventBus::Publish({ "LoadSceneByName", entity.id, entity.generation, sceneName, sceneName });
                return true;
            }
            if (buildIndex >= 0)
            {
                EventBus::Publish({
                    "LoadSceneByBuildIndex",
                    entity.id,
                    entity.generation,
                    {},
                    std::to_string(buildIndex)
                    });
                return true;
            }

            errorOut = "LoadScene action needs scene or buildIndex.";
            return false;
        }

        if (type == "SetParticlePlaying")
        {
            if (entities == nullptr || components == nullptr ||
                !entities->IsAlive(entity) ||
                !components->HasComponent<ParticleEffectComponent>(entity))
            {
                errorOut = "SetParticlePlaying action needs ParticleEffectComponent.";
                return false;
            }

            auto& particle = components->GetComponent<ParticleEffectComponent>(entity);
            particle.previewPlaying = action.value("playing", true);
            particle.elapsedPreview = 0.0f;
            return true;
        }

        errorOut = "Unknown visual action type: " + type;
        return false;
    }
}

VisualScriptExecutionResult VisualScriptRuntime::ExecuteEvent(
    const std::string& graphPath,
    const std::string& eventName,
    const Entity entity,
    const float dt,
    EntityManager* entities,
    ComponentManager* components)
{
    VisualScriptExecutionResult result;
    json graph;
    if (!LoadGraph(graphPath, graph, result.message))
    {
        result.success = false;
        return result;
    }

    const json actions = FindActionsForEvent(graph, eventName);
    if (!actions.is_array())
    {
        return result;
    }

    for (const auto& action : actions)
    {
        std::string error;
        if (!ExecuteAction(action, entity, dt, entities, components, error))
        {
            result.success = false;
            result.message = error;
            return result;
        }
        ++result.executedActions;
    }

    return result;
}

bool VisualScriptRuntime::ValidateGraph(const std::string& graphPath, std::string& errorOut)
{
    json graph;
    if (!LoadGraph(graphPath, graph, errorOut))
    {
        return false;
    }

    if (!graph.contains("events") && !graph.contains("nodes"))
    {
        errorOut = "Visual graph must contain an events object or nodes array.";
        return false;
    }

    return true;
}
