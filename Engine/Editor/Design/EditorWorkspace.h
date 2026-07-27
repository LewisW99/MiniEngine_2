#pragma once

#include "../../ECS/Entity.h"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct EditorEntityPresentation
{
    Entity parent{};
    bool visible = true;
    bool locked = false;
    std::string prefabSource;
    std::vector<std::string> tags;
};

class EditorWorkspace
{
public:
    void Clear() { m_Selection.clear(); m_Presentation.clear(); }
    void Select(const Entity entity, const bool additive)
    {
        if (!additive) m_Selection.clear();
        if (!entity) return;
        if (additive && IsSelected(entity))
        {
            m_Selection.erase(std::remove(m_Selection.begin(), m_Selection.end(), entity), m_Selection.end());
            return;
        }
        m_Selection.push_back(entity);
    }
    bool IsSelected(const Entity entity) const
    {
        return std::find(m_Selection.begin(), m_Selection.end(), entity) != m_Selection.end();
    }
    const std::vector<Entity>& Selection() const { return m_Selection; }
    EditorEntityPresentation& Presentation(const Entity entity) { return m_Presentation[ToEntityKey(entity)]; }
    const EditorEntityPresentation* FindPresentation(const Entity entity) const
    {
        const auto found = m_Presentation.find(ToEntityKey(entity));
        return found == m_Presentation.end() ? nullptr : &found->second;
    }
    bool CanReparent(const Entity child, const Entity parent) const
    {
        if (!child || child == parent) return false;
        Entity cursor = parent;
        std::unordered_set<std::uint64_t> visited;
        while (cursor)
        {
            if (cursor == child || !visited.insert(ToEntityKey(cursor)).second) return false;
            const auto* state = FindPresentation(cursor);
            cursor = state != nullptr ? state->parent : Entity{};
        }
        return true;
    }
    bool Reparent(const Entity child, const Entity parent)
    {
        if (parent && !CanReparent(child, parent)) return false;
        Presentation(child).parent = parent;
        return true;
    }
    void Remove(const Entity entity)
    {
        m_Selection.erase(std::remove(m_Selection.begin(), m_Selection.end(), entity), m_Selection.end());
        m_Presentation.erase(ToEntityKey(entity));
        for (auto& [key, state] : m_Presentation)
        {
            (void)key;
            if (state.parent == entity) state.parent = {};
        }
    }
private:
    std::vector<Entity> m_Selection;
    std::unordered_map<std::uint64_t, EditorEntityPresentation> m_Presentation;
};
