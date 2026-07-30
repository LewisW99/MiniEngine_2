#pragma once

#include <nlohmann/json.hpp>
#include <algorithm>
#include "../Components/AnimationComponent.h"

namespace AnimationSerialization
{
    inline nlohmann::json WriteClip(const TransformAnimationClip& clip)
    {
        nlohmann::json result = {
            {"name", clip.name}, {"duration", clip.duration},
            {"positionKeys", nlohmann::json::array()},
            {"rotationKeys", nlohmann::json::array()},
            {"scaleKeys", nlohmann::json::array()}
        };
        const auto writeKeys = [](const std::vector<TransformKeyframe>& keys)
        {
            nlohmann::json values = nlohmann::json::array();
            for (const auto& key : keys)
                values.push_back({{"time", key.time}, {"value", {key.value.x, key.value.y, key.value.z}}});
            return values;
        };
        result["positionKeys"] = writeKeys(clip.positionKeys);
        result["rotationKeys"] = writeKeys(clip.rotationKeys);
        result["scaleKeys"] = writeKeys(clip.scaleKeys);
        return result;
    }

    inline void ReadClip(const nlohmann::json& source, TransformAnimationClip& clip)
    {
        if (!source.is_object()) return;
        clip.name = source.value("name", clip.name);
        clip.duration = source.value("duration", clip.duration);
        const auto readKeys = [](const nlohmann::json& values, std::vector<TransformKeyframe>& keys)
        {
            if (!values.is_array()) return;
            keys.clear();
            for (const auto& value : values)
            {
                if (!value.is_object()) continue;
                TransformKeyframe key; key.time = value.value("time", 0.0f);
                if (value.contains("value") && value["value"].is_array() && value["value"].size() >= 3)
                    key.value = {value["value"][0], value["value"][1], value["value"][2]};
                keys.push_back(key);
            }
        };
        if (source.contains("positionKeys")) readKeys(source["positionKeys"], clip.positionKeys);
        if (source.contains("rotationKeys")) readKeys(source["rotationKeys"], clip.rotationKeys);
        if (source.contains("scaleKeys")) readKeys(source["scaleKeys"], clip.scaleKeys);
    }

    inline nlohmann::json WriteAdvanced(const AnimationComponent& animation)
    {
        nlohmann::json states = nlohmann::json::array();
        for (const auto& state : animation.states)
            states.push_back({{"name", state.name}, {"loop", state.loop}, {"speed", state.speed},
                {"trimStart", state.trimStart}, {"trimEnd", state.trimEnd}, {"clip", WriteClip(state.clip)}});
        nlohmann::json transitions = nlohmann::json::array();
        for (const auto& transition : animation.transitions)
            transitions.push_back({{"from", transition.fromState}, {"to", transition.toState},
                {"parameter", transition.parameter}, {"threshold", transition.threshold},
                {"crossFadeSeconds", transition.crossFadeSeconds}, {"greaterOrEqual", transition.greaterOrEqual},
                {"priority", transition.priority}, {"canInterrupt", transition.canInterrupt}});
        nlohmann::json parameters = nlohmann::json::object();
        for (const auto& [name, value] : animation.parameters) parameters[name] = value;
        return {{"states", std::move(states)}, {"transitions", std::move(transitions)},
            {"parameters", std::move(parameters)}, {"currentState", animation.currentState},
            {"previousState", animation.previousState}, {"crossFadeDuration", animation.crossFadeDuration},
            {"crossFadeTime", animation.crossFadeTime}, {"applyRootMotion", animation.applyRootMotion}};
    }

    inline void ReadAdvanced(const nlohmann::json& source, AnimationComponent& animation)
    {
        animation.currentState = source.value("currentState", animation.currentState);
        animation.previousState = source.value("previousState", animation.previousState);
        animation.crossFadeDuration = source.value("crossFadeDuration", animation.crossFadeDuration);
        animation.crossFadeTime = source.value("crossFadeTime", animation.crossFadeTime);
        animation.applyRootMotion = source.value("applyRootMotion", animation.applyRootMotion);
        if (source.contains("parameters") && source["parameters"].is_object())
            for (auto it = source["parameters"].begin(); it != source["parameters"].end(); ++it)
                if (it.value().is_number()) animation.parameters[it.key()] = it.value().get<float>();
        if (source.contains("states") && source["states"].is_array())
        {
            animation.states.clear();
            for (const auto& value : source["states"])
            {
                if (!value.is_object()) continue;
                AnimationState state; state.name = value.value("name", std::string{});
                state.loop = value.value("loop", state.loop); state.speed = value.value("speed", state.speed);
                state.trimStart = value.value("trimStart", state.trimStart);
                if (value.contains("clip")) ReadClip(value["clip"], state.clip);
                state.trimEnd = value.value("trimEnd", state.clip.duration);
                animation.states.push_back(std::move(state));
            }
        }
        if (source.contains("transitions") && source["transitions"].is_array())
        {
            animation.transitions.clear();
            for (const auto& value : source["transitions"])
            {
                if (!value.is_object()) continue;
                AnimationTransition transition;
                transition.fromState = value.value("from", std::string{}); transition.toState = value.value("to", std::string{});
                transition.parameter = value.value("parameter", std::string{}); transition.threshold = value.value("threshold", transition.threshold);
                transition.crossFadeSeconds = value.value("crossFadeSeconds", transition.crossFadeSeconds);
                transition.greaterOrEqual = value.value("greaterOrEqual", transition.greaterOrEqual);
                transition.priority = value.value("priority", transition.priority);
                transition.canInterrupt = value.value("canInterrupt", transition.canInterrupt);
                animation.transitions.push_back(std::move(transition));
            }
        }
        const auto activeState = std::find_if(animation.states.begin(), animation.states.end(),
            [&](const auto& state) { return state.name == animation.currentState; });
        if (activeState != animation.states.end())
        {
            animation.playbackStart = std::clamp(activeState->trimStart, 0.0f, activeState->clip.duration);
            animation.playbackEnd = activeState->trimEnd > animation.playbackStart ?
                std::min(activeState->trimEnd, activeState->clip.duration) : activeState->clip.duration;
        }
    }
}
