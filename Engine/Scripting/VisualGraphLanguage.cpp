#include "pch.h"
#include "VisualGraphLanguage.h"
#include "VisualGraphSemantics.h"
#include "../Components/Physics/PhysicsComponent.h"
#include "../Components/AnimationComponent.h"
#include "../Components/NavAgentComponent.h"
#include "../Components/ParticleEffectComponent.h"
#include "../Systems/AnimationSystem.h"
#include "../Components/RuntimeUIComponent.h"
#include "../Components/TagComponent.h"
#include "../ECS/ComponentManager.h"
#include "../ECS/EntityManager.h"
#include "../EditorConsole.h"
#include "../EventBus.h"
#include "../TransformSystem.h"
#include <algorithm>
#include <charconv>
#include <queue>
#include <set>
#include <sstream>

using json = nlohmann::json;
namespace
{
    std::string HashJson(const json& value)
    {
        const std::string text = value.dump(); std::uint64_t hash = 14695981039346656037ull;
        for (const unsigned char c : text) { hash ^= c; hash *= 1099511628211ull; }
        std::ostringstream out; out << std::hex << hash; return out.str();
    }
    bool IsNumeric(const VisualValueType type) { return type == VisualValueType::Int || type == VisualValueType::Float; }
    std::optional<VisualValueType> ParseType(const std::string& value)
    {
        static const std::unordered_map<std::string, VisualValueType> values = {
            {"Exec",VisualValueType::Exec},{"Bool",VisualValueType::Bool},{"Int",VisualValueType::Int},
            {"Float",VisualValueType::Float},{"String",VisualValueType::String},{"Vec2",VisualValueType::Vec2},
            {"Vec3",VisualValueType::Vec3},{"Color",VisualValueType::Color},{"EntityRef",VisualValueType::EntityRef},
            {"AssetRef",VisualValueType::AssetRef},{"Enum",VisualValueType::Enum},{"Any",VisualValueType::Any} };
        const auto found = values.find(value); return found == values.end() ? std::nullopt : std::optional(found->second);
    }
    void AddDiagnostic(CompiledVisualGraph& graph, std::string code, std::string message,
        std::string node = {}, std::string pin = {}, VisualDiagnosticSeverity severity = VisualDiagnosticSeverity::Error)
    { graph.diagnostics.push_back({ std::move(code), severity, std::move(message), std::move(node), std::move(pin) }); }
    bool HasErrors(const CompiledVisualGraph& graph) { return std::any_of(graph.diagnostics.begin(), graph.diagnostics.end(), [](const auto& d) { return d.severity == VisualDiagnosticSeverity::Error; }); }
    std::string EventNameFor(const json& node)
    {
        if (node.contains("event") && node["event"].is_string()) return node["event"].get<std::string>();
        const std::string type = node.value("type", "");
        static const std::unordered_map<std::string,std::string> names = {
            {"Event.Create","OnCreate"},{"Event.Start","OnStart"},{"Event.BeginPlay","OnStart"},{"Event.Update","OnUpdate"},{"Event.Tick","OnUpdate"},
            {"Event.FixedUpdate","OnFixedUpdate"},{"Event.FixedTick","OnFixedUpdate"},{"Event.Destroy","OnDestroy"},{"Event.InputPressed","OnInputPressed"},{"Event.InputAction","OnInputAction"},
            {"Event.InputReleased","OnInputReleased"},{"Event.InputAxis","OnInputAxis"},{"Event.Collision","OnCollision"},
            {"Event.Trigger","OnTrigger"},{"Event.CollisionEnter","OnCollisionEnter"},{"Event.CollisionStay","OnCollisionStay"},{"Event.CollisionExit","OnCollisionExit"},{"Event.TriggerEnter","OnTriggerEnter"},{"Event.TriggerStay","OnTriggerStay"},{"Event.TriggerExit","OnTriggerExit"},{"Event.SceneLoaded","OnSceneLoaded"},{"Event.UI","OnUIEvent"},{"Event.Animation","OnAnimationEvent"},{"Event.Dialogue","OnDialogueEvent"},{"Event.Timer","OnTimer"},{"Event.Custom","Custom"} };
        const auto found = names.find(type); return found == names.end() ? std::string{} : found->second;
    }
    json ReadValue(const VisualGraphInstance& instance, const json& input)
    {
        if (input.is_object() && input.contains("variable") && input["variable"].is_string())
        { const auto found = instance.variables.find(input["variable"].get<std::string>()); return found == instance.variables.end() ? json{} : found->second; }
        return input;
    }
    double Number(const VisualGraphInstance& instance, const json& input, const double fallback = 0.0)
    { const json value = ReadValue(instance, input); return value.is_number() ? value.get<double>() : fallback; }
    bool Boolean(const VisualGraphInstance& instance, const json& input, const bool fallback = false)
    { const json value = ReadValue(instance, input); return value.is_boolean() ? value.get<bool>() : (value.is_number() ? value.get<double>() != 0.0 : fallback); }
    glm::vec3 Vec3(const VisualGraphInstance& instance, const json& input)
    { const json value = ReadValue(instance, input); return value.is_array() && value.size() >= 3 ? glm::vec3(value[0].get<float>(),value[1].get<float>(),value[2].get<float>()) : glm::vec3(0.0f); }
}

