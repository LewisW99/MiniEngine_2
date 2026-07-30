#include "Phase24Tests.h"
#include "MiniTest.h"

#include "../Engine/Editor/Scene/SceneEditingModel.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

namespace
{
    MiniEngine::SceneEntityRecord Record(const Entity entity, const std::string& name,
        const Entity parent = {})
    {
        MiniEngine::SceneEntityRecord record;
        record.entity = entity;
        record.parent = parent;
        record.name = name;
        record.type = "GameObject";
        record.tags = { "Gameplay" };
        record.localTransform = { { "position", { 1.0, 2.0, 3.0 } } };
        record.worldTransform = { { "position", { 10.0, 20.0, 30.0 } } };
        return record;
    }

    ComponentMetadata MovementMetadata()
    {
        ComponentMetadata component;
        component.id = HashComponentTypeName("Movement");
        component.stableGuid = MakeStableComponentGuid("Movement");
        component.displayName = "Movement";
        component.category = "Gameplay";
        component.scriptExposed = true;
        ComponentFieldMetadata speed;
        speed.id = HashComponentFieldName("Movement", "speed");
        speed.name = "speed";
        speed.displayName = "Speed";
        speed.dataType = ReflectedDataType::Number;
        speed.defaultValue = "1.0";
        speed.minimum = 0.0;
        speed.maximum = 20.0;
        speed.step = 0.1;
        speed.units = "m/s";
        speed.widget = EditorWidgetPolicy::Slider;
        speed.luaReadable = true;
        speed.luaWritable = true;
        speed.graphEligible = true;
        component.fields.push_back(speed);
        return component;
    }
}

