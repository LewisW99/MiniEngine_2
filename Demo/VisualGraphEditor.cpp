#include "Editor.h"
#include "Editor/Managers/ProjectManager.h"
#include "../Engine/EditorConsole.h"
#include "../Engine/ProjectContext.h"
#include "../Engine/Scripting/VisualGraphLanguage.h"
#include "../Engine/Scripting/VisualGraphSemantics.h"
#include "../Engine/Scripting/ScriptComponent.h"
#include "../Engine/Scripting/VisualScriptRuntime.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <unordered_map>
#include <unordered_set>

namespace
{
    struct CanvasPin { std::string name; std::string type; bool output=false; };
    struct NodeGeometry { ImVec2 min{},max{};std::vector<std::pair<CanvasPin,ImVec2>> inputs,outputs; };
    std::string Lower(std::string value){std::transform(value.begin(),value.end(),value.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});return value;}
    ImU32 PinColor(const std::string& type)
    {
        if(type=="Exec")return IM_COL32(245,245,245,255);if(type=="Bool")return IM_COL32(210,70,70,255);
        if(type=="Int")return IM_COL32(65,190,110,255);if(type=="Float")return IM_COL32(90,210,180,255);
        if(type=="Vec2"||type=="Vec3")return IM_COL32(235,190,70,255);if(type=="String")return IM_COL32(210,90,200,255);
        if(type=="EntityRef")return IM_COL32(75,170,240,255);if(type=="AssetRef")return IM_COL32(180,110,245,255);return IM_COL32(150,170,190,255);
    }
    ImU32 CategoryColor(const VisualNodeDefinition& def)
    { if(def.event)return IM_COL32(160,55,55,255);if(def.category=="Flow")return IM_COL32(110,65,160,255);if(def.category=="Math")return IM_COL32(45,125,120,255);if(def.category=="Gameplay")return IM_COL32(145,95,35,255);if(def.category=="World")return IM_COL32(40,105,160,255);return IM_COL32(55,75,105,255); }
    ImU32 CommentColor(const nlohmann::json& comment)
    {
        const auto color=comment.value("color",std::vector<float>{0.18f,0.25f,0.38f,0.35f});
        const auto channel=[&](const std::size_t index,const float fallback){return static_cast<int>(std::clamp(color.size()>index?color[index]:fallback,0.0f,1.0f)*255.0f);};
        return IM_COL32(channel(0,0.18f),channel(1,0.25f),channel(2,0.38f),channel(3,0.35f));
    }
    std::vector<CanvasPin> InputPins(const VisualNodeDefinition& def)
    {
        std::vector<CanvasPin> pins;if(!def.event&&!def.pure)pins.push_back({"Exec","Exec",false});const auto& id=def.stableTypeId;
        if(id=="Flow.Branch")pins.push_back({"Condition","Bool",false});
        else if(id=="Flow.Delay")pins.push_back({"Seconds","Float",false});
        else if(id=="Flow.Reroute")pins.push_back({"Value","Any",false});
        else if(id=="Entity.Translate"||id=="Entity.Rotate"||id=="Entity.SetTransform"||id=="Physics.Impulse"||id=="Physics.SetVelocity"||id=="Navigation.SetDestination")pins.push_back({"Vector","Vec3",false});
        else if(id.rfind("Math.",0)==0){pins.push_back({"A","Float",false});pins.push_back({"B","Float",false});}
        else if(id=="Debug.Log"||id=="Debug.Warning"||id=="Debug.Error"||id=="Event.Publish"||id=="Scene.Load"||id=="Lua.CallApproved")pins.push_back({"Value","String",false});
        else if(id.rfind("Audio.",0)==0||id.rfind("Particle.",0)==0)pins.push_back({"Asset","AssetRef",false});
        else if(id=="Entity.Destroy"||id=="Entity.GetTransform"||id=="Entity.HasComponent")pins.push_back({"Entity","EntityRef",false});
        return pins;
    }
    std::vector<CanvasPin> OutputPins(const VisualNodeDefinition& def)
    {
        std::vector<CanvasPin> pins;const auto& id=def.stableTypeId;
        if(def.event)pins.push_back({"Then","Exec",true});
        else if(!def.pure)
        {
            if(id=="Flow.Branch"){pins.push_back({"True","Exec",true});pins.push_back({"False","Exec",true});}
            else if(id=="Flow.Sequence"){pins.push_back({"Then 0","Exec",true});pins.push_back({"Then 1","Exec",true});}
            else pins.push_back({"Then","Exec",true});
        }
        if(def.pure||id=="Entity.Create"||id=="Entity.GetTransform"||id=="Entity.HasComponent")
        { std::string type="Any";if(id.rfind("Math.",0)==0)type="Float";else if(id=="Math.Boolean"||id=="Math.Compare"||id=="Entity.HasComponent")type="Bool";else if(id=="Entity.Create"||id=="Entity.Self")type="EntityRef";else if(id=="Entity.GetTransform"||id=="Math.Vector")type="Vec3";pins.push_back({"Result",type,true}); }
        return pins;
    }
    std::string PinKey(const std::string& node,const std::string& pin,const bool output){return node+"|"+pin+(output?"|o":"|i");}
    ImVec2 GraphToScreen(const ImVec2& origin,const std::pair<float,float>& pan,const float zoom,const float x,const float y){return {origin.x+pan.first+x*zoom,origin.y+pan.second+y*zoom};}
    ImVec2 ScreenToGraph(const ImVec2& origin,const std::pair<float,float>& pan,const float zoom,const ImVec2 p){return {(p.x-origin.x-pan.first)/zoom,(p.y-origin.y-pan.second)/zoom};}
    void DrawGrid(ImDrawList* draw,const ImVec2 min,const ImVec2 max,const std::pair<float,float>& pan,const float zoom)
    {
        const float spacing=64.0f*zoom; if(spacing<12)return;const float startX=std::fmod(pan.first,spacing);const float startY=std::fmod(pan.second,spacing);
        for(float x=min.x+startX;x<max.x;x+=spacing)draw->AddLine({x,min.y},{x,max.y},IM_COL32(255,255,255,18));
        for(float y=min.y+startY;y<max.y;y+=spacing)draw->AddLine({min.x,y},{max.x,y},IM_COL32(255,255,255,18));
    }
}

bool Editor::OpenVisualGraph(const std::string& path)
{
    if(path.empty()){visualGraphEditor.loadError="No visual graph is assigned.";showVisualScriptingWindow=true;return false;}
    const auto absolute=ProjectContext::ResolveAssetPath(path);std::string error;
    if(!visualGraphEditor.model.LoadFile(absolute,error)){visualGraphEditor.loadError=error;showVisualScriptingWindow=true;return false;}
    visualGraphEditor.logicalPath=path;visualGraphEditor.absolutePath=absolute;visualGraphEditor.loadError.clear();visualGraphEditor.loaded=true;visualGraphEditor.requestFocus=true;showVisualScriptingWindow=true;
    if(std::find(visualGraphEditor.openTabs.begin(),visualGraphEditor.openTabs.end(),path)==visualGraphEditor.openTabs.end())visualGraphEditor.openTabs.push_back(path);
    visualGraphEditor.breadcrumbs.clear();for(const auto& part:std::filesystem::path(path))visualGraphEditor.breadcrumbs.push_back(part.string());
    ApplyLayoutPreset(EditorLayoutPreset::VisualGraph);return true;
}

