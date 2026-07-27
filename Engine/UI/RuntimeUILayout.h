#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "../Components/RuntimeUIComponent.h"
#include "../ECS/Entity.h"

struct RuntimeUIRect
{
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    bool Contains(const float px, const float py) const
    {
        return px >= x && py >= y && px <= x + width && py <= y + height;
    }
};

struct RuntimeUIElement
{
    Entity entity{};
    RuntimeUIComponent component{};
    RuntimeUIRect rect{};
};

struct RuntimeUIVertex
{
    float x = 0.0f;
    float y = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    RuntimeUIColor color{};
};

struct RuntimeUIBatch
{
    std::string texturePath;
    std::vector<RuntimeUIVertex> vertices;
    std::vector<std::uint32_t> indices;
};

class RuntimeUILayoutEngine
{
public:
    static RuntimeUIRect ResolveRect(const RuntimeUIComponent& element,
        const int screenWidth, const int screenHeight)
    {
        const float referenceWidth = std::max(element.referenceWidth, 1.0f);
        const float referenceHeight = std::max(element.referenceHeight, 1.0f);
        const float scale = std::min(static_cast<float>(std::max(screenWidth, 1)) / referenceWidth,
            static_cast<float>(std::max(screenHeight, 1)) / referenceHeight);
        const float width = std::max(element.width * scale, 0.0f);
        const float height = std::max(element.height * scale, 0.0f);
        const float ox = element.offsetX * scale;
        const float oy = element.offsetY * scale;
        RuntimeUIRect rect{ ox, oy, width, height };
        switch (element.anchor)
        {
        case RuntimeUIAnchor::TopCenter: rect.x = (screenWidth - width) * 0.5f + ox; break;
        case RuntimeUIAnchor::TopRight: rect.x = screenWidth - width - ox; break;
        case RuntimeUIAnchor::Center:
            rect.x = (screenWidth - width) * 0.5f + ox;
            rect.y = (screenHeight - height) * 0.5f + oy;
            break;
        case RuntimeUIAnchor::BottomLeft: rect.y = screenHeight - height - oy; break;
        case RuntimeUIAnchor::BottomCenter:
            rect.x = (screenWidth - width) * 0.5f + ox;
            rect.y = screenHeight - height - oy;
            break;
        case RuntimeUIAnchor::BottomRight:
            rect.x = screenWidth - width - ox;
            rect.y = screenHeight - height - oy;
            break;
        default: break;
        }
        return rect;
    }

    static std::vector<RuntimeUIElement> Layout(std::vector<RuntimeUIElement> elements,
        const int screenWidth, const int screenHeight)
    {
        std::stable_sort(elements.begin(), elements.end(), [](const auto& a, const auto& b)
        {
            if (a.component.canvasId != b.component.canvasId) return a.component.canvasId < b.component.canvasId;
            if (a.component.navigationOrder != b.component.navigationOrder)
                return a.component.navigationOrder < b.component.navigationOrder;
            return ToEntityKey(a.entity) < ToEntityKey(b.entity);
        });
        for (auto& element : elements)
            element.rect = ResolveRect(element.component, screenWidth, screenHeight);

        for (const auto& canvas : elements)
        {
            if (!(canvas.component.isCanvasRoot || canvas.component.type == RuntimeUIElementType::Canvas) ||
                canvas.component.layout == RuntimeUILayout::Absolute) continue;
            float cursorX = canvas.rect.x;
            float cursorY = canvas.rect.y;
            for (auto& child : elements)
            {
                if (child.entity == canvas.entity || child.component.canvasId != canvas.component.canvasId ||
                    child.component.isCanvasRoot || child.component.type == RuntimeUIElementType::Canvas) continue;
                child.rect.x = cursorX;
                child.rect.y = cursorY;
                if (canvas.component.layout == RuntimeUILayout::Horizontal)
                    cursorX += child.rect.width + canvas.component.spacing;
                else
                    cursorY += child.rect.height + canvas.component.spacing;
            }
        }
        return elements;
    }

    static std::optional<Entity> HitTest(const std::vector<RuntimeUIElement>& elements,
        const float pointerX, const float pointerY)
    {
        for (auto it = elements.rbegin(); it != elements.rend(); ++it)
        {
            const auto& item = *it;
            if (item.component.visible && item.component.interactable &&
                item.component.type != RuntimeUIElementType::Canvas && item.rect.Contains(pointerX, pointerY))
                return item.entity;
        }
        return std::nullopt;
    }

    static std::optional<Entity> MoveFocus(const std::vector<RuntimeUIElement>& elements,
        const std::optional<Entity> current, const int direction)
    {
        std::vector<Entity> candidates;
        for (const auto& item : elements)
            if (item.component.visible && item.component.interactable && item.component.focusable &&
                item.component.type != RuntimeUIElementType::Canvas && item.component.type != RuntimeUIElementType::Text &&
                item.component.type != RuntimeUIElementType::Image) candidates.push_back(item.entity);
        if (candidates.empty()) return std::nullopt;
        const auto found = current ? std::find(candidates.begin(), candidates.end(), *current) : candidates.end();
        if (found == candidates.end()) return direction < 0 ? candidates.back() : candidates.front();
        const std::ptrdiff_t index = std::distance(candidates.begin(), found);
        const std::ptrdiff_t next = (index + (direction < 0 ? -1 : 1) +
            static_cast<std::ptrdiff_t>(candidates.size())) % static_cast<std::ptrdiff_t>(candidates.size());
        return candidates[static_cast<std::size_t>(next)];
    }

    static std::vector<RuntimeUIBatch> BuildBatches(const std::vector<RuntimeUIElement>& elements)
    {
        std::vector<RuntimeUIBatch> batches;
        for (const auto& item : elements)
        {
            if (!item.component.visible || item.component.type == RuntimeUIElementType::Canvas ||
                item.component.type == RuntimeUIElementType::Text) continue;
            const std::string texture = item.component.type == RuntimeUIElementType::Image
                ? item.component.texturePath : std::string{};
            auto found = std::find_if(batches.begin(), batches.end(), [&](const auto& batch)
                { return batch.texturePath == texture; });
            if (found == batches.end()) { batches.push_back({ texture }); found = std::prev(batches.end()); }
            auto& batch = *found;
            const std::uint32_t base = static_cast<std::uint32_t>(batch.vertices.size());
            const auto color = item.component.buttonColor;
            batch.vertices.insert(batch.vertices.end(), {
                {item.rect.x,item.rect.y,0,0,color}, {item.rect.x+item.rect.width,item.rect.y,1,0,color},
                {item.rect.x+item.rect.width,item.rect.y+item.rect.height,1,1,color},
                {item.rect.x,item.rect.y+item.rect.height,0,1,color} });
            batch.indices.insert(batch.indices.end(), {base,base+1,base+2,base+2,base+3,base});
        }
        return batches;
    }
};
