#pragma once
#include "../ECS/Entity.h"

struct HierarchyComponent
{
    Entity parent{};
    bool activeSelf = true;
    bool activeInHierarchy = true;
};
