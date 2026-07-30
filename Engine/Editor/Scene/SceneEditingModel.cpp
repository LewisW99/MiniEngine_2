#include "SceneEditingModel.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>
#include <unordered_set>

namespace MiniEngine
{
namespace
{
    std::string Lower(std::string value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](const unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
        return value;
    }

    bool ContainsInsensitive(const std::string& value, const std::string& query)
    {
        return query.empty() || Lower(value).find(Lower(query)) != std::string::npos;
    }

    bool ContainsValue(const std::vector<std::string>& values, const std::string& query)
    {
        return query.empty() || std::any_of(values.begin(), values.end(), [&](const auto& value) {
            return ContainsInsensitive(value, query);
        });
    }
}

std::uint64_t SceneEditingModel::Key(const Entity entity) noexcept
{
    return (static_cast<std::uint64_t>(entity.generation) << 32u) | entity.id;
}

void SceneEditingModel::Replace(std::vector<SceneEntityRecord> values)
{
    records.clear(); order.clear(); selection.clear(); undo.clear(); redo.clear(); selectionHistory.clear();
    for (auto& value : values) Upsert(std::move(value));
    RecordSelectionHistory();
}

void SceneEditingModel::Upsert(SceneEntityRecord record)
{
    const auto key = Key(record.entity);
    if (!records.contains(key)) order.push_back(key);
    records[key] = std::move(record);
}

void SceneEditingModel::Remove(const Entity entity)
{
    const auto key = Key(entity);
    if (!records.contains(key)) return;
    RecordSnapshot();
    records.erase(key);
    order.erase(std::remove(order.begin(), order.end(), key), order.end());
    selection.erase(std::remove(selection.begin(), selection.end(), entity), selection.end());
    for (auto& [recordKey, record] : records) { (void)recordKey; if (record.parent == entity) record.parent = {}; }
    RecordSelectionHistory();
}

const SceneEntityRecord* SceneEditingModel::Find(const Entity entity) const
{
    const auto found = records.find(Key(entity));
    return found == records.end() ? nullptr : &found->second;
}

SceneEntityRecord* SceneEditingModel::Find(const Entity entity)
{
    const auto found = records.find(Key(entity));
    return found == records.end() ? nullptr : &found->second;
}

bool SceneEditingModel::IsLive(const Entity entity) const
{
    return entity && records.contains(Key(entity));
}

SceneHierarchyQuery SceneEditingModel::ParseQuery(const std::string& query)
{
    SceneHierarchyQuery result;
    std::istringstream tokens(query);
    std::string token;
    while (tokens >> token)
    {
        const auto colon = token.find(':');
        if (colon == std::string::npos)
        {
            if (!result.text.empty()) result.text += ' ';
            result.text += token;
            continue;
        }
        const std::string key = Lower(token.substr(0, colon));
        const std::string value = token.substr(colon + 1);
        if (key == "type") result.type = value;
        else if (key == "tag") result.tag = value;
        else if (key == "component" || key == "has") result.component = value;
        else { if (!result.text.empty()) result.text += ' '; result.text += token; }
    }
    return result;
}

std::vector<Entity> SceneEditingModel::Search(
    const SceneHierarchyQuery& query, const std::size_t offset, const std::size_t maximumResults) const
{
    std::vector<Entity> result;
    std::size_t skipped = 0;
    for (const auto key : order)
    {
        const auto found = records.find(key);
        if (found == records.end()) continue;
        const auto& record = found->second;
        if (!ContainsInsensitive(record.name, query.text) || !ContainsInsensitive(record.type, query.type) ||
            !ContainsValue(record.tags, query.tag) || !ContainsValue(record.components, query.component)) continue;
        if (skipped++ < offset) continue;
        result.push_back(record.entity);
        if (maximumResults != 0 && result.size() >= maximumResults) break;
    }
    return result;
}

void SceneEditingModel::SaveQuery(std::string name, SceneHierarchyQuery query)
{
    savedQueries[std::move(name)] = std::move(query);
}

const std::unordered_map<std::string, SceneHierarchyQuery>& SceneEditingModel::SavedQueries() const noexcept
{
    return savedQueries;
}

void SceneEditingModel::RegisterComponents(std::vector<ComponentMetadata> metadata)
{
    componentMetadata.clear();
    for (auto& component : metadata) componentMetadata[component.displayName] = std::move(component);
}


void SceneEditingModel::SetComponentWorkflowContext(
    std::string category, std::vector<std::string> recent)
{
    componentWorkflowCategory = std::move(category);
    recentComponents = std::move(recent);
    if (recentComponents.size() > 32) recentComponents.resize(32);
}

std::string SceneEditingModel::FieldKey(const std::string& component, const std::string& field)
{
    return component + "." + field;
}

const ComponentFieldMetadata* SceneEditingModel::FindFieldMetadata(
    const std::string& component, const std::string& field) const
{
    const auto componentIt = componentMetadata.find(component);
    if (componentIt == componentMetadata.end()) return nullptr;
    const auto fieldIt = std::find_if(componentIt->second.fields.begin(), componentIt->second.fields.end(),
        [&](const auto& metadata) { return metadata.name == field || metadata.displayName == field; });
    return fieldIt == componentIt->second.fields.end() ? nullptr : &*fieldIt;
}

std::vector<SceneComponentSearchResult> SceneEditingModel::SearchComponents(
    const std::string& query, const std::size_t maximumResults) const
{
    const std::string loweredQuery = Lower(query);
    std::vector<SceneComponentSearchResult> result;
    for (const auto& [name, metadata] : componentMetadata)
    {
        const std::string loweredName = Lower(name);
        const std::string loweredCategory = Lower(metadata.category);
        int rank = 1000;
        if (loweredQuery.empty()) rank = 100;
        else if (loweredName == loweredQuery) rank = 0;
        else if (loweredName.rfind(loweredQuery, 0) == 0) rank = 10;
        else if (loweredName.find(loweredQuery) != std::string::npos) rank = 20;
        else if (loweredCategory.find(loweredQuery) != std::string::npos) rank = 30;
        if (rank == 1000) continue;
        const bool onAll = !selection.empty() && std::all_of(selection.begin(), selection.end(), [&](const Entity entity) {
            const auto* record = Find(entity);
            return record != nullptr && std::find(record->components.begin(), record->components.end(), name) != record->components.end();
        });
        const auto recent = std::find(recentComponents.begin(), recentComponents.end(), name);
        if (recent != recentComponents.end()) rank -= std::max(1, 8 - static_cast<int>(std::distance(recentComponents.begin(), recent)));
        if (!componentWorkflowCategory.empty() && Lower(metadata.category) == Lower(componentWorkflowCategory)) rank -= 4;
        if (metadata.category == "Gameplay" || metadata.category == "General") rank -= 1;
        result.push_back({ metadata, rank, onAll });
    }
    std::sort(result.begin(), result.end(), [](const auto& left, const auto& right) {
        if (left.rank != right.rank) return left.rank < right.rank;
        return left.metadata.displayName < right.metadata.displayName;
    });
    if (maximumResults != 0 && result.size() > maximumResults) result.resize(maximumResults);
    return result;
}

bool SceneEditingModel::AddComponentForSelection(const std::string& component, std::string& error)
{
    const auto metadataIt = componentMetadata.find(component);
    if (metadataIt == componentMetadata.end() || selection.empty())
    {
        error = "Component add requires registered metadata and a non-empty selection";
        return false;
    }
    for (const Entity entity : selection)
    {
        const auto* record = Find(entity);
        if (record == nullptr || record->locked) { error = "Selection changed or contains a locked entity"; return false; }
    }
    RecordSnapshot();
    for (const Entity entity : selection)
    {
        auto& record = records[Key(entity)];
        if (std::find(record.components.begin(), record.components.end(), component) == record.components.end())
            record.components.push_back(component);
        for (const auto& field : metadataIt->second.fields)
        {
            const auto key = FieldKey(component, field.name);
            if (record.fields.contains(key)) continue;
            auto value = nlohmann::json::parse(field.defaultValue, nullptr, false);
            record.fields[key] = value.is_discarded() ? nlohmann::json(field.defaultValue) : std::move(value);
        }
    }
    error.clear();
    return true;
}

bool SceneEditingModel::RemoveComponentForSelection(const std::string& component, std::string& error)
{
    if (selection.empty()) { error = "Component removal requires a non-empty selection"; return false; }
    for (const Entity entity : selection)
    {
        const auto* record = Find(entity);
        if (record == nullptr || record->locked) { error = "Selection changed or contains a locked entity"; return false; }
    }
    RecordSnapshot();
    for (const Entity entity : selection)
    {
        auto& record = records[Key(entity)];
        record.components.erase(std::remove(record.components.begin(), record.components.end(), component), record.components.end());
        const std::string prefix = component + ".";
        for (auto field = record.fields.begin(); field != record.fields.end();)
            if (field.key().rfind(prefix, 0) == 0) field = record.fields.erase(field); else ++field;
    }
    error.clear();
    return true;
}


SceneComponentBatchPreview SceneEditingModel::PreviewBatchComponent(
    const std::string& component, const bool add) const
{
    SceneComponentBatchPreview preview{ component, add, {} };
    for (const Entity entity : selection)
    {
        const auto* record = Find(entity);
        if (record == nullptr || record->locked) continue;
        const bool present = std::find(record->components.begin(), record->components.end(), component) != record->components.end();
        if ((add && !present) || (!add && present)) preview.entities.push_back(entity);
    }
    return preview;
}

bool SceneEditingModel::ApplyBatchComponent(
    const SceneComponentBatchPreview& preview, std::string& error)
{
    const auto current = PreviewBatchComponent(preview.component, preview.add);
    if (preview.component.empty() || preview.entities.empty() || current.entities != preview.entities)
    {
        error = "Batch component preview is empty or stale";
        return false;
    }
    const auto previousSelection = selection;
    selection = preview.entities;
    const bool success = preview.add ? AddComponentForSelection(preview.component, error) :
        RemoveComponentForSelection(preview.component, error);
    selection = previousSelection;
    if (success && preview.add)
    {
        recentComponents.erase(std::remove(recentComponents.begin(), recentComponents.end(), preview.component), recentComponents.end());
        recentComponents.insert(recentComponents.begin(), preview.component);
        if (recentComponents.size() > 32) recentComponents.resize(32);
    }
    return success;
}

bool SceneEditingModel::ValidateFieldValue(
    const ComponentFieldMetadata& metadata, const nlohmann::json& value, std::string& error)
{
    bool typeMatches = false;
    switch (metadata.dataType)
    {
    case ReflectedDataType::Boolean: typeMatches = value.is_boolean(); break;
    case ReflectedDataType::Integer: typeMatches = value.is_number_integer() || value.is_number_unsigned(); break;
    case ReflectedDataType::Number: typeMatches = value.is_number(); break;
    case ReflectedDataType::String:
    case ReflectedDataType::AssetGuid:
    case ReflectedDataType::Enumeration: typeMatches = value.is_string(); break;
    case ReflectedDataType::Vector2: typeMatches = value.is_array() && value.size() == 2; break;
    case ReflectedDataType::Vector3: typeMatches = value.is_array() && value.size() == 3; break;
    case ReflectedDataType::Vector4: typeMatches = value.is_array() && value.size() == 4; break;
    case ReflectedDataType::Entity: typeMatches = value.is_object() || value.is_null(); break;
    case ReflectedDataType::Object: typeMatches = value.is_object() || value.is_array(); break;
    }
    if (!typeMatches) { error = "Value type does not match registered field metadata"; return false; }
    if (value.is_number() && metadata.maximum > metadata.minimum)
    {
        const double number = value.get<double>();
        if (number < metadata.minimum || number > metadata.maximum)
        {
            error = "Value is outside the registered range " + std::to_string(metadata.minimum) +
                " to " + std::to_string(metadata.maximum) + " " + metadata.units;
            return false;
        }
    }
    if (metadata.dataType == ReflectedDataType::AssetGuid && value.is_string())
    {
        const std::string path = value.get<std::string>();
        if (!path.empty() && (path.front() == '/' || path.find(':') != std::string::npos || path.find("..") != std::string::npos))
        {
            error = "Asset fields must use confined project-relative paths or stable GUIDs";
            return false;
        }
    }
    error.clear();
    return true;
}

std::optional<SceneInspectorFieldState> SceneEditingModel::InspectField(
    const std::string& component, const std::string& field) const
{
    const auto* metadata = FindFieldMetadata(component, field);
    if (metadata == nullptr) return std::nullopt;
    SceneInspectorFieldState state;
    state.metadata = *metadata;
    state.value = MixedField(FieldKey(component, metadata->name));
    state.tooltip = metadata->displayName;
    if (!metadata->units.empty()) state.tooltip += " (" + metadata->units + ")";
    state.animatable = metadata->dataType == ReflectedDataType::Number ||
        metadata->dataType == ReflectedDataType::Vector2 || metadata->dataType == ReflectedDataType::Vector3 ||
        metadata->dataType == ReflectedDataType::Vector4;
    state.scriptable = metadata->luaReadable || metadata->luaWritable || metadata->graphEligible;
    if (state.value.presentOnAll && !state.value.mixed)
    {
        std::string validation;
        if (!ValidateFieldValue(*metadata, state.value.value, validation)) state.validationErrors.push_back(validation);
    }
    return state;
}

bool SceneEditingModel::SetRegisteredFieldForSelection(const std::string& component, const std::string& field,
    nlohmann::json value, std::string& error)
{
    const auto* metadata = FindFieldMetadata(component, field);
    if (metadata == nullptr) { error = "Field is not registered"; return false; }
    if (!ValidateFieldValue(*metadata, value, error)) return false;
    return SetFieldForSelection(FieldKey(component, metadata->name), std::move(value), error);
}

bool SceneEditingModel::ResetRegisteredFieldForSelection(
    const std::string& component, const std::string& field, std::string& error)
{
    const auto* metadata = FindFieldMetadata(component, field);
    if (metadata == nullptr) { error = "Field is not registered"; return false; }
    auto value = nlohmann::json::parse(metadata->defaultValue, nullptr, false);
    if (value.is_discarded()) value = metadata->defaultValue;
    return SetRegisteredFieldForSelection(component, metadata->name, std::move(value), error);
}

bool SceneEditingModel::CopyRegisteredField(
    const std::string& component, const std::string& field, std::string& error)
{
    if (selection.empty()) { error = "Copy requires a selection"; return false; }
    const auto* metadata = FindFieldMetadata(component, field);
    const auto* record = Find(selection.front());
    const std::string key = metadata == nullptr ? std::string{} : FieldKey(component, metadata->name);
    if (record == nullptr || key.empty() || !record->fields.contains(key)) { error = "Selected field is unavailable"; return false; }
    fieldClipboard = record->fields[key];
    error.clear();
    return true;
}

bool SceneEditingModel::PasteRegisteredFieldForSelection(
    const std::string& component, const std::string& field, std::string& error)
{
    if (!fieldClipboard.has_value()) { error = "Field clipboard is empty"; return false; }
    return SetRegisteredFieldForSelection(component, field, *fieldClipboard, error);
}

void SceneEditingModel::RecordSelectionHistory()
{
    if (selectionHistoryCursor < selectionHistory.size())
        selectionHistory.erase(selectionHistory.begin() + static_cast<std::ptrdiff_t>(selectionHistoryCursor), selectionHistory.end());
    if (!selectionHistory.empty() && selectionHistory.back() == selection) return;
    selectionHistory.push_back(selection);
    if (selectionHistory.size() > 128) selectionHistory.erase(selectionHistory.begin());
    selectionHistoryCursor = selectionHistory.size();
}

bool SceneEditingModel::Select(const Entity entity, const bool additive, std::string& error)
{
    if (!IsLive(entity)) { error = "Cannot select a stale entity handle"; return false; }
    const auto* record = Find(entity);
    if (record != nullptr && record->locked) { error = "Entity selection is locked"; return false; }
    if (!additive) selection.clear();
    if (std::find(selection.begin(), selection.end(), entity) == selection.end()) selection.push_back(entity);
    RecordSelectionHistory();
    error.clear();
    return true;
}

void SceneEditingModel::ClearSelection()
{
    selection.clear();
    RecordSelectionHistory();
}

const std::vector<Entity>& SceneEditingModel::Selection() const noexcept { return selection; }

bool SceneEditingModel::SelectionBack()
{
    if (selectionHistoryCursor <= 1) return false;
    --selectionHistoryCursor;
    selection = selectionHistory[selectionHistoryCursor - 1];
    PruneStaleSelection();
    return true;
}

bool SceneEditingModel::SelectionForward()
{
    if (selectionHistoryCursor >= selectionHistory.size()) return false;
    selection = selectionHistory[selectionHistoryCursor++];
    PruneStaleSelection();
    return true;
}

void SceneEditingModel::PruneStaleSelection()
{
    selection.erase(std::remove_if(selection.begin(), selection.end(), [&](const auto entity) {
        return !IsLive(entity);
    }), selection.end());
}


bool SceneEditingModel::FocusSelection()
{
    PruneStaleSelection();
    if (selection.empty()) return false;
    focusedEntity = selection.front();
    return true;
}

bool SceneEditingModel::FrameSelection()
{
    return FocusSelection();
}

bool SceneEditingModel::Reveal(const Entity entity)
{
    auto* record = Find(entity);
    if (record == nullptr) return false;
    if (!record->visible)
    {
        RecordSnapshot();
        record = Find(entity);
        record->visible = true;
    }
    revealedEntity = entity;
    focusedEntity = entity;
    return true;
}

bool SceneEditingModel::WouldCycle(const Entity child, Entity parent) const
{
    std::unordered_set<std::uint64_t> visited;
    while (parent)
    {
        if (parent == child || !visited.insert(Key(parent)).second) return true;
        const auto* record = Find(parent);
        parent = record == nullptr ? Entity{} : record->parent;
    }
    return false;
}

SceneReparentPreview SceneEditingModel::PreviewReparent(
    const Entity child, const Entity parent, const SceneTransformSpace transformSpace) const
{
    if (!IsLive(child)) return { child, parent, transformSpace, false, "Child is stale or missing" };
    if (parent && !IsLive(parent)) return { child, parent, transformSpace, false, "Parent is stale or missing" };
    if (child == parent || WouldCycle(child, parent))
        return { child, parent, transformSpace, false, "Reparent would create a hierarchy cycle" };
    return { child, parent, transformSpace, true,
        transformSpace == SceneTransformSpace::KeepWorld ? "World transform will be preserved" : "Local transform will be preserved" };
}

void SceneEditingModel::RecordSnapshot()
{
    undo.push_back({ records, order, selection });
    if (undo.size() > 128) undo.erase(undo.begin());
    redo.clear();
}

bool SceneEditingModel::ApplyReparent(const SceneReparentPreview& preview, std::string& error)
{
    const auto current = PreviewReparent(preview.child, preview.parent, preview.transformSpace);
    if (!preview.valid || !current.valid) { error = current.explanation; return false; }
    RecordSnapshot();
    auto& child = records[Key(preview.child)];
    const auto previousWorld = child.worldTransform;
    const auto previousLocal = child.localTransform;
    child.parent = preview.parent;
    if (preview.transformSpace == SceneTransformSpace::KeepWorld) child.worldTransform = previousWorld;
    else child.localTransform = previousLocal;
    error.clear();
    return true;
}

SceneMixedValue SceneEditingModel::MixedField(const std::string& field) const
{
    SceneMixedValue result;
    bool first = true;
    for (const auto entity : selection)
    {
        const auto* record = Find(entity);
        if (record == nullptr || !record->fields.contains(field)) { result.presentOnAll = false; return result; }
        if (first) { result.value = record->fields[field]; result.presentOnAll = true; first = false; }
        else if (result.value != record->fields[field]) result.mixed = true;
    }
    result.presentOnAll = result.presentOnAll && !selection.empty();
    return result;
}

bool SceneEditingModel::SetFieldForSelection(
    const std::string& field, nlohmann::json value, std::string& error)
{
    if (field.empty() || selection.empty()) { error = "Field edit requires a non-empty selection and field"; return false; }
    for (const auto entity : selection)
    {
        const auto* record = Find(entity);
        if (record == nullptr || record->locked) { error = "Selection changed or contains a locked entity"; return false; }
    }
    RecordSnapshot();
    for (const auto entity : selection) records[Key(entity)].fields[field] = value;
    error.clear();
    return true;
}

SceneBatchRenamePreview SceneEditingModel::PreviewBatchRename(
    const std::string& prefix, const std::size_t firstIndex) const
{
    SceneBatchRenamePreview result;
    std::size_t index = firstIndex;
    for (const auto entity : selection) result.changes.push_back({ entity, prefix + std::to_string(index++) });
    return result;
}

bool SceneEditingModel::ApplyBatchRename(const SceneBatchRenamePreview& preview, std::string& error)
{
    if (preview.changes.empty()) { error = "Batch rename preview is empty"; return false; }
    std::set<std::string> names;
    for (const auto& [entity, name] : preview.changes)
        if (!IsLive(entity) || name.empty() || !names.insert(name).second) { error = "Batch rename preview is stale or contains duplicate names"; return false; }
    RecordSnapshot();
    for (const auto& [entity, name] : preview.changes) records[Key(entity)].name = name;
    error.clear();
    return true;
}

bool SceneEditingModel::SetVisible(const Entity entity, const bool visible)
{
    auto* record = Find(entity); if (record == nullptr) return false; RecordSnapshot(); record->visible = visible; return true;
}

bool SceneEditingModel::SetLocked(const Entity entity, const bool locked)
{
    auto* record = Find(entity); if (record == nullptr) return false; RecordSnapshot(); record->locked = locked; return true;
}

bool SceneEditingModel::IsolateSelection()
{
    if (selection.empty()) return false;
    RecordSnapshot();
    for (auto& [key, record] : records) { (void)key; record.isolated = std::find(selection.begin(), selection.end(), record.entity) != selection.end(); }
    return true;
}

void SceneEditingModel::ClearIsolation()
{
    RecordSnapshot();
    for (auto& [key, record] : records) { (void)key; record.isolated = false; }
}

bool SceneEditingModel::CanEditTransform(const Entity entity, const SceneTransformSpace space) const
{
    const auto* record = Find(entity);
    return record != nullptr && !record->locked &&
        (space == SceneTransformSpace::KeepLocal || !record->parent || IsLive(record->parent));
}


SceneTransformEditPreview SceneEditingModel::PreviewTransformEdit(
    const SceneTransformSpace space, nlohmann::json value) const
{
    SceneTransformEditPreview preview{ space, std::move(value), {}, false, {} };
    if (selection.empty()) { preview.explanation = "Transform edit requires a selection"; return preview; }
    for (const Entity entity : selection)
    {
        if (!CanEditTransform(entity, space))
        {
            preview.explanation = "Selection contains a stale, locked, or unresolved hierarchy transform";
            return preview;
        }
        const auto* record = Find(entity);
        preview.expectedValues.push_back({ entity,
            space == SceneTransformSpace::KeepLocal ? record->localTransform : record->worldTransform });
    }
    preview.valid = true;
    preview.explanation = space == SceneTransformSpace::KeepLocal ? "Edit local transforms" : "Edit world transforms";
    return preview;
}

bool SceneEditingModel::ApplyTransformEdit(const SceneTransformEditPreview& preview, std::string& error)
{
    if (!preview.valid || preview.expectedValues.empty()) { error = "Transform preview is invalid"; return false; }
    for (const auto& [entity, expected] : preview.expectedValues)
    {
        const auto* record = Find(entity);
        if (record == nullptr || !CanEditTransform(entity, preview.space) ||
            (preview.space == SceneTransformSpace::KeepLocal ? record->localTransform : record->worldTransform) != expected)
        {
            error = "Transform preview is stale because the scene changed";
            return false;
        }
    }
    RecordSnapshot();
    for (const auto& [entity, expected] : preview.expectedValues)
    {
        (void)expected;
        auto& record = records[Key(entity)];
        if (preview.space == SceneTransformSpace::KeepLocal) record.localTransform = preview.value;
        else record.worldTransform = preview.value;
    }
    error.clear();
    return true;
}

std::vector<SceneValidationIssue> SceneEditingModel::Validate() const
{
    std::vector<SceneValidationIssue> result;
    std::set<std::string> names;
    for (const auto key : order)
    {
        const auto found = records.find(key); if (found == records.end()) continue;
        const auto& record = found->second;
        if (record.name.empty()) result.push_back({ SceneValidationSeverity::Error, record.entity, "SCENE001", "Entity name is empty", true });
        else if (!names.insert(record.name).second) result.push_back({ SceneValidationSeverity::Warning, record.entity, "SCENE002", "Entity name is duplicated", true });
        if (record.parent && !IsLive(record.parent)) result.push_back({ SceneValidationSeverity::Error, record.entity, "SCENE003", "Parent handle is stale", true });
        if (WouldCycle(record.entity, record.parent)) result.push_back({ SceneValidationSeverity::Error, record.entity, "SCENE004", "Hierarchy cycle detected", true });
    }
    return result;
}


SceneDestructivePreview SceneEditingModel::PreviewDestroySelection() const
{
    SceneDestructivePreview preview;
    std::unordered_set<std::uint64_t> included;
    for (const Entity entity : selection)
        if (IsLive(entity) && included.insert(Key(entity)).second) preview.entities.push_back(entity);
    bool changed = true;
    while (changed)
    {
        changed = false;
        for (const auto key : order)
        {
            const auto found = records.find(key);
            if (found == records.end() || !found->second.parent || included.contains(key) ||
                !included.contains(Key(found->second.parent))) continue;
            included.insert(key);
            preview.entities.push_back(found->second.entity);
            changed = true;
        }
    }
    preview.descendantCount = preview.entities.size() >= selection.size() ? preview.entities.size() - selection.size() : 0;
    preview.summary = "Delete " + std::to_string(selection.size()) + " selected entity/entities";
    if (preview.descendantCount != 0)
        preview.summary += " and " + std::to_string(preview.descendantCount) + " descendant(s)";
    return preview;
}

bool SceneEditingModel::DestroySelection(const SceneDestructivePreview& preview, std::string& error)
{
    const auto current = PreviewDestroySelection();
    if (preview.entities.empty() || preview.entities != current.entities)
    {
        error = "Destructive preview is stale; review the current hierarchy scope again";
        return false;
    }
    for (const Entity entity : preview.entities)
        if (!IsLive(entity) || Find(entity)->locked) { error = "Delete scope contains a stale or locked entity"; return false; }
    RecordSnapshot();
    std::unordered_set<std::uint64_t> removed;
    for (const Entity entity : preview.entities) removed.insert(Key(entity));
    for (const auto key : removed) records.erase(key);
    order.erase(std::remove_if(order.begin(), order.end(), [&](const auto key) { return removed.contains(key); }), order.end());
    selection.clear();
    for (auto& [key, record] : records)
    {
        (void)key;
        if (record.parent && removed.contains(Key(record.parent))) record.parent = {};
    }
    RecordSelectionHistory();
    error.clear();
    return true;
}

bool SceneEditingModel::ApplyFix(const SceneValidationIssue& issue)
{
    auto* record = Find(issue.entity); if (record == nullptr || !issue.fixable) return false;
    RecordSnapshot();
    if (issue.code == "SCENE001") record->name = "Entity " + std::to_string(record->entity.id);
    else if (issue.code == "SCENE002") record->name += " " + std::to_string(record->entity.id);
    else if (issue.code == "SCENE003" || issue.code == "SCENE004") record->parent = {};
    else return false;
    return true;
}

bool SceneEditingModel::Undo()
{
    if (undo.empty()) return false;
    redo.push_back({ records, order, selection });
    records = std::move(undo.back().records); order = std::move(undo.back().order); selection = std::move(undo.back().selection); undo.pop_back();
    return true;
}

bool SceneEditingModel::Redo()
{
    if (redo.empty()) return false;
    undo.push_back({ records, order, selection });
    records = std::move(redo.back().records); order = std::move(redo.back().order); selection = std::move(redo.back().selection); redo.pop_back();
    return true;
}

std::size_t SceneEditingModel::UndoDepth() const noexcept { return undo.size(); }
}
