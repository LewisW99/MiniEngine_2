#pragma once

#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "../Components/HierarchyComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include "../ECS/EntityMeta.h"
#include "../TransformSystem.h"

class HierarchySystem
{
public:
    static bool CanSetParent(const EntityManager& entities, const ComponentManager& components,
        const Entity child, const Entity parent)
    {
        if (!entities.IsAlive(child) || child == parent) return false;
        Entity cursor = parent;
        std::unordered_set<Entity> visited;
        while (cursor)
        {
            if (!entities.IsAlive(cursor) || !visited.insert(cursor).second) return false;
            if (cursor == child) return false;
            if (!components.HasComponent<HierarchyComponent>(cursor)) break;
            cursor = components.GetComponent<HierarchyComponent>(cursor).parent;
        }
        return true;
    }

    static bool SetParent(const EntityManager& entities, ComponentManager& components,
        const Entity child, const Entity parent)
    {
        if (parent && !CanSetParent(entities, components, child, parent)) return false;
        if (!components.HasComponent<HierarchyComponent>(child))
            components.AddComponent(child, HierarchyComponent{});
        components.GetComponent<HierarchyComponent>(child).parent = parent;
        return true;
    }

    static std::vector<Entity> Update(const EntityManager& entities, ComponentManager& components)
    {
        std::vector<Entity> order;
        std::unordered_map<Entity, int> marks;
        const auto visit = [&](const auto& self, const Entity entity) -> void
        {
            int& mark = marks[entity]; if (mark == 2) return;
            if (mark == 1)
            {
                if (components.HasComponent<HierarchyComponent>(entity))
                    components.GetComponent<HierarchyComponent>(entity).parent = {};
                mark = 0;
            }
            mark = 1;
            Entity parent{};
            if (components.HasComponent<HierarchyComponent>(entity))
                parent = components.GetComponent<HierarchyComponent>(entity).parent;
            if (parent && entities.IsAlive(parent)) self(self, parent);
            mark = 2; order.push_back(entity);
        };
        for (EntityID id=0; id<entities.GetMaxEntities(); ++id)
        {
            const Entity entity=entities.GetEntity(id); if(entities.IsAlive(entity)) visit(visit,entity);
        }
        std::sort(order.begin(),order.end(),[](const Entity a,const Entity b){return ToEntityKey(a)<ToEntityKey(b);});
        std::stable_sort(order.begin(),order.end(),[&](const Entity a,const Entity b)
        {
            const auto depth=[&](Entity value){int d=0;std::unordered_set<Entity> seen;while(value&&seen.insert(value).second&&components.HasComponent<HierarchyComponent>(value)){value=components.GetComponent<HierarchyComponent>(value).parent;++d;}return d;};
            const int da=depth(a),db=depth(b);return da!=db?da<db:ToEntityKey(a)<ToEntityKey(b);
        });
        for(const Entity entity:order)
        {
            bool parentActive=true; Mat4 parentWorld=Mat4::Identity();
            if(components.HasComponent<HierarchyComponent>(entity))
            {
                auto& hierarchy=components.GetComponent<HierarchyComponent>(entity);
                if(hierarchy.parent&&entities.IsAlive(hierarchy.parent))
                {
                    if(components.HasComponent<HierarchyComponent>(hierarchy.parent)) parentActive=components.GetComponent<HierarchyComponent>(hierarchy.parent).activeInHierarchy;
                    if(components.HasComponent<TransformComponent>(hierarchy.parent)) parentWorld=components.GetComponent<TransformComponent>(hierarchy.parent).worldMatrix;
                }
                hierarchy.activeInHierarchy=hierarchy.activeSelf&&parentActive;
            }
            if(components.HasComponent<TransformComponent>(entity))
            {
                auto& transform=components.GetComponent<TransformComponent>(entity);
                transform.worldMatrix=parentWorld*Mat4::FromTRS(transform.position,transform.rotation,transform.scale);
            }
        }
        return order;
    }

    static void DestroySubtree(EntityManager& entities, ComponentManager& components, EntityMeta& meta,
        const Entity root)
    {
        std::vector<Entity> victims;
        const auto collect=[&](const auto& self,const Entity parent)->void
        {
            for(EntityID id=0;id<entities.GetMaxEntities();++id){const Entity entity=entities.GetEntity(id);
                if(entities.IsAlive(entity)&&components.HasComponent<HierarchyComponent>(entity)&&components.GetComponent<HierarchyComponent>(entity).parent==parent)self(self,entity);}
            victims.push_back(parent);
        };
        if(entities.IsAlive(root)) collect(collect,root);
        for(const Entity entity:victims){components.EntityDestroyed(entity);meta.Remove(entity);entities.DestroyEntity(entity);}
    }
};
