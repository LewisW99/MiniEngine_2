#pragma once

#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>
#include "AssetDatabase/AssetReference.h"
#include "Components/CameraFollowComponent.h"
#include "Components/AnimationComponent.h"
#include "Components/AudioListenerComponent.h"
#include "Components/AudioSourceComponent.h"
#include "Components/ColliderComponent.h"
#include "Components/DialogueComponent.h"
#include "Components/EnvironmentComponent.h"
#include "Components/LightComponent.h"
#include "Components/HierarchyComponent.h"
#include "Components/MaterialComponent.h"
#include "Components/MeshComponent.h"
#include "Components/NavAgentComponent.h"
#include "Components/NavWaypointComponent.h"
#include "Components/ParticleEffectComponent.h"
#include "Components/PostProcessVolumeComponent.h"
#include "Components/PopulationComponent.h"
#include "Components/ScenePersistenceComponent.h"
#include "Components/StaticSceneComponent.h"
#include "Components/TagComponent.h"
#include "Components/Physics/PhysicsComponent.h"
#include "Components/PlayerControllerComponent.h"
#include "Serialization/AtomicJsonFile.h"
#include "Serialization/AnimationSerialization.h"
#include "Serialization/ComponentSchema.h"
#include "Serialization/RegisteredComponentSerializers.h"
#include "Components/RuntimeUIComponent.h"
#include "ECS/ComponentManager.h"
#include "ECS/EntityManager.h"
#include "ECS/EntityMeta.h"
#include "Scripting/ScriptComponent.h"
#include "TransformSystem.h"

using json = nlohmann::json;

class SceneSerializer
{
public:
    static constexpr int CurrentSceneVersion = 2;

    static void RegisterSceneComponentTypes(ComponentManager& components)
    {
        if (!components.IsComponentRegistered<TransformComponent>()) components.RegisterComponent<TransformComponent>("TransformComponent");
        if (!components.IsComponentRegistered<PhysicsComponent>()) components.RegisterComponent<PhysicsComponent>("PhysicsComponent");
        if (!components.IsComponentRegistered<ScriptComponent>()) components.RegisterComponent<ScriptComponent>("ScriptComponent");
        if (!components.IsComponentRegistered<PlayerControllerComponent>()) components.RegisterComponent<PlayerControllerComponent>("PlayerControllerComponent");
        if (!components.IsComponentRegistered<CameraFollowComponent>()) components.RegisterComponent<CameraFollowComponent>("CameraFollowComponent");
        if (!components.IsComponentRegistered<ColliderComponent>()) components.RegisterComponent<ColliderComponent>("ColliderComponent");
        if (!components.IsComponentRegistered<MaterialComponent>()) components.RegisterComponent<MaterialComponent>("MaterialComponent");
        if (!components.IsComponentRegistered<MeshComponent>()) components.RegisterComponent<MeshComponent>("MeshComponent");
        if (!components.IsComponentRegistered<LightComponent>()) components.RegisterComponent<LightComponent>("LightComponent");
        if (!components.IsComponentRegistered<HierarchyComponent>()) components.RegisterComponent<HierarchyComponent>("HierarchyComponent");
        if (!components.IsComponentRegistered<TagComponent>()) components.RegisterComponent<TagComponent>("TagComponent");
        if (!components.IsComponentRegistered<AnimationComponent>()) components.RegisterComponent<AnimationComponent>("AnimationComponent");
        if (!components.IsComponentRegistered<AudioListenerComponent>()) components.RegisterComponent<AudioListenerComponent>("AudioListenerComponent");
        if (!components.IsComponentRegistered<AudioSourceComponent>()) components.RegisterComponent<AudioSourceComponent>("AudioSourceComponent");
        if (!components.IsComponentRegistered<StaticSceneComponent>()) components.RegisterComponent<StaticSceneComponent>("StaticSceneComponent");
        if (!components.IsComponentRegistered<PostProcessVolumeComponent>()) components.RegisterComponent<PostProcessVolumeComponent>("PostProcessVolumeComponent");
        if (!components.IsComponentRegistered<EnvironmentComponent>()) components.RegisterComponent<EnvironmentComponent>("EnvironmentComponent");
        if (!components.IsComponentRegistered<ParticleEffectComponent>()) components.RegisterComponent<ParticleEffectComponent>("ParticleEffectComponent");
        if (!components.IsComponentRegistered<ScenePersistenceComponent>()) components.RegisterComponent<ScenePersistenceComponent>("ScenePersistenceComponent");
        if (!components.IsComponentRegistered<NavAgentComponent>()) components.RegisterComponent<NavAgentComponent>("NavAgentComponent");
        if (!components.IsComponentRegistered<NavWaypointComponent>()) components.RegisterComponent<NavWaypointComponent>("NavWaypointComponent");
        if (!components.IsComponentRegistered<PopulationComponent>()) components.RegisterComponent<PopulationComponent>("PopulationComponent");
        if (!components.IsComponentRegistered<RuntimeUIComponent>()) components.RegisterComponent<RuntimeUIComponent>("RuntimeUIComponent");
        if (!components.IsComponentRegistered<DialogueComponent>()) components.RegisterComponent<DialogueComponent>("DialogueComponent");
    }

    static json WriteEntityIdArray(const std::vector<Entity>& entities)
    {
        json ids = json::array();
        for (const Entity entity : entities)
        {
            if (entity)
            {
                ids.push_back(entity.id);
            }
        }
        return ids;
    }

    static Entity RemapEntityReference(
        const EntityID oldId,
        const std::unordered_map<EntityID, Entity>& entityMap,
        const char* fieldName)
    {
        if (oldId == INVALID_ENTITY)
        {
            return {};
        }

        const auto found = entityMap.find(oldId);
        if (found != entityMap.end())
        {
            return found->second;
        }

        std::cerr << "[SceneSerializer] Missing entity reference for "
            << fieldName << ": old id " << oldId << "\n";
        return {};
    }

    static std::vector<Entity> RemapEntityList(
        const json& source,
        const std::unordered_map<EntityID, Entity>& entityMap,
        const char* fieldName)
    {
        std::vector<Entity> remapped;
        if (!source.is_array())
        {
            return remapped;
        }

        for (const auto& item : source)
        {
            EntityID oldId = INVALID_ENTITY;
            if (!TryReadEntityId(item, oldId))
            {
                std::cerr << "[SceneSerializer] Invalid entity reference in "
                    << fieldName << "\n";
                continue;
            }

            const Entity entity = RemapEntityReference(
                oldId,
                entityMap,
                fieldName);
            if (entity)
            {
                remapped.push_back(entity);
            }
        }

        return remapped;
    }