bool RunPhase24SceneWorkflowTests()
{
    MiniTestSuite tests;
    tests.Add("Hierarchy search is typed, saved, paged, and scales to 100k records", [] {
        MiniEngine::SceneEditingModel model;
        std::vector<MiniEngine::SceneEntityRecord> records;
        records.reserve(100000);
        for (std::uint32_t index = 1; index <= 100000; ++index)
        {
            auto record = Record(Entity{ index, 1 }, "Entity " + std::to_string(index));
            record.type = index % 2 == 0 ? "Enemy" : "Prop";
            record.tags = { index % 10 == 0 ? "Boss" : "Gameplay" };
            record.components = { index % 5 == 0 ? "Movement" : "Transform" };
            records.push_back(std::move(record));
        }
        const auto begin = std::chrono::steady_clock::now();
        model.Replace(std::move(records));
        const auto query = MiniEngine::SceneEditingModel::ParseQuery("type:Enemy tag:Boss component:Movement Entity");
        model.SaveQuery("Bosses", query);
        const auto page = model.Search(query, 10, 32);
        const auto elapsed = std::chrono::steady_clock::now() - begin;
        MiniRequire(page.size() == 32, "virtualized query did not return the requested page");
        MiniRequire(model.SavedQueries().contains("Bosses"), "saved hierarchy query was lost");
        MiniRequire(elapsed < std::chrono::seconds(8), "100k hierarchy population/search exceeded the bounded test budget");
    });
    tests.Add("Generational selection, history, focus, visibility, and isolation reject stale handles", [] {
        MiniEngine::SceneEditingModel model;
        const Entity live{ 1, 2 };
        const Entity other{ 2, 1 };
        model.Replace({ Record(live, "Live"), Record(other, "Other") });
        std::string error;
        MiniRequire(!model.Select(Entity{ 1, 1 }, false, error), "stale generation was selected");
        MiniRequire(model.Select(live, false, error) && model.FocusSelection() && model.FocusedEntity() == live,
            "live selection did not focus");
        MiniRequire(model.Select(other, false, error) && model.SelectionBack() && model.Selection()[0] == live,
            "selection history did not navigate backward");
        MiniRequire(model.SetVisible(live, false) && model.Reveal(live) && model.Find(live)->visible,
            "reveal did not restore hidden selection");
        MiniRequire(model.IsolateSelection() && model.Find(live)->isolated && !model.Find(other)->isolated,
            "selection isolation scope was incorrect");
    });
    tests.Add("Component search and metadata inspector edits are ranked, mixed, validated, and atomic", [] {
        MiniEngine::SceneEditingModel model;
        const Entity first{ 10, 1 };
        const Entity second{ 11, 1 };
        model.Replace({ Record(first, "First"), Record(second, "Second") });
        model.RegisterComponents({ MovementMetadata() });
        model.SetComponentWorkflowContext("Gameplay", { "Movement" });
        std::string error;
        MiniRequire(model.Select(first, false, error) && model.Select(second, true, error), "multi-selection failed");
        const auto search = model.SearchComponents("move");
        MiniRequire(search.size() == 1 && search[0].metadata.displayName == "Movement" && search[0].rank < 10,
            "component add search did not rank prefix match first");
        const auto addPreview = model.PreviewBatchComponent("Movement", true);
        MiniRequire(addPreview.entities.size() == 2 && model.ApplyBatchComponent(addPreview, error),
            "previewed component batch was not added atomically");
        const auto initial = model.InspectField("Movement", "speed");
        MiniRequire(initial.has_value() && initial->value.presentOnAll && !initial->value.mixed &&
            initial->animatable && initial->scriptable && initial->tooltip.find("m/s") != std::string::npos,
            "metadata inspector omitted value, units, animation, or scripting affordances");
        MiniRequire(!model.SetRegisteredFieldForSelection("Movement", "speed", 100.0, error),
            "out-of-range inspector value was accepted");
        MiniRequire(model.Find(first)->fields["Movement.speed"] == 1.0 &&
            model.Find(second)->fields["Movement.speed"] == 1.0,
            "failed atomic edit partially mutated the selection");
        MiniRequire(model.SetRegisteredFieldForSelection("Movement", "speed", 5.0, error),
            "valid multi-edit failed");
        MiniRequire(model.CopyRegisteredField("Movement", "speed", error), "field copy failed");
        MiniRequire(model.Select(second, false, error) &&
            model.SetRegisteredFieldForSelection("Movement", "speed", 8.0, error) &&
            model.PasteRegisteredFieldForSelection("Movement", "speed", error) &&
            model.Find(second)->fields["Movement.speed"] == 5.0,
            "typed field paste did not restore the copied value");
        MiniRequire(model.ResetRegisteredFieldForSelection("Movement", "speed", error) &&
            model.Find(second)->fields["Movement.speed"] == 1.0,
            "metadata default reset failed");
    });
    tests.Add("Reparent previews reject cycles and preserve the selected transform space with undo", [] {
        MiniEngine::SceneEditingModel model;
        const Entity parent{ 20, 1 };
        const Entity child{ 21, 1 };
        const Entity grandchild{ 22, 1 };
        model.Replace({ Record(parent, "Parent"), Record(child, "Child", parent), Record(grandchild, "Grandchild", child) });
        MiniRequire(!model.PreviewReparent(parent, grandchild, MiniEngine::SceneTransformSpace::KeepWorld).valid,
            "hierarchy cycle preview was accepted");
        const auto before = model.Find(grandchild)->worldTransform;
        const auto preview = model.PreviewReparent(grandchild, parent, MiniEngine::SceneTransformSpace::KeepWorld);
        std::string error;
        MiniRequire(preview.valid && model.ApplyReparent(preview, error), "valid reparent failed");
        MiniRequire(model.Find(grandchild)->parent == parent && model.Find(grandchild)->worldTransform == before,
            "keep-world reparent changed the world transform");
        MiniRequire(model.Undo() && model.Find(grandchild)->parent == child,
            "reparent was not one undoable transaction");
        MiniRequire(model.Select(grandchild, false, error), "transform selection failed");
        const nlohmann::json editedTransform = { { "position", { 7.0, 8.0, 9.0 } } };
        const auto staleTransform = model.PreviewTransformEdit(MiniEngine::SceneTransformSpace::KeepLocal, editedTransform);
        model.Find(grandchild)->localTransform = { { "position", { 2.0, 2.0, 2.0 } } };
        MiniRequire(!model.ApplyTransformEdit(staleTransform, error), "stale transform preview overwrote a concurrent edit");
        const auto currentTransform = model.PreviewTransformEdit(MiniEngine::SceneTransformSpace::KeepLocal, editedTransform);
        MiniRequire(currentTransform.valid && model.ApplyTransformEdit(currentTransform, error) &&
            model.Find(grandchild)->localTransform == editedTransform, "conflict-safe local transform edit failed");
    });
    tests.Add("Batch operations and destructive scope are previewed and undo without partial mutation", [] {
        MiniEngine::SceneEditingModel model;
        const Entity root{ 30, 1 };
        const Entity child{ 31, 1 };
        const Entity grandchild{ 32, 1 };
        model.Replace({ Record(root, "Root"), Record(child, "Child", root), Record(grandchild, "Grandchild", child) });
        std::string error;
        MiniRequire(model.Select(root, false, error) && model.Select(child, true, error), "batch selection failed");
        const auto rename = model.PreviewBatchRename("Actor ", 1);
        MiniRequire(model.ApplyBatchRename(rename, error) && model.Find(root)->name == "Actor 1" &&
            model.Find(child)->name == "Actor 2", "batch rename did not match its preview");
        model.ClearSelection();
        MiniRequire(model.Select(root, false, error), "root selection failed");
        const auto deletion = model.PreviewDestroySelection();
        MiniRequire(deletion.entities.size() == 3 && deletion.descendantCount == 2,
            "destructive preview did not expose descendant scope");
        MiniRequire(model.DestroySelection(deletion, error) && model.Find(root) == nullptr && model.Find(grandchild) == nullptr,
            "confirmed hierarchy delete was incomplete");
        MiniRequire(model.Undo() && model.Find(root) != nullptr && model.Find(grandchild) != nullptr &&
            model.Search({}, 0, 10).size() == 3, "delete undo did not restore records and hierarchy order");
    });
    tests.Add("Grouped validation fixes empty names, duplicate names, stale parents, and cycles", [] {
        MiniEngine::SceneEditingModel model;
        const Entity a{ 40, 1 };
        const Entity b{ 41, 1 };
        const Entity c{ 42, 1 };
        auto first = Record(a, "");
        auto second = Record(b, "Duplicate", Entity{ 999, 1 });
        auto third = Record(c, "Duplicate", c);
        model.Replace({ first, second, third });
        auto issues = model.Validate();
        MiniRequire(issues.size() >= 4, "grouped validation omitted known hierarchy/name issues");
        for (const auto& issue : issues) if (issue.fixable) model.ApplyFix(issue);
        MiniRequire(model.Validate().empty(), "grouped automatic fixes left fixable issues behind");
    });
    return tests.Run();
}
