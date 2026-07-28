#include "VisualGraphEditorModel.h"

#include "../../Scripting/VisualGraphLanguage.h"
#include "../../Scripting/VisualGraphSemantics.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <unordered_map>

namespace
{
    constexpr std::size_t MaximumUndoDepth = 128;

    bool CompatibleTypes(const std::string& fromType, const std::string& toType)
    {
        return fromType == toType || fromType == "Any" || toType == "Any" ||
            (fromType == "Int" && toType == "Float");
    }

    std::pair<float, float> Position(const nlohmann::json& value, const bool comment)
    {
        const char* field = comment ? "position" : "editor";
        if (comment)
        {
            const auto position = value.value(field, std::vector<float>{ 0.0f, 0.0f });
            return position.size() >= 2 ? std::pair{ position[0], position[1] } : std::pair{ 0.0f, 0.0f };
        }
        const auto editor = value.value(field, nlohmann::json::object());
        const auto position = editor.value("position", std::vector<float>{ 0.0f, 0.0f });
        return position.size() >= 2 ? std::pair{ position[0], position[1] } : std::pair{ 0.0f, 0.0f };
    }

    void SetPosition(nlohmann::json& value, const bool comment, const float x, const float y)
    {
        if (comment)
        {
            value["position"] = { x, y };
        }
        else
        {
            value["editor"]["position"] = { x, y };
        }
    }
}

bool VisualGraphBounds::IsValid() const noexcept
{
    return maximumX >= minimumX && maximumY >= minimumY;
}

bool VisualGraphBounds::Intersects(const VisualGraphBounds& other, const float margin) const noexcept
{
    return maximumX + margin >= other.minimumX && minimumX - margin <= other.maximumX &&
        maximumY + margin >= other.minimumY && minimumY - margin <= other.maximumY;
}

void VisualGraphEditorModel::Load(nlohmann::json graph)
{
    history.clear();
    future.clear();
    selection.clear();
    transactionBase = {};
    transactionLabel.clear();
    transactionActive = false;
    transactionChanged = false;
    document = std::move(graph);
    EnsureSchema();
    dirty = false;
}

bool VisualGraphEditorModel::LoadFile(const std::filesystem::path& path, std::string& error)
{
    std::ifstream file(path);
    if (!file)
    {
        error = "Could not open visual graph: " + path.generic_string();
        return false;
    }
    auto parsed = nlohmann::json::parse(file, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object())
    {
        error = "Visual graph JSON is invalid";
        return false;
    }
    Load(std::move(parsed));
    return true;
}

bool VisualGraphEditorModel::SaveFile(const std::filesystem::path& path, std::string& error)
{
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    const auto temporary = std::filesystem::path(path.string() + ".tmp");
    {
        std::ofstream file(temporary, std::ios::trunc);
        if (!file)
        {
            error = "Could not write visual graph";
            return false;
        }
        file << document.dump(2) << '\n';
    }
    std::filesystem::rename(temporary, path, ec);
    if (ec)
    {
        std::filesystem::remove(path, ec);
        ec.clear();
        std::filesystem::rename(temporary, path, ec);
    }
    if (ec)
    {
        error = "Could not replace visual graph: " + ec.message();
        return false;
    }
    dirty = false;
    return true;
}

const nlohmann::json& VisualGraphEditorModel::Document() const
{
    return document;
}

bool VisualGraphEditorModel::IsDirty() const noexcept
{
    return dirty;
}

float VisualGraphEditorModel::Zoom() const noexcept
{
    return zoom;
}

void VisualGraphEditorModel::SetView(const float x, const float y, const float requestedZoom)
{
    panX = x;
    panY = y;
    zoom = std::clamp(requestedZoom, 0.2f, 3.0f);
}

std::pair<float, float> VisualGraphEditorModel::Pan() const noexcept
{
    return { panX, panY };
}

void VisualGraphEditorModel::Select(std::string guid, const bool additive)
{
    if (!additive)
    {
        selection.clear();
    }
    selection.insert(std::move(guid));
}

