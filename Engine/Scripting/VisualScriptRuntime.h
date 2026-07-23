#pragma once

#include <string>
#include "../ECS/Entity.h"

class ComponentManager;
class EntityManager;

struct VisualScriptExecutionResult
{
    bool success = true;
    std::string message;
    int executedActions = 0;
};

class VisualScriptRuntime
{
public:
    static VisualScriptExecutionResult ExecuteEvent(
        const std::string& graphPath,
        const std::string& eventName,
        Entity entity,
        float dt,
        EntityManager* entities,
        ComponentManager* components);

    static bool ValidateGraph(
        const std::string& graphPath,
        std::string& errorOut);
};
