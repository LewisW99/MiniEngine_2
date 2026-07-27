#include "pch.h"
#include "EntityManager.h"

EntityManager::EntityManager(uint32_t maxEntities)
    : m_MaxEntities(maxEntities),
    m_Alive(maxEntities, false),
    m_Generations(maxEntities, 1)
{
    for (EntityID id = 0; id < maxEntities; ++id)
        m_AvailableIDs.push(id);
}

Entity EntityManager::CreateEntity() {
    if (m_AvailableIDs.empty())
    {
        GrowCapacity(m_MaxEntities == 0 ? 1 : m_MaxEntities * 2);
    }
    EntityID id = m_AvailableIDs.front();
    m_AvailableIDs.pop();
    m_Alive[id] = true;
    m_LivingCount++;
    return Entity{ id, m_Generations[id] };
}

void EntityManager::DestroyEntity(Entity entity) {
    if (!IsAlive(entity)) return;
    m_Alive[entity.id] = false;
    m_Generations[entity.id] = NextGeneration(m_Generations[entity.id]);
    m_AvailableIDs.push(entity.id);
    m_LivingCount--;
}

bool EntityManager::IsAlive(Entity entity) const {
    return entity.id < m_MaxEntities &&
        m_Alive[entity.id] &&
        m_Generations[entity.id] == entity.generation;
}

Entity EntityManager::GetEntity(EntityID id) const
{
    if (id >= m_MaxEntities || !m_Alive[id])
    {
        return {};
    }

    return Entity{ id, m_Generations[id] };
}

EntityGeneration EntityManager::GetGeneration(EntityID id) const
{
    return id < m_MaxEntities ? m_Generations[id] : INVALID_ENTITY_GENERATION;
}

void EntityManager::Clear()
{
    for (EntityID id = 0; id < m_MaxEntities; ++id)
    {
        m_Generations[id] = NextGeneration(m_Generations[id]);
    }

    // Reset alive flags
    std::fill(m_Alive.begin(), m_Alive.end(), false);

    // Reset available ID pool
    std::queue<EntityID> empty;
    std::swap(m_AvailableIDs, empty);

    for (EntityID id = 0; id < m_MaxEntities; ++id)
        m_AvailableIDs.push(id);

    // Reset count
    m_LivingCount = 0;
}

void EntityManager::GrowCapacity(const uint32_t minimumCapacity)
{
    const uint32_t previousCapacity = m_MaxEntities;
    const uint32_t newCapacity = std::max(minimumCapacity, previousCapacity + 1);
    m_Alive.resize(newCapacity, false);
    m_Generations.resize(newCapacity, 1);
    for (EntityID id = previousCapacity; id < newCapacity; ++id)
    {
        m_AvailableIDs.push(id);
    }
    m_MaxEntities = newCapacity;
}

EntityGeneration EntityManager::NextGeneration(EntityGeneration generation)
{
    ++generation;
    return generation == INVALID_ENTITY_GENERATION ? 1 : generation;
}
