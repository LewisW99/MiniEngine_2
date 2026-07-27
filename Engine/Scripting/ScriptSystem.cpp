#include "pch.h"
#include "ScriptSystem.h"
#include "ScriptComponent.h"
#include "ScriptApiRegistry.h"
#include "VisualScriptRuntime.h"
#include "../ECS/EntityManager.h"
#include "../TransformSystem.h"
#include "../EditorConsole.h"
#include "../ProjectContext.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <iomanip>
#include <limits>
#include <nlohmann/json.hpp>
#include "../InputSystem.h"
#include "../PhysicsSystem.h"
#include "../Components/AudioListenerComponent.h"
#include "../Components/AnimationComponent.h"
#include "../Systems/AnimationSystem.h"
#include "../Components/ColliderComponent.h"
#include "../Components/DialogueComponent.h"
#include "../Components/LightComponent.h"
#include "../Components/MaterialComponent.h"
#include "../Components/MeshComponent.h"
#include "../Components/RuntimeUIComponent.h"
#include "../Components/TagComponent.h"
#include "../Components/Physics/PhysicsComponent.h"
#include "../Components/PlayerControllerComponent.h"
#include "../Components/CameraFollowComponent.h"
#include "../Components/AudioSourceComponent.h"
#include "../Components/PopulationComponent.h"
#include "../Systems/AudioSystem.h"
#include "../EventBus.h"



extern "C"
{
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include "LuaEntity.h"




}

static ScriptSystem* s_Instance = nullptr;
static ScriptSystem* g_ScriptSystem = nullptr;

static std::uint64_t g_RemainingInstructionBudget = 0;

static void OpenProjectLibraries(lua_State* L, const bool trustedProject)
{
    if (trustedProject)
    {
        luaL_openlibs(L);
        return;
    }
    const luaL_Reg safeLibraries[] = {
        { LUA_GNAME, luaopen_base }, { LUA_COLIBNAME, luaopen_coroutine },
        { LUA_TABLIBNAME, luaopen_table }, { LUA_STRLIBNAME, luaopen_string },
        { LUA_MATHLIBNAME, luaopen_math }, { LUA_UTF8LIBNAME, luaopen_utf8 }, { nullptr, nullptr }
    };
    for (const luaL_Reg* library = safeLibraries; library->func != nullptr; ++library)
    {
        luaL_requiref(L, library->name, library->func, 1);
        lua_pop(L, 1);
    }
}

static void LuaInstructionBudgetHook(lua_State* L, lua_Debug*)
{
    constexpr std::uint64_t HookInterval = 1000;
    if (g_RemainingInstructionBudget <= HookInterval)
    {
        g_RemainingInstructionBudget = 0;
        luaL_error(L, "MiniEngine script instruction budget exceeded");
        return;
    }
    g_RemainingInstructionBudget -= HookInterval;
}

static int LuaDumpWriter(lua_State*, const void* data, const size_t size, void* userData)
{
    auto* output = static_cast<std::vector<char>*>(userData);
    const auto* bytes = static_cast<const char*>(data);
    output->insert(output->end(), bytes, bytes + size);
    return 0;
}

static std::string HashScriptText(const std::string& text)
{
    std::uint64_t hash = 14695981039346656037ull;
    for (const unsigned char byte : text) { hash ^= byte; hash *= 1099511628211ull; }
    std::ostringstream stream;
    stream << std::hex << std::setfill('0') << std::setw(16) << hash;
    return stream.str();
}

static nlohmann::json LuaValueToJson(lua_State* L, int index, const int depth)
{
    if (depth > 8) return nullptr;
    index = lua_absindex(L, index);
    switch (lua_type(L, index))
    {
    case LUA_TNIL: return nullptr;
    case LUA_TBOOLEAN: return lua_toboolean(L, index) != 0;
    case LUA_TNUMBER:
        return lua_isinteger(L, index) ? nlohmann::json(lua_tointeger(L, index)) : nlohmann::json(lua_tonumber(L, index));
    case LUA_TSTRING: return std::string(lua_tostring(L, index));
    case LUA_TTABLE:
    {
        nlohmann::json result = nlohmann::json::object();
        lua_pushnil(L);
        while (lua_next(L, index) != 0)
        {
            if (lua_type(L, -2) == LUA_TSTRING)
            {
                const char* key = lua_tostring(L, -2);
                if (key != nullptr) result[key] = LuaValueToJson(L, -1, depth + 1);
            }
            lua_pop(L, 1);
        }
        return result;
    }
    default: return nullptr;
    }
}

static void PushJsonToLua(lua_State* L, const nlohmann::json& value, const int depth = 0)
{
    if (depth > 8 || value.is_null()) { lua_pushnil(L); return; }
    if (value.is_boolean()) { lua_pushboolean(L, value.get<bool>()); return; }
    if (value.is_number_integer()) { lua_pushinteger(L, value.get<lua_Integer>()); return; }
    if (value.is_number()) { lua_pushnumber(L, value.get<lua_Number>()); return; }
    if (value.is_string()) { lua_pushstring(L, value.get_ref<const std::string&>().c_str()); return; }
    lua_newtable(L);
    if (value.is_object())
    {
        for (const auto& [key, child] : value.items())
        {
            PushJsonToLua(L, child, depth + 1);
            lua_setfield(L, -2, key.c_str());
        }
    }
}

static nlohmann::json CaptureScriptState(lua_State* L, const int environmentRef)
{
    if (L == nullptr || environmentRef == LUA_REFNIL || environmentRef == LUA_NOREF) return nlohmann::json::object();
    lua_rawgeti(L, LUA_REGISTRYINDEX, environmentRef);
    if (!lua_istable(L, -1)) { lua_pop(L, 1); return nlohmann::json::object(); }
    lua_getfield(L, -1, "State");
    nlohmann::json state = lua_istable(L, -1) ? LuaValueToJson(L, -1, 0) : nlohmann::json::object();
    lua_pop(L, 2);
    return state.is_object() ? state : nlohmann::json::object();
}

static nlohmann::json& GetLuaSaveState()
{
    static nlohmann::json state = nlohmann::json::object();
    return state;
}

static std::string SanitizeSaveSlotName(std::string slotName)
{
    if (slotName.empty())
    {
        return "default";
    }

    for (char& character : slotName)
    {
        const unsigned char value = static_cast<unsigned char>(character);
        if (!std::isalnum(value) && character != '_' && character != '-')
        {
            character = '_';
        }
    }

    return slotName;
}

static std::filesystem::path ResolveLuaSaveSlotPath(const std::string& slotName)
{
    return ProjectContext::GetProjectRoot() / "Saves" / (SanitizeSaveSlotName(slotName) + ".json");
}

static int Lua_Translate(lua_State* L);
static int Lua_GetPosition(lua_State* L);
static int Lua_SetPosition(lua_State* L);
static int Lua_GetRotation(lua_State* L);
static int Lua_SetRotation(lua_State* L);
static int Lua_Rotate(lua_State* L);

// Input Lua API
static int Lua_InputMoveForward(lua_State* L);
static int Lua_InputMoveRight(lua_State* L);
static int Lua_InputJumpPressed(lua_State* L);
static int Lua_InputToggleCameraPressed(lua_State* L);

// Physics Lua API
static int Lua_PhysicsSetVelocity(lua_State* L);
static int Lua_PhysicsAddImpulse(lua_State* L);
static int Lua_PhysicsIsGrounded(lua_State* L);
static int Lua_PhysicsSetEnabled(lua_State* L);
static int Lua_PhysicsIsEnabled(lua_State* L);
static int Lua_PhysicsIsTouchingTag(lua_State* L);
static int Lua_PhysicsRaycast(lua_State* L);

static int Lua_EntityDestroy(lua_State* L);
static int Lua_EntityHasComponent(lua_State* L);
static int Lua_EntitySpawn(lua_State* L);
static int Lua_EntityGetTag(lua_State* L);
static int Lua_EntitySetTag(lua_State* L);

static int Lua_MaterialGetAlbedo(lua_State* L);
static int Lua_MaterialSetAlbedo(lua_State* L);
static int Lua_MaterialGetSpecular(lua_State* L);
static int Lua_MaterialSetSpecular(lua_State* L);
static int Lua_MaterialGetShininess(lua_State* L);
static int Lua_MaterialSetShininess(lua_State* L);
static int Lua_MaterialGetTexture(lua_State* L);
static int Lua_MaterialSetTexture(lua_State* L);
static int Lua_MaterialUseTexture(lua_State* L);
static int Lua_MaterialSetUseTexture(lua_State* L);

static int Lua_LightGetDirection(lua_State* L);
static int Lua_LightSetDirection(lua_State* L);
static int Lua_LightGetColor(lua_State* L);
static int Lua_LightSetColor(lua_State* L);
static int Lua_LightGetIntensity(lua_State* L);
static int Lua_LightSetIntensity(lua_State* L);
static int Lua_AudioPlay(lua_State* L);
static int Lua_AudioPause(lua_State* L);
static int Lua_AudioResume(lua_State* L);
static int Lua_AudioStop(lua_State* L);
static int Lua_AudioPlayOneShot(lua_State* L);
static int Lua_AudioSetVolume(lua_State* L);
static int Lua_AudioSetPitch(lua_State* L);
static int Lua_AudioSetBusVolume(lua_State* L);
static int Lua_AnimationPlay(lua_State* L);
static int Lua_AnimationSetParameter(lua_State* L);
static int Lua_AnimationSetRootMotion(lua_State* L);
static int Lua_SceneLoadByBuildIndex(lua_State* L);
static int Lua_SceneLoadByName(lua_State* L);
static int Lua_SaveSetBool(lua_State* L);
static int Lua_SaveGetBool(lua_State* L);
static int Lua_SaveSetNumber(lua_State* L);
static int Lua_SaveGetNumber(lua_State* L);
static int Lua_SaveSetString(lua_State* L);
static int Lua_SaveGetString(lua_State* L);
static int Lua_SaveWriteSlot(lua_State* L);
static int Lua_SaveLoadSlot(lua_State* L);
static int Lua_DialogueGetEntryCount(lua_State* L);
static int Lua_DialogueGetEntryByIndex(lua_State* L);
static int Lua_DialogueGetEntryText(lua_State* L);
bool ScriptSystem::IsApiFunctionBound(const std::string& qualifiedName) const
{
    if (m_L == nullptr) return false;
    const auto separator = qualifiedName.find('.');
    if (separator == std::string::npos)
    {
        lua_getglobal(m_L, qualifiedName.c_str());
        const bool found = lua_isfunction(m_L, -1); lua_pop(m_L, 1); return found;
    }
    const std::string module = qualifiedName.substr(0, separator);
    const std::string function = qualifiedName.substr(separator + 1);
    lua_getglobal(m_L, module.c_str());
    if (!lua_istable(m_L, -1)) { lua_pop(m_L, 1); return false; }
    lua_getfield(m_L, -1, function.c_str());
    const bool found = lua_isfunction(m_L, -1);
    lua_pop(m_L, 2);
    return found;
}

bool ScriptSystem::GenerateApiArtifacts(
    const std::filesystem::path& documentation,
    const std::filesystem::path& stub) const
{
    const std::vector<ComponentMetadata> metadata = components != nullptr
        ? components->GetAllMetadata()
        : std::vector<ComponentMetadata>{};
    return ScriptApiRegistry::GenerateDocumentation(documentation, metadata) &&
        ScriptApiRegistry::GenerateLanguageServerStub(stub, metadata);
}