const std::vector<VisualNodeDefinition>& VisualNodeRegistry::Definitions()
{
    static const std::vector<VisualNodeDefinition> definitions = {
        {"Event.Create","Events",false,true},{"Event.Start","Events",false,true},{"Event.BeginPlay","Events",false,true},{"Event.Update","Events",false,true},{"Event.Tick","Events",false,true},
        {"Event.FixedUpdate","Events",false,true},{"Event.FixedTick","Events",false,true},{"Event.Destroy","Events",false,true},{"Event.InputPressed","Events",false,true},{"Event.InputAction","Events",false,true},
        {"Event.InputReleased","Events",false,true},{"Event.InputAxis","Events",false,true},{"Event.Collision","Events",false,true},
        {"Event.Trigger","Events",false,true},{"Event.CollisionEnter","Events",false,true},{"Event.CollisionStay","Events",false,true},{"Event.CollisionExit","Events",false,true},{"Event.TriggerEnter","Events",false,true},{"Event.TriggerStay","Events",false,true},{"Event.TriggerExit","Events",false,true},{"Event.SceneLoaded","Events",false,true},{"Event.UI","Events",false,true},{"Event.Animation","Events",false,true},{"Event.Dialogue","Events",false,true},{"Event.Timer","Events",false,true},{"Event.Custom","Events",false,true},
        {"Flow.Branch","Flow"},{"Flow.Sequence","Flow"},{"Flow.ForRange","Flow",false,false,true},{"Flow.While","Flow",false,false,true},
        {"Flow.Delay","Flow"},{"Flow.Gate","Flow"},{"Flow.DoOnce","Flow"},{"Flow.Select","Flow"},{"Flow.Switch","Flow"},{"Flow.Reroute","Flow",true},
        {"Data.Literal","Data",true},{"Data.GetVariable","Data",true},{"Data.SetVariable","Data"},{"Math.Add","Math",true},
        {"Math.Subtract","Math",true},{"Math.Multiply","Math",true},{"Math.Divide","Math",true},{"Math.Compare","Math",true},
        {"Math.Boolean","Math",true},{"Math.Vector","Math",true},{"String.Format","Data",true},{"Random.Seeded","Math",true},
        {"Entity.Self","World",true},{"Entity.GetTransform","World",true},{"Entity.SetTransform","World"},{"Entity.Translate","World"},{"Entity.Rotate","World"},
        {"Entity.Create","World"},{"Entity.Destroy","World"},{"Entity.AddComponent","World"},{"Entity.RemoveComponent","World"},
        {"Entity.HasComponent","World",true},{"Entity.FindByTag","World",true},{"Entity.FindByName","World",true},
        {"Physics.Query","Gameplay",true},{"Physics.Impulse","Gameplay"},{"Physics.SetVelocity","Gameplay"},
        {"Audio.Play","Gameplay"},{"Audio.Stop","Gameplay"},{"Audio.Parameter","Gameplay"},{"Particle.Control","Gameplay"},
        {"Scene.Load","Gameplay"},{"UI.SetProperty","Gameplay"},{"UI.Event","Gameplay"},{"Animation.Parameter","Gameplay"},
        {"Animation.Trigger","Gameplay"},{"Navigation.SetDestination","Gameplay"},{"Event.Publish","Integration"},
        {"Event.Subscribe","Integration"},{"Lua.CallApproved","Integration"},{"Debug.Log","Integration"},
        {"Debug.Warning","Integration"},{"Debug.Error","Integration"},{"Function.Call","Functions"},{"Function.Return","Functions"}
    };
    return definitions;
}
const VisualNodeDefinition* VisualNodeRegistry::Find(const std::string& id) { const auto& defs=Definitions(); const auto found=std::find_if(defs.begin(),defs.end(),[&](const auto& d){return d.stableTypeId==id;}); return found==defs.end()?nullptr:&*found; }

