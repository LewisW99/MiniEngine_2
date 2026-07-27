#pragma once

#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include <glm/vec3.hpp>

class Renderer;

class RenderSystem
{
public:
    static void Render(const EntityManager& entities,
        const ComponentManager& components,
        Renderer& renderer,
        const glm::vec3& cameraPosition,
        float farPlane);
};
