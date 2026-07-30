#pragma once

#include <algorithm>
#include <compare>
#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct ColliderHandle
{
    std::uint32_t slot = UINT32_MAX;
    std::uint32_t generation = 0;

    [[nodiscard]] explicit operator bool() const
    {
        return slot != UINT32_MAX;
    }

    auto operator<=>(const ColliderHandle&) const = default;
};

struct PhysicsBackendCapabilities
{
    std::string backendId{ "mini-deterministic" };
    bool deterministic = true;
    bool supportsTriggers = true;
    bool supportsSweeps = true;
    bool supportsContinuousCollision = false;
    bool supportsJoints = false;
    std::uint32_t maximumColliders = 1'000'000;
};

struct PhysicsMaterialAsset
{
    std::string id{ "default" };
    float staticFriction = 0.6f;
    float dynamicFriction = 0.5f;
    float restitution = 0.0f;
    float density = 1.0f;

    [[nodiscard]] std::vector<std::string> Validate() const
    {
        std::vector<std::string> errors;
        if (id.empty()) errors.emplace_back("Physics material ID is required.");
        if (staticFriction < 0.0f || dynamicFriction < 0.0f)
            errors.emplace_back("Friction cannot be negative.");
        if (restitution < 0.0f || restitution > 1.0f)
            errors.emplace_back("Restitution must be between zero and one.");
        if (density <= 0.0f || density > 100'000.0f)
            errors.emplace_back("Density must be positive and bounded.");
        return errors;
    }

    [[nodiscard]] nlohmann::json ToJson() const
    {
        return {
            { "format", "MiniEnginePhysicsMaterial" }, { "version", 1 }, { "id", id },
            { "staticFriction", staticFriction }, { "dynamicFriction", dynamicFriction },
            { "restitution", restitution }, { "density", density }
        };
    }

    static bool FromJson(const nlohmann::json& input, PhysicsMaterialAsset& output, std::string& error)
    {
        if (!input.is_object() || input.value("format", std::string{}) != "MiniEnginePhysicsMaterial" ||
            input.value("version", 0) != 1)
        {
            error = "Unsupported physics material format.";
            return false;
        }
        PhysicsMaterialAsset parsed;
        parsed.id = input.value("id", std::string{});
        parsed.staticFriction = input.value("staticFriction", parsed.staticFriction);
        parsed.dynamicFriction = input.value("dynamicFriction", parsed.dynamicFriction);
        parsed.restitution = input.value("restitution", parsed.restitution);
        parsed.density = input.value("density", parsed.density);
        const auto errors = parsed.Validate();
        if (!errors.empty())
        {
            error = errors.front();
            return false;
        }
        output = std::move(parsed);
        error.clear();
        return true;
    }
};

struct CharacterControllerPreset
{
    std::string id{ "human" };
    float radius = 0.35f;
    float height = 1.8f;
    float slopeLimitDegrees = 45.0f;
    float stepOffset = 0.3f;
    float movementSpeed = 4.0f;
    float jumpImpulse = 5.5f;

    [[nodiscard]] std::vector<std::string> Validate() const
    {
        std::vector<std::string> errors;
        if (id.empty()) errors.emplace_back("Controller preset ID is required.");
        if (radius <= 0.0f || height < radius * 2.0f)
            errors.emplace_back("Controller height must contain its radius.");
        if (slopeLimitDegrees < 0.0f || slopeLimitDegrees > 89.0f)
            errors.emplace_back("Slope limit must be between zero and 89 degrees.");
        if (stepOffset < 0.0f || stepOffset > height)
            errors.emplace_back("Step offset must fit inside the controller.");
        if (movementSpeed < 0.0f || jumpImpulse < 0.0f)
            errors.emplace_back("Movement values cannot be negative.");
        return errors;
    }

    [[nodiscard]] nlohmann::json ToJson() const
    {
        return {
            { "format", "MiniEngineCharacterControllerPreset" }, { "version", 1 }, { "id", id },
            { "radius", radius }, { "height", height }, { "slopeLimitDegrees", slopeLimitDegrees },
            { "stepOffset", stepOffset }, { "movementSpeed", movementSpeed }, { "jumpImpulse", jumpImpulse }
        };
    }

    static bool FromJson(const nlohmann::json& input, CharacterControllerPreset& output, std::string& error)
    {
        if (!input.is_object() ||
            input.value("format", std::string{}) != "MiniEngineCharacterControllerPreset" ||
            input.value("version", 0) != 1)
        {
            error = "Unsupported character-controller preset format.";
            return false;
        }
        CharacterControllerPreset parsed;
        parsed.id = input.value("id", std::string{});
        parsed.radius = input.value("radius", parsed.radius);
        parsed.height = input.value("height", parsed.height);
        parsed.slopeLimitDegrees = input.value("slopeLimitDegrees", parsed.slopeLimitDegrees);
        parsed.stepOffset = input.value("stepOffset", parsed.stepOffset);
        parsed.movementSpeed = input.value("movementSpeed", parsed.movementSpeed);
        parsed.jumpImpulse = input.value("jumpImpulse", parsed.jumpImpulse);
        const auto errors = parsed.Validate();
        if (!errors.empty())
        {
            error = errors.front();
            return false;
        }
        output = std::move(parsed);
        error.clear();
        return true;
    }
};

