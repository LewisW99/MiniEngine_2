#pragma once
#include <queue>
#include <vector>
#include <cassert>
#include "Entity.h"

//Manager for creating and destroying entities
class EntityManager {
public:
    explicit EntityManager(uint32_t maxEntities = 10000);

    Entity CreateEntity();
    void DestroyEntity(Entity entity);

    bool IsAlive(Entity entity) const;
    Entity GetEntity(EntityID id) const;
    EntityGeneration GetGeneration(EntityID id) const;

    void Clear();

    uint32_t GetMaxEntities() const { return m_MaxEntities; }
    uint32_t GetLivingCount() const { return m_LivingCount; }
private:
    std::queue<EntityID> m_AvailableIDs;
    std::vector<bool>    m_Alive;
    std::vector<EntityGeneration> m_Generations;
    uint32_t             m_MaxEntities;
    uint32_t             m_LivingCount = 0;

    void GrowCapacity(uint32_t minimumCapacity);

    static EntityGeneration NextGeneration(EntityGeneration generation);
};
