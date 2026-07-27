#pragma once
#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

struct EngineEvent
{
    std::string name;
    uint32_t entityId = 0;
    uint32_t entityGeneration = 0;
    std::string message;
    std::string payload;
};

class EventBus
{
public:
    using Handler = std::function<void(const EngineEvent&)>;
    using SubscriptionId = std::uint64_t;

    static SubscriptionId Subscribe(const std::string& eventName, Handler handler)
    {
        const SubscriptionId id = NextSubscriptionId()++;
        GetHandlers()[eventName].push_back({ id, std::move(handler) });
        return id;
    }

    static void Unsubscribe(const SubscriptionId id)
    {
        for (auto& [name, handlers] : GetHandlers())
        {
            (void)name;
            handlers.erase(std::remove_if(handlers.begin(), handlers.end(),
                [id](const HandlerEntry& entry) { return entry.id == id; }), handlers.end());
        }
    }

    static void Publish(const EngineEvent& event)
    {
        auto& handlers = GetHandlers();
        if (const auto it = handlers.find(event.name); it != handlers.end())
        {
            const auto snapshot = it->second;
            for (const auto& entry : snapshot) entry.handler(event);
        }
    }

    static void Clear() { GetHandlers().clear(); }

private:
    struct HandlerEntry { SubscriptionId id = 0; Handler handler; };
    static std::unordered_map<std::string, std::vector<HandlerEntry>>& GetHandlers()
    {
        static std::unordered_map<std::string, std::vector<HandlerEntry>> handlers;
        return handlers;
    }
    static SubscriptionId& NextSubscriptionId()
    {
        static SubscriptionId next = 1;
        return next;
    }
};