std::vector<char> CompiledVisualGraph::Serialize(const bool includeDebug) const
{
    json root={{"format","MiniEngineVisualGraphBytecode"},{"version",bytecodeVersion},{"guid",graphGuid},{"kind",kind==VisualGraphKind::Function?"Function":"EntityBehaviour"},{"hash",contentHash},{"events",eventEntries},{"defaults",defaults},{"dependencies",dependencies}};
    root["instructions"]=json::array(); for(const auto& i:instructions) root["instructions"].push_back({{"node",includeDebug?i.nodeGuid:""},{"op",i.opcode},{"inputs",i.inputs},{"next",i.next}});
    const std::string text=root.dump(); std::vector<char> bytes={'M','E','V','G','I','R','0','1'}; bytes.insert(bytes.end(),text.begin(),text.end()); return bytes;
}
bool CompiledVisualGraph::Deserialize(const std::vector<char>& bytes, CompiledVisualGraph& graph, std::string& error)
{
    if(bytes.size()<8 || std::string(bytes.begin(),bytes.begin()+8)!="MEVGIR01"){error="Invalid visual graph bytecode magic";return false;}
    const json root=json::parse(std::string(bytes.begin()+8,bytes.end()),nullptr,false); if(root.is_discarded()){error="Invalid visual graph bytecode JSON";return false;}
    graph={}; graph.bytecodeVersion=root.value("version",0u); if(graph.bytecodeVersion>CurrentBytecodeVersion){error="Visual graph bytecode is newer than runtime";return false;}
    graph.graphGuid=root.value("guid",""); graph.kind=root.value("kind","")=="Function"?VisualGraphKind::Function:VisualGraphKind::EntityBehaviour; graph.contentHash=root.value("hash","");
    graph.eventEntries=root.value("events",decltype(graph.eventEntries){}); graph.defaults=root.value("defaults",decltype(graph.defaults){}); graph.dependencies=root.value("dependencies",std::vector<std::string>{});
    for(const auto& value:root.value("instructions",json::array())) graph.instructions.push_back({value.value("node",""),value.value("op",""),value.value("inputs",json::object()),value.value("next",std::vector<std::uint32_t>{})}); return true;
}

bool VisualGraphCompiler::Migrate(json& authoring, std::vector<std::string>& notes, std::string& error)
{
    if(!authoring.is_object()){error="Graph root must be an object";return false;} const int version=authoring.value("version",0);
    if(version>static_cast<int>(CompiledVisualGraph::CurrentFormatVersion)){error="Graph version is newer than this compiler";return false;}
    if(version<=1 && authoring.contains("events") && authoring["events"].is_object())
    {
        json nodes=json::array(); int id=0;
        for(const auto& [eventName,actions]:authoring["events"].items()) if(actions.is_array())
        {
            const std::string eventGuid="event-"+std::to_string(id++); std::vector<std::string> actionGuids;
            for(std::size_t actionIndex=0;actionIndex<actions.size();++actionIndex) actionGuids.push_back("node-"+std::to_string(id++));
            nodes.push_back({{"guid",eventGuid},{"type","Event.Custom"},{"event",eventName},{"next",actionGuids.empty()?"":actionGuids.front()}});
            for(std::size_t i=0;i<actions.size();++i){std::string type=actions[i].value("type",""); static const std::unordered_map<std::string,std::string> map={{"Log","Debug.Log"},{"Translate","Entity.Translate"},{"PublishEvent","Event.Publish"},{"LoadScene","Scene.Load"},{"SetParticlePlaying","Particle.Control"}}; const auto m=map.find(type); nodes.push_back({{"guid",actionGuids[i]},{"type",m==map.end()?type:m->second},{"inputs",actions[i]},{"next",i+1<actionGuids.size()?actionGuids[i+1]:""}});}
        }
        authoring["nodes"]=std::move(nodes); authoring.erase("events"); authoring["format"]="MiniEngineVisualGraph"; authoring["version"]=2; if(!authoring.contains("guid")) authoring["guid"]="migrated-"+HashJson(authoring); notes.push_back("Migrated sequential visual actions to version 2 node graph");
    }
    if(authoring.value("version",0)!=2){error="Unsupported visual graph version";return false;} return true;
}

