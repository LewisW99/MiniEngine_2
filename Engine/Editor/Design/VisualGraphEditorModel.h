#pragma once
#include "../../Scripting/VisualGraphLanguage.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_set>
#include <vector>

class VisualGraphEditorModel
{
public:
    void Load(nlohmann::json graph)
    {
        history.clear(); future.clear(); selection.clear();
        document = std::move(graph); EnsureSchema(); dirty = false;
    }
    bool LoadFile(const std::filesystem::path& path, std::string& error)
    {
        std::ifstream file(path);
        if (!file) { error = "Could not open visual graph: " + path.generic_string(); return false; }
        auto parsed = nlohmann::json::parse(file, nullptr, false);
        if (parsed.is_discarded() || !parsed.is_object()) { error = "Visual graph JSON is invalid"; return false; }
        Load(std::move(parsed)); return true;
    }
    bool SaveFile(const std::filesystem::path& path, std::string& error)
    {
        std::error_code ec; std::filesystem::create_directories(path.parent_path(), ec);
        const auto temporary = std::filesystem::path(path.string() + ".tmp");
        { std::ofstream file(temporary, std::ios::trunc); if (!file) { error = "Could not write visual graph"; return false; } file << document.dump(2) << '\n'; }
        std::filesystem::rename(temporary, path, ec);
        if (ec) { std::filesystem::remove(path, ec); ec.clear(); std::filesystem::rename(temporary, path, ec); }
        if (ec) { error = "Could not replace visual graph: " + ec.message(); return false; }
        dirty = false; return true;
    }
    const nlohmann::json& Document() const { return document; }
    bool IsDirty() const { return dirty; }
    float Zoom() const { return zoom; }
    void SetView(float x, float y, float requestedZoom) { panX=x; panY=y; zoom=std::clamp(requestedZoom,0.2f,3.0f); }
    std::pair<float,float> Pan() const { return {panX,panY}; }
    void Select(std::string guid, bool additive) { if(!additive) selection.clear(); selection.insert(std::move(guid)); }
    void ClearSelection() { selection.clear(); }
    bool IsSelected(const std::string& guid) const { return selection.contains(guid); }
    const std::unordered_set<std::string>& Selection() const { return selection; }
    void Checkpoint() { Snapshot(); }