bool Editor::SaveVisualGraph()
{
    if(!visualGraphEditor.loaded)return false;std::string error;
    if(!visualGraphEditor.model.SaveFile(visualGraphEditor.absolutePath,error)){visualGraphEditor.loadError=error;EditorConsole::Error("[VisualScript] "+error);return false;}
    VisualScriptRuntime::Invalidate(visualGraphEditor.logicalPath);std::string compileError;
    const bool valid=VisualScriptRuntime::ValidateGraph(visualGraphEditor.logicalPath,compileError);
    statusText=valid?"Visual graph saved and compiled":"Visual graph saved with compiler errors";statusTimer=3.0f;
    if(valid)EditorConsole::Log("[VisualScript] Saved and compiled: "+visualGraphEditor.logicalPath);else EditorConsole::Error("[VisualScript] "+compileError);return true;
}

void Editor::DrawVisualScriptingWindow()
{
    if(!showVisualScriptingWindow)return;if(visualGraphEditor.requestFocus){ImGui::SetNextWindowFocus();visualGraphEditor.requestFocus=false;}
    if(!ImGui::Begin("Visual Graph",&showVisualScriptingWindow,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse)){ImGui::End();return;}
    if(!visualGraphEditor.loaded)
    {
        ImGui::TextUnformatted("Visual Scripting");ImGui::TextDisabled("Create gameplay by connecting execution and typed data pins.");ImGui::Separator();
        if(selectedEntity&&entityMgr->IsAlive(selectedEntity)&&compMgr->HasComponent<ScriptComponent>(selectedEntity))
        {auto& script=compMgr->GetComponent<ScriptComponent>(selectedEntity);if(script.LogicMode==ScriptLogicMode::Visual&&!script.VisualGraphPath.empty()&&ImGui::Button("Open Selected Entity Graph",{-1,42}))OpenVisualGraph(script.VisualGraphPath);else ImGui::TextWrapped("Select an entity with a Visual Script component, create a graph in Details, then press Open Visual Scripting.");}
        else ImGui::TextWrapped("Select an entity with a Script component to begin.");
        if(!visualGraphEditor.loadError.empty())ImGui::TextColored(EditorTheme::Color(EditorColorRole::Error),"%s",visualGraphEditor.loadError.c_str());ImGui::End();return;
    }
    if(ImGui::BeginTabBar("##VisualGraphTabs",ImGuiTabBarFlags_Reorderable|ImGuiTabBarFlags_AutoSelectNewTabs))
    {
        const auto tabs=visualGraphEditor.openTabs;
        for(const auto& tab:tabs)
        {
            bool open=true;
            const std::string label=std::filesystem::path(tab).filename().string()+"##"+tab;
            if(ImGui::BeginTabItem(label.c_str(),&open,tab==visualGraphEditor.logicalPath?ImGuiTabItemFlags_SetSelected:ImGuiTabItemFlags_None))
            {
                if(tab!=visualGraphEditor.logicalPath)OpenVisualGraph(tab);
                ImGui::EndTabItem();
            }
            if(!open)visualGraphEditor.openTabs.erase(std::remove(visualGraphEditor.openTabs.begin(),visualGraphEditor.openTabs.end(),tab),visualGraphEditor.openTabs.end());
        }
        ImGui::EndTabBar();
    }
    for(std::size_t index=0;index<visualGraphEditor.breadcrumbs.size();++index)
    {
        if(index>0){ImGui::SameLine();ImGui::TextDisabled(">");ImGui::SameLine();}
        ImGui::TextUnformatted(visualGraphEditor.breadcrumbs[index].c_str());
    }
    if(ImGui::Button("Save / Compile")||(!ImGui::GetIO().WantTextInput&&ImGui::GetIO().KeyCtrl&&ImGui::IsKeyPressed(ImGuiKey_S)))SaveVisualGraph();
    ImGui::SameLine();if(ImGui::Button("Compile")){VisualScriptRuntime::Invalidate(visualGraphEditor.logicalPath);std::string error;if(!VisualScriptRuntime::ValidateGraph(visualGraphEditor.logicalPath,error))EditorConsole::Error("[VisualScript] "+error);}
    ImGui::SameLine();if(ImGui::Button("Undo"))visualGraphEditor.model.Undo();ImGui::SameLine();if(ImGui::Button("Redo"))visualGraphEditor.model.Redo();
    ImGui::SameLine();if(ImGui::Button("Frame All"))visualGraphEditor.frameAllRequested=true;
    ImGui::SameLine();if(ImGui::Button("Frame Selection"))visualGraphEditor.frameSelectionRequested=true;
    ImGui::SameLine();if(ImGui::Button("Duplicate"))visualGraphEditor.model.DuplicateSelection("-copy-"+std::to_string(visualGraphEditor.nextId++));
    ImGui::SameLine();if(ImGui::Button("Generate Lua")){visualGraphEditor.luaPreview=VisualGraphLuaTranslator::Translate(visualGraphEditor.model.Document());visualGraphEditor.showLuaPreview=true;visualGraphEditor.generatedAssetWritten=false;if(!visualGraphEditor.luaPreview.success)EditorConsole::Error("[VisualScript] Lua generation blocked by graph errors.");}
    ImGui::SameLine();if(ImGui::Button("Refactor..."))ImGui::OpenPopup("VisualGraphRefactor");
    if(ImGui::BeginPopup("VisualGraphRefactor"))
    {
        const char* kinds[]={"Event","Variable","Function","Component Field","Asset Reference","Cross-Graph Call"};
        ImGui::Combo("Symbol kind",&visualGraphEditor.renameKind,kinds,IM_ARRAYSIZE(kinds));
        ImGui::InputText("Current name",visualGraphEditor.renameOld,IM_ARRAYSIZE(visualGraphEditor.renameOld));
        ImGui::InputText("New name",visualGraphEditor.renameNew,IM_ARRAYSIZE(visualGraphEditor.renameNew));
        if(ImGui::Button("Preview Rename")){visualGraphEditor.renamePreview=visualGraphEditor.model.PreviewRename(static_cast<VisualGraphSymbolKind>(visualGraphEditor.renameKind),visualGraphEditor.renameOld,visualGraphEditor.renameNew);visualGraphEditor.renamePreviewReady=true;}
        if(visualGraphEditor.renamePreviewReady){ImGui::Text("%d declaration/reference changes",static_cast<int>(visualGraphEditor.renamePreview.references.size()));for(const auto& reference:visualGraphEditor.renamePreview.references)ImGui::BulletText("%s  %s",reference.nodeGuid.empty()?"Graph":reference.nodeGuid.c_str(),reference.propertyPath.c_str());if(ImGui::Button("Apply Rename")){std::string error;if(!visualGraphEditor.model.ApplyRename(static_cast<VisualGraphSymbolKind>(visualGraphEditor.renameKind),visualGraphEditor.renamePreview,error))EditorConsole::Error("[VisualScript] "+error);visualGraphEditor.renamePreviewReady=false;}}
        ImGui::Separator();ImGui::InputText("Function name",visualGraphEditor.extractName,IM_ARRAYSIZE(visualGraphEditor.extractName));
        if(ImGui::Button("Extract Selection")){std::string callGuid,error;if(!visualGraphEditor.model.ExtractSelectionToFunction(visualGraphEditor.extractName,callGuid,error))EditorConsole::Error("[VisualScript] "+error);}
        if(visualGraphEditor.model.Selection().size()==1){ImGui::SameLine();if(ImGui::Button("Inline Selected Call")){std::string error;if(!visualGraphEditor.model.InlineFunctionCall(*visualGraphEditor.model.Selection().begin(),error))EditorConsole::Error("[VisualScript] "+error);}}
        ImGui::EndPopup();
    }
    ImGui::SameLine();if(ImGui::Button("Arrange"))ImGui::OpenPopup("VisualGraphArrange");
    if(ImGui::BeginPopup("VisualGraphArrange"))
    {
        if(ImGui::MenuItem("Align Left"))visualGraphEditor.model.AlignSelection(VisualGraphAlignment::Left);
        if(ImGui::MenuItem("Align Top"))visualGraphEditor.model.AlignSelection(VisualGraphAlignment::Top);
        if(ImGui::MenuItem("Distribute Horizontally"))visualGraphEditor.model.DistributeSelection(true);
        if(ImGui::MenuItem("Distribute Vertically"))visualGraphEditor.model.DistributeSelection(false);
        if(ImGui::MenuItem("Straighten Wires"))visualGraphEditor.model.StraightenSelectedLinks();
        ImGui::EndPopup();
    }
    ImGui::SameLine();ImGui::Checkbox("Minimap",&visualGraphEditor.showMinimap);
    ImGui::SameLine();ImGui::TextDisabled("RMB create | drag pins | Shift-release reroute | drag empty box-select | MMB pan | wheel zoom");
    const float inspectorWidth=280.0f;const ImVec2 available=ImGui::GetContentRegionAvail();
    ImGui::BeginChild("##VisualCanvas",{std::max(100.0f,available.x-inspectorWidth-8.0f),available.y},true,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
    const ImVec2 canvasMin=ImGui::GetWindowPos(),canvasMax={canvasMin.x+ImGui::GetWindowSize().x,canvasMin.y+ImGui::GetWindowSize().y};ImDrawList* draw=ImGui::GetWindowDrawList();
    auto pan=visualGraphEditor.model.Pan();float zoom=visualGraphEditor.model.Zoom();
    const VisualGraphBounds focusBounds=visualGraphEditor.frameSelectionRequested?visualGraphEditor.model.SelectionBounds():visualGraphEditor.model.DocumentBounds();
    if((visualGraphEditor.frameAllRequested||visualGraphEditor.frameSelectionRequested)&&focusBounds.IsValid())
    {
        const float width=std::max(1.0f,focusBounds.maximumX-focusBounds.minimumX);
        const float height=std::max(1.0f,focusBounds.maximumY-focusBounds.minimumY);
        zoom=std::clamp(std::min((canvasMax.x-canvasMin.x-80.0f)/width,(canvasMax.y-canvasMin.y-80.0f)/height),0.2f,2.0f);
        pan.first=40.0f-focusBounds.minimumX*zoom;pan.second=40.0f-focusBounds.minimumY*zoom;
        visualGraphEditor.model.SetView(pan.first,pan.second,zoom);
    }
    visualGraphEditor.frameAllRequested=false;visualGraphEditor.frameSelectionRequested=false;
    DrawGrid(draw,canvasMin,canvasMax,pan,zoom);
    const bool canvasHovered=ImGui::IsWindowHovered();const ImGuiIO& io=ImGui::GetIO();
    const ImVec2 graphMinimum=ScreenToGraph(canvasMin,pan,zoom,canvasMin);const ImVec2 graphMaximum=ScreenToGraph(canvasMin,pan,zoom,canvasMax);
    const auto visibleVector=visualGraphEditor.model.VisibleNodeGuids({graphMinimum.x,graphMinimum.y,graphMaximum.x,graphMaximum.y},180.0f);
    const std::unordered_set<std::string> visibleNodes(visibleVector.begin(),visibleVector.end());
    if(canvasHovered&&io.MouseWheel!=0.0f){const ImVec2 before=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);zoom=std::clamp(zoom+io.MouseWheel*0.1f,0.2f,3.0f);pan.first=io.MousePos.x-canvasMin.x-before.x*zoom;pan.second=io.MousePos.y-canvasMin.y-before.y*zoom;visualGraphEditor.model.SetView(pan.first,pan.second,zoom);}
    if(canvasHovered&&ImGui::IsMouseDragging(ImGuiMouseButton_Middle)){pan.first+=io.MouseDelta.x;pan.second+=io.MouseDelta.y;visualGraphEditor.model.SetView(pan.first,pan.second,zoom);}
    std::unordered_map<std::string,NodeGeometry> geometry;std::unordered_map<std::string,ImVec2> pinPositions;
    for(const auto& comment:visualGraphEditor.model.Document().value("comments",nlohmann::json::array()))
    {
        const std::string guid=comment.value("guid","");const auto pos=comment.value("position",std::vector<float>{0,0});const auto size=comment.value("size",std::vector<float>{360,220});if(pos.size()<2||size.size()<2)continue;
        const bool collapsed=comment.value("kind","note")=="group" && comment.value("collapsed",false);
        const ImVec2 a=GraphToScreen(canvasMin,pan,zoom,pos[0],pos[1]);const ImVec2 b={a.x+size[0]*zoom,a.y+(collapsed?36.0f:size[1])*zoom};
        draw->AddRectFilled(a,b,CommentColor(comment),8);draw->AddRect(a,b,visualGraphEditor.model.IsSelected(guid)?IM_COL32(115,185,255,225):IM_COL32(95,145,220,145),8,0,visualGraphEditor.model.IsSelected(guid)?3.0f:2.0f);
        draw->AddText({a.x+10,a.y+8},IM_COL32(185,215,255,255),comment.value("title",comment.value("text","Comment")).c_str());
        ImGui::SetCursorScreenPos(a);ImGui::InvisibleButton(("comment##"+guid).c_str(),{b.x-a.x,std::max(30.0f,28.0f*zoom)});
        if(ImGui::IsItemClicked(ImGuiMouseButton_Left))visualGraphEditor.model.Select(guid,io.KeyCtrl);
        if(ImGui::IsItemActivated()){visualGraphEditor.model.BeginTransaction("Move comment");visualGraphEditor.draggingComment=guid;const auto graphMouse=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);visualGraphEditor.dragOffset={graphMouse.x-pos[0],graphMouse.y-pos[1]};}
        if(ImGui::IsItemActive()&&ImGui::IsMouseDragging(ImGuiMouseButton_Left)&&visualGraphEditor.draggingComment==guid){const auto graphMouse=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);visualGraphEditor.model.MoveComment(guid,graphMouse.x-visualGraphEditor.dragOffset.x,graphMouse.y-visualGraphEditor.dragOffset.y);}
        if(ImGui::IsItemDeactivated()){visualGraphEditor.model.CommitTransaction();visualGraphEditor.draggingComment.clear();}
    }
    for(const auto& node:visualGraphEditor.model.Document().value("nodes",nlohmann::json::array()))
    {const std::string guid=node.value("guid","");const std::string type=node.value("type","");const auto* def=VisualNodeRegistry::Find(type);if(!visibleNodes.contains(guid)||visualGraphEditor.model.IsNodeHiddenByCollapsedGroup(guid))continue;if(!def)continue;const auto pos=node.value("editor",nlohmann::json::object()).value("position",std::vector<float>{0,0});if(pos.size()<2)continue;NodeGeometry g;g.min=GraphToScreen(canvasMin,pan,zoom,pos[0],pos[1]);const auto inputs=InputPins(*def),outputs=OutputPins(*def);const float h=std::max(100.0f,52.0f+22.0f*static_cast<float>(std::max(inputs.size(),outputs.size())));g.max={g.min.x+210*zoom,g.min.y+h*zoom};for(size_t i=0;i<inputs.size();++i){ImVec2 p={g.min.x,g.min.y+(55+22*i)*zoom};g.inputs.push_back({inputs[i],p});pinPositions[PinKey(guid,inputs[i].name,false)]=p;}for(size_t i=0;i<outputs.size();++i){ImVec2 p={g.max.x,g.min.y+(55+22*i)*zoom};g.outputs.push_back({outputs[i],p});pinPositions[PinKey(guid,outputs[i].name,true)]=p;}geometry[guid]=g;}
    std::unordered_set<std::string> explicitExecutionSources;
    auto drawWire=[&](const std::string& fromNode,const std::string& fromPin,const std::string& toNode,const std::string& toPin,const std::string& type)
    {
        const auto from=pinPositions.find(PinKey(fromNode,fromPin,true));const auto to=pinPositions.find(PinKey(toNode,toPin,false));if(from==pinPositions.end()||to==pinPositions.end())return;
        const bool executing=VisualScriptRuntime::DebugState().activeNodeGuid==fromNode;
        const bool highlighted=visualGraphEditor.model.IsSelected(fromNode)||visualGraphEditor.model.IsSelected(toNode)||executing;
        const float pulse=executing?0.5f+0.5f*std::sin(static_cast<float>(ImGui::GetTime())*8.0f):0.0f;
        const ImU32 color=highlighted?IM_COL32(255,220,110,255):PinColor(type);const float curve=std::max(55.0f,std::abs(to->second.x-from->second.x)*0.45f);
        draw->AddBezierCubic(from->second,{from->second.x+curve,from->second.y},{to->second.x-curve,to->second.y},to->second,color,executing?3.5f+2.0f*pulse:(highlighted?4.5f:2.5f));
    };
    for(const auto& link:visualGraphEditor.model.Document().value("links",nlohmann::json::array()))
    {const std::string kind=link.value("kind","Exec");if(kind!="Data")explicitExecutionSources.insert(link.value("fromNode",""));drawWire(link.value("fromNode",""),link.value("fromPin","Then"),link.value("toNode",""),link.value("toPin","Exec"),link.value("fromType","Exec"));}
    for(const auto& node:visualGraphEditor.model.Document().value("nodes",nlohmann::json::array()))
    {const std::string guid=node.value("guid","");if(explicitExecutionSources.contains(guid))continue;const std::string type=node.value("type","");if(type=="Flow.Branch"){const std::string trueNext=node.value("trueNext","");const std::string falseNext=node.value("falseNext","");if(!trueNext.empty())drawWire(guid,"True",trueNext,"Exec","Exec");if(!falseNext.empty())drawWire(guid,"False",falseNext,"Exec","Exec");continue;}if(!node.contains("next"))continue;if(node["next"].is_string()){const std::string target=node["next"].get<std::string>();if(!target.empty())drawWire(guid,"Then",target,"Exec","Exec");}else if(node["next"].is_array()){int index=0;for(const auto& target:node["next"]){if(target.is_string())drawWire(guid,"Then "+std::to_string(index),target.get<std::string>(),"Exec","Exec");++index;}}}
    if(!visualGraphEditor.linkFromNode.empty()){const auto p=pinPositions.find(PinKey(visualGraphEditor.linkFromNode,visualGraphEditor.linkFromPin,true));if(p!=pinPositions.end())draw->AddBezierCubic(p->second,{p->second.x+70,p->second.y},{io.MousePos.x-70,io.MousePos.y},io.MousePos,PinColor(visualGraphEditor.linkFromType),2.5f);}
    bool linkHandled=false;
    for(const auto& node:visualGraphEditor.model.Document().value("nodes",nlohmann::json::array()))
    {const std::string guid=node.value("guid","");const std::string type=node.value("type","");const auto* def=VisualNodeRegistry::Find(type);const auto found=geometry.find(guid);if(!def||found==geometry.end())continue;const auto& g=found->second;draw->AddRectFilled(g.min,g.max,IM_COL32(24,29,39,245),7);draw->AddRectFilled(g.min,{g.max.x,g.min.y+30*zoom},CategoryColor(*def),7,ImDrawFlags_RoundCornersTop);draw->AddRect(g.min,g.max,visualGraphEditor.model.IsSelected(guid)?IM_COL32(90,190,255,255):IM_COL32(80,90,110,255),7,0,visualGraphEditor.model.IsSelected(guid)?3.0f:1.0f);draw->AddText({g.min.x+10*zoom,g.min.y+7*zoom},IM_COL32_WHITE,type.c_str());
        ImGui::SetCursorScreenPos(g.min);ImGui::InvisibleButton(("node##"+guid).c_str(),{g.max.x-g.min.x,g.max.y-g.min.y});const bool nodeHovered=ImGui::IsItemHovered();if(ImGui::IsItemClicked(ImGuiMouseButton_Left))visualGraphEditor.model.Select(guid,io.KeyCtrl);if(ImGui::IsItemActivated()&&ImGui::IsMouseDown(ImGuiMouseButton_Left)){visualGraphEditor.model.BeginTransaction("Move node");visualGraphEditor.draggingNode=guid;const auto graphMouse=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);const auto pos=node["editor"].value("position",std::vector<float>{0,0});visualGraphEditor.dragOffset={graphMouse.x-pos[0],graphMouse.y-pos[1]};}if(ImGui::IsItemActive()&&ImGui::IsMouseDragging(ImGuiMouseButton_Left)&&visualGraphEditor.draggingNode==guid){const auto graphMouse=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);visualGraphEditor.model.MoveNode(guid,graphMouse.x-visualGraphEditor.dragOffset.x,graphMouse.y-visualGraphEditor.dragOffset.y);}if(ImGui::IsItemDeactivated()){visualGraphEditor.model.CommitTransaction();visualGraphEditor.draggingNode.clear();}if(nodeHovered&&ImGui::IsMouseClicked(ImGuiMouseButton_Right)){visualGraphEditor.model.Select(guid,false);ImGui::OpenPopup("VisualNodeActions");}
        for(const auto& [pin,p]:g.inputs){draw->AddCircleFilled(p,6*zoom,PinColor(pin.type));draw->AddText({p.x+10*zoom,p.y-7*zoom},IM_COL32(200,205,215,255),pin.name.c_str());ImGui::SetCursorScreenPos({p.x-9,p.y-9});ImGui::InvisibleButton(("in##"+guid+pin.name).c_str(),{18,18});if(!visualGraphEditor.linkFromNode.empty()&&ImGui::IsItemHovered()&&ImGui::IsMouseReleased(ImGuiMouseButton_Left)){const std::string linkId="link-"+std::to_string(visualGraphEditor.nextId++);const std::string kind=visualGraphEditor.linkFromType=="Exec"?"Exec":"Data";if(visualGraphEditor.model.Link(linkId,visualGraphEditor.linkFromNode,guid,kind,visualGraphEditor.linkFromType,pin.type,visualGraphEditor.linkFromPin,pin.name))linkHandled=true;}}
        for(const auto& [pin,p]:g.outputs){draw->AddCircleFilled(p,6*zoom,PinColor(pin.type));const ImVec2 text=ImGui::CalcTextSize(pin.name.c_str());draw->AddText({p.x-text.x-10*zoom,p.y-7*zoom},IM_COL32(200,205,215,255),pin.name.c_str());ImGui::SetCursorScreenPos({p.x-9,p.y-9});ImGui::InvisibleButton(("out##"+guid+pin.name).c_str(),{18,18});if(ImGui::IsItemActivated()){visualGraphEditor.linkFromNode=guid;visualGraphEditor.linkFromPin=pin.name;visualGraphEditor.linkFromType=pin.type;}}
    }
    if(canvasHovered&&ImGui::IsMouseClicked(ImGuiMouseButton_Left)&&!ImGui::IsAnyItemHovered())
    {
        visualGraphEditor.selectionBoxActive=true;visualGraphEditor.selectionBoxStart=io.MousePos;visualGraphEditor.selectionBoxEnd=io.MousePos;
        if(!io.KeyCtrl)visualGraphEditor.model.ClearSelection();
    }
    if(visualGraphEditor.selectionBoxActive)
    {
        visualGraphEditor.selectionBoxEnd=io.MousePos;
        const ImVec2 a={std::min(visualGraphEditor.selectionBoxStart.x,visualGraphEditor.selectionBoxEnd.x),std::min(visualGraphEditor.selectionBoxStart.y,visualGraphEditor.selectionBoxEnd.y)};
        const ImVec2 b={std::max(visualGraphEditor.selectionBoxStart.x,visualGraphEditor.selectionBoxEnd.x),std::max(visualGraphEditor.selectionBoxStart.y,visualGraphEditor.selectionBoxEnd.y)};
        draw->AddRectFilled(a,b,IM_COL32(70,150,240,35));draw->AddRect(a,b,IM_COL32(90,180,255,210));
        if(ImGui::IsMouseReleased(ImGuiMouseButton_Left))
        {
            const ImVec2 ga=ScreenToGraph(canvasMin,pan,zoom,a),gb=ScreenToGraph(canvasMin,pan,zoom,b);
            visualGraphEditor.model.SelectBox({ga.x,ga.y,gb.x,gb.y},io.KeyCtrl);visualGraphEditor.selectionBoxActive=false;
        }
    }
    if(linkHandled){visualGraphEditor.linkFromNode.clear();visualGraphEditor.linkFromPin.clear();}
    else if(!visualGraphEditor.linkFromNode.empty()&&ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    {
        visualGraphEditor.contextGraphPosition=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);
        if(io.KeyShift)
        {
            const std::string reroute="reroute-"+std::to_string(visualGraphEditor.nextId++);
            if(visualGraphEditor.model.AddReroute(reroute,visualGraphEditor.contextGraphPosition.x,visualGraphEditor.contextGraphPosition.y,visualGraphEditor.linkFromType))
            {
                visualGraphEditor.model.Link("link-"+std::to_string(visualGraphEditor.nextId++),visualGraphEditor.linkFromNode,reroute,visualGraphEditor.linkFromType=="Exec"?"Exec":"Data",visualGraphEditor.linkFromType,"Any",visualGraphEditor.linkFromPin,"Value");
            }
            visualGraphEditor.linkFromNode.clear();
        }
        else visualGraphEditor.openCreatePopup=true;
    }
    if(canvasHovered&&ImGui::IsMouseClicked(ImGuiMouseButton_Right)&&!ImGui::IsAnyItemHovered()){visualGraphEditor.contextGraphPosition=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);visualGraphEditor.linkFromNode.clear();visualGraphEditor.openCreatePopup=true;}
    if(canvasHovered&&!io.WantTextInput&&ImGui::IsKeyPressed(ImGuiKey_Delete))visualGraphEditor.model.DeleteSelection();if(canvasHovered&&!io.WantTextInput&&io.KeyCtrl&&ImGui::IsKeyPressed(ImGuiKey_C))visualGraphEditor.clipboard=visualGraphEditor.model.CopySelection();if(canvasHovered&&!io.WantTextInput&&io.KeyCtrl&&ImGui::IsKeyPressed(ImGuiKey_V))visualGraphEditor.model.Paste(visualGraphEditor.clipboard,"-copy-"+std::to_string(visualGraphEditor.nextId++));
    if(visualGraphEditor.openCreatePopup)
    {
        ImGui::OpenPopup("Create Visual Node");visualGraphEditor.openCreatePopup=false;visualGraphEditor.search[0]='\0';visualNodeSearchSession.Open();
        std::vector<MiniEngine::EditorSearchItem> items;items.reserve(VisualNodeRegistry::Definitions().size()+5);
        std::unordered_set<std::string> nearbyCategories;bool graphHasEvent=false;
        for(const auto& graphNode:visualGraphEditor.model.Document().value("nodes",nlohmann::json::array()))
        {
            const auto* graphDefinition=VisualNodeRegistry::Find(graphNode.value("type",""));if(graphDefinition==nullptr)continue;graphHasEvent=graphHasEvent||graphDefinition->event;
            const auto position=graphNode.value("editor",nlohmann::json::object()).value("position",std::vector<float>{0,0});if(position.size()<2)continue;
            const float dx=position[0]-visualGraphEditor.contextGraphPosition.x,dy=position[1]-visualGraphEditor.contextGraphPosition.y;if(dx*dx+dy*dy<360000.0f)nearbyCategories.insert(graphDefinition->category);
        }
        for(const auto& def:VisualNodeRegistry::Definitions())
        {
            MiniEngine::EditorSearchItem item;item.id="visual."+def.stableTypeId;item.label=def.stableTypeId;item.category=def.category;
            item.keywords={def.category,def.event?"event":"node",def.pure?"value":"execution"};item.contexts={"visual-node",def.category,def.event?"event":"action"};
            for(const auto& pin:InputPins(def))item.contexts.push_back("accepts:"+pin.type);
            if(nearbyCategories.contains(def.category)){item.contexts.push_back("nearby-node");item.priority+=65;}
            if(graphHasEvent&&!def.event)item.contexts.push_back("graph-event-context");
            if(selectedEntity&&entityMgr->IsAlive(selectedEntity)){item.contexts.push_back("owning-entity");item.priority+=20;}
            if(!visualGraphEditor.linkFromNode.empty()&&visualGraphEditor.linkFromType=="Exec"&&!def.pure)item.priority+=80;
            const auto recent=std::find(visualGraphEditor.recentNodeTypes.begin(),visualGraphEditor.recentNodeTypes.end(),def.stableTypeId);
            if(recent!=visualGraphEditor.recentNodeTypes.end())item.recentWeight=450-static_cast<int>(std::distance(visualGraphEditor.recentNodeTypes.begin(),recent))*35;
            items.push_back(std::move(item));
        }
        items.push_back({"special.comment","visual.node-definitions","Comment / Note","Graph Objects",{"note","markdown","annotation"},{"visual-node"},25,0,false});
        items.push_back({"special.group","visual.node-definitions","Collapsed Graph Group","Graph Objects",{"group","region","collapse"},{"visual-node"},20,0,false});
        items.push_back({"special.reroute","visual.node-definitions","Reroute Pin","Graph Objects",{"wire","knot","reroute"},{"visual-node","accepts:Any"},30,0,false});
        items.push_back({"special.variable","visual.node-definitions","Get Variable","Variables",{"variable","getter","data"},{"visual-node"},20,0,false});
        items.push_back({"special.event","visual.node-definitions","Custom Event","Events",{"event","custom","entry"},{"visual-node","event"},25,0,false});
        visualNodeSearchIndex.ReplaceOwner("visual.node-definitions",std::move(items));
    }
    if(ImGui::BeginPopup("Create Visual Node"))
    {
        ImGui::SetNextItemWidth(360);if(visualNodeSearchSession.ConsumeFocusRequest())ImGui::SetKeyboardFocusHere();
        ImGui::InputTextWithHint("##NodeSearch","Type to create nodes, events, variables, notes, groups...",visualGraphEditor.search,IM_ARRAYSIZE(visualGraphEditor.search));visualNodeSearchSession.SetQuery(visualGraphEditor.search);
        MiniEngine::EditorSearchQuery nodeQuery;nodeQuery.text=visualNodeSearchSession.Query();nodeQuery.contexts={"visual-node"};nodeQuery.maximumResults=250;
        if(!visualGraphEditor.model.Selection().empty())nodeQuery.contexts.push_back("selected");
        if(!visualGraphEditor.linkFromNode.empty())
        {
            nodeQuery.contexts.push_back("accepts:"+visualGraphEditor.linkFromType);
            for(const auto& def:VisualNodeRegistry::Definitions())
            {
                const auto inputs=InputPins(def);if(std::any_of(inputs.begin(),inputs.end(),[&](const auto& pin){return pin.type==visualGraphEditor.linkFromType||pin.type=="Any"||(visualGraphEditor.linkFromType=="Int"&&pin.type=="Float");}))nodeQuery.allowedIds.insert("visual."+def.stableTypeId);
            }
            nodeQuery.allowedIds.insert("special.reroute");
        }
        const auto results=visualNodeSearchIndex.Search(nodeQuery);
        if(ImGui::IsKeyPressed(ImGuiKey_DownArrow))visualNodeSearchSession.MoveSelection(1,results.size());
        if(ImGui::IsKeyPressed(ImGuiKey_UpArrow))visualNodeSearchSession.MoveSelection(-1,results.size());
        if(ImGui::IsKeyPressed(ImGuiKey_Tab))visualGraphEditor.showSearchDetails=!visualGraphEditor.showSearchDetails;
        const std::size_t selected=visualNodeSearchSession.SelectedIndex(results.size());const bool accept=ImGui::IsKeyPressed(ImGuiKey_Enter)&&!results.empty();
        ImGuiListClipper clipper;clipper.Begin(static_cast<int>(results.size()),ImGui::GetTextLineHeightWithSpacing());
        while(clipper.Step())for(int index=clipper.DisplayStart;index<clipper.DisplayEnd;++index)
        {
            const auto& result=results[static_cast<std::size_t>(index)];const bool rowSelected=static_cast<std::size_t>(index)==selected;
            if(ImGui::Selectable((result.item.category+" / "+result.item.label+"##"+result.item.id).c_str(),rowSelected)||(accept&&rowSelected))
            {
                visualGraphEditor.model.BeginTransaction("Create graph object");
                bool created=false;std::string createdType;
                if(result.item.id=="special.comment"||result.item.id=="special.group")
                {
                    const std::string commentId="comment-"+std::to_string(visualGraphEditor.nextId++);
                    created=visualGraphEditor.model.AddComment(commentId,result.item.id=="special.group"?"Graph Group":visualGraphEditor.noteTitle,visualGraphEditor.contextGraphPosition.x,visualGraphEditor.contextGraphPosition.y,result.item.id=="special.group"?520.0f:360.0f,result.item.id=="special.group"?300.0f:220.0f);
                    if(created&&result.item.id=="special.group")visualGraphEditor.model.SetCommentKind(commentId,"group");
                }
                else if(result.item.id=="special.reroute")
                {
                    const std::string reroute="reroute-"+std::to_string(visualGraphEditor.nextId++);
                    created=visualGraphEditor.model.AddReroute(reroute,visualGraphEditor.contextGraphPosition.x,visualGraphEditor.contextGraphPosition.y,visualGraphEditor.linkFromType);
                    if(created&&!visualGraphEditor.linkFromNode.empty())visualGraphEditor.model.Link("link-"+std::to_string(visualGraphEditor.nextId++),visualGraphEditor.linkFromNode,reroute,visualGraphEditor.linkFromType=="Exec"?"Exec":"Data",visualGraphEditor.linkFromType,"Any",visualGraphEditor.linkFromPin,"Value");
                }
                else
                {
                    createdType=result.item.id=="special.variable"?"Data.GetVariable":result.item.id=="special.event"?"Event.Custom":result.item.id.substr(std::string("visual.").size());
                    const auto* def=VisualNodeRegistry::Find(createdType);const std::string nodeId="node-"+std::to_string(visualGraphEditor.nextId++);
                    if(def!=nullptr)created=visualGraphEditor.model.AddNode(nodeId,createdType,visualGraphEditor.contextGraphPosition.x,visualGraphEditor.contextGraphPosition.y);
                    if(created&&!visualGraphEditor.linkFromNode.empty()&&def!=nullptr)
                    {
                        const auto inputs=InputPins(*def);const auto compatible=std::find_if(inputs.begin(),inputs.end(),[&](const auto& pin){return pin.type==visualGraphEditor.linkFromType||pin.type=="Any"||(visualGraphEditor.linkFromType=="Int"&&pin.type=="Float");});
                        if(compatible!=inputs.end())visualGraphEditor.model.Link("link-"+std::to_string(visualGraphEditor.nextId++),visualGraphEditor.linkFromNode,nodeId,visualGraphEditor.linkFromType=="Exec"?"Exec":"Data",visualGraphEditor.linkFromType,compatible->type,visualGraphEditor.linkFromPin,compatible->name);
                    }
                }
                if(created)visualGraphEditor.model.CommitTransaction();else visualGraphEditor.model.CancelTransaction();
                if(created&&!createdType.empty()){visualGraphEditor.recentNodeTypes.erase(std::remove(visualGraphEditor.recentNodeTypes.begin(),visualGraphEditor.recentNodeTypes.end(),createdType),visualGraphEditor.recentNodeTypes.end());visualGraphEditor.recentNodeTypes.insert(visualGraphEditor.recentNodeTypes.begin(),createdType);if(visualGraphEditor.recentNodeTypes.size()>12)visualGraphEditor.recentNodeTypes.resize(12);}
                visualGraphEditor.linkFromNode.clear();visualGraphEditor.search[0]='\0';
                if(io.KeyShift){visualNodeSearchSession.Open();}else{visualNodeSearchSession.Close();ImGui::CloseCurrentPopup();}
            }
            const auto hasContext=[&](const char* value){return std::find(result.item.contexts.begin(),result.item.contexts.end(),value)!=result.item.contexts.end();};
            const char* reason=!visualGraphEditor.linkFromNode.empty()?"compatible type":hasContext("nearby-node")?"nearby node":hasContext("owning-entity")?"same entity":result.reasons.empty()?"recommended":MiniEngine::EditorSearchReasonText(result.reasons.front());
            ImGui::SameLine();ImGui::TextDisabled("%s",reason);
            if(visualGraphEditor.showSearchDetails&&rowSelected)ImGui::TextWrapped("%s · %s",result.item.category.c_str(),result.item.label.c_str());
        }
        if(ImGui::IsKeyPressed(ImGuiKey_Escape)){visualNodeSearchSession.Close();visualGraphEditor.linkFromNode.clear();ImGui::CloseCurrentPopup();}
        ImGui::EndPopup();
    }
    if(ImGui::BeginPopup("VisualNodeActions"))
    {
        if(ImGui::MenuItem("Delete"))visualGraphEditor.model.DeleteSelection();
        if(ImGui::MenuItem("Duplicate"))visualGraphEditor.model.DuplicateSelection("-copy-"+std::to_string(visualGraphEditor.nextId++));
        if(ImGui::BeginMenu("Replace Node"))
        {
            for(const char* replacement:{"Flow.Branch","Flow.Sequence","Debug.Log","Entity.SetTransform"})if(ImGui::MenuItem(replacement))for(const auto& guid:visualGraphEditor.model.Selection())visualGraphEditor.model.ReplaceNode(guid,replacement);
            ImGui::EndMenu();
        }
        if(ImGui::MenuItem("Add Breakpoint"))for(const auto& guid:visualGraphEditor.model.Selection())VisualScriptRuntime::SetBreakpoint(visualGraphEditor.logicalPath,guid,true);
        if(ImGui::MenuItem("Remove Breakpoint"))for(const auto& guid:visualGraphEditor.model.Selection())VisualScriptRuntime::SetBreakpoint(visualGraphEditor.logicalPath,guid,false);
        ImGui::EndPopup();
    }
    if(visualGraphEditor.showMinimap)
    {
        const VisualGraphBounds bounds=visualGraphEditor.model.DocumentBounds();
        if(bounds.IsValid())
        {
            const ImVec2 mapMin={canvasMax.x-190.0f,canvasMin.y+12.0f},mapMax={canvasMax.x-12.0f,canvasMin.y+126.0f};
            draw->AddRectFilled(mapMin,mapMax,IM_COL32(12,16,24,225),5.0f);draw->AddRect(mapMin,mapMax,IM_COL32(90,110,145,220),5.0f);
            const float sx=(mapMax.x-mapMin.x-12.0f)/std::max(1.0f,bounds.maximumX-bounds.minimumX),sy=(mapMax.y-mapMin.y-12.0f)/std::max(1.0f,bounds.maximumY-bounds.minimumY);const float scale=std::min(sx,sy);
            auto mapPoint=[&](float x,float y){return ImVec2{mapMin.x+6.0f+(x-bounds.minimumX)*scale,mapMin.y+6.0f+(y-bounds.minimumY)*scale};};
            for(const auto& node:visualGraphEditor.model.Document().value("nodes",nlohmann::json::array()))
            {
                const auto position=node.value("editor",nlohmann::json::object()).value("position",std::vector<float>{0,0});if(position.size()<2)continue;const ImVec2 p=mapPoint(position[0],position[1]);draw->AddRectFilled(p,{p.x+std::max(3.0f,210.0f*scale),p.y+std::max(2.0f,70.0f*scale)},visualGraphEditor.model.IsSelected(node.value("guid",""))?IM_COL32(90,190,255,255):IM_COL32(90,115,155,220));
            }
            const ImVec2 viewA=mapPoint(graphMinimum.x,graphMinimum.y),viewB=mapPoint(graphMaximum.x,graphMaximum.y);draw->AddRect(viewA,viewB,IM_COL32(255,215,90,240),0.0f,0,2.0f);
        }
    }
    ImGui::EndChild();ImGui::SameLine();ImGui::BeginChild("##GraphProperties",{inspectorWidth,available.y},true);ImGui::TextUnformatted("Graph Details");ImGui::Separator();ImGui::Text("Zoom %.0f%%",visualGraphEditor.model.Zoom()*100.0f);ImGui::Text("Nodes %d",static_cast<int>(visualGraphEditor.model.Document().value("nodes",nlohmann::json::array()).size()));ImGui::Text("Links %d",static_cast<int>(visualGraphEditor.model.Document().value("links",nlohmann::json::array()).size()));ImGui::TextColored(visualGraphEditor.model.IsDirty()?EditorTheme::Color(EditorColorRole::Warning):EditorTheme::Color(EditorColorRole::Success),visualGraphEditor.model.IsDirty()?"Modified":"Saved");
    if(visualGraphEditor.model.Selection().size()==1){const std::string guid=*visualGraphEditor.model.Selection().begin();if(const auto* node=visualGraphEditor.model.FindNode(guid)){ImGui::SeparatorText("Selected Node");ImGui::TextWrapped("%s",node->value("type","").c_str());ImGui::TextDisabled("%s",guid.c_str());const auto inputs=node->value("inputs",nlohmann::json::object());for(const auto& [name,value]:inputs.items()){if(value.is_boolean()){bool v=value.get<bool>();if(ImGui::Checkbox(name.c_str(),&v))visualGraphEditor.model.SetInput(guid,name,v);}else if(value.is_number_float()){float v=value.get<float>();if(ImGui::DragFloat(name.c_str(),&v,0.05f))visualGraphEditor.model.SetInput(guid,name,v);}else if(value.is_number_integer()){int v=value.get<int>();if(ImGui::DragInt(name.c_str(),&v))visualGraphEditor.model.SetInput(guid,name,v);}else if(value.is_string()){char buffer[256]{};strncpy_s(buffer,value.get<std::string>().c_str(),sizeof(buffer)-1);if(ImGui::InputText(name.c_str(),buffer,IM_ARRAYSIZE(buffer)))visualGraphEditor.model.SetInput(guid,name,std::string(buffer));}}}}
    if(visualGraphEditor.model.Selection().size()==1)
    {
        const std::string guid=*visualGraphEditor.model.Selection().begin();
        if(const auto* comment=visualGraphEditor.model.FindComment(guid))
        {
            ImGui::SeparatorText("Selected Note / Group");
            char title[96]{};char text[512]{};strncpy_s(title,comment->value("title",comment->value("text","Comment")).c_str(),sizeof(title)-1);strncpy_s(text,comment->value("text",std::string{}).c_str(),sizeof(text)-1);
            const bool titleChanged=ImGui::InputText("Title",title,IM_ARRAYSIZE(title));const bool textChanged=ImGui::InputTextMultiline("Text",text,IM_ARRAYSIZE(text),{0,110});if(titleChanged||textChanged)visualGraphEditor.model.SetCommentText(guid,title,text);
            if(comment->value("kind","note")=="group"){bool collapsed=comment->value("collapsed",false);if(ImGui::Checkbox("Collapsed",&collapsed))visualGraphEditor.model.SetCommentCollapsed(guid,collapsed);}
            auto size=comment->value("size",std::vector<float>{360,220});float dimensions[2]={size.size()>0?size[0]:360.0f,size.size()>1?size[1]:220.0f};if(ImGui::DragFloat2("Size",dimensions,2.0f,120.0f,1600.0f))visualGraphEditor.model.ResizeComment(guid,dimensions[0],dimensions[1]);
            auto color=comment->value("color",std::vector<float>{0.18f,0.25f,0.38f,0.35f});float rgba[4]={color.size()>0?color[0]:0.18f,color.size()>1?color[1]:0.25f,color.size()>2?color[2]:0.38f,color.size()>3?color[3]:0.35f};if(ImGui::ColorEdit4("Colour",rgba))visualGraphEditor.model.SetCommentColor(guid,rgba[0],rgba[1],rgba[2],rgba[3]);
            ImGui::TextWrapped("Plain text supports lightweight markdown-style headings and lists without executing markup.");
        }
    }
    const auto& debug=VisualScriptRuntime::DebugState();if(debug.graphPath==visualGraphEditor.logicalPath){ImGui::SeparatorText("Runtime Debug");if(debug.paused){ImGui::TextColored(EditorTheme::Color(EditorColorRole::Warning),"Paused: %s",debug.activeNodeGuid.c_str());if(ImGui::Button("Resume"))VisualScriptRuntime::Resume();}for(const auto& [name,value]:debug.watches)ImGui::TextWrapped("%s = %s",name.c_str(),value.dump().c_str());}ImGui::EndChild();ImGui::End();
    if(visualGraphEditor.showLuaPreview)
    {
        if(ImGui::Begin("Visual Graph -> Lua Preview",&visualGraphEditor.showLuaPreview))
        {
            ImGui::TextWrapped("One-way generation: the visual graph remains authoritative and reverse conversion is not lossless.");
            ImGui::InputText("New project-relative asset",visualGraphEditor.generatedLuaPath,IM_ARRAYSIZE(visualGraphEditor.generatedLuaPath));
            if(ImGui::Button("Write New Lua Asset")){std::string error;visualGraphEditor.generatedAssetWritten=VisualGraphLuaTranslator::WriteNewProjectAsset(ProjectContext::GetProjectRoot(),visualGraphEditor.generatedLuaPath,visualGraphEditor.luaPreview,error);if(visualGraphEditor.generatedAssetWritten)EditorConsole::Log("[VisualScript] Generated new Lua asset: "+std::string(visualGraphEditor.generatedLuaPath));else EditorConsole::Error("[VisualScript] "+error);}
            if(visualGraphEditor.generatedAssetWritten){ImGui::SameLine();if(ImGui::Button("Detach Entity to Generated Lua..."))ImGui::OpenPopup("Detach Generated Script");}
            if(ImGui::BeginPopupModal("Detach Generated Script",nullptr,ImGuiWindowFlags_AlwaysAutoResize))
            {
                ImGui::TextWrapped("Switch the selected entity to the generated Lua asset? The visual graph asset and path are retained.");
                if(ImGui::Button("Detach")){if(selectedEntity&&entityMgr->IsAlive(selectedEntity)&&compMgr->HasComponent<ScriptComponent>(selectedEntity)){auto& script=compMgr->GetComponent<ScriptComponent>(selectedEntity);script.ScriptPath=visualGraphEditor.generatedLuaPath;script.LogicMode=ScriptLogicMode::Lua;}ImGui::CloseCurrentPopup();}
                ImGui::SameLine();if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();ImGui::EndPopup();
            }
            ImGui::InputInt("Runtime error Lua line",&visualGraphEditor.sourceMapLine);ImGui::SameLine();if(ImGui::Button("Go to Graph Node")){const auto node=visualGraphEditor.luaPreview.NodeForLine(static_cast<std::size_t>(std::max(1,visualGraphEditor.sourceMapLine)));if(!node.empty()){visualGraphEditor.model.Select(node,false);visualGraphEditor.requestFocus=true;}}
            if(!visualGraphEditor.luaPreview.warnings.empty()){ImGui::TextColored(EditorTheme::Color(EditorColorRole::Warning),"%d translation warning(s)",static_cast<int>(visualGraphEditor.luaPreview.warnings.size()));for(const auto& warning:visualGraphEditor.luaPreview.warnings)ImGui::BulletText("%s",warning.c_str());}
            ImGui::Columns(2,"GraphLuaDiff",true);
            ImGui::TextUnformatted("Visual graph source");
            ImGui::BeginChild("GraphSource",{0,ImGui::GetContentRegionAvail().y},true,ImGuiWindowFlags_HorizontalScrollbar);
            const std::string graphSource=visualGraphEditor.model.Document().dump(2);
            ImGui::TextUnformatted(graphSource.c_str());
            ImGui::EndChild();
            ImGui::NextColumn();
            ImGui::TextUnformatted("Generated Lua (new asset; existing files are never overwritten)");
            ImGui::BeginChild("LuaSource",{0,ImGui::GetContentRegionAvail().y},true,ImGuiWindowFlags_HorizontalScrollbar);
            ImGui::TextUnformatted(visualGraphEditor.luaPreview.source.c_str());
            ImGui::EndChild();
            ImGui::Columns(1);
        }
        ImGui::End();
    }
}