std::size_t ScriptSystem::GetLuaMemoryBytes() const
{
    if (m_L == nullptr) return 0;
    return static_cast<std::size_t>(lua_gc(m_L, LUA_GCCOUNT)) * 1024u +
        static_cast<std::size_t>(lua_gc(m_L, LUA_GCCOUNTB));
}

std::string ScriptSystem::GetSerializableStateJson(const ScriptComponent& script) const
{
    return CaptureScriptState(m_L, script.Environment).dump();
}

static int Lua_GraphPublish(lua_State* L);
static int Lua_EngineApiVersion(lua_State* L);

static PhysicsComponent* GetPhysics(Entity e)
{
    auto* comps = ScriptSystem::Get().GetComponents();

    if (!comps->HasComponent<PhysicsComponent>(e))
        return nullptr;

    return &comps->GetComponent<PhysicsComponent>(e);
}

static LuaEntity* GetLuaEntity(lua_State* L, const int index)
{
    return static_cast<LuaEntity*>(lua_touserdata(L, index));
}

static bool IsEntityValid(const Entity entity)
{
    auto* entities = ScriptSystem::Get().GetEntities();
    return entities != nullptr && entities->IsAlive(entity);
}

static TransformComponent* GetTransform(Entity e)
{
    auto* comps = ScriptSystem::Get().GetComponents();
    if (comps == nullptr || !comps->HasComponent<TransformComponent>(e))
    {
        return nullptr;
    }

    return &comps->GetComponent<TransformComponent>(e);
}

static MaterialComponent* GetMaterial(Entity e)
{
    auto* comps = ScriptSystem::Get().GetComponents();
    if (comps == nullptr || !comps->HasComponent<MaterialComponent>(e))
    {
        return nullptr;
    }

    return &comps->GetComponent<MaterialComponent>(e);
}

static TagComponent* GetTag(Entity e)
{
    auto* comps = ScriptSystem::Get().GetComponents();
    if (comps == nullptr || !comps->HasComponent<TagComponent>(e))
    {
        return nullptr;
    }

    return &comps->GetComponent<TagComponent>(e);
}

static LightComponent* GetLight(Entity e)
{
    auto* comps = ScriptSystem::Get().GetComponents();
    if (comps == nullptr || !comps->HasComponent<LightComponent>(e))
    {
        return nullptr;
    }

    return &comps->GetComponent<LightComponent>(e);
}

static AudioSourceComponent* GetAudioSource(Entity e)
{
    auto* comps = ScriptSystem::Get().GetComponents();
    if (comps == nullptr || !comps->HasComponent<AudioSourceComponent>(e))
    {
        return nullptr;
    }

    return &comps->GetComponent<AudioSourceComponent>(e);
}

static AnimationComponent* GetAnimation(Entity e)
{
    auto* comps = ScriptSystem::Get().GetComponents();
    if (comps == nullptr || !comps->HasComponent<AnimationComponent>(e)) return nullptr;
    return &comps->GetComponent<AnimationComponent>(e);
}

static DialogueComponent* GetDialogue(Entity e)
{
    auto* comps = ScriptSystem::Get().GetComponents();
    if (comps == nullptr || !comps->HasComponent<DialogueComponent>(e))
    {
        return nullptr;
    }

    return &comps->GetComponent<DialogueComponent>(e);
}

static Entity GetEntityArg(lua_State* L, const int index, bool* valid = nullptr)
{
    const LuaEntity* luaEntity = GetLuaEntity(L, index);
    const Entity entity = luaEntity != nullptr ? luaEntity->entity : Entity{};
    const bool isValid = luaEntity != nullptr && IsEntityValid(entity);

    if (valid != nullptr)
    {
        *valid = isValid;
    }

    return entity;
}

static void PushEntity(lua_State* L, const Entity entity)
{
    auto* luaEntity = static_cast<LuaEntity*>(lua_newuserdata(L, sizeof(LuaEntity)));
    luaEntity->entity = entity;
}

static void PushVec3(lua_State* L, const float x, const float y, const float z)
{
    lua_pushnumber(L, x);
    lua_pushnumber(L, y);
    lua_pushnumber(L, z);
}

static bool HasNamedComponent(ComponentManager& components, const Entity entity, const std::string& name)
{
    if (name == "TransformComponent" || name == "Transform")
    {
        return components.HasComponent<TransformComponent>(entity);
    }
    if (name == "MeshComponent" || name == "Mesh")
    {
        return components.HasComponent<MeshComponent>(entity);
    }
    if (name == "MaterialComponent" || name == "Material")
    {
        return components.HasComponent<MaterialComponent>(entity);
    }
    if (name == "LightComponent" || name == "Light")
    {
        return components.HasComponent<LightComponent>(entity);
    }
    if (name == "TagComponent" || name == "Tag")
    {
        return components.HasComponent<TagComponent>(entity);
    }
    if (name == "PhysicsComponent" || name == "Physics")
    {
        return components.HasComponent<PhysicsComponent>(entity);
    }
    if (name == "ColliderComponent" || name == "Collider")
    {
        return components.HasComponent<ColliderComponent>(entity);
    }
    if (name == "ScriptComponent" || name == "Script")
    {
        return components.HasComponent<ScriptComponent>(entity);
    }
    if (name == "RuntimeUIComponent" || name == "RuntimeUI" || name == "UI")
    {
        return components.HasComponent<RuntimeUIComponent>(entity);
    }
    if (name == "AudioSourceComponent" || name == "AudioSource" || name == "Audio")
    {
        return components.HasComponent<AudioSourceComponent>(entity);
    }
    if (name == "AudioListenerComponent" || name == "AudioListener")
    {
        return components.HasComponent<AudioListenerComponent>(entity);
    }
    if (name == "PopulationComponent" || name == "Population")
    {
        return components.HasComponent<PopulationComponent>(entity);
    }

    return false;
}

static int Lua_Print(lua_State* L)
{
    int n = lua_gettop(L);
    std::string out;

    for (int i = 1; i <= n; ++i)
    {
        const char* str = lua_tostring(L, i);
        if (str)
            out += str;

        if (i < n)
            out += " ";
    }

    EditorConsole::Log(out);
    return 0;
}

static std::optional<ScriptError> ParseLuaError(
    const std::string& luaError,
    const std::string& scriptPath,
    bool runtime)
{
    // Example:
    // [string "Scripts/Player.lua"]:6: ')' expected near '0'

    ScriptError err;
    err.scriptPath = scriptPath;
    err.runtime = runtime;

    size_t linePos = luaError.find("\"]:");
    if (linePos == std::string::npos)
        return std::nullopt;

    linePos += 3;
    const size_t lineEnd = luaError.find(':', linePos);
    if (lineEnd == std::string::npos) return std::nullopt;
    try { err.line = std::stoi(luaError.substr(linePos, lineEnd - linePos)); }
    catch (const std::exception&) { err.line = -1; }

    size_t msgPos = luaError.find(":", linePos);
    if (msgPos != std::string::npos)
        err.message = luaError.substr(msgPos + 1);
    else
        err.message = luaError;

    return err;
}

static int Lua_InputPressed(lua_State* L)
{
    const char* action = luaL_checkstring(L, 1);

    bool pressed =
        g_ScriptSystem &&
        g_ScriptSystem->m_InputSystem &&
        g_ScriptSystem->m_InputSystem->Pressed(action);

    lua_pushboolean(L, pressed);
    return 1;
}

static int Lua_InputHeld(lua_State* L)
{
    const char* action = luaL_checkstring(L, 1);

    bool held =
        g_ScriptSystem &&
        g_ScriptSystem->m_InputSystem &&
        g_ScriptSystem->m_InputSystem->Held(action);

    lua_pushboolean(L, held);
    return 1;
}

static int Lua_InputReleased(lua_State* L)
{
    const char* action = luaL_checkstring(L, 1);

    bool released =
        g_ScriptSystem &&
        g_ScriptSystem->m_InputSystem &&
        g_ScriptSystem->m_InputSystem->Released(action);

    lua_pushboolean(L, released);
    return 1;
}

static int Lua_InputMouseDX(lua_State* L)
{
    float dx =
        g_ScriptSystem &&
        g_ScriptSystem->m_InputSystem
        ? g_ScriptSystem->m_InputSystem->GetMouseDX()
        : 0.0f;

    lua_pushnumber(L, dx);
    return 1;
}

static int Lua_InputMouseDY(lua_State* L)
{
    float dy =
        g_ScriptSystem &&
        g_ScriptSystem->m_InputSystem
        ? g_ScriptSystem->m_InputSystem->GetMouseDY()
        : 0.0f;

    lua_pushnumber(L, dy);
    return 1;
}

static int Lua_InputMoveForward(lua_State* L)
{
    float value =
        g_ScriptSystem &&
        g_ScriptSystem->m_InputSystem
        ? g_ScriptSystem->m_InputSystem->GetAxis("MoveZ")
        : 0.0f;

    lua_pushnumber(L, value);
    return 1;
}

static int Lua_InputMoveRight(lua_State* L)
{
    float value =
        g_ScriptSystem &&
        g_ScriptSystem->m_InputSystem
        ? g_ScriptSystem->m_InputSystem->GetAxis("MoveX")
        : 0.0f;

    lua_pushnumber(L, value);
    return 1;
}

static int Lua_InputJumpPressed(lua_State* L)
{
    bool pressed =
        g_ScriptSystem &&
        g_ScriptSystem->m_InputSystem &&
        g_ScriptSystem->m_InputSystem->Pressed("Jump");

    lua_pushboolean(L, pressed);
    return 1;
}

static int Lua_InputToggleCameraPressed(lua_State* L)
{
    bool pressed =
        g_ScriptSystem &&
        g_ScriptSystem->m_InputSystem &&
        g_ScriptSystem->m_InputSystem->Pressed("ToggleCamera");

    lua_pushboolean(L, pressed);
    return 1;
}



static int LuaTraceback(lua_State* L)
{
    const char* msg = lua_tostring(L, 1);
    if (msg)
        luaL_traceback(L, L, msg, 1);
    else
        lua_pushliteral(L, "Unknown Lua error");

    return 1;
}

ScriptSystem& ScriptSystem::Get()
{
    return *s_Instance;
}

