#pragma once
#include <cstdint>
#include <functional>


using EntityID = uint32_t;
using EntityGeneration = uint32_t;
using EntityKey = uint64_t;

const EntityID INVALID_ENTITY = 0xFFFFFFFF;
const EntityGeneration INVALID_ENTITY_GENERATION = 0;

// Safety wrapper for generational entity handles.
struct Entity {
    EntityID id = INVALID_ENTITY;
    EntityGeneration generation = INVALID_ENTITY_GENERATION;

    [[nodiscard]] bool IsValid() const noexcept
    {
        return id != INVALID_ENTITY && generation != INVALID_ENTITY_GENERATION;
    }
    explicit operator bool() const noexcept { return IsValid(); }
};

inline bool operator==(const Entity lhs, const Entity rhs) noexcept
{
    return lhs.id == rhs.id && lhs.generation == rhs.generation;
}

inline bool operator!=(const Entity lhs, const Entity rhs) noexcept
{
    return !(lhs == rhs);
}

inline Entity MakeEntity(const EntityID id, const EntityGeneration generation) noexcept
{
    return Entity{ id, generation };
}

inline EntityKey ToEntityKey(const Entity entity) noexcept
{
    return (static_cast<EntityKey>(entity.generation) << 32) |
        static_cast<EntityKey>(entity.id);
}

namespace std
{
    template<>
    struct hash<Entity>
    {
        size_t operator()(const Entity entity) const noexcept
        {
            return std::hash<EntityKey>{}(ToEntityKey(entity));
        }
    };
}
