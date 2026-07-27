#include "Editor.h"
#include "Editor/Managers/ProjectManager.h"
#include "../Engine/EditorConsole.h"
#include "../Engine/ProjectContext.h"
#include "../Engine/Scripting/VisualGraphLanguage.h"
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
    std::vector<CanvasPin> InputPins(const VisualNodeDefinition& def)
    {
        std::vector<CanvasPin> pins;if(!def.event&&!def.pure)pins.push_back({"Exec","Exec",false});const auto& id=def.stableTypeId;
        if(id=="Flow.Branch")pins.push_back({"Condition","Bool",false});
        else if(id=="Flow.Delay")pins.push_back({"Seconds","Float",false});
        else if(id=="Entity.Translate"||id=="Entity.SetTransform"||id=="Physics.Impulse"||id=="Physics.SetVelocity"||id=="Navigation.SetDestination")pins.push_back({"Vector","Vec3",false});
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
    ImGui::TextUnformatted(visualGraphEditor.logicalPath.c_str());ImGui::SameLine();if(ImGui::Button("Save / Compile")||(!ImGui::GetIO().WantTextInput&&ImGui::GetIO().KeyCtrl&&ImGui::IsKeyPressed(ImGuiKey_S)))SaveVisualGraph();
    ImGui::SameLine();if(ImGui::Button("Compile")){VisualScriptRuntime::Invalidate(visualGraphEditor.logicalPath);std::string error;if(!VisualScriptRuntime::ValidateGraph(visualGraphEditor.logicalPath,error))EditorConsole::Error("[VisualScript] "+error);}
    ImGui::SameLine();if(ImGui::Button("Undo"))visualGraphEditor.model.Undo();ImGui::SameLine();if(ImGui::Button("Redo"))visualGraphEditor.model.Redo();ImGui::SameLine();ImGui::TextDisabled("RMB create  |  drag pins  |  MMB pan  |  wheel zoom  |  Del remove");
    const float inspectorWidth=280.0f;const ImVec2 available=ImGui::GetContentRegionAvail();
    ImGui::BeginChild("##VisualCanvas",{std::max(100.0f,available.x-inspectorWidth-8.0f),available.y},true,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
    const ImVec2 canvasMin=ImGui::GetWindowPos(),canvasMax={canvasMin.x+ImGui::GetWindowSize().x,canvasMin.y+ImGui::GetWindowSize().y};ImDrawList* draw=ImGui::GetWindowDrawList();
    auto pan=visualGraphEditor.model.Pan();float zoom=visualGraphEditor.model.Zoom();DrawGrid(draw,canvasMin,canvasMax,pan,zoom);
    const bool canvasHovered=ImGui::IsWindowHovered();const ImGuiIO& io=ImGui::GetIO();
    if(canvasHovered&&io.MouseWheel!=0.0f){const ImVec2 before=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);zoom=std::clamp(zoom+io.MouseWheel*0.1f,0.2f,3.0f);pan.first=io.MousePos.x-canvasMin.x-before.x*zoom;pan.second=io.MousePos.y-canvasMin.y-before.y*zoom;visualGraphEditor.model.SetView(pan.first,pan.second,zoom);}
    if(canvasHovered&&ImGui::IsMouseDragging(ImGuiMouseButton_Middle)){pan.first+=io.MouseDelta.x;pan.second+=io.MouseDelta.y;visualGraphEditor.model.SetView(pan.first,pan.second,zoom);}
    std::unordered_map<std::string,NodeGeometry> geometry;std::unordered_map<std::string,ImVec2> pinPositions;
    for(const auto& comment:visualGraphEditor.model.Document().value("comments",nlohmann::json::array()))
    {const std::string guid=comment.value("guid","");const auto pos=comment.value("position",std::vector<float>{0,0});const auto size=comment.value("size",std::vector<float>{360,220});if(pos.size()<2||size.size()<2)continue;const ImVec2 a=GraphToScreen(canvasMin,pan,zoom,pos[0],pos[1]),b={a.x+size[0]*zoom,a.y+size[1]*zoom};draw->AddRectFilled(a,b,IM_COL32(48,70,105,55),8);draw->AddRect(a,b,visualGraphEditor.model.IsSelected(guid)?IM_COL32(115,185,255,225):IM_COL32(95,145,220,145),8,0,visualGraphEditor.model.IsSelected(guid)?3.0f:2.0f);draw->AddText({a.x+10,a.y+8},IM_COL32(185,215,255,255),comment.value("text","Comment").c_str());ImGui::SetCursorScreenPos(a);ImGui::InvisibleButton(("comment##"+guid).c_str(),{b.x-a.x,std::max(30.0f,28.0f*zoom)});if(ImGui::IsItemClicked(ImGuiMouseButton_Left))visualGraphEditor.model.Select(guid,io.KeyCtrl);if(ImGui::IsItemActivated()){visualGraphEditor.model.Checkpoint();visualGraphEditor.draggingComment=guid;const auto graphMouse=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);visualGraphEditor.dragOffset={graphMouse.x-pos[0],graphMouse.y-pos[1]};}if(ImGui::IsItemActive()&&ImGui::IsMouseDragging(ImGuiMouseButton_Left)&&visualGraphEditor.draggingComment==guid){const auto graphMouse=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);visualGraphEditor.model.MoveComment(guid,graphMouse.x-visualGraphEditor.dragOffset.x,graphMouse.y-visualGraphEditor.dragOffset.y);}if(ImGui::IsItemDeactivated())visualGraphEditor.draggingComment.clear();}
    for(const auto& node:visualGraphEditor.model.Document().value("nodes",nlohmann::json::array()))
    {const std::string guid=node.value("guid","");const std::string type=node.value("type","");const auto* def=VisualNodeRegistry::Find(type);if(!def)continue;const auto pos=node.value("editor",nlohmann::json::object()).value("position",std::vector<float>{0,0});if(pos.size()<2)continue;NodeGeometry g;g.min=GraphToScreen(canvasMin,pan,zoom,pos[0],pos[1]);const auto inputs=InputPins(*def),outputs=OutputPins(*def);const float h=std::max(100.0f,52.0f+22.0f*static_cast<float>(std::max(inputs.size(),outputs.size())));g.max={g.min.x+210*zoom,g.min.y+h*zoom};for(size_t i=0;i<inputs.size();++i){ImVec2 p={g.min.x,g.min.y+(55+22*i)*zoom};g.inputs.push_back({inputs[i],p});pinPositions[PinKey(guid,inputs[i].name,false)]=p;}for(size_t i=0;i<outputs.size();++i){ImVec2 p={g.max.x,g.min.y+(55+22*i)*zoom};g.outputs.push_back({outputs[i],p});pinPositions[PinKey(guid,outputs[i].name,true)]=p;}geometry[guid]=g;}
    std::unordered_set<std::string> explicitExecutionSources;
    auto drawWire=[&](const std::string& fromNode,const std::string& fromPin,const std::string& toNode,const std::string& toPin,const std::string& type){const auto from=pinPositions.find(PinKey(fromNode,fromPin,true));const auto to=pinPositions.find(PinKey(toNode,toPin,false));if(from==pinPositions.end()||to==pinPositions.end())return;const ImU32 color=PinColor(type);const float curve=std::max(55.0f,std::abs(to->second.x-from->second.x)*0.45f);draw->AddBezierCubic(from->second,{from->second.x+curve,from->second.y},{to->second.x-curve,to->second.y},to->second,color,2.5f);};
    for(const auto& link:visualGraphEditor.model.Document().value("links",nlohmann::json::array()))
    {const std::string kind=link.value("kind","Exec");if(kind!="Data")explicitExecutionSources.insert(link.value("fromNode",""));drawWire(link.value("fromNode",""),link.value("fromPin","Then"),link.value("toNode",""),link.value("toPin","Exec"),link.value("fromType","Exec"));}
    for(const auto& node:visualGraphEditor.model.Document().value("nodes",nlohmann::json::array()))
    {const std::string guid=node.value("guid","");if(explicitExecutionSources.contains(guid))continue;const std::string type=node.value("type","");if(type=="Flow.Branch"){const std::string trueNext=node.value("trueNext","");const std::string falseNext=node.value("falseNext","");if(!trueNext.empty())drawWire(guid,"True",trueNext,"Exec","Exec");if(!falseNext.empty())drawWire(guid,"False",falseNext,"Exec","Exec");continue;}if(!node.contains("next"))continue;if(node["next"].is_string()){const std::string target=node["next"].get<std::string>();if(!target.empty())drawWire(guid,"Then",target,"Exec","Exec");}else if(node["next"].is_array()){int index=0;for(const auto& target:node["next"]){if(target.is_string())drawWire(guid,"Then "+std::to_string(index),target.get<std::string>(),"Exec","Exec");++index;}}}
    if(!visualGraphEditor.linkFromNode.empty()){const auto p=pinPositions.find(PinKey(visualGraphEditor.linkFromNode,visualGraphEditor.linkFromPin,true));if(p!=pinPositions.end())draw->AddBezierCubic(p->second,{p->second.x+70,p->second.y},{io.MousePos.x-70,io.MousePos.y},io.MousePos,PinColor(visualGraphEditor.linkFromType),2.5f);}
    bool linkHandled=false;
    for(const auto& node:visualGraphEditor.model.Document().value("nodes",nlohmann::json::array()))
    {const std::string guid=node.value("guid","");const std::string type=node.value("type","");const auto* def=VisualNodeRegistry::Find(type);const auto found=geometry.find(guid);if(!def||found==geometry.end())continue;const auto& g=found->second;draw->AddRectFilled(g.min,g.max,IM_COL32(24,29,39,245),7);draw->AddRectFilled(g.min,{g.max.x,g.min.y+30*zoom},CategoryColor(*def),7,ImDrawFlags_RoundCornersTop);draw->AddRect(g.min,g.max,visualGraphEditor.model.IsSelected(guid)?IM_COL32(90,190,255,255):IM_COL32(80,90,110,255),7,0,visualGraphEditor.model.IsSelected(guid)?3.0f:1.0f);draw->AddText({g.min.x+10*zoom,g.min.y+7*zoom},IM_COL32_WHITE,type.c_str());
        ImGui::SetCursorScreenPos(g.min);ImGui::InvisibleButton(("node##"+guid).c_str(),{g.max.x-g.min.x,g.max.y-g.min.y});const bool nodeHovered=ImGui::IsItemHovered();if(ImGui::IsItemClicked(ImGuiMouseButton_Left))visualGraphEditor.model.Select(guid,io.KeyCtrl);if(ImGui::IsItemActivated()&&ImGui::IsMouseDown(ImGuiMouseButton_Left)){visualGraphEditor.model.Checkpoint();visualGraphEditor.draggingNode=guid;const auto graphMouse=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);const auto pos=node["editor"].value("position",std::vector<float>{0,0});visualGraphEditor.dragOffset={graphMouse.x-pos[0],graphMouse.y-pos[1]};}if(ImGui::IsItemActive()&&ImGui::IsMouseDragging(ImGuiMouseButton_Left)&&visualGraphEditor.draggingNode==guid){const auto graphMouse=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);visualGraphEditor.model.MoveNode(guid,graphMouse.x-visualGraphEditor.dragOffset.x,graphMouse.y-visualGraphEditor.dragOffset.y);}if(ImGui::IsItemDeactivated())visualGraphEditor.draggingNode.clear();if(nodeHovered&&ImGui::IsMouseClicked(ImGuiMouseButton_Right)){visualGraphEditor.model.Select(guid,false);ImGui::OpenPopup("VisualNodeActions");}
        for(const auto& [pin,p]:g.inputs){draw->AddCircleFilled(p,6*zoom,PinColor(pin.type));draw->AddText({p.x+10*zoom,p.y-7*zoom},IM_COL32(200,205,215,255),pin.name.c_str());ImGui::SetCursorScreenPos({p.x-9,p.y-9});ImGui::InvisibleButton(("in##"+guid+pin.name).c_str(),{18,18});if(!visualGraphEditor.linkFromNode.empty()&&ImGui::IsItemHovered()&&ImGui::IsMouseReleased(ImGuiMouseButton_Left)){const std::string linkId="link-"+std::to_string(visualGraphEditor.nextId++);const std::string kind=visualGraphEditor.linkFromType=="Exec"?"Exec":"Data";if(visualGraphEditor.model.Link(linkId,visualGraphEditor.linkFromNode,guid,kind,visualGraphEditor.linkFromType,pin.type,visualGraphEditor.linkFromPin,pin.name))linkHandled=true;}}
        for(const auto& [pin,p]:g.outputs){draw->AddCircleFilled(p,6*zoom,PinColor(pin.type));const ImVec2 text=ImGui::CalcTextSize(pin.name.c_str());draw->AddText({p.x-text.x-10*zoom,p.y-7*zoom},IM_COL32(200,205,215,255),pin.name.c_str());ImGui::SetCursorScreenPos({p.x-9,p.y-9});ImGui::InvisibleButton(("out##"+guid+pin.name).c_str(),{18,18});if(ImGui::IsItemActivated()){visualGraphEditor.linkFromNode=guid;visualGraphEditor.linkFromPin=pin.name;visualGraphEditor.linkFromType=pin.type;}}
    }
    if(linkHandled){visualGraphEditor.linkFromNode.clear();visualGraphEditor.linkFromPin.clear();}
    else if(!visualGraphEditor.linkFromNode.empty()&&ImGui::IsMouseReleased(ImGuiMouseButton_Left)){visualGraphEditor.contextGraphPosition=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);visualGraphEditor.openCreatePopup=true;}
    if(canvasHovered&&ImGui::IsMouseClicked(ImGuiMouseButton_Right)&&!ImGui::IsAnyItemHovered()){visualGraphEditor.contextGraphPosition=ScreenToGraph(canvasMin,pan,zoom,io.MousePos);visualGraphEditor.linkFromNode.clear();visualGraphEditor.openCreatePopup=true;}
    if(canvasHovered&&!io.WantTextInput&&ImGui::IsKeyPressed(ImGuiKey_Delete))visualGraphEditor.model.DeleteSelection();if(canvasHovered&&!io.WantTextInput&&io.KeyCtrl&&ImGui::IsKeyPressed(ImGuiKey_C))visualGraphEditor.clipboard=visualGraphEditor.model.CopySelection();if(canvasHovered&&!io.WantTextInput&&io.KeyCtrl&&ImGui::IsKeyPressed(ImGuiKey_V))visualGraphEditor.model.Paste(visualGraphEditor.clipboard,"-copy-"+std::to_string(visualGraphEditor.nextId++));
    if(visualGraphEditor.openCreatePopup){ImGui::OpenPopup("Create Visual Node");visualGraphEditor.openCreatePopup=false;}
    if(ImGui::BeginPopup("Create Visual Node")){ImGui::SetNextItemWidth(280);ImGui::InputTextWithHint("##NodeSearch","Search events, flow, gameplay...",visualGraphEditor.search,IM_ARRAYSIZE(visualGraphEditor.search));if(ImGui::Selectable("Add Comment / Note")){visualGraphEditor.model.AddComment("comment-"+std::to_string(visualGraphEditor.nextId++),visualGraphEditor.noteText,visualGraphEditor.contextGraphPosition.x,visualGraphEditor.contextGraphPosition.y);visualGraphEditor.linkFromNode.clear();ImGui::CloseCurrentPopup();}ImGui::Separator();const std::string query=Lower(visualGraphEditor.search);for(const auto& def:VisualNodeRegistry::Definitions()){const std::string label=def.category+" / "+def.stableTypeId;if(!query.empty()&&Lower(label).find(query)==std::string::npos)continue;if(!visualGraphEditor.linkFromNode.empty()){const auto inputs=InputPins(def);if(std::none_of(inputs.begin(),inputs.end(),[&](const auto& p){return p.type==visualGraphEditor.linkFromType||p.type=="Any"||(visualGraphEditor.linkFromType=="Int"&&p.type=="Float");}))continue;}if(ImGui::Selectable(label.c_str())){const std::string nodeId="node-"+std::to_string(visualGraphEditor.nextId++);visualGraphEditor.model.AddNode(nodeId,def.stableTypeId,visualGraphEditor.contextGraphPosition.x,visualGraphEditor.contextGraphPosition.y);if(!visualGraphEditor.linkFromNode.empty()){const auto inputs=InputPins(def);const auto compatible=std::find_if(inputs.begin(),inputs.end(),[&](const auto& p){return p.type==visualGraphEditor.linkFromType||p.type=="Any"||(visualGraphEditor.linkFromType=="Int"&&p.type=="Float");});if(compatible!=inputs.end())visualGraphEditor.model.Link("link-"+std::to_string(visualGraphEditor.nextId++),visualGraphEditor.linkFromNode,nodeId,visualGraphEditor.linkFromType=="Exec"?"Exec":"Data",visualGraphEditor.linkFromType,compatible->type,visualGraphEditor.linkFromPin,compatible->name);}visualGraphEditor.linkFromNode.clear();visualGraphEditor.search[0]='\0';ImGui::CloseCurrentPopup();}}ImGui::EndPopup();}
    if(ImGui::BeginPopup("VisualNodeActions")){if(ImGui::MenuItem("Delete"))visualGraphEditor.model.DeleteSelection();if(ImGui::MenuItem("Add Breakpoint")){for(const auto& guid:visualGraphEditor.model.Selection())VisualScriptRuntime::SetBreakpoint(visualGraphEditor.logicalPath,guid,true);}if(ImGui::MenuItem("Remove Breakpoint")){for(const auto& guid:visualGraphEditor.model.Selection())VisualScriptRuntime::SetBreakpoint(visualGraphEditor.logicalPath,guid,false);}if(ImGui::MenuItem("Duplicate")){auto copy=visualGraphEditor.model.CopySelection();visualGraphEditor.model.Paste(copy,"-copy-"+std::to_string(visualGraphEditor.nextId++));}ImGui::EndPopup();}
    ImGui::EndChild();ImGui::SameLine();ImGui::BeginChild("##GraphProperties",{inspectorWidth,available.y},true);ImGui::TextUnformatted("Graph Details");ImGui::Separator();ImGui::Text("Zoom %.0f%%",visualGraphEditor.model.Zoom()*100.0f);ImGui::Text("Nodes %d",static_cast<int>(visualGraphEditor.model.Document().value("nodes",nlohmann::json::array()).size()));ImGui::Text("Links %d",static_cast<int>(visualGraphEditor.model.Document().value("links",nlohmann::json::array()).size()));ImGui::TextColored(visualGraphEditor.model.IsDirty()?EditorTheme::Color(EditorColorRole::Warning):EditorTheme::Color(EditorColorRole::Success),visualGraphEditor.model.IsDirty()?"Modified":"Saved");
    if(visualGraphEditor.model.Selection().size()==1){const std::string guid=*visualGraphEditor.model.Selection().begin();if(const auto* node=visualGraphEditor.model.FindNode(guid)){ImGui::SeparatorText("Selected Node");ImGui::TextWrapped("%s",node->value("type","").c_str());ImGui::TextDisabled("%s",guid.c_str());const auto inputs=node->value("inputs",nlohmann::json::object());for(const auto& [name,value]:inputs.items()){if(value.is_boolean()){bool v=value.get<bool>();if(ImGui::Checkbox(name.c_str(),&v))visualGraphEditor.model.SetInput(guid,name,v);}else if(value.is_number_float()){float v=value.get<float>();if(ImGui::DragFloat(name.c_str(),&v,0.05f))visualGraphEditor.model.SetInput(guid,name,v);}else if(value.is_number_integer()){int v=value.get<int>();if(ImGui::DragInt(name.c_str(),&v))visualGraphEditor.model.SetInput(guid,name,v);}else if(value.is_string()){char buffer[256]{};strncpy_s(buffer,value.get<std::string>().c_str(),sizeof(buffer)-1);if(ImGui::InputText(name.c_str(),buffer,IM_ARRAYSIZE(buffer)))visualGraphEditor.model.SetInput(guid,name,std::string(buffer));}}}}
    const auto& debug=VisualScriptRuntime::DebugState();if(debug.graphPath==visualGraphEditor.logicalPath){ImGui::SeparatorText("Runtime Debug");if(debug.paused){ImGui::TextColored(EditorTheme::Color(EditorColorRole::Warning),"Paused: %s",debug.activeNodeGuid.c_str());if(ImGui::Button("Resume"))VisualScriptRuntime::Resume();}for(const auto& [name,value]:debug.watches)ImGui::TextWrapped("%s = %s",name.c_str(),value.dump().c_str());}ImGui::EndChild();ImGui::End();
}

