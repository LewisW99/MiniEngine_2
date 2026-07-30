#pragma once

#include <nlohmann/json.hpp>
#include <iostream>
#include <set>
#include <string>

namespace ComponentSchema
{
    inline nlohmann::json CurrentVersions()
    {
        return {
            {"AnimationComponent",4},{"AudioListenerComponent",1},{"AudioSourceComponent",2},
            {"CameraFollowComponent",1},{"ColliderComponent",2},{"DialogueComponent",2},
            {"EnvironmentComponent",1},{"HierarchyComponent",1},{"LightComponent",2},{"MaterialComponent",1},
            {"MeshComponent",1},{"NavAgentComponent",2},{"NavWaypointComponent",1},
            {"ParticleEffectComponent",1},{"PhysicsComponent",2},{"PlayerControllerComponent",1},
            {"PopulationComponent",1},{"PostProcessVolumeComponent",2},{"RuntimeUIComponent",2},
            {"ScenePersistenceComponent",1},{"ScriptComponent",2},{"StaticSceneComponent",1},
            {"TagComponent",1},{"TransformComponent",1}
        };
    }

    inline void ReportUnknownEntityFields(const nlohmann::json& entry, const std::string& source)
    {
        static const std::set<std::string> known = {
            "animation", "audioListener", "audioSource", "cameraFollow", "collider", "dialogue",
            "environment", "generation", "hierarchy", "id", "light", "material", "mesh", "name", "navAgent",
            "navWaypoint", "particleEffect", "physics", "playerController", "population",
            "postProcessVolume", "runtimeUI", "scenePersistence", "script", "staticScene", "tag",
            "transform"
        };
        if (!entry.is_object()) return;
        for (const auto& [key, value] : entry.items())
        {
            (void)value;
            if (!known.contains(key))
            {
                std::cerr << "[Serialization] Preserving is unavailable for unknown entity field '"
                    << key << "' in " << source << "; field was ignored.\n";
            }
        }
    }
}