    const nlohmann::json* FindNode(const std::string& guid) const
    { for(const auto& node:document["nodes"]) if(node.value("guid","")==guid) return &node; return nullptr; }
    nlohmann::json* FindNode(const std::string& guid)
    { for(auto& node:document["nodes"]) if(node.value("guid","")==guid) return &node; return nullptr; }
    bool AddNode(const std::string& guid,const std::string& type,float x,float y)
    {
        if(!VisualNodeRegistry::Find(type)||FindNode(guid)!=nullptr)return false; Snapshot();
        document["nodes"].push_back({{"guid",guid},{"type",type},{"editor",{{"position",{x,y}},{"size",{210,110}},{"collapsed",false}}},{"inputs",nlohmann::json::object()}});
        selection.clear(); selection.insert(guid); dirty=true; return true;
    }
    bool MoveNode(const std::string& guid,float x,float y)
    { auto* node=FindNode(guid); if(!node)return false; (*node)["editor"]["position"]={x,y}; dirty=true; return true; }
    bool SetInput(const std::string& guid,const std::string& name,nlohmann::json value)
    { auto* node=FindNode(guid); if(!node)return false; Snapshot(); (*node)["inputs"][name]=std::move(value);dirty=true;return true; }
    bool Link(const std::string& guid,const std::string& from,const std::string& to,const std::string& kind="Exec",const std::string& fromType="Exec",const std::string& toType="Exec",const std::string& fromPin="Then",const std::string& toPin="Exec")
    {
        if(FindNode(from)==nullptr||FindNode(to)==nullptr||from==to)return false;
        const bool compatible=fromType==toType||fromType=="Any"||toType=="Any"||(fromType=="Int"&&toType=="Float"); if(!compatible)return false;
        for(const auto& link:document["links"]) if(link.value("fromNode","")==from&&link.value("toNode","")==to&&link.value("fromPin","")==fromPin&&link.value("toPin","")==toPin)return false;
        Snapshot(); document["links"].push_back({{"guid",guid},{"fromNode",from},{"toNode",to},{"fromPin",fromPin},{"toPin",toPin},{"kind",kind},{"fromType",fromType},{"toType",toType}});dirty=true;return true;
    }
    bool RemoveLink(const std::string& guid)
    { auto& links=document["links"];const auto before=links.size();Snapshot();links.erase(std::remove_if(links.begin(),links.end(),[&](const auto& l){return l.value("guid","")==guid;}),links.end());if(before==links.size()){history.pop_back();return false;}dirty=true;return true; }
    bool AddComment(const std::string& guid,const std::string& text,float x,float y,float width=360,float height=220)
    { Snapshot();document["comments"].push_back({{"guid",guid},{"text",text},{"position",{x,y}},{"size",{width,height}},{"color",{0.18f,0.25f,0.38f,0.35f}}});selection.clear();selection.insert(guid);dirty=true;return true; }
    bool MoveComment(const std::string& guid,float x,float y)
    { for(auto& c:document["comments"])if(c.value("guid","")==guid){c["position"]={x,y};dirty=true;return true;}return false; }
    bool DeleteSelection()
    {
        if(selection.empty())return false;Snapshot();auto& nodes=document["nodes"];
        nodes.erase(std::remove_if(nodes.begin(),nodes.end(),[&](const auto& n){return selection.contains(n.value("guid",""));}),nodes.end());
        auto& links=document["links"];links.erase(std::remove_if(links.begin(),links.end(),[&](const auto& l){return selection.contains(l.value("fromNode",""))||selection.contains(l.value("toNode",""))||selection.contains(l.value("guid",""));}),links.end());
        auto& comments=document["comments"];comments.erase(std::remove_if(comments.begin(),comments.end(),[&](const auto& c){return selection.contains(c.value("guid",""));}),comments.end());selection.clear();dirty=true;return true;
    }
    nlohmann::json CopySelection() const
    { nlohmann::json copy={{"nodes",nlohmann::json::array()},{"comments",nlohmann::json::array()}};for(const auto& node:document["nodes"])if(selection.contains(node.value("guid","")))copy["nodes"].push_back(node);for(const auto& c:document["comments"])if(selection.contains(c.value("guid","")))copy["comments"].push_back(c);return copy; }
    bool Paste(const nlohmann::json& copied,const std::string& suffix,float offset=24.0f)
    {
        nlohmann::json nodes=copied.is_array()?copied:copied.value("nodes",nlohmann::json::array()); if(!nodes.is_array()||nodes.empty())return false;Snapshot();selection.clear();
        for(auto node:nodes){node["guid"]=node.value("guid","")+suffix;if(node.contains("editor")&&node["editor"].contains("position")){node["editor"]["position"][0]=node["editor"]["position"][0].get<float>()+offset;node["editor"]["position"][1]=node["editor"]["position"][1].get<float>()+offset;}selection.insert(node["guid"].get<std::string>());document["nodes"].push_back(std::move(node));}
        const auto comments=copied.is_object()?copied.value("comments",nlohmann::json::array()):nlohmann::json::array();for(auto comment:comments){comment["guid"]=comment.value("guid","")+suffix;if(comment.contains("position")&&comment["position"].is_array()&&comment["position"].size()>=2){comment["position"][0]=comment["position"][0].get<float>()+offset;comment["position"][1]=comment["position"][1].get<float>()+offset;}selection.insert(comment["guid"].get<std::string>());document["comments"].push_back(std::move(comment));}dirty=true;return true;
    }
    bool Undo(){if(history.empty())return false;future.push_back(document);document=history.back();history.pop_back();selection.clear();dirty=true;return true;}
    bool Redo(){if(future.empty())return false;history.push_back(document);document=future.back();future.pop_back();selection.clear();dirty=true;return true;}
private:
    nlohmann::json document;std::unordered_set<std::string> selection;std::vector<nlohmann::json> history,future;float panX=32,panY=32,zoom=1;bool dirty=false;
    void EnsureSchema(){if(!document.is_object())document=nlohmann::json::object();document["format"]=document.value("format","MiniEngineVisualGraph");document["version"]=document.value("version",2);if(!document.contains("nodes")||!document["nodes"].is_array())document["nodes"]=nlohmann::json::array();if(!document.contains("links")||!document["links"].is_array())document["links"]=nlohmann::json::array();if(!document.contains("comments")||!document["comments"].is_array())document["comments"]=nlohmann::json::array();}
    void Snapshot(){history.push_back(document);if(history.size()>128)history.erase(history.begin());future.clear();}
};
