#pragma once

#include <algorithm>
#include <functional>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "../AssetDatabase/AssetImporter.h"
#include "../Components/AnimationComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include "../EventBus.h"
#include "../TransformSystem.h"

class AnimationSystem
{
public:
    static bool Play(AnimationComponent& animation, const std::string& stateName, const float crossFadeSeconds = 0.0f)
    {
        const auto found = std::find_if(animation.states.begin(), animation.states.end(), [&](const auto& state) { return state.name == stateName; });
        if (found == animation.states.end()) return false;
        animation.previousState = animation.currentState;
        animation.currentState = stateName;
        animation.clip = found->clip;
        animation.loop = found->loop;
        animation.speed = found->speed;
        animation.playbackStart = std::clamp(found->trimStart, 0.0f, found->clip.duration);
        animation.playbackEnd = found->trimEnd > animation.playbackStart
            ? std::min(found->trimEnd, found->clip.duration) : found->clip.duration;
        animation.currentTime = animation.playbackStart;
        animation.crossFadeDuration = std::max(crossFadeSeconds, 0.0f);
        animation.crossFadeTime = 0.0f;
        animation.activeTransitionCanInterrupt = true;
        animation.playing = true;
        for (auto& event : animation.events) event.fired = false;
        return true;
    }

    static void SetParameter(AnimationComponent& animation, const std::string& name, const float value)
    {
        animation.parameters[name] = value;
    }
    static TransformAnimationSample SampleClip(const TransformAnimationClip& clip, const float time,
        const TransformAnimationSample& fallback = {})
    {
        return { Sample(clip.positionKeys, time, fallback.position),
            Sample(clip.rotationKeys, time, fallback.rotation),
            Sample(clip.scaleKeys, time, fallback.scale) };
    }
    static void Update(const EntityManager& entities, ComponentManager& components, const float dt)
    {
        for (uint32_t id = 0; id < entities.GetMaxEntities(); ++id)
        {
            const Entity entity = entities.GetEntity(id);
            if (!entities.IsAlive(entity) ||
                !components.HasComponent<AnimationComponent>(entity) ||
                !components.HasComponent<TransformComponent>(entity))
            {
                continue;
            }

            auto& animation = components.GetComponent<AnimationComponent>(entity);
            if (!animation.skeletalImportAttempted && !animation.animationAsset.empty())
            {
                animation.skeletalImportAttempted = true;
                AssetImporter::ImportSkeletalAnimation(animation.animationAsset, animation.skeleton, animation.skeletalClips);
            }
            EvaluateTransitions(animation);
            const float playbackStart = std::clamp(animation.playbackStart, 0.0f, animation.clip.duration);
            const float playbackEnd = animation.playbackEnd > playbackStart
                ? std::min(animation.playbackEnd, animation.clip.duration) : animation.clip.duration;
            if (!animation.playing || playbackEnd <= playbackStart)
            {
                EvaluateSkeleton(animation);
                if (animation.bonePalette.empty()) animation.bonePalette.push_back(Mat4::Identity());
                continue;
            }

            const float previousTime = animation.currentTime;
            animation.currentTime += dt * animation.speed;
            bool looped = false;
            if (animation.loop)
            {
                while (animation.currentTime > playbackEnd)
                {
                    animation.currentTime = playbackStart + (animation.currentTime - playbackEnd);
                    looped = true;
                }
            }
            else if (animation.currentTime > playbackEnd)
            {
                animation.currentTime = playbackEnd;
                animation.playing = false;
            }

            DispatchEvents(entity, animation, previousTime, animation.currentTime, playbackStart, playbackEnd, looped);

            auto& transform = components.GetComponent<TransformComponent>(entity);
            const auto sampled = SampleClip(animation.clip, animation.currentTime,
                { transform.position, transform.rotation, transform.scale });
            Vec3 position = sampled.position;
            Vec3 rotation = sampled.rotation;
            Vec3 scale = sampled.scale;
            if (animation.crossFadeDuration > 0.0f && animation.crossFadeTime < animation.crossFadeDuration)
            {
                animation.crossFadeTime = std::min(animation.crossFadeTime + dt, animation.crossFadeDuration);
                const float blend = animation.crossFadeTime / animation.crossFadeDuration;
                position = Lerp(transform.position, position, blend);
                rotation = Lerp(transform.rotation, rotation, blend);
                scale = Lerp(transform.scale, scale, blend);
            }
            if (animation.applyRootMotion) transform.position = position;
            transform.rotation = rotation;
            transform.scale = scale;
            EvaluateSkeleton(animation);
            if (animation.bonePalette.empty()) animation.bonePalette.push_back(Mat4::Identity());
        }
    }

private:
    static Mat4 ToEngineMatrix(const glm::mat4& value)
    {
        Mat4 result{};for(int column=0;column<4;++column)for(int row=0;row<4;++row)result.m[column*4+row]=value[column][row];return result;
    }

    static glm::quat SampleRotation(const std::vector<QuaternionKeyframe>& keys,const float time)
    {
        if(keys.empty())return glm::quat(1.0f,0.0f,0.0f,0.0f);if(keys.size()==1||time<=keys.front().time)return keys.front().value;
        for(std::size_t index=1;index<keys.size();++index)if(time<=keys[index].time){const auto& a=keys[index-1];const auto& b=keys[index];const float duration=b.time-a.time;const float alpha=duration>0.0f?(time-a.time)/duration:0.0f;return glm::normalize(glm::slerp(a.value,b.value,std::clamp(alpha,0.0f,1.0f)));}
        return keys.back().value;
    }