void VisualGraphEditorModel::SelectBox(const VisualGraphBounds& bounds, const bool additive)
{
    if (!additive)
    {
        selection.clear();
    }
    for (const auto& node : document["nodes"])
    {
        if (BoundsFor(node, false).Intersects(bounds))
        {
            selection.insert(node.value("guid", ""));
        }
    }
    for (const auto& comment : document["comments"])
    {
        if (BoundsFor(comment, true).Intersects(bounds))
        {
            selection.insert(comment.value("guid", ""));
        }
    }
}

void VisualGraphEditorModel::ClearSelection()
{
    selection.clear();
}

bool VisualGraphEditorModel::IsSelected(const std::string& guid) const
{
    return selection.contains(guid);
}

const std::unordered_set<std::string>& VisualGraphEditorModel::Selection() const noexcept
{
    return selection;
}

VisualGraphBounds VisualGraphEditorModel::SelectionBounds() const
{
    VisualGraphBounds result{
        std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
        std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest() };
    bool found = false;
    for (const auto& node : document["nodes"])
    {
        if (!selection.contains(node.value("guid", "")))
        {
            continue;
        }
        const auto bounds = BoundsFor(node, false);
        result.minimumX = std::min(result.minimumX, bounds.minimumX);
        result.minimumY = std::min(result.minimumY, bounds.minimumY);
        result.maximumX = std::max(result.maximumX, bounds.maximumX);
        result.maximumY = std::max(result.maximumY, bounds.maximumY);
        found = true;
    }
    for (const auto& comment : document["comments"])
    {
        if (!selection.contains(comment.value("guid", "")))
        {
            continue;
        }
        const auto bounds = BoundsFor(comment, true);
        result.minimumX = std::min(result.minimumX, bounds.minimumX);
        result.minimumY = std::min(result.minimumY, bounds.minimumY);
        result.maximumX = std::max(result.maximumX, bounds.maximumX);
        result.maximumY = std::max(result.maximumY, bounds.maximumY);
        found = true;
    }
    return found ? result : VisualGraphBounds{ 0.0f, 0.0f, -1.0f, -1.0f };
}

VisualGraphBounds VisualGraphEditorModel::DocumentBounds() const
{
    VisualGraphBounds result{
        std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
        std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest() };
    bool found = false;
    for (const auto& node : document["nodes"])
    {
        const auto bounds = BoundsFor(node, false);
        result.minimumX = std::min(result.minimumX, bounds.minimumX);
        result.minimumY = std::min(result.minimumY, bounds.minimumY);
        result.maximumX = std::max(result.maximumX, bounds.maximumX);
        result.maximumY = std::max(result.maximumY, bounds.maximumY);
        found = true;
    }
    for (const auto& comment : document["comments"])
    {
        const auto bounds = BoundsFor(comment, true);
        result.minimumX = std::min(result.minimumX, bounds.minimumX);
        result.minimumY = std::min(result.minimumY, bounds.minimumY);
        result.maximumX = std::max(result.maximumX, bounds.maximumX);
        result.maximumY = std::max(result.maximumY, bounds.maximumY);
        found = true;
    }
    return found ? result : VisualGraphBounds{ 0.0f, 0.0f, -1.0f, -1.0f };
}

std::vector<std::string> VisualGraphEditorModel::VisibleNodeGuids(
    const VisualGraphBounds& graphViewport, const float margin) const
{
    std::vector<std::string> result;
    for (const auto& node : document["nodes"])
    {
        if (BoundsFor(node, false).Intersects(graphViewport, margin))
        {
            result.push_back(node.value("guid", ""));
        }
    }
    return result;
}

void VisualGraphEditorModel::Checkpoint()
{
    RecordMutation();
}

bool VisualGraphEditorModel::BeginTransaction(std::string label)
{
    if (transactionActive)
    {
        return false;
    }
    transactionBase = document;
    transactionLabel = std::move(label);
    transactionActive = true;
    transactionChanged = false;
    return true;
}

