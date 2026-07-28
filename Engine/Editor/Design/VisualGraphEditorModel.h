#pragma once

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

enum class VisualGraphSymbolKind;
class VisualGraphSymbolIndex;
struct VisualGraphRenamePreview;

enum class VisualGraphAlignment
{
    Left,
    Right,
    Top,
    Bottom,
    HorizontalCentre,
    VerticalCentre
};

struct VisualGraphBounds
{
    float minimumX = 0.0f;
    float minimumY = 0.0f;
    float maximumX = 0.0f;
    float maximumY = 0.0f;

    [[nodiscard]] bool IsValid() const noexcept;
    [[nodiscard]] bool Intersects(const VisualGraphBounds& other, float margin = 0.0f) const noexcept;
};

class VisualGraphEditorModel
{
public:
    void Load(nlohmann::json graph);
    bool LoadFile(const std::filesystem::path& path, std::string& error);
    bool SaveFile(const std::filesystem::path& path, std::string& error);

    [[nodiscard]] const nlohmann::json& Document() const;
    [[nodiscard]] bool IsDirty() const noexcept;
    [[nodiscard]] float Zoom() const noexcept;
    void SetView(float x, float y, float requestedZoom);
    [[nodiscard]] std::pair<float, float> Pan() const noexcept;

    void Select(std::string guid, bool additive);
    void SelectBox(const VisualGraphBounds& bounds, bool additive);
    void ClearSelection();
    [[nodiscard]] bool IsSelected(const std::string& guid) const;
    [[nodiscard]] const std::unordered_set<std::string>& Selection() const noexcept;
    [[nodiscard]] VisualGraphBounds SelectionBounds() const;
    [[nodiscard]] VisualGraphBounds DocumentBounds() const;
    [[nodiscard]] std::vector<std::string> VisibleNodeGuids(
        const VisualGraphBounds& graphViewport, float margin = 100.0f) const;

    void Checkpoint();
    bool BeginTransaction(std::string label);
    bool CommitTransaction();
    bool CancelTransaction();
    [[nodiscard]] bool InTransaction() const noexcept;
    [[nodiscard]] const std::string& TransactionLabel() const noexcept;

    [[nodiscard]] const nlohmann::json* FindNode(const std::string& guid) const;
    [[nodiscard]] nlohmann::json* FindNode(const std::string& guid);
    [[nodiscard]] const nlohmann::json* FindComment(const std::string& guid) const;
    [[nodiscard]] nlohmann::json* FindComment(const std::string& guid);

    bool AddNode(const std::string& guid, const std::string& type, float x, float y);
    bool AddReroute(const std::string& guid, float x, float y, const std::string& valueType);
    bool MoveNode(const std::string& guid, float x, float y);
    bool MoveSelection(float deltaX, float deltaY);
    bool SetInput(const std::string& guid, const std::string& name, nlohmann::json value);
    bool ReplaceNode(const std::string& guid, const std::string& replacementType);

    bool Link(const std::string& guid, const std::string& from, const std::string& to,
        const std::string& kind = "Exec", const std::string& fromType = "Exec",
        const std::string& toType = "Exec", const std::string& fromPin = "Then",
        const std::string& toPin = "Exec");
    bool RemoveLink(const std::string& guid);
    bool ReconnectLink(const std::string& guid, const std::string& from, const std::string& to,
        const std::string& fromType, const std::string& toType,
        const std::string& fromPin, const std::string& toPin);

    bool AddComment(const std::string& guid, const std::string& text, float x, float y,
        float width = 360.0f, float height = 220.0f);
    bool MoveComment(const std::string& guid, float x, float y);
    bool ResizeComment(const std::string& guid, float width, float height);
    bool SetCommentText(const std::string& guid, std::string title, std::string text);
    bool SetCommentColor(const std::string& guid, float red, float green, float blue, float alpha);
    bool SetCommentKind(const std::string& guid, std::string kind);
    bool SetCommentCollapsed(const std::string& guid, bool collapsed);
    [[nodiscard]] bool IsNodeHiddenByCollapsedGroup(const std::string& guid) const;

    bool DeleteSelection();
    [[nodiscard]] nlohmann::json CopySelection() const;
    bool Paste(const nlohmann::json& copied, const std::string& suffix, float offset = 24.0f);
    bool DuplicateSelection(const std::string& suffix, float offset = 24.0f);
    bool AlignSelection(VisualGraphAlignment alignment);
    bool DistributeSelection(bool horizontally);
    bool StraightenSelectedLinks();

    [[nodiscard]] VisualGraphSymbolIndex BuildSymbolIndex() const;
    [[nodiscard]] VisualGraphRenamePreview PreviewRename(
        VisualGraphSymbolKind kind, const std::string& oldName, const std::string& newName) const;
    bool ApplyRename(VisualGraphSymbolKind kind, const VisualGraphRenamePreview& preview,
        std::string& error);
    bool ExtractSelectionToFunction(const std::string& functionName,
        std::string& createdCallGuid, std::string& error);
    bool InlineFunctionCall(const std::string& callGuid, std::string& error);

    bool Undo();
    bool Redo();
    [[nodiscard]] std::size_t UndoDepth() const noexcept;
    [[nodiscard]] std::size_t RedoDepth() const noexcept;

private:
    nlohmann::json document;
    std::unordered_set<std::string> selection;
    std::vector<nlohmann::json> history;
    std::vector<nlohmann::json> future;
    nlohmann::json transactionBase;
    std::string transactionLabel;
    float panX = 32.0f;
    float panY = 32.0f;
    float zoom = 1.0f;
    bool dirty = false;
    bool transactionActive = false;
    bool transactionChanged = false;

    void EnsureSchema();
    void Snapshot();
    void RecordMutation();
    [[nodiscard]] VisualGraphBounds BoundsFor(const nlohmann::json& value, bool comment) const;
};