void ScriptSystem::Init(ComponentManager* cm, EntityManager* em)
{
    if (m_L != nullptr)
    {
        Shutdown();
    }

    s_Instance = this;
	g_ScriptSystem = this;
    components = cm;
    entityManager = em;

    m_L = luaL_newstate();
    if (m_L == nullptr)
    {
        throw std::runtime_error("Could not create Lua state");
    }
    OpenProjectLibraries(m_L, m_Security.trustedProject);

    // ---------------- Transform API ----------------
    lua_newtable(m_L);
    lua_pushcfunction(m_L, Lua_GetPosition);
    lua_setfield(m_L, -2, "GetPosition");
    lua_pushcfunction(m_L, Lua_SetPosition);
    lua_setfield(m_L, -2, "SetPosition");
    lua_pushcfunction(m_L, Lua_GetRotation);
    lua_setfield(m_L, -2, "GetRotation");
    lua_pushcfunction(m_L, Lua_SetRotation);
    lua_setfield(m_L, -2, "SetRotation");
    lua_pushcfunction(m_L, Lua_Rotate);
    lua_setfield(m_L, -2, "Rotate");
    lua_pushcfunction(m_L, Lua_Translate);
    lua_setfield(m_L, -2, "Translate");
    lua_setglobal(m_L, "Transform");

    lua_pushcfunction(m_L, Lua_Print);
    lua_setglobal(m_L, "print");

    // ---------------- Input API ----------------
    lua_newtable(m_L);               

    lua_pushcfunction(m_L, Lua_InputMouseDX);
    lua_setfield(m_L, -2, "MouseDX");

    lua_pushcfunction(m_L, Lua_InputMouseDY);
    lua_setfield(m_L, -2, "MouseDY");

    lua_pushcfunction(m_L, Lua_InputPressed);
    lua_setfield(m_L, -2, "Pressed");

    lua_pushcfunction(m_L, Lua_InputHeld);
    lua_setfield(m_L, -2, "Held");

    lua_pushcfunction(m_L, Lua_InputReleased);
    lua_setfield(m_L, -2, "Released");

    lua_pushcfunction(m_L, Lua_InputMoveForward);
    lua_setfield(m_L, -2, "MoveForward");

    lua_pushcfunction(m_L, Lua_InputMoveRight);
    lua_setfield(m_L, -2, "MoveRight");

    lua_pushcfunction(m_L, Lua_InputJumpPressed);
    lua_setfield(m_L, -2, "JumpPressed");

    lua_pushcfunction(m_L, Lua_InputToggleCameraPressed);
    lua_setfield(m_L, -2, "ToggleCameraPressed");

    lua_setglobal(m_L, "Input");

    lua_newtable(m_L);

    lua_pushcfunction(m_L, Lua_PhysicsSetVelocity);
    lua_setfield(m_L, -2, "SetVelocity");

    lua_pushcfunction(m_L, Lua_PhysicsAddImpulse);
    lua_setfield(m_L, -2, "AddImpulse");

    lua_pushcfunction(m_L, Lua_PhysicsIsGrounded);
    lua_setfield(m_L, -2, "IsGrounded");
    lua_pushcfunction(m_L, Lua_PhysicsSetEnabled);
    lua_setfield(m_L, -2, "SetEnabled");
    lua_pushcfunction(m_L, Lua_PhysicsIsEnabled);
    lua_setfield(m_L, -2, "IsEnabled");
    lua_pushcfunction(m_L, Lua_PhysicsIsTouchingTag);
    lua_setfield(m_L, -2, "IsTouchingTag");
    lua_pushcfunction(m_L, Lua_PhysicsRaycast);
    lua_setfield(m_L, -2, "Raycast");

    lua_setglobal(m_L, "Physics");

    lua_newtable(m_L);
    lua_pushcfunction(m_L, Lua_EntityDestroy);
    lua_setfield(m_L, -2, "Destroy");
    lua_pushcfunction(m_L, Lua_EntityHasComponent);
    lua_setfield(m_L, -2, "HasComponent");
    lua_pushcfunction(m_L, Lua_EntitySpawn);
    lua_setfield(m_L, -2, "Spawn");
    lua_pushcfunction(m_L, Lua_EntityGetTag);
    lua_setfield(m_L, -2, "GetTag");
    lua_pushcfunction(m_L, Lua_EntitySetTag);
    lua_setfield(m_L, -2, "SetTag");
    lua_setglobal(m_L, "Entity");

    lua_newtable(m_L);
    lua_pushcfunction(m_L, Lua_MaterialGetAlbedo);
    lua_setfield(m_L, -2, "GetAlbedo");
    lua_pushcfunction(m_L, Lua_MaterialSetAlbedo);
    lua_setfield(m_L, -2, "SetAlbedo");
    lua_pushcfunction(m_L, Lua_MaterialGetSpecular);
    lua_setfield(m_L, -2, "GetSpecular");
    lua_pushcfunction(m_L, Lua_MaterialSetSpecular);
    lua_setfield(m_L, -2, "SetSpecular");
    lua_pushcfunction(m_L, Lua_MaterialGetShininess);
    lua_setfield(m_L, -2, "GetShininess");
    lua_pushcfunction(m_L, Lua_MaterialSetShininess);
    lua_setfield(m_L, -2, "SetShininess");
    lua_pushcfunction(m_L, Lua_MaterialGetTexture);
    lua_setfield(m_L, -2, "GetTexture");
    lua_pushcfunction(m_L, Lua_MaterialSetTexture);
    lua_setfield(m_L, -2, "SetTexture");
    lua_pushcfunction(m_L, Lua_MaterialUseTexture);
    lua_setfield(m_L, -2, "UseTexture");
    lua_pushcfunction(m_L, Lua_MaterialSetUseTexture);
    lua_setfield(m_L, -2, "SetUseTexture");
    lua_setglobal(m_L, "Material");

    lua_newtable(m_L);
    lua_pushcfunction(m_L, Lua_LightGetDirection);
    lua_setfield(m_L, -2, "GetDirection");
    lua_pushcfunction(m_L, Lua_LightSetDirection);
    lua_setfield(m_L, -2, "SetDirection");
    lua_pushcfunction(m_L, Lua_LightGetColor);
    lua_setfield(m_L, -2, "GetColor");
    lua_pushcfunction(m_L, Lua_LightSetColor);
    lua_setfield(m_L, -2, "SetColor");
    lua_pushcfunction(m_L, Lua_LightGetIntensity);
    lua_setfield(m_L, -2, "GetIntensity");
    lua_pushcfunction(m_L, Lua_LightSetIntensity);
    lua_setfield(m_L, -2, "SetIntensity");
    lua_setglobal(m_L, "Light");

    lua_newtable(m_L);
    lua_pushcfunction(m_L, Lua_AudioPlay);
    lua_setfield(m_L, -2, "Play");
    lua_pushcfunction(m_L, Lua_AudioPause);
    lua_setfield(m_L, -2, "Pause");
    lua_pushcfunction(m_L, Lua_AudioResume);
    lua_setfield(m_L, -2, "Resume");
    lua_pushcfunction(m_L, Lua_AudioStop);
    lua_setfield(m_L, -2, "Stop");
    lua_pushcfunction(m_L, Lua_AudioPlayOneShot);
    lua_setfield(m_L, -2, "PlayOneShot");
    lua_pushcfunction(m_L, Lua_AudioSetVolume);
    lua_setfield(m_L, -2, "SetVolume");
    lua_pushcfunction(m_L, Lua_AudioSetPitch);
    lua_setfield(m_L, -2, "SetPitch");
    lua_pushcfunction(m_L, Lua_AudioSetBusVolume);
    lua_setfield(m_L, -2, "SetBusVolume");
    lua_setglobal(m_L, "Audio");

    lua_newtable(m_L);
    lua_pushcfunction(m_L, Lua_AnimationPlay); lua_setfield(m_L, -2, "Play");
    lua_pushcfunction(m_L, Lua_AnimationSetParameter); lua_setfield(m_L, -2, "SetParameter");
    lua_pushcfunction(m_L, Lua_AnimationSetRootMotion); lua_setfield(m_L, -2, "SetRootMotion");
    lua_setglobal(m_L, "Animation");

    lua_newtable(m_L);
    lua_pushcfunction(m_L, Lua_SceneLoadByBuildIndex);
    lua_setfield(m_L, -2, "LoadByBuildIndex");
    lua_pushcfunction(m_L, Lua_SceneLoadByName);
    lua_setfield(m_L, -2, "LoadByName");
    lua_setglobal(m_L, "Scene");

    lua_newtable(m_L);
    lua_pushcfunction(m_L, Lua_SaveSetBool);
    lua_setfield(m_L, -2, "SetBool");
    lua_pushcfunction(m_L, Lua_SaveGetBool);
    lua_setfield(m_L, -2, "GetBool");
    lua_pushcfunction(m_L, Lua_SaveSetNumber);
    lua_setfield(m_L, -2, "SetNumber");
    lua_pushcfunction(m_L, Lua_SaveGetNumber);
    lua_setfield(m_L, -2, "GetNumber");
    lua_pushcfunction(m_L, Lua_SaveSetString);
    lua_setfield(m_L, -2, "SetString");
    lua_pushcfunction(m_L, Lua_SaveGetString);
    lua_setfield(m_L, -2, "GetString");
    lua_pushcfunction(m_L, Lua_SaveWriteSlot);
    lua_setfield(m_L, -2, "WriteSlot");
    lua_pushcfunction(m_L, Lua_SaveLoadSlot);
    lua_setfield(m_L, -2, "LoadSlot");
    lua_setglobal(m_L, "Save");

    lua_newtable(m_L);
    lua_pushcfunction(m_L, Lua_DialogueGetEntryCount);
    lua_setfield(m_L, -2, "GetEntryCount");
    lua_pushcfunction(m_L, Lua_DialogueGetEntryByIndex);
    lua_setfield(m_L, -2, "GetEntryByIndex");
    lua_pushcfunction(m_L, Lua_DialogueGetEntryText);
    lua_setfield(m_L, -2, "GetEntryText");
    lua_setglobal(m_L, "Dialogue");

    lua_newtable(m_L);
    lua_pushcfunction(m_L, Lua_GraphPublish);
    lua_setfield(m_L, -2, "Publish");
    lua_setglobal(m_L, "Graph");

    lua_newtable(m_L);
    lua_pushcfunction(m_L, Lua_EngineApiVersion);
    lua_setfield(m_L, -2, "ApiVersion");
    lua_setglobal(m_L, "Engine");

    m_EventSubscriptions.push_back(EventBus::Subscribe("UIButtonClicked", [this](const EngineEvent& event)
        {
            if (!event.payload.empty())
            {
                const Entity entity{ event.entityId, event.entityGeneration };
                if (CallNamedFunction(event.payload, entity))
                {
                    EditorConsole::Log("[Lua] UI callback '" + event.payload + "' invoked on entity " + std::to_string(entity.id) + ".");
                }
                else
                {
                    EditorConsole::Warn("[Lua] UI callback '" + event.payload + "' could not be invoked on entity " + std::to_string(entity.id) + ".");
                }
            }
            else
            {
                EditorConsole::Warn("[Lua] UI button click ignored because no function is bound.");
            }
        }));

    m_EventSubscriptions.push_back(EventBus::Subscribe("AnimationLuaEvent", [this](const EngineEvent& event)
        {
            if (event.payload.empty())
            {
                return;
            }

            const Entity entity{ event.entityId, event.entityGeneration };
            if (!CallNamedFunction(event.payload, entity, false))
            {
                EditorConsole::Warn("[Lua] Animation event '" + event.message +
                    "' could not invoke '" + event.payload + "' on entity " + std::to_string(entity.id) + ".");
            }
        }));

    m_EventSubscriptions.push_back(EventBus::Subscribe("ScriptEvent", [this](const EngineEvent& event)
        {
            if (components == nullptr || entityManager == nullptr) return;
            for (EntityID id = 0; id < entityManager->GetMaxEntities(); ++id)
            {
                const Entity entity = entityManager->GetEntity(id);
                if (!entityManager->IsAlive(entity) || !components->HasComponent<ScriptComponent>(entity)) continue;
                auto& script = components->GetComponent<ScriptComponent>(entity);
                if (script.LogicMode == ScriptLogicMode::Lua && script.UseOnEvent)
                    NotifyEvent(entity, script, event.message, event.payload);
            }
        }));

    m_EventSubscriptions.push_back(EventBus::Subscribe("VisualCallLua", [this](const EngineEvent& event)
        {
            if (components == nullptr || entityManager == nullptr || event.message.empty()) return;
            bool invoked = false;
            for (EntityID id = 0; id < entityManager->GetMaxEntities(); ++id)
            {
                const Entity target = entityManager->GetEntity(id);
                if (!entityManager->IsAlive(target) || !components->HasComponent<ScriptComponent>(target)) continue;
                const auto& script = components->GetComponent<ScriptComponent>(target);
                if (script.LogicMode == ScriptLogicMode::Lua && script.Enabled && script.Environment != LUA_REFNIL)
                    invoked = CallNamedFunction(event.message, target, false) || invoked;
            }
            if (!invoked) EditorConsole::Warn("[VisualScript] Approved Lua function '" + event.message + "' was not found in a live Lua script instance.");
        }));

    m_EventSubscriptions.push_back(EventBus::Subscribe("VisualGraphEvent", [this](const EngineEvent& event)
        {
            if (components == nullptr || entityManager == nullptr) return;
            for (EntityID id = 0; id < entityManager->GetMaxEntities(); ++id)
            {
                const Entity entity = entityManager->GetEntity(id);
                if (!entityManager->IsAlive(entity) || !components->HasComponent<ScriptComponent>(entity)) continue;
                auto& script = components->GetComponent<ScriptComponent>(entity);
                if (script.LogicMode != ScriptLogicMode::Visual || script.VisualGraphPath.empty()) continue;
                const auto result = VisualScriptRuntime::ExecuteEvent(script.VisualGraphPath, event.message, entity, 0.0f, entityManager, components);
                if (!result.success) EditorConsole::Error("[VisualScript] " + result.message);
            }
        }));
}

