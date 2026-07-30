#pragma once

#include <string>
#include <unordered_map>
#include <vector>
#include <glm/gtc/quaternion.hpp>
#include "../Math/MathTypes.h"

struct TransformKeyframe
{
    float time = 0.0f;
    Vec3 value{};
};

struct TransformAnimationClip
{
    std::string name{ "Default" };
    std::vector<TransformKeyframe> positionKeys;
    std::vector<TransformKeyframe> rotationKeys;
    std::vector<TransformKeyframe> scaleKeys;
    float duration = 0.0f;
};

struct AnimationTransition
{
    std::string fromState;
    std::string toState;
    std::string parameter;
    float threshold = 0.5f;
    float crossFadeSeconds = 0.15f;
    bool greaterOrEqual = true;
    int priority = 0;
    bool canInterrupt = true;
};

struct AnimationState
{
    std::string name;
    TransformAnimationClip clip;
    bool loop = true;
    float speed = 1.0f;
    float trimStart = 0.0f;
    float trimEnd = 0.0f;
};

struct QuaternionKeyframe
{
    float time = 0.0f;
    glm::quat value{1.0f, 0.0f, 0.0f, 0.0f};
};

struct SkeletalBoneTrack
{
    std::string boneName;
    std::vector<TransformKeyframe> positionKeys;
    std::vector<QuaternionKeyframe> rotationKeys;
    std::vector<TransformKeyframe> scaleKeys;
};

struct SkeletonBone
{
    std::string name;
    int parentIndex = -1;
    Mat4 inverseBindPose = Mat4::Identity();
    Mat4 bindLocalPose = Mat4::Identity();
};

struct SkeletalAnimationClip
{
    std::string name;
    float duration = 0.0f;
    std::vector<SkeletalBoneTrack> tracks;
};

struct AnimationEvent
{
    std::string name;
    float time = 0.0f;
    std::string luaFunction;
    std::string audioPath;
    bool fired = false;
};

struct TransformAnimationSample
{
    Vec3 position{};
    Vec3 rotation{};
    Vec3 scale{ 1.0f, 1.0f, 1.0f };
};

struct AnimationComponent
{
    std::string animationAsset;
    TransformAnimationClip clip{};
    bool playing = false;
    bool loop = true;
    float speed = 1.0f;
    float currentTime = 0.0f;
    float playbackStart = 0.0f;
    float playbackEnd = 0.0f;
    std::vector<AnimationEvent> events;
    std::vector<AnimationState> states;
    std::vector<AnimationTransition> transitions;
    std::unordered_map<std::string, float> parameters;
    std::string currentState;
    std::string previousState;
    float crossFadeDuration = 0.0f;
    float crossFadeTime = 0.0f;
    bool activeTransitionCanInterrupt = true;
    bool applyRootMotion = true;
    std::vector<SkeletonBone> skeleton;
    std::vector<SkeletalAnimationClip> skeletalClips;
    bool skeletalImportAttempted = false;
    std::vector<Mat4> bonePalette;
};