CompiledVisualGraph VisualGraphCompiler::Compile(json authoring, const bool runtimePackage)
{
    CompiledVisualGraph graph; std::vector<std::string> notes; std::string migrationError;
    if(!Migrate(authoring,notes,migrationError)){AddDiagnostic(graph,"VG001",migrationError);return graph;}
    for (std::size_t expansion = 0; expansion < 128; ++expansion) { std::string callGuid; for (const auto& node : authoring.value("nodes", json::array())) if (node.value("type", "") == "Function.Call") { callGuid = node.value("guid", ""); break; } if (callGuid.empty()) break; std::string inlineError; if (!VisualGraphRefactor::InlineCall(authoring, callGuid, inlineError)) { AddDiagnostic(graph, "VG017", "Function expansion failed: " + inlineError, callGuid); return graph; } }
    graph.graphGuid=authoring.value("guid",""); graph.kind=authoring.value("kind","EntityBehaviour")=="Function"?VisualGraphKind::Function:VisualGraphKind::EntityBehaviour; graph.contentHash=HashJson(authoring);
    if(graph.graphGuid.empty()) AddDiagnostic(graph,"VG002","Graph GUID is required");
    if(authoring.contains("dependencies")&&authoring["dependencies"].is_array()) graph.dependencies=authoring["dependencies"].get<std::vector<std::string>>();
    if(authoring.contains("variables")&&authoring["variables"].is_array()) for(const auto& variable:authoring["variables"]) { const std::string name=variable.value("name",""); if(name.empty()) AddDiagnostic(graph,"VG003","Variable name is required"); else graph.defaults[name]=variable.value("default",json{}); }
    const json nodes=authoring.value("nodes",json::array()); if(!nodes.is_array()){AddDiagnostic(graph,"VG004","Nodes must be an array");return graph;}
    std::unordered_map<std::string,std::size_t> indices; std::unordered_map<std::string,std::vector<std::pair<std::string,std::string>>> outgoing;
    for(std::size_t i=0;i<nodes.size();++i){const std::string guid=nodes[i].value("guid",""); if(guid.empty()||indices.contains(guid)) AddDiagnostic(graph,"VG005","Node GUID is missing or duplicated",guid); else indices[guid]=i;}
    for(const auto& link:authoring.value("links",json::array())) if(link.is_object())
    {
        const std::string from=link.value("fromNode",""); const std::string to=link.value("toNode",""); const std::string kind=link.value("kind","Exec");
        if(!indices.contains(from)||!indices.contains(to)){AddDiagnostic(graph,"VG006","Link references a missing node",from,link.value("guid",""));continue;}
        if(kind=="Data") { const auto fromType=ParseType(link.value("fromType","Any")); const auto toType=ParseType(link.value("toType","Any")); if(!fromType||!toType) AddDiagnostic(graph,"VG007","Link has unknown value type",from); else if(*fromType!=*toType && !(*fromType==VisualValueType::Int&&*toType==VisualValueType::Float) && *fromType!=VisualValueType::Any&&*toType!=VisualValueType::Any) AddDiagnostic(graph,"VG008","Prohibited implicit conversion",from); }
        else outgoing[from].push_back({link.value("fromPin","Then"),to});
    }
    std::vector<std::vector<std::string>> nextGuids(nodes.size());
    for(std::size_t i=0;i<nodes.size();++i)
    {
        const auto& node=nodes[i]; const std::string guid=node.value("guid",""); const std::string type=node.value("type",""); const auto* definition=VisualNodeRegistry::Find(type);
        if(definition==nullptr){AddDiagnostic(graph,"VG009","Unknown node type: "+type,guid);continue;} if(runtimePackage&&!definition->runtimeAvailable) AddDiagnostic(graph,"VG010","Editor-only node is forbidden in runtime graph",guid);
        if(node.contains("required")&&node["required"].is_array()) for(const auto& required:node["required"]) if(!node.value("inputs",json::object()).contains(required.get<std::string>())) AddDiagnostic(graph,"VG011","Required input is unset: "+required.get<std::string>(),guid);
        if(outgoing.contains(guid))
        {
            auto links=outgoing[guid];
            if(type=="Flow.Branch") std::stable_sort(links.begin(),links.end(),[](const auto& a,const auto& b){const auto rank=[](const std::string& pin){return pin=="True"?0:pin=="False"?1:2;};return rank(a.first)<rank(b.first);});
            else if(type=="Flow.Sequence") std::stable_sort(links.begin(),links.end(),[](const auto& a,const auto& b){return a.first<b.first;});
            for(const auto& [pin,target]:links){(void)pin;nextGuids[i].push_back(target);}
        }
        else if(node.contains("next")) { if(node["next"].is_string()&&!node["next"].get<std::string>().empty()) nextGuids[i].push_back(node["next"].get<std::string>()); else if(node["next"].is_array()) nextGuids[i]=node["next"].get<std::vector<std::string>>(); }
        if(type=="Flow.Branch"&&!outgoing.contains(guid)){nextGuids[i].clear(); const std::string a=node.value("trueNext","");const std::string b=node.value("falseNext","");if(!a.empty())nextGuids[i].push_back(a);if(!b.empty())nextGuids[i].push_back(b);}
        VisualInstruction instruction{guid,type,node.value("inputs",json::object()),{}};
        if(type=="Math.Add"&&instruction.inputs.value("a",json{}).is_number()&&instruction.inputs.value("b",json{}).is_number()){instruction.opcode="Data.Literal";instruction.inputs={{"value",instruction.inputs["a"].get<double>()+instruction.inputs["b"].get<double>()},{"target",instruction.inputs.value("target","")}};}
        graph.instructions.push_back(std::move(instruction)); const std::string event=EventNameFor(node); if(!event.empty()) { if(graph.eventEntries.contains(event)) AddDiagnostic(graph,"VG012","Duplicate event entry: "+event,guid); else graph.eventEntries[event]=static_cast<std::uint32_t>(i); }
    }
    for(std::size_t i=0;i<nextGuids.size();++i) for(const auto& target:nextGuids[i]) { const auto found=indices.find(target); if(found==indices.end()) AddDiagnostic(graph,"VG013","Execution target is missing: "+target,graph.instructions[i].nodeGuid); else graph.instructions[i].next.push_back(static_cast<std::uint32_t>(found->second)); }
    std::set<std::uint32_t> reachable; std::vector<std::uint32_t> stack; for(const auto& [event,entry]:graph.eventEntries){(void)event;stack.push_back(entry);} while(!stack.empty()){const auto i=stack.back();stack.pop_back();if(!reachable.insert(i).second||i>=graph.instructions.size())continue;for(auto n:graph.instructions[i].next)stack.push_back(n);}
    for(std::uint32_t i=0;i<graph.instructions.size();++i) if(!reachable.contains(i)) AddDiagnostic(graph,"VG014","Unreachable node eliminated",graph.instructions[i].nodeGuid,{},VisualDiagnosticSeverity::Warning);
    if (graph.kind == VisualGraphKind::EntityBehaviour && graph.eventEntries.empty()) AddDiagnostic(graph, "VG018", "Entity behaviour graph requires at least one lifecycle event");
    for (const auto& instruction : graph.instructions) if (instruction.opcode == "Flow.Branch" && instruction.inputs.contains("condition") && instruction.inputs["condition"].is_boolean()) AddDiagnostic(graph, "VG019", "Branch condition is constant; one execution path is impossible", instruction.nodeGuid, "condition", VisualDiagnosticSeverity::Warning);
    std::function<void(const json&, const std::string&)> validateVariables = [&](const json& value, const std::string& nodeGuid) { if (value.is_object()) { if (value.contains("variable") && value["variable"].is_string() && !graph.defaults.contains(value["variable"].get<std::string>())) AddDiagnostic(graph, "VG020", "Variable is used without an initial value: " + value["variable"].get<std::string>(), nodeGuid); for (const auto& [key, child] : value.items()) { (void)key; validateVariables(child, nodeGuid); } } else if (value.is_array()) for (const auto& child : value) validateVariables(child, nodeGuid); };
    for (const auto& instruction : graph.instructions) validateVariables(instruction.inputs, instruction.nodeGuid);
    const std::size_t declaredBudget = authoring.value("instructionBudget", static_cast<std::size_t>(10000)); if (graph.instructions.size() > declaredBudget) AddDiagnostic(graph, "VG021", "Compiled graph exceeds its declared instruction budget");
    std::vector<int> color(graph.instructions.size()); std::function<void(std::uint32_t)> visit=[&](std::uint32_t i){if(i>=color.size()||color[i]==2)return;if(color[i]==1){AddDiagnostic(graph,"VG015","Execution cycle requires an explicit bounded loop node",graph.instructions[i].nodeGuid);return;}color[i]=1;const auto* def=VisualNodeRegistry::Find(graph.instructions[i].opcode);if(def&&def->loop){if(graph.instructions[i].inputs.value("maxIterations",0)<=0)AddDiagnostic(graph,"VG016","Loop requires positive maxIterations",graph.instructions[i].nodeGuid);}else for(auto n:graph.instructions[i].next)visit(n);color[i]=2;}; for(const auto& [e,i]:graph.eventEntries){(void)e;visit(i);} return graph;
}

