#pragma once
#include <cstdint>
#include "../Math/MathTypes.h"

enum class CollisionMode
{
    None = 0,
    Blocking,
    Trigger
};

enum class ColliderShape
{
    Box = 0,
    Sphere,
    Capsule
};

enum class PhysicsBodyType
{
    Static = 0,
    Dynamic,
    Kinematic
};

struct ColliderComponent
{
    Vec3  halfExtents{ 0.5f, 0.5f, 0.5f };
    ColliderShape shape = ColliderShape::Box;
    PhysicsBodyType bodyType = PhysicsBodyType::Dynamic;
    float radius = 0.5f;
    float capsuleHalfHeight = 0.5f;
    bool isStatic = false;   // Legacy alias retained for scene compatibility.
    CollisionMode mode = CollisionMode::Blocking;
    std::uint32_t layer = 1u;
    std::uint32_t mask = 0xFFFFFFFFu;
};
