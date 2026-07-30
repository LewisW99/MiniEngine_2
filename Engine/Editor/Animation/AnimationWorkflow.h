#pragma once

#include "../../Components/AnimationComponent.h"
#include "../../Rendering/RenderProfileAsset.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace MiniEngine
{
struct AnimationClipAuthoring
{
    std::string stateName;
    float trimStart = 0.0f;
    float trimEnd = 0.0f;
    float speed = 1.0f;
    bool loop = true;
};

struct AnimationRetargetDiagnostic
{
    std::string severity;
    std::string bone;
    std::string message;
};

struct AnimationStateSearchResult
{
    std::string stateName;
    int rank = 0;
};

struct BlendTreeChild
{
    std::string stateName;
    float threshold = 0.0f;
};

struct BlendTreeWeight
{
    std::string stateName;
    float weight = 0.0f;
};

struct TransitionVisualization
{
    std::string fromState;
    std::string toState;
    int priority = 0;
    bool canInterrupt = true;
    bool active = false;
    std::string explanation;
};

struct AnimationRuntimeSnapshot
{
    std::string currentState;
    std::string previousState;
    float normalizedTime = 0.0f;
    float crossFadeWeight = 1.0f;
    std::unordered_map<std::string, float> parameters;
    std::vector<std::string> firedEvents;
    Vec3 rootMotionPosition{};
    std::size_t boneCount = 0;
};

struct AnimationEventInsertion
{
    std::string luaFunction;
    std::string luaSnippet;
    nlohmann::json graphNode;
};

struct SkinningBudget
{
    std::size_t maximumBonesPerMesh = 0;
    std::size_t maximumVisibleSkinnedMeshes = 0;
    bool gpuSkinning = false;
    std::string explanation;
};

struct AnimationReimportResult
{
    bool success = false;
    std::size_t refreshedStates = 0;
    std::vector<std::string> preservedAuthoring;
    std::vector<std::string> warnings;
};

class AnimationWorkflow
{
public:
    void Load(AnimationComponent animation);
    [[nodiscard]] const AnimationComponent& Document() const noexcept { return document; }
    bool ConfigureClip(const AnimationClipAuthoring& authoring, std::string& error);
    bool AddEventMarker(AnimationEvent marker, std::string& error);
    [[nodiscard]] std::vector<Vec3> RootMotionPath(const std::string& stateName, std::size_t samples) const;
    [[nodiscard]] std::vector<AnimationRetargetDiagnostic> DiagnoseRetarget(
        const std::vector<std::string>& targetBones) const;

    [[nodiscard]] std::vector<AnimationStateSearchResult> SearchStates(const std::string& query) const;
    bool ConnectTransition(AnimationTransition transition, std::string& error);
    [[nodiscard]] std::vector<TransitionVisualization> VisualizeTransitions() const;
    [[nodiscard]] static std::vector<BlendTreeWeight> EvaluateBlendTree(
        std::vector<BlendTreeChild> children, float parameter);

    [[nodiscard]] TransformAnimationSample PreviewSample(const std::string& stateName, float time) const;
    [[nodiscard]] AnimationRuntimeSnapshot InspectRuntime() const;
    [[nodiscard]] AnimationEventInsertion CreateEventInsertion(const AnimationEvent& marker) const;
    [[nodiscard]] static SkinningBudget ResolveSkinningBudget(RenderQualityTier tier, bool gpuAvailable);
    [[nodiscard]] AnimationReimportResult ReimportPreservingAuthoring(
        const std::vector<TransformAnimationClip>& transformClips,
        std::vector<SkeletonBone> skeleton, std::vector<SkeletalAnimationClip> skeletalClips);

private:
    AnimationComponent document;
    std::unordered_map<std::string, AnimationClipAuthoring> clipAuthoring;

    [[nodiscard]] const AnimationState* FindState(const std::string& stateName) const;
    [[nodiscard]] AnimationState* FindState(const std::string& stateName);
    [[nodiscard]] static std::string Lower(std::string value);
};
}
