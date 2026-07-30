#include "AnimationWorkflow.h"

#include "../../Systems/AnimationSystem.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>

namespace MiniEngine
{
std::string AnimationWorkflow::Lower(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](const unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    return value;
}

void AnimationWorkflow::Load(AnimationComponent animation)
{
    document = std::move(animation);
    clipAuthoring.clear();
    for (const auto& state : document.states)
        clipAuthoring[state.name] = { state.name, state.trimStart,
            state.trimEnd > state.trimStart ? state.trimEnd : state.clip.duration, state.speed, state.loop };
}

const AnimationState* AnimationWorkflow::FindState(const std::string& stateName) const
{
    const auto found = std::find_if(document.states.begin(), document.states.end(), [&](const auto& state) { return state.name == stateName; });
    return found == document.states.end() ? nullptr : &*found;
}

AnimationState* AnimationWorkflow::FindState(const std::string& stateName)
{
    const auto found = std::find_if(document.states.begin(), document.states.end(), [&](const auto& state) { return state.name == stateName; });
    return found == document.states.end() ? nullptr : &*found;
}

bool AnimationWorkflow::ConfigureClip(const AnimationClipAuthoring& authoring, std::string& error)
{
    auto* state = FindState(authoring.stateName);
    if (state == nullptr) { error = "Animation state is missing"; return false; }
    if (authoring.trimStart < 0.0f || authoring.trimEnd <= authoring.trimStart || authoring.trimEnd > state->clip.duration ||
        authoring.speed <= 0.0f)
    {
        error = "Clip trim and speed must stay within the imported duration";
        return false;
    }
    clipAuthoring[authoring.stateName] = authoring;
    state->speed = authoring.speed;
    state->loop = authoring.loop;
    state->trimStart = authoring.trimStart;
    state->trimEnd = authoring.trimEnd;
    error.clear();
    return true;
}

bool AnimationWorkflow::AddEventMarker(AnimationEvent marker, std::string& error)
{
    const auto* state = FindState(document.currentState.empty() && !document.states.empty() ? document.states.front().name : document.currentState);
    const float duration = state == nullptr ? document.clip.duration : state->clip.duration;
    if (marker.name.empty() || marker.time < 0.0f || marker.time > duration)
    {
        error = "Animation marker requires a name and a time inside the active clip";
        return false;
    }
    const auto duplicate = std::find_if(document.events.begin(), document.events.end(), [&](const auto& value) {
        return value.name == marker.name && std::abs(value.time - marker.time) < 0.0001f;
    });
    if (duplicate != document.events.end()) { error = "Animation marker already exists at this time"; return false; }
    document.events.push_back(std::move(marker));
    std::sort(document.events.begin(), document.events.end(), [](const auto& left, const auto& right) { return left.time < right.time; });
    error.clear();
    return true;
}

std::vector<Vec3> AnimationWorkflow::RootMotionPath(const std::string& stateName, const std::size_t samples) const
{
    std::vector<Vec3> result;
    const auto* state = FindState(stateName);
    if (state == nullptr || samples == 0) return result;
    const auto authored = clipAuthoring.find(stateName);
    const float begin = authored == clipAuthoring.end() ? 0.0f : authored->second.trimStart;
    const float end = authored == clipAuthoring.end() ? state->clip.duration : authored->second.trimEnd;
    result.reserve(samples);
    for (std::size_t index = 0; index < samples; ++index)
    {
        const float alpha = samples == 1 ? 0.0f : static_cast<float>(index) / static_cast<float>(samples - 1);
        result.push_back(AnimationSystem::SampleClip(state->clip, begin + (end - begin) * alpha).position);
    }
    return result;
}

std::vector<AnimationRetargetDiagnostic> AnimationWorkflow::DiagnoseRetarget(
    const std::vector<std::string>& targetBones) const
{
    std::vector<AnimationRetargetDiagnostic> result;
    std::set<std::string> targets(targetBones.begin(), targetBones.end());
    for (const auto& bone : document.skeleton)
        if (!targets.contains(bone.name)) result.push_back({ "Error", bone.name, "Source bone has no target mapping." });
    for (const auto& target : targets)
        if (std::none_of(document.skeleton.begin(), document.skeleton.end(), [&](const auto& bone) { return bone.name == target; }))
            result.push_back({ "Warning", target, "Target bone is not animated by the source skeleton." });
    for (const auto& clip : document.skeletalClips) for (const auto& track : clip.tracks)
        if (std::none_of(document.skeleton.begin(), document.skeleton.end(), [&](const auto& bone) { return bone.name == track.boneName; }))
            result.push_back({ "Error", track.boneName, "Animation track references a missing source bone." });
    return result;
}

std::vector<AnimationStateSearchResult> AnimationWorkflow::SearchStates(const std::string& query) const
{
    const std::string lowered = Lower(query);
    std::vector<AnimationStateSearchResult> result;
    for (const auto& state : document.states)
    {
        const std::string name = Lower(state.name);
        int rank = 1000;
        if (lowered.empty()) rank = 100;
        else if (name == lowered) rank = 0;
        else if (name.rfind(lowered, 0) == 0) rank = 10;
        else if (name.find(lowered) != std::string::npos) rank = 20;
        if (rank != 1000) result.push_back({ state.name, rank });
    }
    std::sort(result.begin(), result.end(), [](const auto& left, const auto& right) {
        if (left.rank != right.rank) return left.rank < right.rank;
        return left.stateName < right.stateName;
    });
    return result;
}

bool AnimationWorkflow::ConnectTransition(AnimationTransition transition, std::string& error)
{
    if (FindState(transition.fromState) == nullptr || FindState(transition.toState) == nullptr ||
        transition.fromState == transition.toState || transition.parameter.empty())
    {
        error = "Transition requires distinct existing states and a parameter pin";
        return false;
    }
    const auto duplicate = std::find_if(document.transitions.begin(), document.transitions.end(), [&](const auto& value) {
        return value.fromState == transition.fromState && value.toState == transition.toState && value.parameter == transition.parameter;
    });
    if (duplicate != document.transitions.end()) *duplicate = std::move(transition); else document.transitions.push_back(std::move(transition));
    error.clear();
    return true;
}

std::vector<TransitionVisualization> AnimationWorkflow::VisualizeTransitions() const
{
    std::vector<TransitionVisualization> result;
    for (const auto& transition : document.transitions)
    {
        const auto parameter = document.parameters.find(transition.parameter);
        const bool condition = parameter != document.parameters.end() &&
            (transition.greaterOrEqual ? parameter->second >= transition.threshold : parameter->second < transition.threshold);
        result.push_back({ transition.fromState, transition.toState, transition.priority, transition.canInterrupt,
            condition && (transition.fromState.empty() || transition.fromState == document.currentState),
            transition.canInterrupt ? "May interrupt lower-priority transitions." : "Waits for the active blend to finish." });
    }
    std::stable_sort(result.begin(), result.end(), [](const auto& left, const auto& right) { return left.priority > right.priority; });
    return result;
}

std::vector<BlendTreeWeight> AnimationWorkflow::EvaluateBlendTree(
    std::vector<BlendTreeChild> children, const float parameter)
{
    std::vector<BlendTreeWeight> result;
    if (children.empty()) return result;
    std::sort(children.begin(), children.end(), [](const auto& left, const auto& right) { return left.threshold < right.threshold; });
    result.resize(children.size());
    for (std::size_t index = 0; index < children.size(); ++index) result[index].stateName = children[index].stateName;
    if (parameter <= children.front().threshold) { result.front().weight = 1.0f; return result; }
    if (parameter >= children.back().threshold) { result.back().weight = 1.0f; return result; }
    for (std::size_t index = 1; index < children.size(); ++index) if (parameter <= children[index].threshold)
    {
        const float span = children[index].threshold - children[index - 1].threshold;
        const float alpha = span > 0.0f ? (parameter - children[index - 1].threshold) / span : 0.0f;
        result[index - 1].weight = 1.0f - alpha;
        result[index].weight = alpha;
        break;
    }
    return result;
}

TransformAnimationSample AnimationWorkflow::PreviewSample(const std::string& stateName, float time) const
{
    const auto* state = FindState(stateName);
    if (state == nullptr) return {};
    const auto authored = clipAuthoring.find(stateName);
    if (authored != clipAuthoring.end())
    {
        time = authored->second.trimStart + time * authored->second.speed;
        if (authored->second.loop)
        {
            const float duration = authored->second.trimEnd - authored->second.trimStart;
            if (duration > 0.0f) time = authored->second.trimStart + std::fmod(std::max(time - authored->second.trimStart, 0.0f), duration);
        }
        time = std::clamp(time, authored->second.trimStart, authored->second.trimEnd);
    }
    return AnimationSystem::SampleClip(state->clip, time);
}

AnimationRuntimeSnapshot AnimationWorkflow::InspectRuntime() const
{
    AnimationRuntimeSnapshot snapshot;
    snapshot.currentState = document.currentState;
    snapshot.previousState = document.previousState;
    const float playbackStart = std::clamp(document.playbackStart, 0.0f, document.clip.duration);
    const float playbackEnd = document.playbackEnd > playbackStart ?
        std::min(document.playbackEnd, document.clip.duration) : document.clip.duration;
    snapshot.normalizedTime = playbackEnd > playbackStart ?
        std::clamp((document.currentTime - playbackStart) / (playbackEnd - playbackStart), 0.0f, 1.0f) : 0.0f;
    snapshot.crossFadeWeight = document.crossFadeDuration > 0.0f ?
        std::clamp(document.crossFadeTime / document.crossFadeDuration, 0.0f, 1.0f) : 1.0f;
    snapshot.parameters = document.parameters;
    for (const auto& event : document.events) if (event.fired) snapshot.firedEvents.push_back(event.name);
    snapshot.rootMotionPosition = AnimationSystem::SampleClip(document.clip, document.currentTime).position;
    snapshot.boneCount = document.bonePalette.size();
    return snapshot;
}

AnimationEventInsertion AnimationWorkflow::CreateEventInsertion(const AnimationEvent& marker) const
{
    AnimationEventInsertion insertion;
    insertion.luaFunction = marker.luaFunction.empty() ? "OnAnimation_" + marker.name : marker.luaFunction;
    insertion.luaSnippet = "function " + insertion.luaFunction + "(entity, event)\n    -- " + marker.name + "\nend\n";
    insertion.graphNode = {
        { "guid", "animation-event-" + marker.name }, { "type", "Event.Animation" },
        { "event", marker.name }, { "time", marker.time }, { "luaFunction", insertion.luaFunction }
    };
    return insertion;
}

SkinningBudget AnimationWorkflow::ResolveSkinningBudget(const RenderQualityTier tier, const bool gpuAvailable)
{
    if (!gpuAvailable) return { 64, tier == RenderQualityTier::Low ? 8u : 16u, false,
        "CPU skinning fallback uses reduced bone and visible-mesh budgets." };
    switch (tier)
    {
    case RenderQualityTier::Low: return { 96, 24, true, "Low tier limits visible skinned meshes." };
    case RenderQualityTier::Balanced: return { 128, 48, true, "Balanced GPU skinning budget." };
    case RenderQualityTier::High: return { 192, 96, true, "High GPU skinning budget." };
    case RenderQualityTier::Ultra: return { 256, 160, true, "Ultra GPU skinning budget." };
    }
    return {};
}

AnimationReimportResult AnimationWorkflow::ReimportPreservingAuthoring(
    const std::vector<TransformAnimationClip>& transformClips,
    std::vector<SkeletonBone> skeleton, std::vector<SkeletalAnimationClip> skeletalClips)
{
    AnimationReimportResult result;
    for (auto& state : document.states)
    {
        const auto imported = std::find_if(transformClips.begin(), transformClips.end(), [&](const auto& clip) { return clip.name == state.clip.name || clip.name == state.name; });
        if (imported == transformClips.end()) { result.warnings.push_back("Imported clip missing for authored state " + state.name); continue; }
        const bool loop = state.loop;
        const float speed = state.speed;
        const float trimStart = state.trimStart;
        const float trimEnd = state.trimEnd > trimStart ? state.trimEnd : state.clip.duration;
        state.clip = *imported;
        state.loop = loop;
        state.speed = speed;
        if (state.clip.duration <= 0.001f)
        {
            state.trimStart = 0.0f;
            state.trimEnd = state.clip.duration;
        }
        else
        {
            state.trimStart = std::clamp(trimStart, 0.0f, state.clip.duration - 0.001f);
            state.trimEnd = std::clamp(trimEnd, state.trimStart + 0.001f, state.clip.duration);
        }
        if (state.trimStart != trimStart || state.trimEnd != trimEnd)
            result.warnings.push_back("Trim range clamped to reimported duration for " + state.name);
        ++result.refreshedStates;
    }
    document.skeleton = std::move(skeleton);
    document.skeletalClips = std::move(skeletalClips);
    document.skeletalImportAttempted = true;
    result.preservedAuthoring = { "state names", "loop/speed", "transitions", "parameters", "event markers", "root-motion policy" };
    result.success = !document.states.empty() && result.refreshedStates > 0;
    return result;
}
}
