#pragma once

#include "../../Engine/ECS/Entity.h"

#include <filesystem>
#include <string>

class AssetDatabase;
class Camera;
class ComponentManager;
class EntityManager;
class InputSystem;
class Renderer;
class ScriptSystem;
class StreamingManager;

struct EditorPanelContext
{
    EntityManager* entities = nullptr;
    ComponentManager* components = nullptr;
    Renderer* renderer = nullptr;
    Camera* camera = nullptr;
    StreamingManager* streaming = nullptr;
    ScriptSystem* scripts = nullptr;
    InputSystem* input = nullptr;
    AssetDatabase* assets = nullptr;
    Entity* selection = nullptr;
    std::filesystem::path* activeScene = nullptr;
    std::string* status = nullptr;

    [[nodiscard]] bool IsValid() const noexcept
    {
        return entities != nullptr && components != nullptr && assets != nullptr &&
            selection != nullptr && activeScene != nullptr && status != nullptr;
    }
};
