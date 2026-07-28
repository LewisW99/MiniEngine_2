#include "pch.h"
#include "VisualScriptRuntime.h"
#include "../Assets/CookedAssetFormat.h"
#include "../ProjectContext.h"
#include "../Core/PathEncoding.h"
#include <fstream>
#include <set>
#include <unordered_map>

using json = nlohmann::json;
namespace
{
    struct CachedGraph { CompiledVisualGraph graph; std::filesystem::file_time_type writeTime{}; };
    std::unordered_map<std::string, CachedGraph> g_Cache;
    std::unordered_map<std::string, VisualGraphInstance> g_Instances;
    std::set<std::string> g_Breakpoints;
    VisualGraphDebugState g_Debug;
    std::vector<VisualGraphDiagnostic> g_EmptyDiagnostics;

    std::filesystem::path Resolve(const std::string& path) { return ProjectContext::ResolveAssetPath(MiniEngine::PathEncoding::FromUtf8(path)); }
    std::string InstanceKey(const std::string& path, const Entity entity) { return path + "#" + std::to_string(entity.id) + ":" + std::to_string(entity.generation); }
    bool LoadBytes(const std::filesystem::path& path, std::vector<char>& bytes)
    { std::ifstream file(path,std::ios::binary);if(!file)return false;bytes.assign(std::istreambuf_iterator<char>(file),{});return true; }
    bool LoadCompiled(const std::string& path, const bool runtimePackage, CompiledVisualGraph*& out, std::string& error)
    {
        const auto full=Resolve(path);std::error_code ec;const auto write=std::filesystem::last_write_time(full,ec);
        const auto found=g_Cache.find(path);if(found!=g_Cache.end()&&!ec&&found->second.writeTime==write){out=&found->second.graph;return true;}
        CompiledVisualGraph compiled;
        if(full.extension()==".cooked")
        {
            std::vector<char> envelope;if(!LoadBytes(full,envelope)||envelope.size()<24){error="Cooked visual graph is unreadable";return false;}
            std::vector<char> payload(envelope.begin()+24,envelope.end());if(!CompiledVisualGraph::Deserialize(payload,compiled,error))return false;
        }
        else
        {
            std::ifstream file(full);if(!file){error="Visual graph not found: "+MiniEngine::PathEncoding::ToUtf8(full);return false;}
            const json root=json::parse(file,nullptr,false);if(root.is_discarded()){error="Visual graph JSON is invalid: "+MiniEngine::PathEncoding::ToUtf8(full);return false;}
            compiled=VisualGraphCompiler::Compile(root,runtimePackage);
            const auto bad=std::find_if(compiled.diagnostics.begin(),compiled.diagnostics.end(),[](const auto& d){return d.severity==VisualDiagnosticSeverity::Error;});
            if(bad!=compiled.diagnostics.end()){error=bad->code+": "+bad->message+(bad->nodeGuid.empty()?"":" [node "+bad->nodeGuid+"]");g_Cache[path]={compiled,write};out=&g_Cache[path].graph;return false;}
        }
        g_Cache[path]={std::move(compiled),write};out=&g_Cache[path].graph;return true;
    }
    VisualScriptExecutionResult Convert(const VisualVmResult& value)
    { return {value.success,value.yielded,value.message,value.nodeGuid,static_cast<int>(value.executedInstructions)}; }
}

VisualScriptExecutionResult VisualScriptRuntime::ExecuteEvent(const std::string& path,const std::string& eventName,const Entity entity,const float dt,EntityManager* entities,ComponentManager* components)
{
    CompiledVisualGraph* graph=nullptr;std::string error;if(!LoadCompiled(path,false,graph,error))return {false,false,error,{},0};
    const auto entry=graph->eventEntries.find(eventName);if(entry!=graph->eventEntries.end()&&entry->second<graph->instructions.size())
    {
        const std::string node=graph->instructions[entry->second].nodeGuid;const std::string key=path+"#"+node;
        if(g_Breakpoints.contains(key)){g_Debug={true,path,node,entity,{}};return {true,true,"Paused at visual graph breakpoint",node,0};}
    }
    auto& instance=g_Instances[InstanceKey(path,entity)];auto result=VisualGraphVm::Execute(*graph,instance,eventName,entity,dt,entities,components);
    g_Debug.activeNodeGuid=result.nodeGuid;g_Debug.graphPath=path;g_Debug.entity=entity;g_Debug.watches=instance.variables;
    return Convert(result);
}
VisualScriptExecutionResult VisualScriptRuntime::Tick(const std::string& path,const Entity entity,const float dt,EntityManager* entities,ComponentManager* components)
{CompiledVisualGraph* graph=nullptr;std::string error;if(!LoadCompiled(path,false,graph,error))return {false,false,error,{},0};auto& instance=g_Instances[InstanceKey(path,entity)];return Convert(VisualGraphVm::Tick(*graph,instance,entity,dt,entities,components));}
bool VisualScriptRuntime::ValidateGraph(const std::string& path,std::string& error){CompiledVisualGraph* graph=nullptr;return LoadCompiled(path,false,graph,error);}
bool VisualScriptRuntime::CompileToCooked(const std::string& path,const std::filesystem::path& output,const bool strip,std::string& error)
{CompiledVisualGraph* graph=nullptr;if(!LoadCompiled(path,true,graph,error))return false;const auto bytes=graph->Serialize(!strip);const auto result=CookedAssetFormat::WritePayload(bytes,output,CookedAssetKind::VisualGraph);if(!result){error=result.Error().message;return false;}return true;}
const std::vector<VisualGraphDiagnostic>& VisualScriptRuntime::Diagnostics(const std::string& path){CompiledVisualGraph* graph=nullptr;std::string error;LoadCompiled(path,false,graph,error);return graph?graph->diagnostics:g_EmptyDiagnostics;}
std::size_t VisualScriptRuntime::CachedGraphCount(){return g_Cache.size();}
void VisualScriptRuntime::Invalidate(const std::string& path){if(path.empty()){g_Cache.clear();g_Instances.clear();}else{g_Cache.erase(path);for(auto it=g_Instances.begin();it!=g_Instances.end();)it=it->first.rfind(path+"#",0)==0?g_Instances.erase(it):std::next(it);}}
void VisualScriptRuntime::DestroyInstance(const std::string& path,const Entity entity){g_Instances.erase(InstanceKey(path,entity));}
void VisualScriptRuntime::SetBreakpoint(const std::string& path,const std::string& node,const bool enabled){const std::string key=path+"#"+node;if(enabled)g_Breakpoints.insert(key);else g_Breakpoints.erase(key);}
const VisualGraphDebugState& VisualScriptRuntime::DebugState(){return g_Debug;}
void VisualScriptRuntime::Resume(){g_Debug.paused=false;}
