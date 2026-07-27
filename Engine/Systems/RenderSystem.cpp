#include "pch.h"
#include "RenderSystem.h"
#include "../Components/AnimationComponent.h"
#include "../Components/MaterialComponent.h"
#include "../Components/MeshComponent.h"
#include "../Components/StaticSceneComponent.h"
#include "../Renderer.h"
#include "../Rendering/RenderFoundation.h"

void RenderSystem::Render(const EntityManager& entities, const ComponentManager& components,
    Renderer& renderer, const glm::vec3& cameraPosition, const float farPlane)
{
    const RenderFrameSnapshot frame = RenderFrameExtractor::Extract(entities, components, cameraPosition, farPlane);
    auto submit = [&](const RenderItem& item)
    {
        if (!entities.IsAlive(item.entity) || !components.HasComponent<TransformComponent>(item.entity) ||
            !components.HasComponent<MeshComponent>(item.entity)) return;
        const auto& transform = components.GetComponent<TransformComponent>(item.entity);
        const auto& mesh = components.GetComponent<MeshComponent>(item.entity);
        const MaterialComponent* material = components.HasComponent<MaterialComponent>(item.entity)
            ? &components.GetComponent<MaterialComponent>(item.entity) : nullptr;
        const StaticSceneComponent* staticScene = components.HasComponent<StaticSceneComponent>(item.entity)
            ? &components.GetComponent<StaticSceneComponent>(item.entity) : nullptr;
        const AnimationComponent* animation = components.HasComponent<AnimationComponent>(item.entity)
            ? &components.GetComponent<AnimationComponent>(item.entity) : nullptr;
        renderer.DrawRenderable(transform, mesh, material, staticScene, animation);
    };
    for (const auto& item : frame.opaque) submit(item);
    for (const auto& item : frame.transparent) submit(item);
}