bool ScriptSystem::CallNamedFunction(const std::string& functionName, const Entity entity, const bool includeUiArguments)
{
    if (m_L == nullptr || functionName.empty())
    {
        return false;
    }

    if (entityManager == nullptr || !entityManager->IsAlive(entity))
    {
        EditorConsole::Error("[Lua] UI callback ignored because the target entity is invalid.");
        return false;
    }

    if (components == nullptr || !components->HasComponent<ScriptComponent>(entity))
    {
        EditorConsole::Error("[Lua] UI callback ignored because the button entity has no Script component.");
        return false;
    }

    auto& script = components->GetComponent<ScriptComponent>(entity);
    if (script.ScriptPath.empty())
    {
        EditorConsole::Error("[Lua] UI callback ignored because the button Script component has no script path.");
        return false;
    }

    lua_pushcfunction(m_L, LuaTraceback);
    const int errFunc = lua_gettop(m_L);

    lua_rawgeti(m_L, LUA_REGISTRYINDEX, script.Environment);
    if (!lua_istable(m_L, -1))
    {
        EditorConsole::Warn("[Lua] Script environment is not available for '" + script.ScriptPath + "'.");
        lua_pop(m_L, 1);
        lua_remove(m_L, errFunc);
        return false;
    }

    lua_getfield(m_L, -1, functionName.c_str());
    if (!lua_isfunction(m_L, -1))
    {
        EditorConsole::Warn("[Lua] Function '" + functionName + "' is not available in script '" + script.ScriptPath + "'.");
        lua_pop(m_L, 1);
        lua_pop(m_L, 1);
        lua_remove(m_L, errFunc);
        return false;
    }
    lua_remove(m_L, -2);

    int argCount = 1;
    PushEntity(m_L, entity);

    if (includeUiArguments && components != nullptr && components->HasComponent<RuntimeUIComponent>(entity))
    {
        const auto& ui = components->GetComponent<RuntimeUIComponent>(entity);
        switch (ui.luaArgumentType)
        {
        case RuntimeUIArgumentType::String:
            lua_pushstring(m_L, ui.luaStringArgument.c_str());
            ++argCount;
            break;
        case RuntimeUIArgumentType::Bool:
            lua_pushboolean(m_L, ui.luaBoolArgument ? 1 : 0);
            ++argCount;
            break;
        case RuntimeUIArgumentType::Int:
            lua_pushinteger(m_L, ui.luaIntArgument);
            ++argCount;
            break;
        case RuntimeUIArgumentType::None:
            break;
        default:
            break;
        }
    }

    BeginBudget();
    ++m_CallbackDepth;
    const int result = lua_pcall(m_L, argCount, 0, errFunc);
    --m_CallbackDepth;
    EndBudget();
    if (result != LUA_OK)
    {
        const char* error = lua_tostring(m_L, -1);
        const std::string message = error != nullptr ? error : "[Lua] Named callback failed.";
        lua_pop(m_L, 1);
        lua_remove(m_L, errFunc);
        RecordRuntimeError(script, entity, functionName.c_str(), message);
        return false;
    }

    lua_remove(m_L, errFunc);
    return true;
}

void ScriptSystem::Shutdown()
{
    if (m_L != nullptr && components != nullptr && entityManager != nullptr)
    {
        for (EntityID id = 0; id < entityManager->GetMaxEntities(); ++id)
        {
            const Entity entity = entityManager->GetEntity(id);
            if (!entityManager->IsAlive(entity) || !components->HasComponent<ScriptComponent>(entity)) continue;
            auto& script = components->GetComponent<ScriptComponent>(entity);
            NotifyDestroy(entity, script);
            ReleaseScriptRefs(script);
        }
    }
    for (const std::uint64_t subscription : m_EventSubscriptions) EventBus::Unsubscribe(subscription);
    m_EventSubscriptions.clear();
    if (m_L != nullptr) { lua_close(m_L); m_L = nullptr; }
    if (s_Instance == this) s_Instance = nullptr;
    if (g_ScriptSystem == this) g_ScriptSystem = nullptr;
    components = nullptr;
    entityManager = nullptr;
    m_CompiledScripts.clear();
    m_DeferredDestroy.clear();
    m_FrameActive = false;
}

int ScriptSystem::GetFunctionRef(const char* name)
{
    lua_getglobal(m_L, name);

    if (!lua_isfunction(m_L, -1))
    {
        lua_pop(m_L, 1);
        return LUA_REFNIL;
    }

    return luaL_ref(m_L, LUA_REGISTRYINDEX);
}

int ScriptSystem::GetFunctionRefFromEnvironment(const int environmentRef, const char* name)
{
    if (environmentRef == LUA_REFNIL)
    {
        return LUA_REFNIL;
    }

    lua_rawgeti(m_L, LUA_REGISTRYINDEX, environmentRef);
    if (!lua_istable(m_L, -1))
    {
        lua_pop(m_L, 1);
        return LUA_REFNIL;
    }

    lua_getfield(m_L, -1, name);
    if (!lua_isfunction(m_L, -1))
    {
        lua_pop(m_L, 2);
        return LUA_REFNIL;
    }

    const int functionRef = luaL_ref(m_L, LUA_REGISTRYINDEX);
    lua_pop(m_L, 1);
    return functionRef;
}

void ScriptSystem::ReleaseScriptRefs(ScriptComponent& script)
{
    if (m_L == nullptr) return;
    auto unref = [this](int& ref)
        {
            if (ref != LUA_REFNIL && ref != LUA_NOREF) luaL_unref(m_L, LUA_REGISTRYINDEX, ref);
            ref = LUA_REFNIL;
        };
    unref(script.OnCreate); unref(script.OnEnable); unref(script.OnStart); unref(script.OnUpdate);
    unref(script.OnFixedUpdate); unref(script.OnDisable); unref(script.OnDestroy);
    unref(script.OnCollisionEnter); unref(script.OnCollisionStay); unref(script.OnCollisionExit);
    unref(script.OnTriggerEnter); unref(script.OnTriggerStay); unref(script.OnTriggerExit);
    unref(script.OnInput); unref(script.OnEvent); unref(script.Environment);
}