void Editor::DrawGraphDiagnosticsWindow()
{
    if(!showGraphDiagnosticsWindow)return;if(!ImGui::Begin("Graph Diagnostics",&showGraphDiagnosticsWindow)){ImGui::End();return;}if(!visualGraphEditor.loaded){ImGui::TextDisabled("Open a visual graph to see compiler diagnostics.");ImGui::End();return;}
    const auto& diagnostics=VisualScriptRuntime::Diagnostics(visualGraphEditor.logicalPath);if(diagnostics.empty())ImGui::TextColored(EditorTheme::Color(EditorColorRole::Success),"Graph compiles with no diagnostics.");for(const auto& diagnostic:diagnostics){ImGui::PushID((diagnostic.code+diagnostic.nodeGuid).c_str());const ImVec4 color=diagnostic.severity==VisualDiagnosticSeverity::Error?EditorTheme::Color(EditorColorRole::Error):EditorTheme::Color(EditorColorRole::Warning);if(ImGui::Selectable((diagnostic.code+"  "+diagnostic.message).c_str())){if(!diagnostic.nodeGuid.empty())visualGraphEditor.model.Select(diagnostic.nodeGuid,false);visualGraphEditor.requestFocus=true;}ImGui::SameLine();ImGui::TextColored(color,"%s",diagnostic.nodeGuid.c_str());ImGui::PopID();}ImGui::End();
}