namespace
{
VisualVmResult RunFrom(const CompiledVisualGraph& graph, VisualGraphInstance& instance, std::uint32_t ip, const Entity entity, const float dt, EntityManager* entities, ComponentManager* components, std::uint32_t budget)
{
    VisualVmResult result; std::vector<std::uint32_t> pending{ip};
    auto fail=[&](const VisualInstruction& ins,const std::string& message){result.success=false;result.message=message;result.nodeGuid=ins.nodeGuid;};
    while(!pending.empty()&&result.success)
    {
        ip=pending.back();pending.pop_back(); if(ip>=graph.instructions.size()){result.success=false;result.message="Instruction pointer outside bytecode";break;} if(result.executedInstructions++>=budget){result.success=false;result.message="Visual graph instruction budget exceeded";result.nodeGuid=graph.instructions[ip].nodeGuid;break;}
        const auto& ins=graph.instructions[ip]; const auto& in=ins.inputs; bool scheduleDefault=true;
        if(ins.opcode=="Debug.Log") EditorConsole::Log("[VisualGraph] "+in.value("message","Log"));
        else if(ins.opcode=="Debug.Warning") EditorConsole::Warn("[VisualGraph] "+in.value("message","Warning"));
        else if(ins.opcode=="Debug.Error") { fail(ins,in.value("message","Visual graph error")); break; }
        else if(ins.opcode=="Data.SetVariable"||ins.opcode=="Data.Literal") { const std::string name=in.value(ins.opcode=="Data.Literal"?"target":"name",""); if(!name.empty()) instance.variables[name]=ReadValue(instance,in.value("value",json{})); }
        else if(ins.opcode=="Math.Add"||ins.opcode=="Math.Subtract"||ins.opcode=="Math.Multiply"||ins.opcode=="Math.Divide") { const double a=Number(instance,in.value("a",0.0)),b=Number(instance,in.value("b",0.0)); double value=0; if(ins.opcode=="Math.Add")value=a+b;else if(ins.opcode=="Math.Subtract")value=a-b;else if(ins.opcode=="Math.Multiply")value=a*b;else {if(b==0){fail(ins,"Division by zero");break;}value=a/b;} instance.variables[in.value("target","result")]=value; }
        else if(ins.opcode=="Math.Compare") instance.variables[in.value("target","result")]=Number(instance,in.value("a",0.0))>Number(instance,in.value("b",0.0));
        else if(ins.opcode=="Flow.Branch") { scheduleDefault=false; const bool condition=Boolean(instance,in.value("condition",false)); const std::size_t branch=condition?0:1;if(branch<ins.next.size())pending.push_back(ins.next[branch]); }
        else if(ins.opcode=="Flow.Sequence") { scheduleDefault=false; for(auto it=ins.next.rbegin();it!=ins.next.rend();++it)pending.push_back(*it); }
        else if(ins.opcode=="Flow.Delay") { scheduleDefault=false; if(!ins.next.empty())instance.continuations.push_back({ins.next.front(),static_cast<float>(Number(instance,in.value("seconds",0.0)))});result.yielded=true; }
        else if(ins.opcode=="Flow.Gate"||ins.opcode=="Flow.DoOnce") { const bool open=instance.gates.contains(ins.nodeGuid)?instance.gates[ins.nodeGuid]:in.value("open",true); if(!open)scheduleDefault=false; if(ins.opcode=="Flow.DoOnce"&&open)instance.gates[ins.nodeGuid]=false; }
        else if(ins.opcode=="Flow.ForRange"||ins.opcode=="Flow.While") { const std::uint32_t maximum=static_cast<std::uint32_t>(std::max(0,in.value("maxIterations",0))); if(maximum>budget-result.executedInstructions){fail(ins,"Loop exceeds remaining instruction budget");break;} const std::uint32_t count=ins.opcode=="Flow.ForRange"?static_cast<std::uint32_t>(std::max(0,in.value("count",0))):maximum; if(ins.next.size()>0)for(std::uint32_t n=0;n<count;++n)pending.push_back(ins.next[0]); if(ins.next.size()>1)pending.push_back(ins.next[1]); scheduleDefault=false; }
        else if(ins.opcode=="Entity.Translate"||ins.opcode=="Entity.Rotate"||ins.opcode=="Entity.SetTransform") { if(!entities||!components||!entities->IsAlive(entity)||!components->HasComponent<TransformComponent>(entity)){fail(ins,"Transform node requires a live entity with TransformComponent");break;} auto& t=components->GetComponent<TransformComponent>(entity); const std::string field=ins.opcode=="Entity.Translate"?"delta":ins.opcode=="Entity.Rotate"?"rotationDelta":"position"; const glm::vec3 v=Vec3(instance,in.value(field,in.value("vector",json::array()))); if(ins.opcode=="Entity.Translate"||ins.opcode=="Entity.Rotate"){const float scale=in.value("deltaTime",true)?dt:1.0f;auto& target=ins.opcode=="Entity.Rotate"?t.rotation:t.position;target.x+=v.x*scale;target.y+=v.y*scale;target.z+=v.z*scale;}else t.position={v.x,v.y,v.z}; }
        else if(ins.opcode=="Physics.SetVelocity"||ins.opcode=="Physics.Impulse") { if(!components||!components->HasComponent<PhysicsComponent>(entity)){fail(ins,"Physics node requires PhysicsComponent");break;} auto& p=components->GetComponent<PhysicsComponent>(entity);const auto v=Vec3(instance,in.value(ins.opcode=="Physics.Impulse"?"impulse":"velocity",json::array()));if(ins.opcode=="Physics.Impulse")p.velocity+=v/std::max(p.mass,0.001f);else p.velocity=v; }
        else if(ins.opcode=="Entity.Destroy") { EventBus::Publish({"DestroyEntityRequested",entity.id,entity.generation,"visual-graph",{}});instance.destroyed=true;scheduleDefault=false; }
        else if(ins.opcode=="Entity.Create") { if(entities){const Entity created=entities->CreateEntity();if(components&&components->IsComponentRegistered<TransformComponent>()){TransformComponent t;const auto position=Vec3(instance,in.value("position",json::array()));t.position={position.x,position.y,position.z};components->AddComponent(created,t);}instance.variables[in.value("target","createdEntity")]=json{{"id",created.id},{"generation",created.generation}};} }
        else if(ins.opcode=="Event.Publish") { const std::string name=in.value("name","");if(name.empty()){fail(ins,"Publish event requires a name");break;}EventBus::Publish({name,entity.id,entity.generation,in.value("message",""),in.value("payload","")});EventBus::Publish({"ScriptEvent",entity.id,entity.generation,name,in.value("payload","")}); }
        else if(ins.opcode=="Scene.Load") { const std::string scene=in.value("scene","");EventBus::Publish({"LoadSceneByName",entity.id,entity.generation,scene,scene}); }
        else if(ins.opcode=="Lua.CallApproved") EventBus::Publish({"VisualCallLua",entity.id,entity.generation,in.value("function",""),in.value("payload","")});
        else if(ins.opcode=="Animation.Parameter") { if(!components||!components->HasComponent<AnimationComponent>(entity)){fail(ins,"Animation node requires AnimationComponent");break;} AnimationSystem::SetParameter(components->GetComponent<AnimationComponent>(entity),in.value("parameter",in.value("name",std::string{})),static_cast<float>(Number(instance,in.value("value",0.0)))); }
        else if(ins.opcode=="Animation.Trigger") { if(!components||!components->HasComponent<AnimationComponent>(entity)){fail(ins,"Animation node requires AnimationComponent");break;} auto& animation=components->GetComponent<AnimationComponent>(entity);if(!AnimationSystem::Play(animation,in.value("state",in.value("trigger",std::string{})),static_cast<float>(in.value("crossFadeSeconds",0.15)))){fail(ins,"Animation state was not found");break;} }
        else if(ins.opcode=="Navigation.SetDestination") { if(!components||!components->HasComponent<NavAgentComponent>(entity)){fail(ins,"Navigation node requires NavAgentComponent");break;} const auto destination=Vec3(instance,in.value("destination",in.value("vector",json::array())));auto& agent=components->GetComponent<NavAgentComponent>(entity);agent.pathPoints={{destination.x,destination.y,destination.z}};agent.currentPathPoint=0;agent.repathTimer=agent.repathInterval; }
        else if(ins.opcode=="Particle.Control") { if(!components||!components->HasComponent<ParticleEffectComponent>(entity)){fail(ins,"Particle node requires ParticleEffectComponent");break;} auto& particle=components->GetComponent<ParticleEffectComponent>(entity);particle.enabled=in.value("enabled",true);particle.previewPlaying=in.value("playing",particle.previewPlaying); }
        else if(ins.opcode=="UI.Event") { EventBus::Publish({in.value("event",std::string{"UIEvent"}),entity.id,entity.generation,in.value("message",std::string{}),in.value("payload",std::string{})}); }
        else if(ins.opcode=="UI.SetProperty")
        {
            const std::string property=in.value("property",""); const json value=ReadValue(instance,in.value("value",json{})); bool updated=false;
            if(components&&components->IsComponentRegistered<RuntimeUIComponent>()) components->ForEach<RuntimeUIComponent>([&](const Entity uiEntity,RuntimeUIComponent& ui)
            {
                if(!entities||!entities->IsAlive(uiEntity)||(!property.empty()&&ui.canvasId!=property))return;
                ui.text=value.is_string()?value.get<std::string>():value.dump();updated=true;
            });
            if(!updated)EventBus::Publish({"VisualHostCall",entity.id,entity.generation,ins.opcode,in.dump()});
        }
        else if(ins.opcode.rfind("Audio.",0)==0||ins.opcode.rfind("Particle.",0)==0||ins.opcode.rfind("UI.",0)==0||ins.opcode.rfind("Animation.",0)==0||ins.opcode.rfind("Navigation.",0)==0) EventBus::Publish({"VisualHostCall",entity.id,entity.generation,ins.opcode,in.dump()});
        if(scheduleDefault) for(auto it=ins.next.rbegin();it!=ins.next.rend();++it)pending.push_back(*it);
    }
    return result;
}
}
VisualVmResult VisualGraphVm::Execute(const CompiledVisualGraph& graph, VisualGraphInstance& instance,const std::string& eventName,const Entity entity,const float dt,EntityManager* entities,ComponentManager* components,const std::uint32_t budget)
{ if(instance.variables.empty())instance.variables=graph.defaults;const auto found=graph.eventEntries.find(eventName);if(found==graph.eventEntries.end())return {};return RunFrom(graph,instance,found->second,entity,dt,entities,components,budget); }
VisualVmResult VisualGraphVm::Tick(const CompiledVisualGraph& graph, VisualGraphInstance& instance,const Entity entity,const float dt,EntityManager* entities,ComponentManager* components,const std::uint32_t budget)
{ VisualVmResult total;std::vector<VisualGraphInstance::Continuation> ready;for(auto& c:instance.continuations){c.remainingSeconds-=dt;if(c.remainingSeconds<=0)ready.push_back(c);}instance.continuations.erase(std::remove_if(instance.continuations.begin(),instance.continuations.end(),[](const auto& c){return c.remainingSeconds<=0;}),instance.continuations.end());for(const auto& c:ready){auto r=RunFrom(graph,instance,c.instruction,entity,dt,entities,components,budget-total.executedInstructions);total.executedInstructions+=r.executedInstructions;if(!r.success)return r;}return total; }
