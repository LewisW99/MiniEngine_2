#pragma once
#include <memory>
#include <unordered_map>
#include <typeindex>
#include "ComponentArray.h"
#include "ComponentMetadata.h"
#include "BuiltinComponentMetadata.h"
#include <iostream>
#include <algorithm>
#include <vector>

// ------------------------------------------------------------
// ComponentManager - owns all component arrays by type
// ------------------------------------------------------------
class ComponentManager {
public:
    template<typename T>
    void RegisterComponent(const char* debugName = nullptr)
    {
        std::type_index ti = typeid(T);

        if (m_ComponentArrays.find(ti) != m_ComponentArrays.end())
        {
            std::cerr
                << "[ComponentManager] "
                << (debugName ? debugName : ti.name())
                << " already registered\n";
            return;
        }

        std::cerr
            << "[ComponentManager] Registering "
            << (debugName ? debugName : ti.name())
            << "...\n";

        m_ComponentArrays[ti] =
            std::make_shared<ComponentArray<T>>();
        const std::string componentName = debugName != nullptr ? debugName : "Component";
        const ComponentTypeId componentId = HashComponentTypeName(componentName);
        m_TypeIds[ti] = componentId;
        m_Metadata[componentId] = BuiltinComponentMetadata::Create(componentName);

        std::cerr
            << "[ComponentManager] "
            << (debugName ? debugName : ti.name())
            << " registered OK\n";
    }

    template<typename T>
    void AddComponent(Entity entity, const T& component)
    {
        GetArray<T>()->InsertData(entity, component);
    }

    template<typename T>
    void RemoveComponent(Entity entity)
    {
        GetArray<T>()->RemoveData(entity);
    }

    template<typename T>
    T& GetComponent(Entity entity)
    {
        return GetArray<T>()->GetData(entity);
    }

    template<typename T>
    const T& GetComponent(Entity entity) const
    {
        return GetArray<T>()->GetData(entity);
    }

    template<typename T>
    std::vector<T>& GetAll()
    {
        return GetArray<T>()->GetRaw();
    }

    template<typename T>
    const std::vector<T>& GetAll() const
    {
        return GetArray<T>()->GetRaw();
    }

    template<typename T>
    size_t GetActiveCount() const
    {
        return GetArray<T>()->GetActiveCount();
    }

    // Clears ALL component data (used for Play Mode transitions)
    void Clear()
    {
        for (auto& [type, array] : m_ComponentArrays)
            array->Clear();
    }

    void EntityDestroyed(Entity entity)
    {
        for (auto& [type, array] : m_ComponentArrays)
            array->EntityDestroyed(entity);
    }

    template<typename T>
    bool HasComponent(Entity entity) const
    {
        auto it = m_ComponentArrays.find(std::type_index(typeid(T)));
        if (it == m_ComponentArrays.end())
            return false;

        auto array =
            static_cast<const ComponentArray<T>*>(it->second.get());

        return array->HasData(entity);
    }
    template<typename T>
    bool IsComponentRegistered() const
    {
        return m_ComponentArrays.find(
            std::type_index(typeid(T))
        ) != m_ComponentArrays.end();
    }

    template<typename T>
    [[nodiscard]] const ComponentMetadata* GetMetadata() const
    {
        const auto typeIt = m_TypeIds.find(std::type_index(typeid(T)));
        return typeIt == m_TypeIds.end() ? nullptr : FindMetadata(typeIt->second);
    }

    [[nodiscard]] const ComponentMetadata* FindMetadata(const ComponentTypeId id) const
    {
        const auto it = m_Metadata.find(id);
        return it == m_Metadata.end() ? nullptr : &it->second;
    }

    [[nodiscard]] std::vector<ComponentMetadata> GetAllMetadata() const
    {
        std::vector<ComponentMetadata> result;
        result.reserve(m_Metadata.size());
        for (const auto& [id, metadata] : m_Metadata) { (void)id; result.push_back(metadata); }
        std::sort(result.begin(), result.end(), [](const ComponentMetadata& lhs, const ComponentMetadata& rhs)
            { return lhs.stableGuid < rhs.stableGuid; });
        return result;
    }

    template<typename T, typename Fn>
    void ForEach(Fn&& fn)
    {
        GetArray<T>()->ForEach(std::forward<Fn>(fn));
    }

    template<typename T, typename Fn>
    void ForEach(Fn&& fn) const
    {
        GetArray<T>()->ForEach(std::forward<Fn>(fn));
    }

    void DumpRegisteredComponents() const
    {
        std::cerr << "---- Registered Components ----\n";

        for (const auto& [type, array] : m_ComponentArrays)
        {
            std::cerr << "  " << type.name() << "\n";
        }

        std::cerr << "--------------------------------\n";
    }

private:
    std::unordered_map<std::type_index, std::shared_ptr<IComponentArray>> m_ComponentArrays;
    std::unordered_map<ComponentTypeId, ComponentMetadata> m_Metadata;
    std::unordered_map<std::type_index, ComponentTypeId> m_TypeIds;

    template<typename T>
    std::shared_ptr<ComponentArray<T>> GetArray()
    {
        return std::static_pointer_cast<ComponentArray<T>>(
            m_ComponentArrays.at(std::type_index(typeid(T)))
        );
    }

    template<typename T>
    std::shared_ptr<const ComponentArray<T>> GetArray() const
    {
        return std::static_pointer_cast<const ComponentArray<T>>(
            m_ComponentArrays.at(std::type_index(typeid(T)))
        );
    }
};