    static void Save(const std::string& path,
        const EntityManager& entities,
        const ComponentManager& comps,
        const EntityMeta& meta)
    {
        json root;
        root["format"] = "MiniEngineScene";
        root["version"] = CurrentSceneVersion;
        root["componentVersions"] = ComponentSchema::CurrentVersions();
        root["entities"] = json::array();

        for (uint32_t id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!entities.IsAlive(entity))
            {
                continue;
            }

            json entry;
            entry["id"] = entity.id;
            entry["generation"] = entity.generation;
            entry["name"] = meta.names.count(entity.id)
                ? meta.names.at(entity.id)
                : "Entity " + std::to_string(entity.id);
            RegisteredComponentSerializers::Builtins().WriteAll(entity, comps, entry);

            if (comps.HasComponent<MeshComponent>(entity))
            {
                const auto& mesh = comps.GetComponent<MeshComponent>(entity);
                entry["mesh"] = {
                    { "path", mesh.meshPath }
                };
                AssetReference::WriteGuid(entry["mesh"], "guid", mesh.meshPath);
            }

            if (comps.HasComponent<MaterialComponent>(entity))
            {
                const auto& material = comps.GetComponent<MaterialComponent>(entity);
                entry["material"] = {
                    { "albedo", { material.albedo.x, material.albedo.y, material.albedo.z } },
                    { "specular", material.specular },
                    { "shininess", material.shininess },
                    { "albedoTexture", material.albedoTexture },
                    { "useTexture", material.useTexture },
                    { "normalTexture", material.normalTexture },
                    { "roughnessTexture", material.roughnessTexture },
                    { "metallicTexture", material.metallicTexture },
                    { "ambientOcclusionTexture", material.ambientOcclusionTexture },
                    { "emissionTexture", material.emissionTexture },
                    { "heightTexture", material.heightTexture },
                    { "useNormalMap", material.useNormalMap },
                    { "useRoughnessMap", material.useRoughnessMap },
                    { "useMetallicMap", material.useMetallicMap },
                    { "useAmbientOcclusionMap", material.useAmbientOcclusionMap },
                    { "useEmissionMap", material.useEmissionMap },
                    { "useHeightMap", material.useHeightMap },
                    { "tiling", { material.tiling.x, material.tiling.y } },
                    { "offset", { material.offset.x, material.offset.y } },
                    { "tint", { material.tint.x, material.tint.y, material.tint.z } },
                    { "roughness", material.roughness },
                    { "metallic", material.metallic },
                    { "ambientOcclusion", material.ambientOcclusion },
                    { "emissionStrength", material.emissionStrength },
                    { "opacity", material.opacity },
                    { "blendMode", static_cast<int>(material.blendMode) },
                    { "twoSided", material.twoSided }
                };
                AssetReference::WriteGuid(entry["material"], "albedoTextureGuid", material.albedoTexture);
                AssetReference::WriteGuid(entry["material"], "normalTextureGuid", material.normalTexture);
                AssetReference::WriteGuid(entry["material"], "roughnessTextureGuid", material.roughnessTexture);
                AssetReference::WriteGuid(entry["material"], "metallicTextureGuid", material.metallicTexture);
                AssetReference::WriteGuid(entry["material"], "ambientOcclusionTextureGuid", material.ambientOcclusionTexture);
                AssetReference::WriteGuid(entry["material"], "emissionTextureGuid", material.emissionTexture);
                AssetReference::WriteGuid(entry["material"], "heightTextureGuid", material.heightTexture);
            }

            if (comps.HasComponent<LightComponent>(entity))
            {
                const auto& light = comps.GetComponent<LightComponent>(entity);
                entry["light"] = {
                    { "type", static_cast<int>(light.type) },
                    { "mode", static_cast<int>(light.mode) },
                    { "direction", { light.direction.x, light.direction.y, light.direction.z } },
                    { "color", { light.color.x, light.color.y, light.color.z } },
                    { "intensity", light.intensity },
                    { "enabled", light.enabled },
                    { "shadowMode", static_cast<int>(light.shadowMode) },
                    { "castShadows", light.castShadows },
                    { "range", light.range },
                    { "spotInnerAngle", light.spotInnerAngle },
                    { "spotAngle", light.spotAngle },
                    { "layerMask", light.layerMask },
                    { "shadowBias", light.shadowBias },
                    { "shadowNormalBias", light.shadowNormalBias },
                    { "shadowResolution", light.shadowResolution },
                    { "staticShadowCache", light.staticShadowCache },
                    { "areaWidth", light.areaWidth },
                    { "areaHeight", light.areaHeight },
                    { "lightmapSize", light.lightmapSize },
                    { "bounceCount", light.bounceCount },
                    { "ambientOcclusion", light.ambientOcclusion },
                    { "fogContribution", light.fogContribution },
                    { "includeInBake", light.includeInBake },
                    { "baked", light.baked },
                    { "lightmapPath", light.lightmapPath }
                };
            }

            if (comps.HasComponent<StaticSceneComponent>(entity))
            {
                const auto& staticScene = comps.GetComponent<StaticSceneComponent>(entity);
                entry["staticScene"] = {
                    { "isStatic", staticScene.isStatic },
                    { "includeInLightBake", staticScene.includeInLightBake },
                    { "contributeGI", staticScene.contributeGI },
                    { "receiveLightmap", staticScene.receiveLightmap },
                    { "castBakedShadows", staticScene.castBakedShadows },
                    { "lightmapSize", staticScene.lightmapSize },
                    { "lightmapPath", staticScene.lightmapPath },
                    { "lightmapUvScale", { staticScene.lightmapUvScale.x, staticScene.lightmapUvScale.y } },
                    { "lightmapUvOffset", { staticScene.lightmapUvOffset.x, staticScene.lightmapUvOffset.y } },
                    { "bakedLighting", { staticScene.bakedLighting.r, staticScene.bakedLighting.g, staticScene.bakedLighting.b } }
                };
            }

            if (comps.HasComponent<ScenePersistenceComponent>(entity))
            {
                const auto& persistence = comps.GetComponent<ScenePersistenceComponent>(entity);
                entry["scenePersistence"] = {
                    { "persistentAcrossScenes", persistence.persistentAcrossScenes },
                    { "saveEntityState", persistence.saveEntityState },
                    { "restoreOnLoad", persistence.restoreOnLoad },
                    { "persistenceKey", persistence.persistenceKey },
                    { "onBeforeSceneUnload", persistence.onBeforeSceneUnload },
                    { "onAfterSceneLoaded", persistence.onAfterSceneLoaded }
                };
            }

            if (comps.HasComponent<EnvironmentComponent>(entity))
            {
                const auto& environment = comps.GetComponent<EnvironmentComponent>(entity);
                entry["environment"] = {
                    { "ambientColor", { environment.ambientColor.x, environment.ambientColor.y, environment.ambientColor.z } },
                    { "skyColor", { environment.skyColor.x, environment.skyColor.y, environment.skyColor.z } },
                    { "skyboxPath", environment.skyboxPath },
                    { "globalFog", environment.globalFog },
                    { "fogColor", { environment.fogColor.x, environment.fogColor.y, environment.fogColor.z } },
                    { "fogStart", environment.fogStart },
                    { "fogEnd", environment.fogEnd },
                    { "fogDensity", environment.fogDensity },
                    { "exposure", environment.exposure },
                    { "timeOfDay", environment.timeOfDay },
                    { "timeOfDayEnabled", environment.timeOfDayEnabled },
                    { "globalIllumination", environment.globalIllumination },
                    { "bounceCount", environment.bounceCount },
                    { "bounceIntensity", environment.bounceIntensity }
                };
                AssetReference::WriteGuid(entry["environment"], "skyboxGuid", environment.skyboxPath);
            }

            if (comps.HasComponent<PostProcessVolumeComponent>(entity))
            {
                const auto& post = comps.GetComponent<PostProcessVolumeComponent>(entity);
                entry["postProcessVolume"] = {
                    { "enabled", post.enabled },
                    { "isGlobal", post.isGlobal },
                    { "priority", post.priority },
                    { "blendDistance", post.blendDistance },
                    { "blendWeight", post.blendWeight },
                    { "overrides", post.overrides },
                    { "bloom", post.bloom },
                    { "bloomIntensity", post.bloomIntensity },
                    { "bloomThreshold", post.bloomThreshold },
                    { "bloomSoftKnee", post.bloomSoftKnee },
                    { "exposure", post.exposure },
                    { "contrast", post.contrast },
                    { "saturation", post.saturation },
                    { "vignette", post.vignette },
                    { "vignetteStrength", post.vignetteStrength },
                    { "chromaticAberration", post.chromaticAberration },
                    { "colorGrading", post.colorGrading },
                    { "lutPath", post.lutPath },
                    { "lutIntensity", post.lutIntensity },
                    { "toneMapping", static_cast<int>(post.toneMapping) },
                    { "fxaa", post.fxaa },
                    { "depthOfField", post.depthOfField },
                    { "focalDistance", post.focalDistance },
                    { "aperture", post.aperture }
                };
                AssetReference::WriteGuid(entry["postProcessVolume"], "lutGuid", post.lutPath);
            }

            if (comps.HasComponent<ParticleEffectComponent>(entity))
            {
                const auto& particle = comps.GetComponent<ParticleEffectComponent>(entity);
                entry["particleEffect"] = {
                    { "enabled", particle.enabled },
                    { "looping", particle.looping },
                    { "playOnStart", particle.playOnStart },
                    { "duration", particle.duration },
                    { "emissionRate", particle.emissionRate },
                    { "startSize", particle.startSize },
                    { "endSize", particle.endSize },
                    { "startColor", { particle.startColor.r, particle.startColor.g, particle.startColor.b, particle.startColor.a } },
                    { "endColor", { particle.endColor.r, particle.endColor.g, particle.endColor.b, particle.endColor.a } },
                    { "speed", particle.speed },
                    { "spreadAngle", particle.spreadAngle },
                    { "texturePath", particle.texturePath }
                };
                AssetReference::WriteGuid(entry["particleEffect"], "textureGuid", particle.texturePath);
            }

            if (comps.HasComponent<PhysicsComponent>(entity))
            {
                const auto& physics = comps.GetComponent<PhysicsComponent>(entity);
                entry["physics"] = {
                    { "enabled", physics.enabled },
                    { "mass", physics.mass },
                    { "linearDamping", physics.linearDamping },
                    { "velocity", { physics.velocity.x, physics.velocity.y, physics.velocity.z } },
                    { "useGravity", physics.useGravity },
                    { "groundHeight", physics.groundHeight },
                    { "jumpImpulse", physics.jumpImpulse },
                    { "slopeLimitDegrees", physics.slopeLimitDegrees },
                    { "stepOffset", physics.stepOffset }
                };
            }

            if (comps.HasComponent<ColliderComponent>(entity))
            {
                const auto& collider = comps.GetComponent<ColliderComponent>(entity);
                entry["collider"] = {
                    { "halfExtents", { collider.halfExtents.x, collider.halfExtents.y, collider.halfExtents.z } },
                    { "shape", static_cast<int>(collider.shape) },
                    { "bodyType", static_cast<int>(collider.bodyType) },
                    { "radius", collider.radius },
                    { "capsuleHalfHeight", collider.capsuleHalfHeight },
                    { "isStatic", collider.isStatic },
                    { "mode", static_cast<int>(collider.mode) },
                    { "layer", collider.layer },
                    { "mask", collider.mask }
                };
            }

            if (comps.HasComponent<ScriptComponent>(entity))
            {
                const auto& script = comps.GetComponent<ScriptComponent>(entity);
                entry["script"] = {
                    { "path", script.ScriptPath },
                    { "logicMode", static_cast<int>(script.LogicMode) },
                    { "packageMode", static_cast<int>(script.PackageMode) },
                    { "visualGraphPath", script.VisualGraphPath },
                    { "useOnCreate", script.UseOnCreate },
                    { "useOnEnable", script.UseOnEnable },
                    { "useOnStart", script.UseOnStart },
                    { "useOnUpdate", script.UseOnUpdate },
                    { "useOnFixedUpdate", script.UseOnFixedUpdate },
                    { "useOnDisable", script.UseOnDisable },
                    { "useOnDestroy", script.UseOnDestroy },
                    { "useOnCollision", script.UseOnCollision },
                    { "useOnTrigger", script.UseOnTrigger },
                    { "useOnInput", script.UseOnInput },
                    { "useOnEvent", script.UseOnEvent },
                    { "useOnSceneLoaded", script.UseOnSceneLoaded },
                    { "preserveStateOnReload", script.PreserveStateOnReload }
                };
                AssetReference::WriteGuid(entry["script"], "guid", script.ScriptPath);
                AssetReference::WriteGuid(entry["script"], "visualGraphGuid", script.VisualGraphPath);
            }

            if (comps.HasComponent<DialogueComponent>(entity))
            {
                const auto& dialogue = comps.GetComponent<DialogueComponent>(entity);
                entry["dialogue"] = {
                    { "nextEntryId", dialogue.nextEntryId },
                    { "entries", json::array() }
                };

                for (const auto& dialogueEntry : dialogue.entries)
                {
                    entry["dialogue"]["entries"].push_back({
                        { "id", dialogueEntry.id },
                        { "text", dialogueEntry.text },
                        { "speaker", dialogueEntry.speaker },
                        { "localizationKey", dialogueEntry.localizationKey },
                        { "nextEntryId", dialogueEntry.nextEntryId },
                        { "eventName", dialogueEntry.eventName },
                        { "luaFunction", dialogueEntry.luaFunction },
                        { "visualGraphEvent", dialogueEntry.visualGraphEvent }
                    });
                }
            }

            if (comps.HasComponent<AudioSourceComponent>(entity))
            {
                const auto& audio = comps.GetComponent<AudioSourceComponent>(entity);
                entry["audioSource"] = {
                    { "path", audio.path },
                    { "loop", audio.loop },
                    { "playOnStart", audio.playOnStart },
                    { "volume", audio.volume },
                    { "pitch", audio.pitch },
                    { "spatial", audio.spatial },
                    { "minDistance", audio.minDistance },
                    { "maxDistance", audio.maxDistance },
                    { "bus", static_cast<int>(audio.bus) },
                    { "priority", audio.priority },
                    { "streaming", audio.streaming },
                    { "enabled", audio.enabled }
                };
                AssetReference::WriteGuid(entry["audioSource"], "guid", audio.path);
            }

            if (comps.HasComponent<AudioListenerComponent>(entity))
            {
                const auto& listener = comps.GetComponent<AudioListenerComponent>(entity);
                entry["audioListener"] = {
                    { "active", listener.active },
                    { "gain", listener.gain }
                };
            }

            if (comps.HasComponent<AnimationComponent>(entity))
            {
                const auto& animation = comps.GetComponent<AnimationComponent>(entity);
                json clip;
                clip["name"] = animation.clip.name;
                clip["duration"] = animation.clip.duration;
                clip["positionKeys"] = json::array();
                clip["rotationKeys"] = json::array();
                clip["scaleKeys"] = json::array();

                for (const auto& key : animation.clip.positionKeys)
                {
                    clip["positionKeys"].push_back({ { "time", key.time }, { "value", { key.value.x, key.value.y, key.value.z } } });
                }
                for (const auto& key : animation.clip.rotationKeys)
                {
                    clip["rotationKeys"].push_back({ { "time", key.time }, { "value", { key.value.x, key.value.y, key.value.z } } });
                }
                for (const auto& key : animation.clip.scaleKeys)
                {
                    clip["scaleKeys"].push_back({ { "time", key.time }, { "value", { key.value.x, key.value.y, key.value.z } } });
                }

                json events = json::array();
                for (const auto& event : animation.events)
                {
                    events.push_back({
                        { "name", event.name },
                        { "time", event.time },
                        { "luaFunction", event.luaFunction },
                        { "audioPath", event.audioPath }
                        });
                }

                entry["animation"] = {
                    { "asset", animation.animationAsset },
                    { "animationAsset", animation.animationAsset },
                    { "playing", animation.playing },
                    { "loop", animation.loop },
                    { "speed", animation.speed },
                    { "currentTime", animation.currentTime },
                    { "clip", clip },
                    { "events", events }
                };
                entry["animation"].update(AnimationSerialization::WriteAdvanced(animation));
                AssetReference::WriteGuid(entry["animation"], "animationAssetGuid", animation.animationAsset);
            }

            if (comps.HasComponent<NavWaypointComponent>(entity))
            {
                entry["navWaypoint"] = {
                    { "links", WriteEntityIdArray(comps.GetComponent<NavWaypointComponent>(entity).links) }
                };
            }

            if (comps.HasComponent<NavAgentComponent>(entity))
            {
                const auto& nav = comps.GetComponent<NavAgentComponent>(entity);
                entry["navAgent"] = {
                    { "mode", static_cast<int>(nav.mode) },
                    { "waypoints", WriteEntityIdArray(nav.waypointEntities) },
                    { "target", nav.targetEntity ? nav.targetEntity.id : INVALID_ENTITY },
                    { "speed", nav.speed },
                    { "stoppingDistance", nav.stoppingDistance },
                    { "radius", nav.radius },
                    { "height", nav.height },
                    { "maxSlopeDegrees", nav.maxSlopeDegrees },
                    { "stepHeight", nav.stepHeight },
                    { "repathInterval", nav.repathInterval },
                    { "currentWaypointIndex", nav.currentWaypointIndex },
                    { "loop", nav.loop },
                    { "active", nav.active }
                };
            }

            if (comps.HasComponent<PopulationComponent>(entity))
            {
                const auto& population = comps.GetComponent<PopulationComponent>(entity);
                entry["population"] = {
                    { "active", population.active },
                    { "behavior", static_cast<int>(population.behavior) },
                    { "moveSpeed", population.moveSpeed },
                    { "wanderRadius", population.wanderRadius },
                    { "retargetSeconds", population.retargetSeconds },
                    { "despawnDistance", population.despawnDistance }
                };
            }

            if (comps.HasComponent<RuntimeUIComponent>(entity))
            {
                const auto& ui = comps.GetComponent<RuntimeUIComponent>(entity);
                entry["runtimeUI"] = {
                    { "isScreenUI", ui.isScreenUI },
                    { "isCanvasRoot", ui.isCanvasRoot },
                    { "type", static_cast<int>(ui.type) },
                    { "anchor", static_cast<int>(ui.anchor) },
                    { "canvasId", ui.canvasId },
                    { "text", ui.text },
                    { "texturePath", ui.texturePath },
                    { "buttonEvent", ui.buttonEvent },
                    { "luaFunction", ui.luaFunction },
                    { "luaArgumentType", static_cast<int>(ui.luaArgumentType) },
                    { "luaStringArgument", ui.luaStringArgument },
                    { "luaBoolArgument", ui.luaBoolArgument },
                    { "luaIntArgument", ui.luaIntArgument },
                    { "offsetX", ui.offsetX },
                    { "offsetY", ui.offsetY },
                    { "width", ui.width },
                    { "height", ui.height },
                    { "referenceWidth", ui.referenceWidth },
                    { "referenceHeight", ui.referenceHeight },
                    { "spacing", ui.spacing },
                    { "value", ui.value },
                    { "minimum", ui.minimum },
                    { "maximum", ui.maximum },
                    { "layout", static_cast<int>(ui.layout) },
                    { "buttonColor", { ui.buttonColor.r, ui.buttonColor.g, ui.buttonColor.b, ui.buttonColor.a } },
                    { "buttonHoveredColor", { ui.buttonHoveredColor.r, ui.buttonHoveredColor.g, ui.buttonHoveredColor.b, ui.buttonHoveredColor.a } },
                    { "buttonPressedColor", { ui.buttonPressedColor.r, ui.buttonPressedColor.g, ui.buttonPressedColor.b, ui.buttonPressedColor.a } },
                    { "textColor", { ui.textColor.r, ui.textColor.g, ui.textColor.b, ui.textColor.a } },
                    { "visible", ui.visible },
                    { "interactable", ui.interactable },
                    { "focusable", ui.focusable },
                    { "navigationOrder", ui.navigationOrder }
                };
                AssetReference::WriteGuid(entry["runtimeUI"], "textureGuid", ui.texturePath);
            }

            if (comps.HasComponent<PlayerControllerComponent>(entity))
            {
                const auto& controller = comps.GetComponent<PlayerControllerComponent>(entity);
                entry["playerController"] = {
                    { "moveSpeed", controller.moveSpeed },
                    { "lookSpeed", controller.lookSpeed }
                };
            }

            if (comps.HasComponent<CameraFollowComponent>(entity))
            {
                const auto& follow = comps.GetComponent<CameraFollowComponent>(entity);
                entry["cameraFollow"] = {
                    { "target", follow.target ? follow.target.id : INVALID_ENTITY },
                    { "distance", follow.distance },
                    { "height", follow.height },
                    { "smoothness", follow.smoothness }
                };
            }

            root["entities"].push_back(entry);
        }