    static void EvaluateSkeleton(AnimationComponent& animation)
    {
        if(animation.skeleton.empty())return;const SkeletalAnimationClip* clip=nullptr;
        for(const auto& candidate:animation.skeletalClips)if(candidate.name==animation.currentState||candidate.name==animation.clip.name){clip=&candidate;break;}
        if(clip==nullptr&&!animation.skeletalClips.empty())clip=&animation.skeletalClips.front();
        std::vector<Mat4> local(animation.skeleton.size());
        for(std::size_t index=0;index<animation.skeleton.size();++index)
        {
            local[index]=animation.skeleton[index].bindLocalPose;if(clip==nullptr)continue;
            const auto track=std::find_if(clip->tracks.begin(),clip->tracks.end(),[&](const auto& value){return value.boneName==animation.skeleton[index].name;});
            if(track==clip->tracks.end())continue;const Vec3 position=Sample(track->positionKeys,animation.currentTime,{0,0,0});const Vec3 scale=Sample(track->scaleKeys,animation.currentTime,{1,1,1});
            const glm::mat4 matrix=glm::translate(glm::mat4(1.0f),{position.x,position.y,position.z})*glm::mat4_cast(SampleRotation(track->rotationKeys,animation.currentTime))*glm::scale(glm::mat4(1.0f),{scale.x,scale.y,scale.z});
            local[index]=ToEngineMatrix(matrix);
        }
        std::vector<Mat4> global(animation.skeleton.size());std::vector<int> marks(animation.skeleton.size());animation.bonePalette.resize(animation.skeleton.size());
        const auto evaluate=[&](const auto& self,const std::size_t index)->void
        {
            if(marks[index]==2)return;if(marks[index]==1){global[index]=local[index];marks[index]=2;return;}marks[index]=1;const int parent=animation.skeleton[index].parentIndex;
            if(parent>=0&&static_cast<std::size_t>(parent)<animation.skeleton.size()){self(self,static_cast<std::size_t>(parent));global[index]=global[static_cast<std::size_t>(parent)]*local[index];}else global[index]=local[index];
            animation.bonePalette[index]=global[index]*animation.skeleton[index].inverseBindPose;marks[index]=2;
        };
        for(std::size_t index=0;index<animation.skeleton.size();++index)evaluate(evaluate,index);
    }

    static void EvaluateTransitions(AnimationComponent& animation)
    {
        if (animation.crossFadeDuration > 0.0f && animation.crossFadeTime < animation.crossFadeDuration &&
            !animation.activeTransitionCanInterrupt) return;
        const AnimationTransition* selected = nullptr;
        for (const auto& transition : animation.transitions)
        {
            if (!transition.fromState.empty() && transition.fromState != animation.currentState) continue;
            if (transition.toState == animation.currentState) continue;

            const auto parameter = animation.parameters.find(transition.parameter);
            if (parameter == animation.parameters.end()) continue;
            const bool condition = transition.greaterOrEqual ? parameter->second >= transition.threshold :
                parameter->second < transition.threshold;
            if (condition && (selected == nullptr || transition.priority > selected->priority)) selected = &transition;
        }
        if (selected != nullptr)
        {
            const bool canInterrupt = selected->canInterrupt;
            Play(animation, selected->toState, selected->crossFadeSeconds);
            animation.activeTransitionCanInterrupt = canInterrupt;
        }
    }

    static bool CrossedEventTime(
        const float eventTime,
        const float previousTime,
        const float currentTime,
        const float playbackStart,
        const float playbackEnd,
        const bool looped)
    {
        if (eventTime < playbackStart || eventTime > playbackEnd) return false;
        if (looped)
        {
            return (eventTime > previousTime && eventTime <= playbackEnd) ||
                (eventTime >= playbackStart && eventTime <= currentTime);
        }

        return eventTime > previousTime && eventTime <= currentTime;
    }

    static void DispatchEvents(
        const Entity entity,
        AnimationComponent& animation,
        const float previousTime,
        const float currentTime,
        const float playbackStart,
        const float playbackEnd,
        const bool looped)
    {
        if (looped)
        {
            for (auto& event : animation.events)
            {
                event.fired = false;
            }
        }

        for (auto& event : animation.events)
        {
            if (event.fired ||
                !CrossedEventTime(event.time, previousTime, currentTime, playbackStart, playbackEnd, looped))
            {
                continue;
            }

            event.fired = true;
            if (!event.luaFunction.empty())
            {
                EventBus::Publish({ "AnimationLuaEvent", entity.id, entity.generation, event.name, event.luaFunction });
            }
            if (!event.audioPath.empty())
            {
                EventBus::Publish({ "AnimationAudioEvent", entity.id, entity.generation, event.name, event.audioPath });
            }
        }
    }

    static Vec3 Lerp(const Vec3& a, const Vec3& b, const float t)
    {
        return {
            a.x + (b.x - a.x) * t,
            a.y + (b.y - a.y) * t,
            a.z + (b.z - a.z) * t
        };
    }

    static Vec3 Sample(const std::vector<TransformKeyframe>& keys, const float time, const Vec3& fallback)
    {
        if (keys.empty())
        {
            return fallback;
        }

        if (keys.size() == 1 || time <= keys.front().time)
        {
            return keys.front().value;
        }

        for (size_t index = 1; index < keys.size(); ++index)
        {
            if (time <= keys[index].time)
            {
                const auto& previous = keys[index - 1];
                const auto& current = keys[index];
                const float segmentDuration = current.time - previous.time;
                const float alpha = segmentDuration > 0.0f ? (time - previous.time) / segmentDuration : 0.0f;
                return Lerp(previous.value, current.value, std::clamp(alpha, 0.0f, 1.0f));
            }
        }

        return keys.back().value;
    }
};