bool ScriptSystem::LoadCompiledChunk(
    const std::filesystem::path& fullPath,
    const std::string& scriptPath,
    std::string& errorOut)
{
    std::error_code ec;
    const auto writeTime = std::filesystem::last_write_time(fullPath, ec);
    if (ec) { errorOut = "Could not read script timestamp: " + fullPath.string(); return false; }
    auto cached = m_CompiledScripts.find(scriptPath);
    if (cached == m_CompiledScripts.end() || cached->second.writeTime != writeTime)
    {
        std::ifstream file(fullPath, std::ios::binary);
        if (!file.is_open()) { errorOut = "Could not open script: " + fullPath.string(); return false; }
        const std::string source((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (luaL_loadbufferx(m_L, source.data(), source.size(), scriptPath.c_str(), "t") != LUA_OK)
        {
            const char* error = lua_tostring(m_L, -1);
            errorOut = error != nullptr ? error : "Lua compile failed";
            lua_pop(m_L, 1);
            return false;
        }
        CompiledScript compiled;
        compiled.writeTime = writeTime;
        compiled.sourceHash = HashScriptText(source);
        if (lua_dump(m_L, LuaDumpWriter, &compiled.bytecode, 0) != 0 || compiled.bytecode.empty())
        {
            lua_pop(m_L, 1);
            errorOut = "Could not cache compiled Lua chunk";
            return false;
        }
        lua_pop(m_L, 1);
        cached = m_CompiledScripts.insert_or_assign(scriptPath, std::move(compiled)).first;
        ++m_CompileCount;
    }
    if (luaL_loadbufferx(m_L, cached->second.bytecode.data(), cached->second.bytecode.size(), scriptPath.c_str(), "b") != LUA_OK)
    {
        const char* error = lua_tostring(m_L, -1);
        errorOut = error != nullptr ? error : "Cached Lua bytecode load failed";
        lua_pop(m_L, 1);
        return false;
    }
    return true;
}

void ScriptSystem::LoadScript(ScriptComponent& script)
{
    if (script.LogicMode == ScriptLogicMode::Visual)
    {
        ReleaseScriptRefs(script);
        script.Enabled = true; script.Created = false; script.EnableNotified = false; script.Started = false;
        script.HasError = false; script.LastError.clear(); script.LastErrorFunction.clear(); script.LastErrorLine = -1;
        if (!script.VisualGraphPath.empty())
        {
            std::string graphError;
            if (!VisualScriptRuntime::ValidateGraph(script.VisualGraphPath, graphError))
            {
                script.HasError = true; script.Enabled = false; script.LastError = graphError;
                script.LastErrorFunction = "LoadVisualGraph"; m_LastReloadSucceeded = false;
                m_LastReloadMessage = "[VisualScript] Failed to load graph: " + graphError;
                EditorConsole::Error(m_LastReloadMessage); return;
            }
        }
        m_LastReloadSucceeded = true;
        m_LastReloadMessage = "[VisualScript] Graph metadata ready: " + script.VisualGraphPath;
        return;
    }

    auto fail = [&](const std::string& message, const int line = -1)
        {
            script.HasError = true; script.Enabled = false; script.LastError = message;
            script.LastErrorFunction = "LoadScript"; script.LastErrorLine = line;
            m_LastReloadSucceeded = false; m_LastReloadMessage = "[Lua] Failed to load script: " + script.ScriptPath;
            EditorConsole::Error(message, script.ScriptPath, line);
        };
    if (m_L == nullptr) { fail("Lua state is NULL"); return; }
    if (!ProjectContext::HasActiveProjectRoot()) { fail("No active project"); return; }

    const std::filesystem::path fullPath = ProjectContext::ResolveAssetPath(script.ScriptPath);
    if (!std::filesystem::exists(fullPath)) { fail("Script not found: " + fullPath.string()); return; }

    const nlohmann::json preservedState = script.PreserveStateOnReload
        ? CaptureScriptState(m_L, script.Environment)
        : nlohmann::json::object();
    ReleaseScriptRefs(script);

    lua_pushcfunction(m_L, LuaTraceback);
    const int errFunc = lua_gettop(m_L);
    std::string compileError;
    if (!LoadCompiledChunk(fullPath, script.ScriptPath, compileError))
    {
        lua_remove(m_L, errFunc);
        int line = -1;
        if (auto parsed = ParseLuaError(compileError, script.ScriptPath, false))
        {
            line = parsed->line; m_Errors.push_back(*parsed);
        }
        fail(compileError, line); return;
    }

    lua_newtable(m_L);
    const int environmentIndex = lua_gettop(m_L);
    PushJsonToLua(m_L, preservedState);
    lua_setfield(m_L, environmentIndex, "State");
    lua_newtable(m_L);
    lua_getglobal(m_L, "_G");
    lua_setfield(m_L, -2, "__index");
    lua_setmetatable(m_L, environmentIndex);
    lua_pushvalue(m_L, environmentIndex);
    if (lua_setupvalue(m_L, -3, 1) == nullptr) lua_pop(m_L, 1);
    lua_pushvalue(m_L, environmentIndex);
    script.Environment = luaL_ref(m_L, LUA_REGISTRYINDEX);
    lua_remove(m_L, environmentIndex);

    BeginBudget();
    ++m_CallbackDepth;
    const int callResult = lua_pcall(m_L, 0, 0, errFunc);
    --m_CallbackDepth;
    EndBudget();
    if (callResult != LUA_OK)
    {
        const char* error = lua_tostring(m_L, -1);
        const std::string message = error != nullptr ? error : "Unknown Lua load error";
        lua_pop(m_L, 1); lua_remove(m_L, errFunc);
        ReleaseScriptRefs(script); fail(message); return;
    }
    lua_remove(m_L, errFunc);

    script.OnCreate = GetFunctionRefFromEnvironment(script.Environment, "OnCreate");
    script.OnEnable = GetFunctionRefFromEnvironment(script.Environment, "OnEnable");
    script.OnStart = GetFunctionRefFromEnvironment(script.Environment, "OnStart");
    script.OnUpdate = GetFunctionRefFromEnvironment(script.Environment, "OnUpdate");
    script.OnFixedUpdate = GetFunctionRefFromEnvironment(script.Environment, "OnFixedUpdate");
    script.OnDisable = GetFunctionRefFromEnvironment(script.Environment, "OnDisable");
    script.OnDestroy = GetFunctionRefFromEnvironment(script.Environment, "OnDestroy");
    script.OnCollisionEnter = GetFunctionRefFromEnvironment(script.Environment, "OnCollisionEnter");
    script.OnCollisionStay = GetFunctionRefFromEnvironment(script.Environment, "OnCollisionStay");
    script.OnCollisionExit = GetFunctionRefFromEnvironment(script.Environment, "OnCollisionExit");
    script.OnTriggerEnter = GetFunctionRefFromEnvironment(script.Environment, "OnTriggerEnter");
    script.OnTriggerStay = GetFunctionRefFromEnvironment(script.Environment, "OnTriggerStay");
    script.OnTriggerExit = GetFunctionRefFromEnvironment(script.Environment, "OnTriggerExit");
    script.OnInput = GetFunctionRefFromEnvironment(script.Environment, "OnInput");
    script.OnEvent = GetFunctionRefFromEnvironment(script.Environment, "OnEvent");
    script.Created = false; script.EnableNotified = false; script.Started = false; script.Enabled = true;
    script.HasError = false; script.LastError.clear(); script.LastErrorFunction.clear(); script.LastErrorLine = -1;
    m_LastWriteTimes[script.ScriptPath] = std::filesystem::last_write_time(fullPath);
    m_LastReloadSucceeded = true; m_LastReloadMessage = "[Lua] Loaded script: " + script.ScriptPath;
    EditorConsole::Log(m_LastReloadMessage);
}

void ScriptSystem::BeginBudget()
{
    g_RemainingInstructionBudget = std::max<std::uint64_t>(1000, m_Security.instructionBudget);
    lua_sethook(m_L, LuaInstructionBudgetHook, LUA_MASKCOUNT, 1000);
}

void ScriptSystem::EndBudget()
{
    if (m_L != nullptr) lua_sethook(m_L, nullptr, 0, 0);
    g_RemainingInstructionBudget = 0;
}

bool ScriptSystem::IsBreakpoint(const std::string& scriptPath, const std::string& callback) const
{
    return m_Breakpoints.contains(scriptPath + "::" + callback);
}

void ScriptSystem::SetBreakpoint(const std::string& scriptPath, const std::string& callback, const bool enabled)
{
    const std::string key = scriptPath + "::" + callback;
    if (enabled) m_Breakpoints.insert(key); else m_Breakpoints.erase(key);
}

void ScriptSystem::CaptureDebugger(
    const Entity entity,
    const ScriptComponent& script,
    const char* callback,
    const std::string& error)
{
    m_Debugger = {};
    m_Debugger.paused = m_Security.pauseOnError;
    m_Debugger.entity = entity;
    m_Debugger.callback = callback != nullptr ? callback : "<unknown>";
    m_Debugger.message = error;
    std::istringstream lines(error);
    std::string line;
    while (std::getline(lines, line))
    {
        if (line.find(':') == std::string::npos) continue;
        m_Debugger.callStack.push_back({ m_Debugger.callback, script.ScriptPath, script.LastErrorLine });
        if (m_Debugger.callStack.size() >= 32) break;
    }
    if (m_Debugger.callStack.empty())
        m_Debugger.callStack.push_back({ m_Debugger.callback, script.ScriptPath, script.LastErrorLine });
    const nlohmann::json state = CaptureScriptState(m_L, script.Environment);
    for (const auto& [key, value] : state.items()) m_Debugger.locals[key] = value.dump();
}

void ScriptSystem::RecordRuntimeError(
    ScriptComponent& script,
    const Entity entity,
    const char* callback,
    const std::string& error)
{
    ScriptError structured;
    structured.scriptPath = script.ScriptPath;
    structured.message = error;
    structured.stackTrace = error;
    structured.callback = callback != nullptr ? callback : "<unknown>";
    structured.entity = entity;
    structured.runtime = true;
    if (auto parsed = ParseLuaError(error, script.ScriptPath, true)) structured.line = parsed->line;
    script.HasError = true;
    script.Enabled = false;
    script.LastError = error;
    script.LastErrorFunction = structured.callback;
    script.LastErrorLine = structured.line;
    m_Errors.push_back(structured);
    CaptureDebugger(entity, script, callback, error);
    EditorConsole::Error(error, script.ScriptPath, structured.line);
}

bool ScriptSystem::CallFunction(
    ScriptComponent& script,
    const int fnRef,
    const Entity entity,
    const float dt,
    const char* functionName)
{
    if (fnRef == LUA_REFNIL || fnRef == LUA_NOREF) return true;
    const std::string callback = functionName != nullptr ? functionName : "<unknown>";
    if (IsBreakpoint(script.ScriptPath, callback))
    {
        CaptureDebugger(entity, script, functionName, "Paused at breakpoint");
        m_Debugger.paused = true;
        return true;
    }
    lua_pushcfunction(m_L, LuaTraceback);
    const int errFunc = lua_gettop(m_L);
    lua_rawgeti(m_L, LUA_REGISTRYINDEX, fnRef);
    PushEntity(m_L, entity);
    lua_pushnumber(m_L, dt);
    m_LifecycleTrace.push_back(callback + ":" + std::to_string(entity.id));
    BeginBudget();
    ++m_CallbackDepth;
    const int result = lua_pcall(m_L, 2, 0, errFunc);
    --m_CallbackDepth;
    EndBudget();
    if (result != LUA_OK)
    {
        const char* error = lua_tostring(m_L, -1);
        const std::string message = error != nullptr ? error : "Lua runtime error";
        lua_pop(m_L, 1); lua_remove(m_L, errFunc);
        RecordRuntimeError(script, entity, functionName, message);
        return false;
    }
    lua_remove(m_L, errFunc);
    return true;
}

bool ScriptSystem::CallTriggerFunction(
    ScriptComponent& script,
    const int fnRef,
    const Entity entity,
    const Entity other,
    const char* functionName)
{
    if (fnRef == LUA_REFNIL || fnRef == LUA_NOREF) return true;
    lua_pushcfunction(m_L, LuaTraceback);
    const int errFunc = lua_gettop(m_L);
    lua_rawgeti(m_L, LUA_REGISTRYINDEX, fnRef);
    PushEntity(m_L, entity);
    PushEntity(m_L, other);
    const std::string callback = functionName != nullptr ? functionName : "<event>";
    m_LifecycleTrace.push_back(callback + ":" + std::to_string(entity.id));
    BeginBudget(); ++m_CallbackDepth;
    const int result = lua_pcall(m_L, 2, 0, errFunc);
    --m_CallbackDepth; EndBudget();
    if (result != LUA_OK)
    {
        const char* error = lua_tostring(m_L, -1);
        const std::string message = error != nullptr ? error : "Lua event error";
        lua_pop(m_L, 1); lua_remove(m_L, errFunc);
        RecordRuntimeError(script, entity, functionName, message);
        return false;
    }
    lua_remove(m_L, errFunc);
    return true;
}

void ScriptSystem::BeginFrame()
{
    m_FrameActive = true;
}

void ScriptSystem::EndFrame()
{
    m_FrameActive = false;
    FlushDeferredMutations();
}

void ScriptSystem::Update(Entity entity, ScriptComponent& script, const float dt)
{
    script.Owner = entity;
    if (m_Debugger.paused || !script.Enabled || script.HasError) return;
    if (script.LogicMode == ScriptLogicMode::Visual)
    {
        if (script.VisualGraphPath.empty()) return;
        const auto tickResult = VisualScriptRuntime::Tick(script.VisualGraphPath, entity, dt, entityManager, components);
        if (!tickResult.success)
        {
            script.HasError = true; script.Enabled = false; script.LastError = tickResult.message;
            script.LastErrorFunction = tickResult.nodeGuid; EditorConsole::Error("[VisualScript] " + tickResult.message); return;
        }
        auto execute = [&](const char* eventName, const float eventDt)
            {
                m_LifecycleTrace.push_back(std::string(eventName) + ":" + std::to_string(entity.id));
                const auto result = VisualScriptRuntime::ExecuteEvent(script.VisualGraphPath, eventName, entity, eventDt, entityManager, components);
                if (!result.success)
                {
                    script.HasError = true; script.Enabled = false; script.LastError = result.message;
                    script.LastErrorFunction = eventName; EditorConsole::Error("[VisualScript] " + result.message); return false;
                }
                return true;
            };
        if (!script.Created) { if (script.UseOnCreate && !execute("OnCreate", 0.0f)) return; script.Created = true; }
        if (!script.EnableNotified) { if (script.UseOnEnable && !execute("OnEnable", 0.0f)) return; script.EnableNotified = true; }
        if (!script.Started)
        {
            if (script.UseOnStart && !execute("OnStart", 0.0f)) return;
            if (script.UseOnSceneLoaded && !execute("OnSceneLoaded", 0.0f)) return;
            script.Started = true;
        }
        if (script.UseOnUpdate && !execute("OnUpdate", dt)) return;
        if (components != nullptr && components->HasComponent<PhysicsComponent>(entity))
        {
            auto& physics = components->GetComponent<PhysicsComponent>(entity);
            auto emitTransitions = [&](const std::vector<EntityID>& current, const std::vector<EntityID>& previous,
                const char* prefix)
            {
                for (const EntityID other : current)
                {
                    const bool existed = std::find(previous.begin(), previous.end(), other) != previous.end();
                    if (!execute((std::string(prefix) + (existed ? "Stay" : "Enter")).c_str(), 0.0f)) return false;
                }
                for (const EntityID other : previous)
                    if (std::find(current.begin(), current.end(), other) == current.end() &&
                        !execute((std::string(prefix) + "Exit").c_str(), 0.0f)) return false;
                return true;
            };
            if (script.UseOnCollision && !emitTransitions(physics.collisionEntities, physics.previousCollisionEntities, "OnCollision")) return;
            if (script.UseOnTrigger && !emitTransitions(physics.triggerEntities, physics.previousTriggerEntities, "OnTrigger")) return;
            physics.previousCollisionEntities = physics.collisionEntities;
            physics.previousTriggerEntities = physics.triggerEntities;
        }
        return;
    }

    if (!script.Created)
    {
        if (script.UseOnCreate && !CallFunction(script, script.OnCreate, entity, 0.0f, "OnCreate")) return;
        script.Created = true;
    }
    if (!script.EnableNotified)
    {
        if (script.UseOnEnable && !CallFunction(script, script.OnEnable, entity, 0.0f, "OnEnable")) return;
        script.EnableNotified = true;
    }
    if (!script.Started)
    {
        if (script.UseOnStart && !CallFunction(script, script.OnStart, entity, 0.0f, "OnStart")) return;
        script.Started = true;
    }
    if (script.UseOnUpdate && !CallFunction(script, script.OnUpdate, entity, dt, "OnUpdate")) return;
    if (components == nullptr || !components->HasComponent<PhysicsComponent>(entity)) return;
    auto& physics = components->GetComponent<PhysicsComponent>(entity);
    if (script.UseOnCollision)
    {
        for (const EntityID otherId : physics.collisionEntities)
        {
            const bool previous = std::find(
                physics.previousCollisionEntities.begin(),
                physics.previousCollisionEntities.end(),
                otherId) != physics.previousCollisionEntities.end();
            NotifyCollision(entity, script,
                entityManager != nullptr ? entityManager->GetEntity(otherId) : Entity{},
                previous ? "Stay" : "Enter");
            if (script.HasError) return;
        }
        for (const EntityID otherId : physics.previousCollisionEntities)
        {
            const bool current = std::find(
                physics.collisionEntities.begin(),
                physics.collisionEntities.end(),
                otherId) != physics.collisionEntities.end();
            if (!current)
            {
                NotifyCollision(entity, script,
                    entityManager != nullptr ? entityManager->GetEntity(otherId) : Entity{},
                    "Exit");
                if (script.HasError) return;
            }
        }
    }
    physics.previousCollisionEntities = physics.collisionEntities;

    if (script.UseOnTrigger)
    {
        for (const EntityID otherId : physics.triggerEntities)
        {
            const Entity other = entityManager != nullptr ? entityManager->GetEntity(otherId) : Entity{};
            const bool previous = std::find(physics.previousTriggerEntities.begin(), physics.previousTriggerEntities.end(), otherId) != physics.previousTriggerEntities.end();
            if (!previous && !CallTriggerFunction(script, script.OnTriggerEnter, entity, other, "OnTriggerEnter")) return;
            if (!CallTriggerFunction(script, script.OnTriggerStay, entity, other, "OnTriggerStay")) return;
        }
        for (const EntityID otherId : physics.previousTriggerEntities)
        {
            const bool current = std::find(physics.triggerEntities.begin(), physics.triggerEntities.end(), otherId) != physics.triggerEntities.end();
            if (!current && !CallTriggerFunction(script, script.OnTriggerExit, entity,
                entityManager != nullptr ? entityManager->GetEntity(otherId) : Entity{}, "OnTriggerExit")) return;
        }
    }
    physics.previousTriggerEntities = physics.triggerEntities;
}

void ScriptSystem::FixedUpdate(Entity entity, ScriptComponent& script, const float fixedDt)
{
    if (m_Debugger.paused || !script.Enabled || script.HasError || !script.UseOnFixedUpdate) return;
    if (script.LogicMode == ScriptLogicMode::Visual)
    {
        if (!script.VisualGraphPath.empty())
            VisualScriptRuntime::ExecuteEvent(script.VisualGraphPath, "OnFixedUpdate", entity, fixedDt, entityManager, components);
        return;
    }
    CallFunction(script, script.OnFixedUpdate, entity, fixedDt, "OnFixedUpdate");
}

void ScriptSystem::SetScriptEnabled(Entity entity, ScriptComponent& script, const bool enabled)
{
    if (script.Enabled == enabled) return;
    if (!enabled && script.EnableNotified && script.UseOnDisable)
        CallFunction(script, script.OnDisable, entity, 0.0f, "OnDisable");
    script.Enabled = enabled;
    script.EnableNotified = false;
    if (enabled && !script.HasError)
    {
        if (script.UseOnEnable) CallFunction(script, script.OnEnable, entity, 0.0f, "OnEnable");
        script.EnableNotified = true;
    }
}

void ScriptSystem::NotifyDestroy(Entity entity, ScriptComponent& script)
{
    if (m_L == nullptr) return;
    if (script.LogicMode == ScriptLogicMode::Visual && !script.VisualGraphPath.empty())
    {
        VisualScriptRuntime::ExecuteEvent(script.VisualGraphPath, "OnDestroy", entity, 0.0f, entityManager, components);
        VisualScriptRuntime::DestroyInstance(script.VisualGraphPath, entity);
    }
    if (script.LogicMode == ScriptLogicMode::Lua)
    {
        if (script.EnableNotified && script.UseOnDisable) CallFunction(script, script.OnDisable, entity, 0.0f, "OnDisable");
        if (script.Created && script.UseOnDestroy) CallFunction(script, script.OnDestroy, entity, 0.0f, "OnDestroy");
        ReleaseScriptRefs(script);
    }
    script.Enabled = false; script.Created = false; script.EnableNotified = false; script.Started = false;
}

void ScriptSystem::NotifyCollision(Entity entity, ScriptComponent& script, Entity other, const char* phase)
{
    if (!script.Enabled || script.HasError || !script.UseOnCollision || phase == nullptr) return;
    if (script.LogicMode == ScriptLogicMode::Visual)
    {
        const auto result = VisualScriptRuntime::ExecuteEvent(script.VisualGraphPath, std::string("OnCollision") + phase, entity, 0.0f, entityManager, components);
        if (!result.success) { script.HasError = true; script.LastError = result.message; }
        return;
    }
    int ref = script.OnCollisionStay;
    if (std::string_view(phase) == "Enter") ref = script.OnCollisionEnter;
    else if (std::string_view(phase) == "Exit") ref = script.OnCollisionExit;
    const std::string callback = std::string("OnCollision") + phase;
    CallTriggerFunction(script, ref, entity, other, callback.c_str());
}

void ScriptSystem::NotifyInput(Entity entity, ScriptComponent& script, const std::string& action)
{
    if (!script.Enabled || script.HasError || !script.UseOnInput) return;
    if (script.LogicMode == ScriptLogicMode::Visual)
    {
        const auto result = VisualScriptRuntime::ExecuteEvent(script.VisualGraphPath, "OnInputPressed", entity, 0.0f, entityManager, components);
        if (!result.success) { script.HasError = true; script.LastError = result.message; }
        return;
    }
    if (script.OnInput == LUA_REFNIL) return;
    lua_pushcfunction(m_L, LuaTraceback); const int errFunc = lua_gettop(m_L);
    lua_rawgeti(m_L, LUA_REGISTRYINDEX, script.OnInput); PushEntity(m_L, entity); lua_pushstring(m_L, action.c_str());
    m_LifecycleTrace.push_back("OnInput:" + std::to_string(entity.id)); BeginBudget(); ++m_CallbackDepth;
    const int result = lua_pcall(m_L, 2, 0, errFunc); --m_CallbackDepth; EndBudget();
    if (result != LUA_OK)
    {
        const char* error = lua_tostring(m_L, -1); const std::string message = error != nullptr ? error : "Lua input error";
        lua_pop(m_L, 1); lua_remove(m_L, errFunc); RecordRuntimeError(script, entity, "OnInput", message); return;
    }
    lua_remove(m_L, errFunc);
}

void ScriptSystem::NotifyEvent(Entity entity, ScriptComponent& script, const std::string& name, const std::string& payload)
{
    if (!script.Enabled || script.HasError || !script.UseOnEvent || script.OnEvent == LUA_REFNIL) return;
    lua_pushcfunction(m_L, LuaTraceback); const int errFunc = lua_gettop(m_L);
    lua_rawgeti(m_L, LUA_REGISTRYINDEX, script.OnEvent); PushEntity(m_L, entity);
    lua_pushstring(m_L, name.c_str()); lua_pushstring(m_L, payload.c_str());
    m_LifecycleTrace.push_back("OnEvent:" + std::to_string(entity.id)); BeginBudget(); ++m_CallbackDepth;
    const int result = lua_pcall(m_L, 3, 0, errFunc); --m_CallbackDepth; EndBudget();
    if (result != LUA_OK)
    {
        const char* error = lua_tostring(m_L, -1); const std::string message = error != nullptr ? error : "Lua event error";
        lua_pop(m_L, 1); lua_remove(m_L, errFunc); RecordRuntimeError(script, entity, "OnEvent", message); return;
    }
    lua_remove(m_L, errFunc);
}

void ScriptSystem::RequestDestroy(const Entity entity)
{
    if (!entity || entityManager == nullptr || !entityManager->IsAlive(entity)) return;
    if (std::find(m_DeferredDestroy.begin(), m_DeferredDestroy.end(), entity) == m_DeferredDestroy.end())
        m_DeferredDestroy.push_back(entity);
    if (!m_FrameActive && m_CallbackDepth == 0) FlushDeferredMutations();
}

void ScriptSystem::FlushDeferredMutations()
{
    if (m_CallbackDepth != 0 || entityManager == nullptr || components == nullptr) return;
    std::vector<Entity> pending; pending.swap(m_DeferredDestroy);
    for (const Entity entity : pending)
    {
        if (!entityManager->IsAlive(entity)) continue;
        if (components->HasComponent<ScriptComponent>(entity))
        {
            auto& script = components->GetComponent<ScriptComponent>(entity);
            NotifyDestroy(entity, script);
        }
        components->EntityDestroyed(entity);
        entityManager->DestroyEntity(entity);
    }
}

void ScriptSystem::AutoReloadModifiedScripts(const EntityManager& entities, ComponentManager& componentManager)
{
    if (!ProjectContext::HasActiveProjectRoot())
    {
        return;
    }

    for (EntityID id = 0; id < entities.GetMaxEntities(); ++id)
    {
        const Entity entity = entities.GetEntity(id);
        if (!entities.IsAlive(entity) || !componentManager.HasComponent<ScriptComponent>(entity))
        {
            continue;
        }

        auto& script = componentManager.GetComponent<ScriptComponent>(entity);
        if (script.LogicMode == ScriptLogicMode::Visual)
        {
            continue;
        }

        if (script.ScriptPath.empty())
        {
            continue;
        }

        const std::filesystem::path fullPath = ProjectContext::ResolveAssetPath(script.ScriptPath);
        if (!std::filesystem::exists(fullPath))
        {
            continue;
        }

        const auto writeTime = std::filesystem::last_write_time(fullPath);
        const auto existing = m_LastWriteTimes.find(script.ScriptPath);
        if (existing != m_LastWriteTimes.end() && existing->second >= writeTime)
        {
            continue;
        }

        std::ifstream file(fullPath);
        std::stringstream buffer;
        buffer << file.rdbuf();

        std::string error;
        if (!ValidateScriptText(buffer.str(), error))
        {
            m_LastReloadSucceeded = false;
            m_LastReloadMessage = "[Lua] Auto-reload failed for " + script.ScriptPath;
            if (auto parsed = ParseLuaError(error, script.ScriptPath, false))
            {
                EditorConsole::Error(
                    "[Lua] Auto-reload failed for " + script.ScriptPath + ": " + parsed->message,
                    parsed->scriptPath,
                    parsed->line);
                m_Errors.push_back(*parsed);
            }
            else
            {
                EditorConsole::Error("[Lua] Auto-reload failed for " + script.ScriptPath + ": " + error);
            }
            m_LastWriteTimes[script.ScriptPath] = writeTime;
            continue;
        }

        LoadScript(script);
        m_LastReloadSucceeded = true;
        m_LastReloadMessage = "[Lua] Auto-reloaded script: " + script.ScriptPath;
        EditorConsole::Log(m_LastReloadMessage);
    }
}

bool ScriptSystem::ValidateScriptText(
    const std::string& text,
    std::string& outError)
{
    lua_State* L = luaL_newstate();
    luaL_openlibs(L);

    if (luaL_loadstring(L, text.c_str()) != LUA_OK)
    {
        outError = lua_tostring(L, -1);

        

        lua_close(L);
        return false;
    }

    lua_close(L);
    return true;
}

static int Lua_GetPosition(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (const TransformComponent* transform = GetTransform(entity))
    {
        PushVec3(L, transform->position.x, transform->position.y, transform->position.z);
        return 3;
    }

    return 0;
}

static int Lua_SetPosition(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (TransformComponent* transform = GetTransform(entity))
    {
        transform->position.x = static_cast<float>(luaL_optnumber(L, 2, transform->position.x));
        transform->position.y = static_cast<float>(luaL_optnumber(L, 3, transform->position.y));
        transform->position.z = static_cast<float>(luaL_optnumber(L, 4, transform->position.z));
    }

    return 0;
}

static int Lua_GetRotation(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (const TransformComponent* transform = GetTransform(entity))
    {
        PushVec3(L, transform->rotation.x, transform->rotation.y, transform->rotation.z);
        return 3;
    }

    return 0;
}

static int Lua_SetRotation(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (TransformComponent* transform = GetTransform(entity))
    {
        transform->rotation.x = static_cast<float>(luaL_optnumber(L, 2, transform->rotation.x));
        transform->rotation.y = static_cast<float>(luaL_optnumber(L, 3, transform->rotation.y));
        transform->rotation.z = static_cast<float>(luaL_optnumber(L, 4, transform->rotation.z));
    }

    return 0;
}

static int Lua_Translate(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (TransformComponent* transform = GetTransform(entity))
    {
        transform->position.x += static_cast<float>(luaL_optnumber(L, 2, 0.0));
        transform->position.y += static_cast<float>(luaL_optnumber(L, 3, 0.0));
        transform->position.z += static_cast<float>(luaL_optnumber(L, 4, 0.0));
    }

    return 0;
}

static int Lua_Rotate(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (TransformComponent* transform = GetTransform(entity))
    {
        transform->rotation.x += static_cast<float>(luaL_optnumber(L, 2, 0.0));
        transform->rotation.y += static_cast<float>(luaL_optnumber(L, 3, 0.0));
        transform->rotation.z += static_cast<float>(luaL_optnumber(L, 4, 0.0));
    }

    return 0;
}

static int Lua_PhysicsSetVelocity(lua_State* L)
{
    LuaEntity* le = (LuaEntity*)lua_touserdata(L, 1);
    if (!le) return 0;

    float x = (float)luaL_optnumber(L, 2, 0.0f);
    float y = (float)luaL_optnumber(L, 3, 0.0f);
    float z = (float)luaL_optnumber(L, 4, 0.0f);

    auto* phys = GetPhysics(le->entity);
    if (!phys) return 0;

    phys->velocity = { x, y, z };
    return 0;
}

static int Lua_PhysicsAddImpulse(lua_State* L)
{
    LuaEntity* le = (LuaEntity*)lua_touserdata(L, 1);
    if (!le) return 0;

    float x = (float)luaL_optnumber(L, 2, 0.0f);
    float y = (float)luaL_optnumber(L, 3, 0.0f);
    float z = (float)luaL_optnumber(L, 4, 0.0f);

    auto* phys = GetPhysics(le->entity);
    if (!phys) return 0;

    phys->velocity.x += x;
    phys->velocity.y += y;
    phys->velocity.z += z;

    return 0;
}

static int Lua_PhysicsIsGrounded(lua_State* L)
{
    LuaEntity* le = (LuaEntity*)lua_touserdata(L, 1);
    if (!le)
    {
        lua_pushboolean(L, false);
        return 1;
    }

    auto* phys = GetPhysics(le->entity);
    lua_pushboolean(L, phys ? phys->grounded : false);
    return 1;
}

static int Lua_PhysicsSetEnabled(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (auto* physics = GetPhysics(entity))
    {
        physics->enabled = lua_toboolean(L, 2) != 0;
    }

    return 0;
}

static int Lua_PhysicsIsEnabled(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        lua_pushboolean(L, false);
        return 1;
    }

    if (const auto* physics = GetPhysics(entity))
    {
        lua_pushboolean(L, physics->enabled);
        return 1;
    }

    lua_pushboolean(L, false);
    return 1;
}

static int Lua_PhysicsIsTouchingTag(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    const char* tagName = luaL_optstring(L, 2, "");
    if (!valid || tagName == nullptr)
    {
        lua_pushboolean(L, false);
        return 1;
    }

    if (const auto* physics = GetPhysics(entity))
    {
        const bool touching = std::find(
            physics->overlappingTags.begin(),
            physics->overlappingTags.end(),
            tagName) != physics->overlappingTags.end();
        lua_pushboolean(L, touching);
        return 1;
    }

    lua_pushboolean(L, false);
    return 1;
}

static int Lua_PhysicsRaycast(lua_State* L)
{
    auto& scriptSystem = ScriptSystem::Get();
    auto* entities = scriptSystem.GetEntities();
    auto* components = scriptSystem.GetComponents();
    if (entities == nullptr || components == nullptr)
    {
        lua_pushboolean(L, false);
        return 1;
    }

    const Vec3 origin{
        static_cast<float>(luaL_optnumber(L, 1, 0.0)),
        static_cast<float>(luaL_optnumber(L, 2, 0.0)),
        static_cast<float>(luaL_optnumber(L, 3, 0.0))
    };
    const Vec3 direction{
        static_cast<float>(luaL_optnumber(L, 4, 0.0)),
        static_cast<float>(luaL_optnumber(L, 5, 0.0)),
        static_cast<float>(luaL_optnumber(L, 6, 1.0))
    };
    const float maxDistance = static_cast<float>(luaL_optnumber(L, 7, 100.0));

    PhysicsQueryFilter filter;
    filter.includeTriggers = lua_toboolean(L, 8) != 0;
    const auto hit = PhysicsSystem::Raycast(*entities, *components, origin, direction, maxDistance, filter);
    lua_pushboolean(L, hit.hit);
    if (!hit.hit)
    {
        return 1;
    }

    PushEntity(L, hit.entity);
    lua_pushnumber(L, hit.distance);
    PushVec3(L, hit.point.x, hit.point.y, hit.point.z);
    PushVec3(L, hit.normal.x, hit.normal.y, hit.normal.z);
    return 9;
}

static int Lua_EntityDestroy(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    ScriptSystem::Get().RequestDestroy(entity);
    return 0;
}

static int Lua_EntityHasComponent(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    const char* componentName = luaL_optstring(L, 2, "");
    if (!valid || componentName == nullptr)
    {
        lua_pushboolean(L, false);
        return 1;
    }

    auto* components = ScriptSystem::Get().GetComponents();
    lua_pushboolean(L, components != nullptr && HasNamedComponent(*components, entity, componentName));
    return 1;
}

static int Lua_EntitySpawn(lua_State* L)
{
    auto& scriptSystem = ScriptSystem::Get();
    auto* entities = scriptSystem.GetEntities();
    auto* components = scriptSystem.GetComponents();
    if (entities == nullptr || components == nullptr)
    {
        return 0;
    }

    const Entity entity = entities->CreateEntity();
    if (!components->HasComponent<TransformComponent>(entity))
    {
        components->AddComponent(entity, TransformComponent{});
    }
    if (!components->HasComponent<TagComponent>(entity))
    {
        components->AddComponent(entity, TagComponent{});
    }

    PushEntity(L, entity);
    return 1;
}

static int Lua_EntityGetTag(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    const auto* tag = valid ? GetTag(entity) : nullptr;
    lua_pushstring(L, tag != nullptr ? tag->tag.c_str() : "");
    return 1;
}

static int Lua_EntitySetTag(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    auto* components = ScriptSystem::Get().GetComponents();
    if (components == nullptr)
    {
        return 0;
    }

    if (!components->HasComponent<TagComponent>(entity))
    {
        components->AddComponent(entity, TagComponent{});
    }

    auto& tag = components->GetComponent<TagComponent>(entity);
    const char* value = luaL_optstring(L, 2, tag.tag.c_str());
    tag.tag = value != nullptr ? value : "";
    return 0;
}

static int Lua_MaterialGetAlbedo(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (const auto* material = GetMaterial(entity))
    {
        PushVec3(L, material->albedo.x, material->albedo.y, material->albedo.z);
        return 3;
    }

    return 0;
}

static int Lua_MaterialSetAlbedo(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (auto* material = GetMaterial(entity))
    {
        material->albedo.x = static_cast<float>(luaL_optnumber(L, 2, material->albedo.x));
        material->albedo.y = static_cast<float>(luaL_optnumber(L, 3, material->albedo.y));
        material->albedo.z = static_cast<float>(luaL_optnumber(L, 4, material->albedo.z));
    }

    return 0;
}

static int Lua_MaterialGetSpecular(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    const auto* material = valid ? GetMaterial(entity) : nullptr;
    lua_pushnumber(L, material != nullptr ? material->specular : 0.0f);
    return 1;
}

static int Lua_MaterialSetSpecular(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (auto* material = GetMaterial(entity))
    {
        material->specular = static_cast<float>(luaL_optnumber(L, 2, material->specular));
    }

    return 0;
}

static int Lua_MaterialGetShininess(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    const auto* material = valid ? GetMaterial(entity) : nullptr;
    lua_pushnumber(L, material != nullptr ? material->shininess : 0.0f);
    return 1;
}

static int Lua_MaterialSetShininess(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (auto* material = GetMaterial(entity))
    {
        material->shininess = static_cast<float>(luaL_optnumber(L, 2, material->shininess));
    }

    return 0;
}

static int Lua_MaterialGetTexture(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    const auto* material = valid ? GetMaterial(entity) : nullptr;
    lua_pushstring(L, material != nullptr ? material->albedoTexture.c_str() : "");
    return 1;
}

static int Lua_MaterialSetTexture(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (auto* material = GetMaterial(entity))
    {
        const char* path = luaL_optstring(L, 2, material->albedoTexture.c_str());
        material->albedoTexture = path != nullptr ? path : "";
        material->useTexture = !material->albedoTexture.empty();
    }

    return 0;
}

static int Lua_MaterialUseTexture(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    const auto* material = valid ? GetMaterial(entity) : nullptr;
    lua_pushboolean(L, material != nullptr && material->useTexture);
    return 1;
}

static int Lua_MaterialSetUseTexture(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (auto* material = GetMaterial(entity))
    {
        material->useTexture = lua_toboolean(L, 2) != 0;
    }

    return 0;
}

static int Lua_LightGetDirection(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (const auto* light = GetLight(entity))
    {
        PushVec3(L, light->direction.x, light->direction.y, light->direction.z);
        return 3;
    }

    return 0;
}

static int Lua_LightSetDirection(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (auto* light = GetLight(entity))
    {
        light->direction.x = static_cast<float>(luaL_optnumber(L, 2, light->direction.x));
        light->direction.y = static_cast<float>(luaL_optnumber(L, 3, light->direction.y));
        light->direction.z = static_cast<float>(luaL_optnumber(L, 4, light->direction.z));
    }

    return 0;
}

static int Lua_LightGetColor(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (const auto* light = GetLight(entity))
    {
        PushVec3(L, light->color.x, light->color.y, light->color.z);
        return 3;
    }

    return 0;
}

static int Lua_LightSetColor(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (auto* light = GetLight(entity))
    {
        light->color.x = static_cast<float>(luaL_optnumber(L, 2, light->color.x));
        light->color.y = static_cast<float>(luaL_optnumber(L, 3, light->color.y));
        light->color.z = static_cast<float>(luaL_optnumber(L, 4, light->color.z));
    }

    return 0;
}

static int Lua_LightGetIntensity(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    const auto* light = valid ? GetLight(entity) : nullptr;
    lua_pushnumber(L, light != nullptr ? light->intensity : 0.0f);
    return 1;
}

static int Lua_LightSetIntensity(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (auto* light = GetLight(entity))
    {
        light->intensity = static_cast<float>(luaL_optnumber(L, 2, light->intensity));
    }

    return 0;
}

static int Lua_AudioPlay(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    auto& scriptSystem = ScriptSystem::Get();
    if (!valid || scriptSystem.GetAudioSystem() == nullptr)
    {
        return 0;
    }

    if (auto* source = GetAudioSource(entity))
    {
        scriptSystem.GetAudioSystem()->Play(entity, *source);
        source->started = true;
    }

    return 0;
}

static int Lua_AudioPause(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    auto& scriptSystem = ScriptSystem::Get();
    if (!valid || scriptSystem.GetAudioSystem() == nullptr)
    {
        return 0;
    }

    scriptSystem.GetAudioSystem()->Pause(entity);
    if (auto* source = GetAudioSource(entity))
    {
        source->playing = false;
        source->paused = true;
    }

    return 0;
}

static int Lua_AudioResume(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    auto& scriptSystem = ScriptSystem::Get();
    if (!valid || scriptSystem.GetAudioSystem() == nullptr)
    {
        return 0;
    }

    if (auto* source = GetAudioSource(entity))
    {
        scriptSystem.GetAudioSystem()->Resume(entity, *source);
    }

    return 0;
}

static int Lua_AudioStop(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    auto& scriptSystem = ScriptSystem::Get();
    if (!valid || scriptSystem.GetAudioSystem() == nullptr)
    {
        return 0;
    }

    scriptSystem.GetAudioSystem()->Stop(entity);
    if (auto* source = GetAudioSource(entity))
    {
        source->playing = false;
        source->paused = false;
        source->started = false;
    }

    return 0;
}

static int Lua_AudioPlayOneShot(lua_State* L)
{
    auto& scriptSystem = ScriptSystem::Get();
    if (scriptSystem.GetAudioSystem() == nullptr)
    {
        return 0;
    }

    const char* path = luaL_optstring(L, 1, "");
    if (path != nullptr && path[0] != '\0')
    {
        scriptSystem.GetAudioSystem()->PlayOneShot(path);
    }

    return 0;
}

static int Lua_AudioSetVolume(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (auto* source = GetAudioSource(entity))
    {
        source->volume = static_cast<float>(luaL_optnumber(L, 2, source->volume));
    }

    return 0;
}

static int Lua_AudioSetPitch(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    if (!valid)
    {
        return 0;
    }

    if (auto* source = GetAudioSource(entity))
    {
        source->pitch = static_cast<float>(luaL_optnumber(L, 2, source->pitch));
    }

    return 0;
}

static AudioBus ParseAudioBus(const std::string& name)
{
    if (name == "Master") return AudioBus::Master;
    if (name == "Music") return AudioBus::Music;
    if (name == "UI") return AudioBus::UI;
    if (name == "Ambience") return AudioBus::Ambience;
    if (name == "Voice") return AudioBus::Voice;
    return AudioBus::SFX;
}

static int Lua_AudioSetBusVolume(lua_State* L)
{
    auto& scriptSystem = ScriptSystem::Get();
    if (scriptSystem.GetAudioSystem() == nullptr)
    {
        return 0;
    }

    const char* busName = luaL_optstring(L, 1, "SFX");
    const float volume = static_cast<float>(luaL_optnumber(L, 2, 1.0));
    scriptSystem.GetAudioSystem()->SetBusVolume(ParseAudioBus(busName != nullptr ? busName : "SFX"), volume);
    return 0;
}

static int Lua_AnimationPlay(lua_State* L)
{
    bool valid=false;const Entity entity=GetEntityArg(L,1,&valid);const char* state=luaL_optstring(L,2,"");
    const float crossFade=static_cast<float>(luaL_optnumber(L,3,0.15));AnimationComponent* animation=valid?GetAnimation(entity):nullptr;
    const bool played=animation!=nullptr&&state!=nullptr&&AnimationSystem::Play(*animation,state,crossFade);
    lua_pushboolean(L,played?1:0);return 1;
}

static int Lua_AnimationSetParameter(lua_State* L)
{
    bool valid=false;const Entity entity=GetEntityArg(L,1,&valid);const char* name=luaL_optstring(L,2,"");
    AnimationComponent* animation=valid?GetAnimation(entity):nullptr;
    if(animation!=nullptr&&name!=nullptr)AnimationSystem::SetParameter(*animation,name,static_cast<float>(luaL_optnumber(L,3,0.0)));
    return 0;
}

static int Lua_AnimationSetRootMotion(lua_State* L)
{
    bool valid=false;const Entity entity=GetEntityArg(L,1,&valid);AnimationComponent* animation=valid?GetAnimation(entity):nullptr;
    if(animation!=nullptr)animation->applyRootMotion=lua_toboolean(L,2)!=0;return 0;
}

static int Lua_SceneLoadByBuildIndex(lua_State* L)
{
    const int buildIndex = static_cast<int>(luaL_optinteger(L, 1, -1));
    if (buildIndex >= 0)
    {
        EventBus::Publish({ "LoadSceneByBuildIndex", 0, 0, {}, std::to_string(buildIndex) });
    }

    return 0;
}

static int Lua_SceneLoadByName(lua_State* L)
{
    const char* sceneName = luaL_optstring(L, 1, "");
    if (sceneName != nullptr && sceneName[0] != '\0')
    {
        EventBus::Publish({ "LoadSceneByName", 0, 0, sceneName, sceneName });
    }

    return 0;
}

static int Lua_SaveSetBool(lua_State* L)
{
    const char* key = luaL_checkstring(L, 1);
    GetLuaSaveState()[key] = lua_toboolean(L, 2) != 0;
    return 0;
}

static int Lua_SaveGetBool(lua_State* L)
{
    const char* key = luaL_checkstring(L, 1);
    const bool defaultValue = lua_gettop(L) >= 2 ? lua_toboolean(L, 2) != 0 : false;
    const auto& state = GetLuaSaveState();
    const auto it = state.find(key);
    lua_pushboolean(L, it != state.end() && it->is_boolean() ? it->get<bool>() : defaultValue);
    return 1;
}

static int Lua_SaveSetNumber(lua_State* L)
{
    const char* key = luaL_checkstring(L, 1);
    GetLuaSaveState()[key] = luaL_checknumber(L, 2);
    return 0;
}

static int Lua_SaveGetNumber(lua_State* L)
{
    const char* key = luaL_checkstring(L, 1);
    const double defaultValue = luaL_optnumber(L, 2, 0.0);
    const auto& state = GetLuaSaveState();
    const auto it = state.find(key);
    lua_pushnumber(L, it != state.end() && it->is_number() ? it->get<double>() : defaultValue);
    return 1;
}

static int Lua_SaveSetString(lua_State* L)
{
    const char* key = luaL_checkstring(L, 1);
    const char* value = luaL_optstring(L, 2, "");
    GetLuaSaveState()[key] = value != nullptr ? value : "";
    return 0;
}

static int Lua_SaveGetString(lua_State* L)
{
    const char* key = luaL_checkstring(L, 1);
    const char* defaultValue = luaL_optstring(L, 2, "");
    const auto& state = GetLuaSaveState();
    const auto it = state.find(key);
    lua_pushstring(L, it != state.end() && it->is_string() ? it->get<std::string>().c_str() : defaultValue);
    return 1;
}

static int Lua_SaveWriteSlot(lua_State* L)
{
    const char* slotName = luaL_optstring(L, 1, "default");
    const std::filesystem::path path = ResolveLuaSaveSlotPath(slotName != nullptr ? slotName : "default");
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);

    std::ofstream file(path);
    if (!file.is_open())
    {
        EditorConsole::Error("[Save] Failed to write slot: " + path.string());
        lua_pushboolean(L, 0);
        return 1;
    }

    file << GetLuaSaveState().dump(4);
    lua_pushboolean(L, 1);
    return 1;
}