        if (!AtomicJsonFile::Save(path, root))
        {
            throw std::runtime_error("Failed to atomically save scene: " + path);
        }
    }

    static void Load(const std::string& path,
        EntityManager& entities,
        ComponentManager& comps,
        EntityMeta& meta)
    {
        std::ifstream file(path);
        if (!file.is_open())
        {
            return;
        }

        json root = json::parse(file, nullptr, false);
        if (root.is_discarded())
        {
            std::cerr << "[SceneSerializer] Invalid scene JSON: "
                << path << "\n";
            return;
        }

        if (root.is_array())
        {
            json migrated;
            migrated["format"] = "MiniEngineScene";
            migrated["version"] = 0;
            migrated["entities"] = std::move(root);
            root = std::move(migrated);
        }
        else if (!root.is_object())
        {
            std::cerr << "[SceneSerializer] Scene root must be an object: "
                << path << "\n";
            return;
        }

        if (!MigrateSceneRoot(root, path))
        {
            return;
        }

        if (!root.contains("entities") || !root["entities"].is_array())
        {
            std::cerr << "[SceneSerializer] Scene has no entities array: "
                << path << "\n";
            return;
        }

        entities.Clear();
        comps.Clear();
        meta.Clear();

        std::unordered_map<EntityID, Entity> entityMap;
        std::vector<std::pair<Entity, json>> pendingEntries;
        EntityID fallbackOldId = 0;

        for (const auto& entry : root["entities"])
        {
            if (!entry.is_object())
            {
                std::cerr << "[SceneSerializer] Skipping malformed entity entry in "
                    << path << "\n";
                continue;
            }

            const Entity entity = entities.CreateEntity();
            const EntityID oldId = ReadEntityIdField(entry, "id", fallbackOldId);
            ++fallbackOldId;
            entityMap[oldId] = entity;
            ComponentSchema::ReportUnknownEntityFields(entry, path);
            pendingEntries.push_back({ entity, entry });

            meta.SetName(entity, ReadStringField(entry, "name", "Entity " + std::to_string(entity.id)));

        }

        for (const auto& [entity, entry] : pendingEntries)
        {
            RegisteredComponentSerializers::Builtins().ReadAll(entity, comps, entry);

            if (entry.contains("mesh"))
            {
                MeshComponent mesh;
                mesh.meshPath = AssetReference::ReadPath(entry["mesh"], "path", "guid", "builtin://cube");
                comps.AddComponent(entity, mesh);
            }

            if (entry.contains("material"))
            {
                MaterialComponent material;
                const auto& materialEntry = entry["material"];

                material.albedo = ReadVec3Field(materialEntry, "albedo", material.albedo);

                material.specular = materialEntry.value("specular", material.specular);
                material.shininess = materialEntry.value("shininess", material.shininess);
                material.albedoTexture = AssetReference::ReadPath(
                    materialEntry,
                    "albedoTexture",
                    "albedoTextureGuid",
                    materialEntry.value("albedoTexturePath", std::string{}));
                material.useTexture = materialEntry.value("useTexture", false);
                material.normalTexture = AssetReference::ReadPath(materialEntry, "normalTexture", "normalTextureGuid", "");
                material.roughnessTexture = AssetReference::ReadPath(materialEntry, "roughnessTexture", "roughnessTextureGuid", "");
                material.metallicTexture = AssetReference::ReadPath(materialEntry, "metallicTexture", "metallicTextureGuid", "");
                material.ambientOcclusionTexture = AssetReference::ReadPath(materialEntry, "ambientOcclusionTexture", "ambientOcclusionTextureGuid", "");
                material.emissionTexture = AssetReference::ReadPath(materialEntry, "emissionTexture", "emissionTextureGuid", "");
                material.heightTexture = AssetReference::ReadPath(materialEntry, "heightTexture", "heightTextureGuid", "");
                material.useNormalMap = materialEntry.value("useNormalMap", material.useNormalMap);
                material.useRoughnessMap = materialEntry.value("useRoughnessMap", material.useRoughnessMap);
                material.useMetallicMap = materialEntry.value("useMetallicMap", material.useMetallicMap);
                material.useAmbientOcclusionMap = materialEntry.value("useAmbientOcclusionMap", material.useAmbientOcclusionMap);
                material.useEmissionMap = materialEntry.value("useEmissionMap", material.useEmissionMap);
                material.useHeightMap = materialEntry.value("useHeightMap", material.useHeightMap);
                material.tiling = ReadVec2Field(materialEntry, "tiling", material.tiling);
                material.offset = ReadVec2Field(materialEntry, "offset", material.offset);
                material.tint = ReadVec3Field(materialEntry, "tint", material.tint);
                material.roughness = materialEntry.value("roughness", material.roughness);
                material.metallic = materialEntry.value("metallic", material.metallic);
                material.ambientOcclusion = materialEntry.value("ambientOcclusion", material.ambientOcclusion);
                material.emissionStrength = materialEntry.value("emissionStrength", material.emissionStrength);
                material.opacity = materialEntry.value("opacity", material.opacity);
                material.blendMode = static_cast<MaterialBlendMode>(materialEntry.value("blendMode", static_cast<int>(material.blendMode)));
                material.twoSided = materialEntry.value("twoSided", material.twoSided);
                comps.AddComponent(entity, material);
            }

            if (entry.contains("light"))
            {
                LightComponent light;
                const auto& lightEntry = entry["light"];

                light.type = static_cast<LightType>(lightEntry.value("type", static_cast<int>(light.type)));
                light.mode = static_cast<LightMode>(lightEntry.value("mode", static_cast<int>(light.mode)));
                light.direction = ReadVec3Field(lightEntry, "direction", light.direction);
                light.color = ReadVec3Field(lightEntry, "color", light.color);
                light.intensity = lightEntry.value("intensity", light.intensity);
                light.enabled = lightEntry.value("enabled", true);
                light.shadowMode = static_cast<ShadowMode>(lightEntry.value("shadowMode", static_cast<int>(light.shadowMode)));
                light.castShadows = lightEntry.value("castShadows", light.castShadows);
                light.range = lightEntry.value("range", light.range);
                light.spotInnerAngle = lightEntry.value("spotInnerAngle", light.spotInnerAngle);
                light.spotAngle = lightEntry.value("spotAngle", light.spotAngle);
                light.layerMask = lightEntry.value("layerMask", light.layerMask);
                light.shadowBias = lightEntry.value("shadowBias", light.shadowBias);
                light.shadowNormalBias = lightEntry.value("shadowNormalBias", light.shadowNormalBias);
                light.shadowResolution = lightEntry.value("shadowResolution", light.shadowResolution);
                light.staticShadowCache = lightEntry.value("staticShadowCache", light.staticShadowCache);
                light.areaWidth = lightEntry.value("areaWidth", light.areaWidth);
                light.areaHeight = lightEntry.value("areaHeight", light.areaHeight);
                light.lightmapSize = lightEntry.value("lightmapSize", light.lightmapSize);
                light.bounceCount = lightEntry.value("bounceCount", light.bounceCount);
                light.ambientOcclusion = lightEntry.value("ambientOcclusion", light.ambientOcclusion);
                light.fogContribution = lightEntry.value("fogContribution", light.fogContribution);
                light.includeInBake = lightEntry.value("includeInBake", light.includeInBake);
                light.baked = lightEntry.value("baked", light.baked);
                light.lightmapPath = lightEntry.value("lightmapPath", light.lightmapPath);
                comps.AddComponent(entity, light);
            }

            if (entry.contains("staticScene"))
            {
                StaticSceneComponent staticScene;
                const auto& staticEntry = entry["staticScene"];
                staticScene.isStatic = staticEntry.value("isStatic", staticScene.isStatic);
                staticScene.includeInLightBake = staticEntry.value("includeInLightBake", staticScene.includeInLightBake);
                staticScene.contributeGI = staticEntry.value("contributeGI", staticScene.contributeGI);
                staticScene.receiveLightmap = staticEntry.value("receiveLightmap", staticScene.receiveLightmap);
                staticScene.castBakedShadows = staticEntry.value("castBakedShadows", staticScene.castBakedShadows);
                staticScene.lightmapSize = staticEntry.value("lightmapSize", staticScene.lightmapSize);
                staticScene.lightmapPath = staticEntry.value("lightmapPath", staticScene.lightmapPath);
                staticScene.lightmapUvScale = ReadVec2Field(staticEntry, "lightmapUvScale", staticScene.lightmapUvScale);
                staticScene.lightmapUvOffset = ReadVec2Field(staticEntry, "lightmapUvOffset", staticScene.lightmapUvOffset);
                staticScene.bakedLighting = ReadVec3Field(staticEntry, "bakedLighting", staticScene.bakedLighting);
                comps.AddComponent(entity, staticScene);
            }

            if (entry.contains("scenePersistence"))
            {
                ScenePersistenceComponent persistence;
                const auto& persistenceEntry = entry["scenePersistence"];
                persistence.persistentAcrossScenes = persistenceEntry.value("persistentAcrossScenes", persistence.persistentAcrossScenes);
                persistence.saveEntityState = persistenceEntry.value("saveEntityState", persistence.saveEntityState);
                persistence.restoreOnLoad = persistenceEntry.value("restoreOnLoad", persistence.restoreOnLoad);
                persistence.persistenceKey = persistenceEntry.value("persistenceKey", persistence.persistenceKey);
                persistence.onBeforeSceneUnload = persistenceEntry.value("onBeforeSceneUnload", persistence.onBeforeSceneUnload);
                persistence.onAfterSceneLoaded = persistenceEntry.value("onAfterSceneLoaded", persistence.onAfterSceneLoaded);
                comps.AddComponent(entity, persistence);
            }

            if (entry.contains("environment"))
            {
                EnvironmentComponent environment;
                const auto& environmentEntry = entry["environment"];
                environment.ambientColor = ReadVec3Field(environmentEntry, "ambientColor", environment.ambientColor);
                environment.skyColor = ReadVec3Field(environmentEntry, "skyColor", environment.skyColor);
                environment.skyboxPath = AssetReference::ReadPath(environmentEntry, "skyboxPath", "skyboxGuid", "");
                environment.globalFog = environmentEntry.value("globalFog", environment.globalFog);
                environment.fogColor = ReadVec3Field(environmentEntry, "fogColor", environment.fogColor);
                environment.fogStart = environmentEntry.value("fogStart", environment.fogStart);
                environment.fogEnd = environmentEntry.value("fogEnd", environment.fogEnd);
                environment.fogDensity = environmentEntry.value("fogDensity", environment.fogDensity);
                environment.exposure = environmentEntry.value("exposure", environment.exposure);
                environment.timeOfDay = environmentEntry.value("timeOfDay", environment.timeOfDay);
                environment.timeOfDayEnabled = environmentEntry.value("timeOfDayEnabled", environment.timeOfDayEnabled);
                environment.globalIllumination = environmentEntry.value("globalIllumination", environment.globalIllumination);
                environment.bounceCount = environmentEntry.value("bounceCount", environment.bounceCount);
                environment.bounceIntensity = environmentEntry.value("bounceIntensity", environment.bounceIntensity);
                comps.AddComponent(entity, environment);
            }

            if (entry.contains("postProcessVolume"))
            {
                PostProcessVolumeComponent post;
                const auto& postEntry = entry["postProcessVolume"];
                post.enabled = postEntry.value("enabled", post.enabled);
                post.isGlobal = postEntry.value("isGlobal", post.isGlobal);
                post.priority = postEntry.value("priority", post.priority);
                post.blendDistance = postEntry.value("blendDistance", post.blendDistance);
                post.blendWeight = postEntry.value("blendWeight", post.blendWeight);
                post.overrides = postEntry.value("overrides", post.overrides);
                post.bloom = postEntry.value("bloom", post.bloom);
                post.bloomIntensity = postEntry.value("bloomIntensity", post.bloomIntensity);
                post.bloomThreshold = postEntry.value("bloomThreshold", post.bloomThreshold);
                post.bloomSoftKnee = postEntry.value("bloomSoftKnee", post.bloomSoftKnee);
                post.exposure = postEntry.value("exposure", post.exposure);
                post.contrast = postEntry.value("contrast", post.contrast);
                post.saturation = postEntry.value("saturation", post.saturation);
                post.vignette = postEntry.value("vignette", post.vignette);
                post.vignetteStrength = postEntry.value("vignetteStrength", post.vignetteStrength);
                post.chromaticAberration = postEntry.value("chromaticAberration", post.chromaticAberration);
                post.colorGrading = postEntry.value("colorGrading", post.colorGrading);
                post.lutPath = AssetReference::ReadPath(postEntry, "lutPath", "lutGuid", "");
                post.lutIntensity = postEntry.value("lutIntensity", post.lutIntensity);
                post.toneMapping = static_cast<ToneMappingMode>(postEntry.value("toneMapping", static_cast<int>(post.toneMapping)));
                post.fxaa = postEntry.value("fxaa", post.fxaa);
                post.depthOfField = postEntry.value("depthOfField", post.depthOfField);
                post.focalDistance = postEntry.value("focalDistance", post.focalDistance);
                post.aperture = postEntry.value("aperture", post.aperture);
                comps.AddComponent(entity, post);
            }

            if (entry.contains("particleEffect"))
            {
                ParticleEffectComponent particle;
                const auto& particleEntry = entry["particleEffect"];
                particle.enabled = particleEntry.value("enabled", particle.enabled);
                particle.looping = particleEntry.value("looping", particle.looping);
                particle.playOnStart = particleEntry.value("playOnStart", particle.playOnStart);
                particle.duration = particleEntry.value("duration", particle.duration);
                particle.emissionRate = particleEntry.value("emissionRate", particle.emissionRate);
                particle.startSize = particleEntry.value("startSize", particle.startSize);
                particle.endSize = particleEntry.value("endSize", particle.endSize);
                particle.startColor = ReadVec4Field(particleEntry, "startColor", particle.startColor);
                particle.endColor = ReadVec4Field(particleEntry, "endColor", particle.endColor);
                particle.speed = particleEntry.value("speed", particle.speed);
                particle.spreadAngle = particleEntry.value("spreadAngle", particle.spreadAngle);
                particle.texturePath = AssetReference::ReadPath(particleEntry, "texturePath", "textureGuid", "");
                comps.AddComponent(entity, particle);
            }

            if (entry.contains("hierarchy"))
            {
                HierarchyComponent hierarchy;
                hierarchy.parent = RemapEntityReference(ReadEntityIdField(entry["hierarchy"], "parent", INVALID_ENTITY), entityMap, "hierarchy.parent");
                hierarchy.activeSelf = entry["hierarchy"].value("activeSelf", true);
                hierarchy.activeInHierarchy = hierarchy.activeSelf;
                comps.AddComponent(entity, hierarchy);
            }

            if (entry.contains("physics"))
            {
                PhysicsComponent physics;
                physics.enabled = entry["physics"].value("enabled", true);
                physics.mass = entry["physics"].value("mass", 1.0f);
                physics.linearDamping = entry["physics"].value("linearDamping", physics.linearDamping);
                if (entry["physics"].contains("velocity") && entry["physics"]["velocity"].size() >= 3)
                {
                    physics.velocity = {
                        entry["physics"]["velocity"][0],
                        entry["physics"]["velocity"][1],
                        entry["physics"]["velocity"][2]
                    };
                }
                physics.useGravity = entry["physics"].value("useGravity", physics.useGravity);
                physics.groundHeight = entry["physics"].value("groundHeight", physics.groundHeight);
                physics.jumpImpulse = entry["physics"].value("jumpImpulse", physics.jumpImpulse);
                physics.slopeLimitDegrees = entry["physics"].value("slopeLimitDegrees", physics.slopeLimitDegrees);
                physics.stepOffset = entry["physics"].value("stepOffset", physics.stepOffset);
                comps.AddComponent(entity, physics);
            }

            if (entry.contains("collider"))
            {
                ColliderComponent collider;
                const auto& colliderEntry = entry["collider"];
                collider.halfExtents = {
                    colliderEntry["halfExtents"][0],
                    colliderEntry["halfExtents"][1],
                    colliderEntry["halfExtents"][2]
                };
                collider.shape = static_cast<ColliderShape>(colliderEntry.value("shape", static_cast<int>(collider.shape)));
                collider.bodyType = static_cast<PhysicsBodyType>(colliderEntry.value("bodyType", static_cast<int>(collider.bodyType)));
                collider.radius = colliderEntry.value("radius", collider.radius);
                collider.capsuleHalfHeight = colliderEntry.value("capsuleHalfHeight", collider.capsuleHalfHeight);
                collider.isStatic = colliderEntry.value("isStatic", false);
                if (collider.isStatic) collider.bodyType = PhysicsBodyType::Static;
                collider.mode = static_cast<CollisionMode>(colliderEntry.value("mode", static_cast<int>(CollisionMode::Blocking)));
                collider.layer = colliderEntry.value("layer", collider.layer);
                collider.mask = colliderEntry.value("mask", collider.mask);
                comps.AddComponent(entity, collider);
            }

            if (entry.contains("script"))
            {
                ScriptComponent script;
                script.ScriptPath = AssetReference::ReadPath(entry["script"], "path", "guid", "");
                script.LogicMode = static_cast<ScriptLogicMode>(entry["script"].value("logicMode", static_cast<int>(script.LogicMode)));
                script.PackageMode = static_cast<ScriptPackageMode>(entry["script"].value("packageMode", static_cast<int>(script.PackageMode)));
                script.VisualGraphPath = AssetReference::ReadPath(entry["script"], "visualGraphPath", "visualGraphGuid", "");
                script.UseOnCreate = entry["script"].value("useOnCreate", script.UseOnCreate);
                script.UseOnEnable = entry["script"].value("useOnEnable", script.UseOnEnable);
                script.UseOnStart = entry["script"].value("useOnStart", script.UseOnStart);
                script.UseOnUpdate = entry["script"].value("useOnUpdate", script.UseOnUpdate);
                script.UseOnFixedUpdate = entry["script"].value("useOnFixedUpdate", script.UseOnFixedUpdate);
                script.UseOnDisable = entry["script"].value("useOnDisable", script.UseOnDisable);
                script.UseOnDestroy = entry["script"].value("useOnDestroy", script.UseOnDestroy);
                script.UseOnCollision = entry["script"].value("useOnCollision", script.UseOnCollision);
                script.UseOnTrigger = entry["script"].value("useOnTrigger", script.UseOnTrigger);
                script.UseOnInput = entry["script"].value("useOnInput", script.UseOnInput);
                script.UseOnEvent = entry["script"].value("useOnEvent", script.UseOnEvent);
                script.UseOnSceneLoaded = entry["script"].value("useOnSceneLoaded", script.UseOnSceneLoaded);
                script.PreserveStateOnReload = entry["script"].value("preserveStateOnReload", script.PreserveStateOnReload);
                comps.AddComponent(entity, script);
            }

            if (entry.contains("dialogue"))
            {
                DialogueComponent dialogue;
                const auto& dialogueEntry = entry["dialogue"];
                dialogue.nextEntryId = dialogueEntry.value("nextEntryId", dialogue.nextEntryId);

                if (dialogueEntry.contains("entries"))
                {
                    for (const auto& item : dialogueEntry["entries"])
                    {
                        DialogueEntry value;
                        value.id = item.value("id", value.id);
                        value.text = item.value("text", std::string{});
                        value.speaker = item.value("speaker", std::string{});
                        value.localizationKey = item.value("localizationKey", std::string{});
                        value.nextEntryId = item.value("nextEntryId", 0);
                        value.eventName = item.value("eventName", std::string{});
                        value.luaFunction = item.value("luaFunction", std::string{});
                        value.visualGraphEvent = item.value("visualGraphEvent", std::string{});
                        dialogue.entries.push_back(value);
                        dialogue.nextEntryId = std::max(dialogue.nextEntryId, value.id + 1);
                    }
                }

                comps.AddComponent(entity, dialogue);
            }

            if (entry.contains("audioSource"))
            {
                AudioSourceComponent audio;
                const auto& audioEntry = entry["audioSource"];
                audio.path = AssetReference::ReadPath(audioEntry, "path", "guid", "");
                audio.loop = audioEntry.value("loop", false);
                audio.playOnStart = audioEntry.value("playOnStart", true);
                audio.volume = audioEntry.value("volume", 1.0f);
                audio.pitch = audioEntry.value("pitch", audio.pitch);
                audio.spatial = audioEntry.value("spatial", false);
                audio.minDistance = audioEntry.value("minDistance", audio.minDistance);
                audio.maxDistance = audioEntry.value("maxDistance", audio.maxDistance);
                audio.bus = static_cast<AudioBus>(audioEntry.value("bus", static_cast<int>(audio.bus)));
                audio.priority = audioEntry.value("priority", audio.priority);
                audio.streaming = audioEntry.value("streaming", audio.streaming);
                audio.enabled = audioEntry.value("enabled", true);
                comps.AddComponent(entity, audio);
            }

            if (entry.contains("audioListener"))
            {
                AudioListenerComponent listener;
                const auto& listenerEntry = entry["audioListener"];
                listener.active = listenerEntry.value("active", listener.active);
                listener.gain = listenerEntry.value("gain", listener.gain);
                comps.AddComponent(entity, listener);
            }

            if (entry.contains("animation"))
            {
                AnimationComponent animation;
                const auto& animationEntry = entry["animation"];
                animation.animationAsset = AssetReference::ReadPath(
                    animationEntry,
                    "animationAsset",
                    "animationAssetGuid",
                    animationEntry.value("asset", std::string{}));
                animation.playing = animationEntry.value("playing", false);
                animation.loop = animationEntry.value("loop", true);
                animation.speed = animationEntry.value("speed", animation.speed);
                animation.currentTime = animationEntry.value("currentTime", 0.0f);

                if (animationEntry.contains("clip"))
                {
                    const auto& clipEntry = animationEntry["clip"];
                    animation.clip.name = clipEntry.value("name", std::string{ "Default" });
                    animation.clip.duration = clipEntry.value("duration", 0.0f);

                    auto readKeys = [](const json& source, std::vector<TransformKeyframe>& destination)
                    {
                        for (const auto& key : source)
                        {
                            TransformKeyframe frame;
                            frame.time = key.value("time", 0.0f);
                            if (key.contains("value") && key["value"].size() >= 3)
                            {
                                frame.value = { key["value"][0], key["value"][1], key["value"][2] };
                            }
                            destination.push_back(frame);
                        }
                    };

                    if (clipEntry.contains("positionKeys"))
                    {
                        readKeys(clipEntry["positionKeys"], animation.clip.positionKeys);
                    }
                    if (clipEntry.contains("rotationKeys"))
                    {
                        readKeys(clipEntry["rotationKeys"], animation.clip.rotationKeys);
                    }
                    if (clipEntry.contains("scaleKeys"))
                    {
                        readKeys(clipEntry["scaleKeys"], animation.clip.scaleKeys);
                    }
                }

                if (animationEntry.contains("events") && animationEntry["events"].is_array())
                {
                    for (const auto& eventEntry : animationEntry["events"])
                    {
                        if (!eventEntry.is_object())
                        {
                            continue;
                        }

                        AnimationEvent event;
                        event.name = eventEntry.value("name", std::string{});
                        event.time = eventEntry.value("time", 0.0f);
                        event.luaFunction = eventEntry.value("luaFunction", std::string{});
                        event.audioPath = eventEntry.value("audioPath", std::string{});
                        event.fired = false;
                        animation.events.push_back(event);
                    }
                }

                AnimationSerialization::ReadAdvanced(animationEntry, animation);
                comps.AddComponent(entity, animation);
            }

            if (entry.contains("navWaypoint"))
            {
                NavWaypointComponent waypoint;
                if (entry["navWaypoint"].contains("links"))
                {
                    waypoint.links = RemapEntityList(entry["navWaypoint"]["links"], entityMap, "navWaypoint.links");
                }
                comps.AddComponent(entity, waypoint);
            }

            if (entry.contains("navAgent"))
            {
                NavAgentComponent nav;
                const auto& navEntry = entry["navAgent"];
                nav.mode = static_cast<NavAgentMode>(navEntry.value("mode", 0));
                if (navEntry.contains("waypoints"))
                {
                    nav.waypointEntities = RemapEntityList(navEntry["waypoints"], entityMap, "navAgent.waypoints");
                }
                nav.targetEntity = RemapEntityReference(
                    ReadEntityIdField(navEntry, "target", INVALID_ENTITY),
                    entityMap,
                    "navAgent.target");
                nav.speed = navEntry.value("speed", nav.speed);
                nav.stoppingDistance = navEntry.value("stoppingDistance", nav.stoppingDistance);
                nav.radius = navEntry.value("radius", nav.radius);
                nav.height = navEntry.value("height", nav.height);
                nav.maxSlopeDegrees = navEntry.value("maxSlopeDegrees", nav.maxSlopeDegrees);
                nav.stepHeight = navEntry.value("stepHeight", nav.stepHeight);
                nav.repathInterval = navEntry.value("repathInterval", nav.repathInterval);
                nav.currentWaypointIndex = navEntry.value("currentWaypointIndex", nav.currentWaypointIndex);
                nav.loop = navEntry.value("loop", nav.loop);
                nav.active = navEntry.value("active", nav.active);
                comps.AddComponent(entity, nav);
            }

            if (entry.contains("population"))
            {
                PopulationComponent population;
                const auto& populationEntry = entry["population"];
                population.active = populationEntry.value("active", population.active);
                population.behavior = static_cast<PopulationBehavior>(
                    populationEntry.value("behavior", static_cast<int>(population.behavior)));
                population.moveSpeed = populationEntry.value("moveSpeed", population.moveSpeed);
                population.wanderRadius = populationEntry.value("wanderRadius", population.wanderRadius);
                population.retargetSeconds = populationEntry.value("retargetSeconds", population.retargetSeconds);
                population.despawnDistance = populationEntry.value("despawnDistance", population.despawnDistance);
                comps.AddComponent(entity, population);
            }

            if (entry.contains("runtimeUI"))
            {
                RuntimeUIComponent ui;
                const auto& uiEntry = entry["runtimeUI"];
                ui.isScreenUI = uiEntry.value("isScreenUI", ui.isScreenUI);
                ui.isCanvasRoot = uiEntry.value("isCanvasRoot", ui.isCanvasRoot);
                ui.type = static_cast<RuntimeUIElementType>(uiEntry.value("type", static_cast<int>(ui.type)));
                ui.anchor = static_cast<RuntimeUIAnchor>(uiEntry.value("anchor", static_cast<int>(ui.anchor)));
                ui.canvasId = uiEntry.value("canvasId", ui.canvasId);
                ui.text = uiEntry.value("text", ui.text);
                ui.texturePath = AssetReference::ReadPath(uiEntry, "texturePath", "textureGuid", ui.texturePath);
                ui.buttonEvent = uiEntry.value("buttonEvent", ui.buttonEvent);
                ui.luaFunction = uiEntry.value("luaFunction", ui.luaFunction);
                ui.luaArgumentType = static_cast<RuntimeUIArgumentType>(uiEntry.value("luaArgumentType", static_cast<int>(ui.luaArgumentType)));
                ui.luaStringArgument = uiEntry.value("luaStringArgument", ui.luaStringArgument);
                ui.luaBoolArgument = uiEntry.value("luaBoolArgument", ui.luaBoolArgument);
                ui.luaIntArgument = uiEntry.value("luaIntArgument", ui.luaIntArgument);
                ui.offsetX = uiEntry.value("offsetX", ui.offsetX);
                ui.offsetY = uiEntry.value("offsetY", ui.offsetY);
                ui.width = uiEntry.value("width", ui.width);
                ui.height = uiEntry.value("height", ui.height);
                ui.referenceWidth = uiEntry.value("referenceWidth", ui.referenceWidth);
                ui.referenceHeight = uiEntry.value("referenceHeight", ui.referenceHeight);
                ui.spacing = uiEntry.value("spacing", ui.spacing);
                ui.value = uiEntry.value("value", ui.value);
                ui.minimum = uiEntry.value("minimum", ui.minimum);
                ui.maximum = uiEntry.value("maximum", ui.maximum);
                ui.layout = static_cast<RuntimeUILayout>(uiEntry.value("layout", static_cast<int>(ui.layout)));
                if (uiEntry.contains("buttonColor") && uiEntry["buttonColor"].is_array() && uiEntry["buttonColor"].size() == 4)
                {
                    ui.buttonColor = {
                        uiEntry["buttonColor"][0].get<float>(),
                        uiEntry["buttonColor"][1].get<float>(),
                        uiEntry["buttonColor"][2].get<float>(),
                        uiEntry["buttonColor"][3].get<float>()
                    };
                }
                if (uiEntry.contains("buttonHoveredColor") && uiEntry["buttonHoveredColor"].is_array() && uiEntry["buttonHoveredColor"].size() == 4)
                {
                    ui.buttonHoveredColor = {
                        uiEntry["buttonHoveredColor"][0].get<float>(),
                        uiEntry["buttonHoveredColor"][1].get<float>(),
                        uiEntry["buttonHoveredColor"][2].get<float>(),
                        uiEntry["buttonHoveredColor"][3].get<float>()
                    };
                }
                if (uiEntry.contains("buttonPressedColor") && uiEntry["buttonPressedColor"].is_array() && uiEntry["buttonPressedColor"].size() == 4)
                {
                    ui.buttonPressedColor = {
                        uiEntry["buttonPressedColor"][0].get<float>(),
                        uiEntry["buttonPressedColor"][1].get<float>(),
                        uiEntry["buttonPressedColor"][2].get<float>(),
                        uiEntry["buttonPressedColor"][3].get<float>()
                    };
                }
                if (uiEntry.contains("textColor") && uiEntry["textColor"].is_array() && uiEntry["textColor"].size() == 4)
                {
                    ui.textColor = {
                        uiEntry["textColor"][0].get<float>(),
                        uiEntry["textColor"][1].get<float>(),
                        uiEntry["textColor"][2].get<float>(),
                        uiEntry["textColor"][3].get<float>()
                    };
                }
                ui.visible = uiEntry.value("visible", ui.visible);
                ui.interactable = uiEntry.value("interactable", ui.interactable);
                ui.focusable = uiEntry.value("focusable", ui.focusable);
                ui.navigationOrder = uiEntry.value("navigationOrder", ui.navigationOrder);
                comps.AddComponent(entity, ui);
            }

            if (entry.contains("playerController"))
            {
                PlayerControllerComponent controller;
                controller.moveSpeed = entry["playerController"].value("moveSpeed", 5.0f);
                controller.lookSpeed = entry["playerController"].value("lookSpeed", 0.1f);
                comps.AddComponent(entity, controller);
            }

            if (entry.contains("cameraFollow"))
            {
                CameraFollowComponent follow;
                follow.target = RemapEntityReference(
                    ReadEntityIdField(entry["cameraFollow"], "target", INVALID_ENTITY),
                    entityMap,
                    "cameraFollow.target");
                follow.distance = entry["cameraFollow"].value("distance", 5.0f);
                follow.height = entry["cameraFollow"].value("height", 2.0f);
                follow.smoothness = entry["cameraFollow"].value("smoothness", 10.0f);
                comps.AddComponent(entity, follow);
            }
        }
    }