void Editor::DrawGraphDiagnosticsWindow()
{
    if(!showGraphDiagnosticsWindow)return;if(!ImGui::Begin("Graph Diagnostics",&showGraphDiagnosticsWindow)){ImGui::End();return;}if(!visualGraphEditor.loaded){ImGui::TextDisabled("Open a visual graph to see compiler diagnostics.");ImGui::End();return;}
    const auto& diagnostics=VisualScriptRuntime::Diagnostics(visualGraphEditor.logicalPath);if(diagnostics.empty())ImGui::TextColored(EditorTheme::Color(EditorColorRole::Success),"Graph compiles with no diagnostics.");for(const auto& diagnostic:diagnostics){ImGui::PushID((diagnostic.code+diagnostic.nodeGuid).c_str());const ImVec4 color=diagnostic.severity==VisualDiagnosticSeverity::Error?EditorTheme::Color(EditorColorRole::Error):EditorTheme::Color(EditorColorRole::Warning);if(ImGui::Selectable((diagnostic.code+"  "+diagnostic.message).c_str())){if(!diagnostic.nodeGuid.empty())visualGraphEditor.model.Select(diagnostic.nodeGuid,false);visualGraphEditor.requestFocus=true;}ImGui::SameLine();ImGui::TextColored(color,"%s",diagnostic.nodeGuid.c_str());ImGui::PopID();}ImGui::End();
}