static int Lua_SaveLoadSlot(lua_State* L)
{
    const char* slotName = luaL_optstring(L, 1, "default");
    const std::filesystem::path path = ResolveLuaSaveSlotPath(slotName != nullptr ? slotName : "default");
    std::ifstream file(path);
    if (!file.is_open())
    {
        lua_pushboolean(L, 0);
        return 1;
    }

    try
    {
        nlohmann::json loaded;
        file >> loaded;
        GetLuaSaveState() = loaded.is_object() ? loaded : nlohmann::json::object();
    }
    catch (const std::exception& ex)
    {
        EditorConsole::Error("[Save] Failed to load slot '" + path.string() + "': " + ex.what());
        lua_pushboolean(L, 0);
        return 1;
    }

    lua_pushboolean(L, 1);
    return 1;
}

static int Lua_DialogueGetEntryCount(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    const auto* dialogue = valid ? GetDialogue(entity) : nullptr;
    lua_pushinteger(L, dialogue != nullptr ? static_cast<lua_Integer>(dialogue->entries.size()) : 0);
    return 1;
}

static int Lua_DialogueGetEntryByIndex(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    const int index = static_cast<int>(luaL_optinteger(L, 2, 0));
    if (!valid || index < 0)
    {
        return 0;
    }

    const auto* dialogue = GetDialogue(entity);
    if (dialogue == nullptr || index >= static_cast<int>(dialogue->entries.size()))
    {
        return 0;
    }

    const auto& entry = dialogue->entries[static_cast<std::size_t>(index)];
    lua_pushinteger(L, entry.id);
    lua_pushstring(L, entry.text.c_str());
    return 2;
}

static int Lua_DialogueGetEntryText(lua_State* L)
{
    bool valid = false;
    const Entity entity = GetEntityArg(L, 1, &valid);
    const int entryId = static_cast<int>(luaL_optinteger(L, 2, -1));
    if (!valid || entryId < 0)
    {
        lua_pushstring(L, "");
        return 1;
    }

    const auto* dialogue = GetDialogue(entity);
    const auto* entry = dialogue != nullptr ? dialogue->FindEntryById(entryId) : nullptr;
    lua_pushstring(L, entry != nullptr ? entry->text.c_str() : "");
    return 1;
}


static int Lua_GraphPublish(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    const char* payload = luaL_optstring(L, 2, "");
    EventBus::Publish({ "VisualGraphEvent", 0, 0, name != nullptr ? name : "", payload != nullptr ? payload : "" });
    return 0;
}

static int Lua_EngineApiVersion(lua_State* L)
{
    lua_pushinteger(L, ScriptApiRegistry::CurrentVersion);
    return 1;
}

void ScriptSystem::SetInputSystem(InputSystem* input)
{
    m_InputSystem = input;
}

void ScriptSystem::SetAudioSystem(AudioSystem* audioSystem)
{
    m_AudioSystem = audioSystem;
}


