#pragma once

#include "../../ECS/Entity.h"
#include "../../ECS/ComponentMetadata.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace MiniEngine
{
enum class SceneTransformSpace { KeepLocal, KeepWorld };
enum class SceneValidationSeverity { Information, Warning, Error };

struct SceneEntityRecord
{
    Entity entity{};
    Entity parent{};
    std::string name;
    std::string type;
    std::vector<std::string> tags;
    std::vector<std::string> components;
    nlohmann::json fields = nlohmann::json::object();
    nlohmann::json localTransform = nlohmann::json::object();
    nlohmann::json worldTransform = nlohmann::json::object();
    bool visible = true;
    bool locked = false;
    bool isolated = false;
};

struct SceneHierarchyQuery
{
    std::string text;
    std::string type;
    std::string tag;
    std::string component;
};

struct SceneReparentPreview
{
    Entity child{};
    Entity parent{};
    SceneTransformSpace transformSpace = SceneTransformSpace::KeepWorld;
    bool valid = false;
    std::string explanation;
};

struct SceneMixedValue
{
    bool presentOnAll = false;
    bool mixed = false;
    nlohmann::json value;
};

struct SceneBatchRenamePreview
{
    std::vector<std::pair<Entity, std::string>> changes;
};

struct SceneComponentBatchPreview
{
    std::string component;
    bool add = true;
    std::vector<Entity> entities;
};

struct SceneTransformEditPreview
{
    SceneTransformSpace space = SceneTransformSpace::KeepLocal;
    nlohmann::json value;
    std::vector<std::pair<Entity, nlohmann::json>> expectedValues;
    bool valid = false;
    std::string explanation;
};

struct SceneValidationIssue
{
    SceneValidationSeverity severity = SceneValidationSeverity::Error;
    Entity entity{};
    std::string code;
    std::string message;
    bool fixable = false;
};

struct SceneComponentSearchResult
{
    ComponentMetadata metadata;
    int rank = 0;
    bool presentOnAllSelected = false;
};

struct SceneInspectorFieldState
{
    ComponentFieldMetadata metadata;
    SceneMixedValue value;
    std::string tooltip;
    bool animatable = false;
    bool scriptable = false;
    std::vector<std::string> validationErrors;
};

struct SceneDestructivePreview
{
    std::vector<Entity> entities;
    std::size_t descendantCount = 0;
    std::string summary;
};

class SceneEditingModel
{
public:
    void Replace(std::vector<SceneEntityRecord> records);
    void Upsert(SceneEntityRecord record);
    void Remove(Entity entity);
    [[nodiscard]] const SceneEntityRecord* Find(Entity entity) const;
    [[nodiscard]] SceneEntityRecord* Find(Entity entity);

    [[nodiscard]] static SceneHierarchyQuery ParseQuery(const std::string& query);
    [[nodiscard]] std::vector<Entity> Search(
        const SceneHierarchyQuery& query, std::size_t offset, std::size_t maximumResults) const;
    void SaveQuery(std::string name, SceneHierarchyQuery query);
    [[nodiscard]] const std::unordered_map<std::string, SceneHierarchyQuery>& SavedQueries() const noexcept;

    void RegisterComponents(std::vector<ComponentMetadata> metadata);
    void SetComponentWorkflowContext(std::string category, std::vector<std::string> recentComponents);
    [[nodiscard]] std::vector<SceneComponentSearchResult> SearchComponents(
        const std::string& query, std::size_t maximumResults = 32) const;
    bool AddComponentForSelection(const std::string& component, std::string& error);
    bool RemoveComponentForSelection(const std::string& component, std::string& error);
    [[nodiscard]] SceneComponentBatchPreview PreviewBatchComponent(const std::string& component, bool add) const;
    bool ApplyBatchComponent(const SceneComponentBatchPreview& preview, std::string& error);
    [[nodiscard]] std::optional<SceneInspectorFieldState> InspectField(
        const std::string& component, const std::string& field) const;
    bool SetRegisteredFieldForSelection(const std::string& component, const std::string& field,
        nlohmann::json value, std::string& error);
    bool ResetRegisteredFieldForSelection(const std::string& component, const std::string& field,
        std::string& error);
    bool CopyRegisteredField(const std::string& component, const std::string& field, std::string& error);
    bool PasteRegisteredFieldForSelection(const std::string& component, const std::string& field,
        std::string& error);

    bool Select(Entity entity, bool additive, std::string& error);
    void ClearSelection();
    [[nodiscard]] const std::vector<Entity>& Selection() const noexcept;
    bool SelectionBack();
    bool SelectionForward();
    void PruneStaleSelection();
    bool FocusSelection();
    bool FrameSelection();
    bool Reveal(Entity entity);
    [[nodiscard]] Entity FocusedEntity() const noexcept { return focusedEntity; }
    [[nodiscard]] Entity RevealedEntity() const noexcept { return revealedEntity; }

    [[nodiscard]] SceneReparentPreview PreviewReparent(
        Entity child, Entity parent, SceneTransformSpace transformSpace) const;
    bool ApplyReparent(const SceneReparentPreview& preview, std::string& error);
    [[nodiscard]] SceneMixedValue MixedField(const std::string& field) const;
    bool SetFieldForSelection(const std::string& field, nlohmann::json value, std::string& error);
    [[nodiscard]] SceneBatchRenamePreview PreviewBatchRename(
        const std::string& prefix, std::size_t firstIndex = 1) const;
    bool ApplyBatchRename(const SceneBatchRenamePreview& preview, std::string& error);

    bool SetVisible(Entity entity, bool visible);
    bool SetLocked(Entity entity, bool locked);
    bool IsolateSelection();
    void ClearIsolation();
    [[nodiscard]] bool CanEditTransform(Entity entity, SceneTransformSpace space) const;
    [[nodiscard]] SceneTransformEditPreview PreviewTransformEdit(
        SceneTransformSpace space, nlohmann::json value) const;
    bool ApplyTransformEdit(const SceneTransformEditPreview& preview, std::string& error);

    [[nodiscard]] std::vector<SceneValidationIssue> Validate() const;
    [[nodiscard]] SceneDestructivePreview PreviewDestroySelection() const;
    bool DestroySelection(const SceneDestructivePreview& preview, std::string& error);
    bool ApplyFix(const SceneValidationIssue& issue);
    bool Undo();
    bool Redo();
    [[nodiscard]] std::size_t UndoDepth() const noexcept;

private:
    struct Snapshot
    {
        std::unordered_map<std::uint64_t, SceneEntityRecord> records;
        std::vector<std::uint64_t> order;
        std::vector<Entity> selection;
    };

    std::unordered_map<std::uint64_t, SceneEntityRecord> records;
    std::vector<std::uint64_t> order;
    std::vector<Entity> selection;
    std::vector<std::vector<Entity>> selectionHistory;
    std::size_t selectionHistoryCursor = 0;
    std::unordered_map<std::string, SceneHierarchyQuery> savedQueries;
    std::unordered_map<std::string, ComponentMetadata> componentMetadata;
    std::string componentWorkflowCategory;
    std::vector<std::string> recentComponents;
    std::optional<nlohmann::json> fieldClipboard;
    Entity focusedEntity{};
    Entity revealedEntity{};
    std::vector<Snapshot> undo;
    std::vector<Snapshot> redo;

    [[nodiscard]] bool IsLive(Entity entity) const;
    [[nodiscard]] bool WouldCycle(Entity child, Entity parent) const;
    [[nodiscard]] const ComponentFieldMetadata* FindFieldMetadata(
        const std::string& component, const std::string& field) const;
    [[nodiscard]] static bool ValidateFieldValue(const ComponentFieldMetadata& metadata,
        const nlohmann::json& value, std::string& error);
    [[nodiscard]] static std::string FieldKey(const std::string& component, const std::string& field);
    void RecordSnapshot();
    void RecordSelectionHistory();
    [[nodiscard]] static std::uint64_t Key(Entity entity) noexcept;
};
}