bool VisualGraphEditorModel::CommitTransaction()
{
    if (!transactionActive)
    {
        return false;
    }
    if (transactionChanged && transactionBase != document)
    {
        history.push_back(std::move(transactionBase));
        if (history.size() > MaximumUndoDepth)
        {
            history.erase(history.begin());
        }
        future.clear();
        dirty = true;
    }
    transactionBase = {};
    transactionLabel.clear();
    transactionActive = false;
    const bool changed = transactionChanged;
    transactionChanged = false;
    return changed;
}

bool VisualGraphEditorModel::CancelTransaction()
{
    if (!transactionActive)
    {
        return false;
    }
    document = std::move(transactionBase);
    transactionLabel.clear();
    transactionActive = false;
    transactionChanged = false;
    return true;
}

bool VisualGraphEditorModel::InTransaction() const noexcept
{
    return transactionActive;
}

const std::string& VisualGraphEditorModel::TransactionLabel() const noexcept
{
    return transactionLabel;
}

const nlohmann::json* VisualGraphEditorModel::FindNode(const std::string& guid) const
{
    for (const auto& node : document["nodes"])
    {
        if (node.value("guid", "") == guid)
        {
            return &node;
        }
    }
    return nullptr;
}

nlohmann::json* VisualGraphEditorModel::FindNode(const std::string& guid)
{
    for (auto& node : document["nodes"])
    {
        if (node.value("guid", "") == guid)
        {
            return &node;
        }
    }
    return nullptr;
}

const nlohmann::json* VisualGraphEditorModel::FindComment(const std::string& guid) const
{
    for (const auto& comment : document["comments"])
    {
        if (comment.value("guid", "") == guid)
        {
            return &comment;
        }
    }
    return nullptr;
}

nlohmann::json* VisualGraphEditorModel::FindComment(const std::string& guid)
{
    for (auto& comment : document["comments"])
    {
        if (comment.value("guid", "") == guid)
        {
            return &comment;
        }
    }
    return nullptr;
}

