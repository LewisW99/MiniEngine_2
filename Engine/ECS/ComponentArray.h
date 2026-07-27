#pragma once
#include <unordered_map>
#include <vector>
#include <cassert>
#include "../ECS/Entity.h"


struct IComponentArray
{
    virtual ~IComponentArray() = default;
    virtual void Clear() = 0;
    virtual void EntityDestroyed(Entity entity) = 0;
};

// ------------------------------------------------------------
// ComponentArray<T> - tightly-packed storage for one component type
// ------------------------------------------------------------
template<typename T>
class ComponentArray : public IComponentArray 
{
public:
    void InsertData(Entity entity, const T& component) {
        assert(m_EntityToIndex.find(entity) == m_EntityToIndex.end() && "Component already exists!");
        size_t index = m_Size;
        m_EntityToIndex[entity] = index;
        if (index >= m_Components.size()) m_Components.resize(index + 1);
        m_Components[index] = component;
        m_IndexToEntity[index] = entity;
        ++m_Size;
    }

    void RemoveData(Entity entity) {
        assert(m_EntityToIndex.find(entity) != m_EntityToIndex.end() && "Component does not exist!");
        size_t removedIndex = m_EntityToIndex[entity];
        size_t lastIndex = m_Size - 1;
        if (removedIndex != lastIndex)
        {
            m_Components[removedIndex] = m_Components[lastIndex];
            Entity lastEntity = m_IndexToEntity[lastIndex];
            m_EntityToIndex[lastEntity] = removedIndex;
            m_IndexToEntity[removedIndex] = lastEntity;
        }
        m_EntityToIndex.erase(entity);
        m_IndexToEntity.erase(lastIndex);
        m_Components.pop_back();
        --m_Size;
    }

    T& GetData(Entity entity) {
        assert(m_EntityToIndex.find(entity) != m_EntityToIndex.end() && "Component does not exist!");
        return m_Components[m_EntityToIndex[entity]];
    }

    void Clear() override
    {
        m_Components.clear();
        m_EntityToIndex.clear();
        m_IndexToEntity.clear();
        m_Size = 0;
    }

    void EntityDestroyed(Entity entity) override
    {
        if (HasData(entity))
        {
            RemoveData(entity);
        }
    }

    const T& GetData(Entity entity) const {
        return m_Components[m_EntityToIndex.at(entity)];
    }

    bool HasData(Entity entity) const {
        return m_EntityToIndex.find(entity) != m_EntityToIndex.end();
    }

    std::vector<T>& GetRaw() { return m_Components; }
    const std::vector<T>& GetRaw() const { return m_Components; }
    std::vector<T>& GetRawActive() { return m_Components; }
    const std::vector<T>& GetRawActive() const { return m_Components; }
    size_t GetActiveCount() const { return m_Size; }

    template<typename Fn>
    void ForEach(Fn&& fn)
    {
        for (size_t index = 0; index < m_Size; ++index)
            fn(m_IndexToEntity.at(index), m_Components[index]);
    }

    template<typename Fn>
    void ForEach(Fn&& fn) const
    {
        for (size_t index = 0; index < m_Size; ++index)
            fn(m_IndexToEntity.at(index), m_Components[index]);
    }



private:
    std::vector<T> m_Components;
    std::unordered_map<Entity, size_t> m_EntityToIndex;
    std::unordered_map<size_t, Entity> m_IndexToEntity;
    size_t m_Size = 0;
};