private:
    static glm::vec2 ReadVec2Field(const json& object, const char* key, const glm::vec2& fallback)
    {
        if (!object.is_object() || !object.contains(key) || !object[key].is_array() || object[key].size() < 2)
        {
            return fallback;
        }

        return { object[key][0], object[key][1] };
    }

    static glm::vec3 ReadVec3Field(const json& object, const char* key, const glm::vec3& fallback)
    {
        if (!object.is_object() || !object.contains(key) || !object[key].is_array() || object[key].size() < 3)
        {
            return fallback;
        }

        return { object[key][0], object[key][1], object[key][2] };
    }

    static glm::vec4 ReadVec4Field(const json& object, const char* key, const glm::vec4& fallback)
    {
        if (!object.is_object() || !object.contains(key) || !object[key].is_array() || object[key].size() < 4)
        {
            return fallback;
        }

        return { object[key][0], object[key][1], object[key][2], object[key][3] };
    }

    static bool MigrateSceneRoot(json& root, const std::string& path)
    {
        int sceneVersion = ReadIntField(root, "version", 0);
        if (sceneVersion > CurrentSceneVersion)
        {
            std::cerr << "[SceneSerializer] Scene version " << sceneVersion
                << " is newer than supported version " << CurrentSceneVersion
                << ": " << path << "\n";
            return false;
        }

        while (sceneVersion < CurrentSceneVersion)
        {
            if (sceneVersion == 0)
            {
                std::cerr << "[SceneSerializer] Migrating legacy scene schema 0 to 1: " << path << "\n";
                MigrateLegacySceneRoot(root);
                sceneVersion = 1;
                root["version"] = sceneVersion;
                continue;
            }
            if (sceneVersion == 1)
            {
                root["componentVersions"] = ComponentSchema::CurrentVersions();
                sceneVersion = 2;
                root["version"] = sceneVersion;
                continue;
            }
            std::cerr << "[SceneSerializer] No migration registered from schema " << sceneVersion << " for " << path << "\n";
            return false;
        }

        root["format"] = "MiniEngineScene";
        root["version"] = CurrentSceneVersion;
        if (!root.contains("componentVersions")) root["componentVersions"] = ComponentSchema::CurrentVersions();
        return true;
    }

    static void MigrateLegacySceneRoot(json& root)
    {
        if (!root.contains("entities"))
        {
            root["entities"] = json::array();
        }
    }

    static int ReadIntField(const json& object, const char* key, const int fallback)
    {
        if (!object.is_object())
        {
            return fallback;
        }

        const auto it = object.find(key);
        if (it == object.end())
        {
            return fallback;
        }

        if (it->is_number_integer())
        {
            return it->get<int>();
        }

        if (it->is_number_unsigned())
        {
            const auto value = it->get<std::uint64_t>();
            return value <= static_cast<std::uint64_t>(std::numeric_limits<int>::max())
                ? static_cast<int>(value)
                : fallback;
        }

        return fallback;
    }

    static std::string ReadStringField(const json& object, const char* key, const std::string& fallback)
    {
        if (!object.is_object())
        {
            return fallback;
        }

        const auto it = object.find(key);
        return it != object.end() && it->is_string() ? it->get<std::string>() : fallback;
    }

    static EntityID ReadEntityIdField(const json& object, const char* key, const EntityID fallback)
    {
        if (!object.is_object())
        {
            return fallback;
        }

        const auto it = object.find(key);
        if (it == object.end())
        {
            return fallback;
        }

        EntityID value = fallback;
        return TryReadEntityId(*it, value) ? value : fallback;
    }

    static bool TryReadEntityId(const json& source, EntityID& value)
    {
        if (source.is_number_unsigned())
        {
            const auto raw = source.get<std::uint64_t>();
            if (raw > std::numeric_limits<EntityID>::max())
            {
                return false;
            }

            value = static_cast<EntityID>(raw);
            return true;
        }

        if (source.is_number_integer())
        {
            const auto raw = source.get<std::int64_t>();
            if (raw < 0)
            {
                value = INVALID_ENTITY;
                return true;
            }
            if (static_cast<std::uint64_t>(raw) > std::numeric_limits<EntityID>::max())
            {
                return false;
            }

            value = static_cast<EntityID>(raw);
            return true;
        }

        return false;
    }
};