bool VisualGraphEditorModel::AddNode(
    const std::string& guid, const std::string& type, const float x, const float y)
{
    if (guid.empty() || VisualNodeRegistry::Find(type) == nullptr || FindNode(guid) != nullptr)
    {
        return false;
    }
    RecordMutation();
    document["nodes"].push_back({
        { "guid", guid }, { "type", type },
        { "editor", { { "position", { x, y } }, { "size", { 210.0f, 110.0f } }, { "collapsed", false } } },
        { "inputs", nlohmann::json::object() } });
    selection.clear();
    selection.insert(guid);
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::AddReroute(
    const std::string& guid, const float x, const float y, const std::string& valueType)
{
    if (!AddNode(guid, "Flow.Reroute", x, y))
    {
        return false;
    }
    if (auto* node = FindNode(guid))
    {
        (*node)["inputs"]["valueType"] = valueType;
        (*node)["editor"]["size"] = { 48.0f, 36.0f };
    }
    return true;
}

bool VisualGraphEditorModel::MoveNode(
    const std::string& guid, const float x, const float y)
{
    auto* node = FindNode(guid);
    if (node == nullptr)
    {
        return false;
    }
    RecordMutation();
    SetPosition(*node, false, x, y);
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::MoveSelection(const float deltaX, const float deltaY)
{
    if (selection.empty())
    {
        return false;
    }
    RecordMutation();
    bool changed = false;
    for (auto& node : document["nodes"])
    {
        if (selection.contains(node.value("guid", "")))
        {
            const auto [x, y] = Position(node, false);
            SetPosition(node, false, x + deltaX, y + deltaY);
            changed = true;
        }
    }
    for (auto& comment : document["comments"])
    {
        if (selection.contains(comment.value("guid", "")))
        {
            const auto [x, y] = Position(comment, true);
            SetPosition(comment, true, x + deltaX, y + deltaY);
            changed = true;
        }
    }
    dirty = dirty || changed;
    return changed;
}

bool VisualGraphEditorModel::SetInput(
    const std::string& guid, const std::string& name, nlohmann::json value)
{
    auto* node = FindNode(guid);
    if (node == nullptr || name.empty())
    {
        return false;
    }
    RecordMutation();
    (*node)["inputs"][name] = std::move(value);
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::ReplaceNode(
    const std::string& guid, const std::string& replacementType)
{
    auto* node = FindNode(guid);
    if (node == nullptr || VisualNodeRegistry::Find(replacementType) == nullptr)
    {
        return false;
    }
    RecordMutation();
    (*node)["type"] = replacementType;
    (*node)["inputs"] = nlohmann::json::object();
    auto& links = document["links"];
    links.erase(std::remove_if(links.begin(), links.end(), [&](const auto& link)
        {
            return link.value("fromNode", "") == guid || link.value("toNode", "") == guid;
        }), links.end());
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::Link(const std::string& guid, const std::string& from,
    const std::string& to, const std::string& kind, const std::string& fromType,
    const std::string& toType, const std::string& fromPin, const std::string& toPin)
{
    if (guid.empty() || FindNode(from) == nullptr || FindNode(to) == nullptr || from == to ||
        !CompatibleTypes(fromType, toType) ||
        (fromType == "Exec" ? kind == "Data" : kind != "Data"))
    {
        return false;
    }
    for (const auto& link : document["links"])
    {
        if (link.value("guid", "") == guid ||
            (link.value("fromNode", "") == from && link.value("toNode", "") == to &&
                link.value("fromPin", "") == fromPin && link.value("toPin", "") == toPin) ||
            (link.value("toNode", "") == to && link.value("toPin", "") == toPin))
        {
            return false;
        }
    }
    RecordMutation();
    document["links"].push_back({
        { "guid", guid }, { "fromNode", from }, { "toNode", to },
        { "fromPin", fromPin }, { "toPin", toPin }, { "kind", kind },
        { "fromType", fromType }, { "toType", toType } });
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::RemoveLink(const std::string& guid)
{
    auto& links = document["links"];
    const auto found = std::find_if(links.begin(), links.end(), [&](const auto& link)
        {
            return link.value("guid", "") == guid;
        });
    if (found == links.end())
    {
        return false;
    }
    RecordMutation();
    links.erase(found);
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::ReconnectLink(const std::string& guid,
    const std::string& from, const std::string& to, const std::string& fromType,
    const std::string& toType, const std::string& fromPin, const std::string& toPin)
{
    if (FindNode(from) == nullptr || FindNode(to) == nullptr || from == to ||
        !CompatibleTypes(fromType, toType))
    {
        return false;
    }
    auto& links = document["links"];
    const auto found = std::find_if(links.begin(), links.end(), [&](const auto& link)
        {
            return link.value("guid", "") == guid;
        });
    if (found == links.end())
    {
        return false;
    }
    for (const auto& link : links)
    {
        if (link.value("guid", "") != guid && link.value("toNode", "") == to &&
            link.value("toPin", "") == toPin)
        {
            return false;
        }
    }
    RecordMutation();
    (*found)["fromNode"] = from;
    (*found)["toNode"] = to;
    (*found)["fromPin"] = fromPin;
    (*found)["toPin"] = toPin;
    (*found)["fromType"] = fromType;
    (*found)["toType"] = toType;
    (*found)["kind"] = fromType == "Exec" ? "Exec" : "Data";
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::AddComment(const std::string& guid, const std::string& text,
    const float x, const float y, const float width, const float height)
{
    if (guid.empty() || FindComment(guid) != nullptr)
    {
        return false;
    }
    RecordMutation();
    document["comments"].push_back({
        { "guid", guid }, { "title", text }, { "text", "" },
        { "position", { x, y } }, { "size", { std::max(width, 120.0f), std::max(height, 80.0f) } },
        { "color", { 0.18f, 0.25f, 0.38f, 0.35f } }, { "kind", "note" } });
    selection.clear();
    selection.insert(guid);
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::MoveComment(
    const std::string& guid, const float x, const float y)
{
    auto* comment = FindComment(guid);
    if (comment == nullptr)
    {
        return false;
    }
    const auto [oldX, oldY] = Position(*comment, true);
    const auto oldBounds = BoundsFor(*comment, true);
    const bool moveContents = comment->value("kind", "note") == "group" &&
        !comment->value("collapsed", false);
    RecordMutation();
    SetPosition(*comment, true, x, y);
    if (moveContents)
    {
        const float deltaX = x - oldX;
        const float deltaY = y - oldY;
        for (auto& node : document["nodes"])
        {
            const auto nodeBounds = BoundsFor(node, false);
            if (nodeBounds.minimumX >= oldBounds.minimumX &&
                nodeBounds.minimumY >= oldBounds.minimumY &&
                nodeBounds.maximumX <= oldBounds.maximumX &&
                nodeBounds.maximumY <= oldBounds.maximumY)
            {
                const auto [nodeX, nodeY] = Position(node, false);
                SetPosition(node, false, nodeX + deltaX, nodeY + deltaY);
            }
        }
    }
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::ResizeComment(
    const std::string& guid, const float width, const float height)
{
    auto* comment = FindComment(guid);
    if (comment == nullptr)
    {
        return false;
    }
    RecordMutation();
    (*comment)["size"] = { std::max(width, 120.0f), std::max(height, 80.0f) };
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::SetCommentText(
    const std::string& guid, std::string title, std::string text)
{
    auto* comment = FindComment(guid);
    if (comment == nullptr)
    {
        return false;
    }
    RecordMutation();
    (*comment)["title"] = std::move(title);
    (*comment)["text"] = std::move(text);
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::SetCommentColor(const std::string& guid,
    const float red, const float green, const float blue, const float alpha)
{
    auto* comment = FindComment(guid);
    if (comment == nullptr)
    {
        return false;
    }
    RecordMutation();
    (*comment)["color"] = {
        std::clamp(red, 0.0f, 1.0f), std::clamp(green, 0.0f, 1.0f),
        std::clamp(blue, 0.0f, 1.0f), std::clamp(alpha, 0.05f, 1.0f) };
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::SetCommentKind(const std::string& guid, std::string kind)
{
    auto* comment = FindComment(guid);
    if (comment == nullptr || (kind != "note" && kind != "group"))
    {
        return false;
    }
    RecordMutation();
    (*comment)["kind"] = std::move(kind);
    if (!comment->contains("collapsed"))
    {
        (*comment)["collapsed"] = false;
    }
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::SetCommentCollapsed(
    const std::string& guid, const bool collapsed)
{
    auto* comment = FindComment(guid);
    if (comment == nullptr || comment->value("kind", "note") != "group")
    {
        return false;
    }
    RecordMutation();
    (*comment)["collapsed"] = collapsed;
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::IsNodeHiddenByCollapsedGroup(const std::string& guid) const
{
    const auto* node = FindNode(guid);
    if (node == nullptr)
    {
        return false;
    }
    const auto nodeBounds = BoundsFor(*node, false);
    for (const auto& comment : document["comments"])
    {
        if (comment.value("kind", "note") != "group" ||
            !comment.value("collapsed", false))
        {
            continue;
        }
        const auto groupBounds = BoundsFor(comment, true);
        if (nodeBounds.minimumX >= groupBounds.minimumX &&
            nodeBounds.minimumY >= groupBounds.minimumY &&
            nodeBounds.maximumX <= groupBounds.maximumX &&
            nodeBounds.maximumY <= groupBounds.maximumY)
        {
            return true;
        }
    }
    return false;
}

bool VisualGraphEditorModel::DeleteSelection()
{
    if (selection.empty())
    {
        return false;
    }
    RecordMutation();
    auto& nodes = document["nodes"];
    nodes.erase(std::remove_if(nodes.begin(), nodes.end(), [&](const auto& node)
        {
            return selection.contains(node.value("guid", ""));
        }), nodes.end());
    auto& links = document["links"];
    links.erase(std::remove_if(links.begin(), links.end(), [&](const auto& link)
        {
            return selection.contains(link.value("fromNode", "")) ||
                selection.contains(link.value("toNode", "")) ||
                selection.contains(link.value("guid", ""));
        }), links.end());
    auto& comments = document["comments"];
    comments.erase(std::remove_if(comments.begin(), comments.end(), [&](const auto& comment)
        {
            return selection.contains(comment.value("guid", ""));
        }), comments.end());
    selection.clear();
    dirty = true;
    return true;
}

nlohmann::json VisualGraphEditorModel::CopySelection() const
{
    nlohmann::json copy = {
        { "nodes", nlohmann::json::array() },
        { "links", nlohmann::json::array() },
        { "comments", nlohmann::json::array() },
        { "externalReferences", nlohmann::json::array() } };
    for (const auto& node : document["nodes"])
    {
        if (selection.contains(node.value("guid", "")))
        {
            copy["nodes"].push_back(node);
        }
    }
    for (const auto& link : document["links"])
    {
        const bool fromSelected = selection.contains(link.value("fromNode", ""));
        const bool toSelected = selection.contains(link.value("toNode", ""));
        if (fromSelected && toSelected)
        {
            copy["links"].push_back(link);
        }
        else if (fromSelected || toSelected)
        {
            copy["externalReferences"].push_back(link);
        }
    }
    for (const auto& comment : document["comments"])
    {
        if (selection.contains(comment.value("guid", "")))
        {
            copy["comments"].push_back(comment);
        }
    }
    return copy;
}

bool VisualGraphEditorModel::Paste(
    const nlohmann::json& copied, const std::string& suffix, const float offset)
{
    const nlohmann::json nodes = copied.is_array() ? copied :
        copied.value("nodes", nlohmann::json::array());
    if (!nodes.is_array() || nodes.empty() || suffix.empty())
    {
        return false;
    }
    for (const auto& node : nodes)
    {
        const std::string newGuid = node.value("guid", "") + suffix;
        if (newGuid == suffix || FindNode(newGuid) != nullptr)
        {
            return false;
        }
    }
    if (copied.is_object())
    {
        for (const auto& comment : copied.value("comments", nlohmann::json::array()))
        {
            const std::string newGuid = comment.value("guid", "") + suffix;
            if (newGuid == suffix || FindComment(newGuid) != nullptr)
            {
                return false;
            }
        }
    }
    RecordMutation();
    selection.clear();
    std::unordered_map<std::string, std::string> remap;
    for (auto node : nodes)
    {
        const std::string oldGuid = node.value("guid", "");
        const std::string newGuid = oldGuid + suffix;
        remap[oldGuid] = newGuid;
        node["guid"] = newGuid;
        const auto [x, y] = Position(node, false);
        SetPosition(node, false, x + offset, y + offset);
        selection.insert(newGuid);
        document["nodes"].push_back(std::move(node));
    }
    if (copied.is_object())
    {
        for (auto link : copied.value("links", nlohmann::json::array()))
        {
            const auto from = remap.find(link.value("fromNode", ""));
            const auto to = remap.find(link.value("toNode", ""));
            if (from == remap.end() || to == remap.end())
            {
                continue;
            }
            const std::string linkGuid = link.value("guid", "link") + suffix;
            const std::string fromType = link.value("fromType", "Exec");
            const std::string toType = link.value("toType", "Exec");
            const std::string toPin = link.value("toPin", "Exec");
            const bool occupied = std::any_of(document["links"].begin(), document["links"].end(),
                [&](const auto& existing) { return existing.value("toNode", "") == to->second &&
                    existing.value("toPin", "") == toPin; });
            const bool duplicateGuid = std::any_of(document["links"].begin(), document["links"].end(),
                [&](const auto& existing) { return existing.value("guid", "") == linkGuid; });
            const std::string kind = link.value("kind", "Exec");
            if (!CompatibleTypes(fromType, toType) || occupied || duplicateGuid ||
                (fromType == "Exec" ? kind == "Data" : kind != "Data"))
            {
                continue;
            }
            link["guid"] = linkGuid;
            link["fromNode"] = from->second;
            link["toNode"] = to->second;
            document["links"].push_back(std::move(link));
        }
        for (auto comment : copied.value("comments", nlohmann::json::array()))
        {
            const std::string newGuid = comment.value("guid", "") + suffix;
            comment["guid"] = newGuid;
            const auto [x, y] = Position(comment, true);
            SetPosition(comment, true, x + offset, y + offset);
            selection.insert(newGuid);
            document["comments"].push_back(std::move(comment));
        }
    }
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::DuplicateSelection(const std::string& suffix, const float offset)
{
    return Paste(CopySelection(), suffix, offset);
}

bool VisualGraphEditorModel::AlignSelection(const VisualGraphAlignment alignment)
{
    const auto bounds = SelectionBounds();
    if (!bounds.IsValid() || selection.size() < 2)
    {
        return false;
    }
    RecordMutation();
    for (auto& node : document["nodes"])
    {
        if (!selection.contains(node.value("guid", "")))
        {
            continue;
        }
        const auto nodeBounds = BoundsFor(node, false);
        const auto [x, y] = Position(node, false);
        float newX = x;
        float newY = y;
        switch (alignment)
        {
        case VisualGraphAlignment::Left: newX = bounds.minimumX; break;
        case VisualGraphAlignment::Right: newX += bounds.maximumX - nodeBounds.maximumX; break;
        case VisualGraphAlignment::Top: newY = bounds.minimumY; break;
        case VisualGraphAlignment::Bottom: newY += bounds.maximumY - nodeBounds.maximumY; break;
        case VisualGraphAlignment::HorizontalCentre:
            newX += (bounds.minimumX + bounds.maximumX - nodeBounds.minimumX - nodeBounds.maximumX) * 0.5f;
            break;
        case VisualGraphAlignment::VerticalCentre:
            newY += (bounds.minimumY + bounds.maximumY - nodeBounds.minimumY - nodeBounds.maximumY) * 0.5f;
            break;
        }
        SetPosition(node, false, newX, newY);
    }
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::DistributeSelection(const bool horizontally)
{
    std::vector<nlohmann::json*> selected;
    for (auto& node : document["nodes"])
    {
        if (selection.contains(node.value("guid", "")))
        {
            selected.push_back(&node);
        }
    }
    if (selected.size() < 3)
    {
        return false;
    }
    std::sort(selected.begin(), selected.end(), [&](const auto* left, const auto* right)
        {
            const auto leftPosition = Position(*left, false);
            const auto rightPosition = Position(*right, false);
            return horizontally ? leftPosition.first < rightPosition.first :
                leftPosition.second < rightPosition.second;
        });
    const auto first = Position(*selected.front(), false);
    const auto last = Position(*selected.back(), false);
    const float range = horizontally ? last.first - first.first : last.second - first.second;
    RecordMutation();
    for (std::size_t index = 1; index + 1 < selected.size(); ++index)
    {
        auto [x, y] = Position(*selected[index], false);
        const float value = (horizontally ? first.first : first.second) +
            range * static_cast<float>(index) / static_cast<float>(selected.size() - 1);
        if (horizontally)
        {
            x = value;
        }
        else
        {
            y = value;
        }
        SetPosition(*selected[index], false, x, y);
    }
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::StraightenSelectedLinks()
{
    if (selection.empty())
    {
        return false;
    }
    RecordMutation();
    bool changed = false;
    for (const auto& link : document["links"])
    {
        if (!selection.contains(link.value("fromNode", "")) ||
            !selection.contains(link.value("toNode", "")))
        {
            continue;
        }
        auto* from = FindNode(link.value("fromNode", ""));
        auto* to = FindNode(link.value("toNode", ""));
        if (from == nullptr || to == nullptr)
        {
            continue;
        }
        auto [fromX, fromY] = Position(*from, false);
        auto [toX, toY] = Position(*to, false);
        (void)fromX;
        SetPosition(*to, false, toX, fromY);
        changed = true;
    }
    dirty = dirty || changed;
    return changed;
}

bool VisualGraphEditorModel::Undo()
{
    if (history.empty() || transactionActive)
    {
        return false;
    }
    future.push_back(document);
    document = history.back();
    history.pop_back();
    selection.clear();
    dirty = true;
    return true;
}

bool VisualGraphEditorModel::Redo()
{
    if (future.empty() || transactionActive)
    {
        return false;
    }
    history.push_back(document);
    document = future.back();
    future.pop_back();
    selection.clear();
    dirty = true;
    return true;
}

std::size_t VisualGraphEditorModel::UndoDepth() const noexcept
{
    return history.size();
}

std::size_t VisualGraphEditorModel::RedoDepth() const noexcept
{
    return future.size();
}

VisualGraphSymbolIndex VisualGraphEditorModel::BuildSymbolIndex() const
{
    return VisualGraphSymbolIndex::Build(document);
}

VisualGraphRenamePreview VisualGraphEditorModel::PreviewRename(
    const VisualGraphSymbolKind kind, const std::string& oldName, const std::string& newName) const
{
    return BuildSymbolIndex().PreviewRename(kind, oldName, newName);
}

bool VisualGraphEditorModel::ApplyRename(const VisualGraphSymbolKind kind,
    const VisualGraphRenamePreview& preview, std::string& error)
{
    if (!BeginTransaction("Rename graph symbol")) { error = "Another graph transaction is active"; return false; }
    if (!VisualGraphRefactor::ApplyRename(document, kind, preview, error)) { CancelTransaction(); return false; }
    RecordMutation();
    return CommitTransaction();
}

bool VisualGraphEditorModel::ExtractSelectionToFunction(const std::string& functionName,
    std::string& createdCallGuid, std::string& error)
{
    if (!BeginTransaction("Extract graph function")) { error = "Another graph transaction is active"; return false; }
    if (!VisualGraphRefactor::ExtractSelection(document, selection, functionName, createdCallGuid, error)) { CancelTransaction(); return false; }
    RecordMutation(); selection.clear(); selection.insert(createdCallGuid);
    return CommitTransaction();
}

bool VisualGraphEditorModel::InlineFunctionCall(const std::string& callGuid, std::string& error)
{
    if (!BeginTransaction("Inline graph function")) { error = "Another graph transaction is active"; return false; }
    if (!VisualGraphRefactor::InlineCall(document, callGuid, error)) { CancelTransaction(); return false; }
    RecordMutation(); selection.clear();
    return CommitTransaction();
}

void VisualGraphEditorModel::EnsureSchema()
{
    if (!document.is_object())
    {
        document = nlohmann::json::object();
    }
    document["format"] = document.value("format", "MiniEngineVisualGraph");
    document["version"] = document.value("version", 2);
    if (!document.contains("nodes") || !document["nodes"].is_array())
    {
        document["nodes"] = nlohmann::json::array();
    }
    if (!document.contains("links") || !document["links"].is_array())
    {
        document["links"] = nlohmann::json::array();
    }
    if (!document.contains("comments") || !document["comments"].is_array())
    {
        document["comments"] = nlohmann::json::array();
    }
    if (!document.contains("variables") || !document["variables"].is_array())
    {
        document["variables"] = nlohmann::json::array();
    }
    if (!document.contains("functions") || !document["functions"].is_array())
    {
        document["functions"] = nlohmann::json::array();
    }
}

void VisualGraphEditorModel::Snapshot()
{
    history.push_back(document);
    if (history.size() > MaximumUndoDepth)
    {
        history.erase(history.begin());
    }
    future.clear();
}

void VisualGraphEditorModel::RecordMutation()
{
    if (transactionActive)
    {
        transactionChanged = true;
        return;
    }
    Snapshot();
}

VisualGraphBounds VisualGraphEditorModel::BoundsFor(
    const nlohmann::json& value, const bool comment) const
{
    const auto [x, y] = Position(value, comment);
    std::vector<float> size;
    if (comment)
    {
        size = value.value("size", std::vector<float>{ 360.0f, 220.0f });
    }
    else
    {
        size = value.value("editor", nlohmann::json::object())
            .value("size", std::vector<float>{ 210.0f, 110.0f });
    }
    const float width = size.size() >= 1 ? size[0] : 210.0f;
    const float height = size.size() >= 2 ? size[1] : 110.0f;
    return { x, y, x + width, y + height };
}
