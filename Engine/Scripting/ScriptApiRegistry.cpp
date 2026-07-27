#include "pch.h"
#include "ScriptApiRegistry.h"
#include <algorithm>
#include <fstream>
#include <map>

namespace
{
    using Function = ScriptApiFunctionMetadata;
    Function Api(const char* module, const char* name, const char* signature, const char* description,
        const bool graphCallable = false, const std::uint32_t introduced = 1)
    {
        return { module, name, signature, description, introduced, 0, graphCallable, true };
    }

    const std::vector<Function> kFunctions = {
        Api("Transform","GetPosition","Transform.GetPosition(entity) -> x, y, z","Read world position.",true),
        Api("Transform","SetPosition","Transform.SetPosition(entity, x, y, z)","Set world position.",true),
        Api("Transform","GetRotation","Transform.GetRotation(entity) -> x, y, z","Read Euler rotation.",true),
        Api("Transform","SetRotation","Transform.SetRotation(entity, x, y, z)","Set Euler rotation.",true),
        Api("Transform","Translate","Transform.Translate(entity, x, y, z)","Translate in world space.",true),
        Api("Transform","Rotate","Transform.Rotate(entity, x, y, z)","Add Euler rotation.",true),
        Api("Entity","Spawn","Entity.Spawn() -> EntityRef","Create an entity through the structural queue.",true),
        Api("Entity","Destroy","Entity.Destroy(entity)","Queue destruction until a safe point.",true),
        Api("Entity","HasComponent","Entity.HasComponent(entity, name) -> bool","Query a registered component.",true),
        Api("Entity","GetTag","Entity.GetTag(entity) -> string","Read the entity tag.",true),
        Api("Entity","SetTag","Entity.SetTag(entity, tag)","Set the entity tag.",true),
        Api("Physics","SetVelocity","Physics.SetVelocity(entity, x, y, z)","Set linear velocity.",true),
        Api("Physics","AddImpulse","Physics.AddImpulse(entity, x, y, z)","Apply an impulse.",true),
        Api("Physics","IsGrounded","Physics.IsGrounded(entity) -> bool","Query grounded state.",true),
        Api("Physics","SetEnabled","Physics.SetEnabled(entity, enabled)","Enable physics.",true),
        Api("Physics","IsEnabled","Physics.IsEnabled(entity) -> bool","Query physics enable state.",true),
        Api("Physics","IsTouchingTag","Physics.IsTouchingTag(entity, tag) -> bool","Query overlap tags.",true),
        Api("Physics","Raycast","Physics.Raycast(...) -> hit","Raycast runtime colliders.",true),
        Api("Material","GetAlbedo","Material.GetAlbedo(entity) -> r, g, b","Read albedo."),
        Api("Material","SetAlbedo","Material.SetAlbedo(entity, r, g, b)","Set albedo.",true),
        Api("Material","GetSpecular","Material.GetSpecular(entity) -> number","Read specular."),
        Api("Material","SetSpecular","Material.SetSpecular(entity, value)","Set specular.",true),
        Api("Material","GetShininess","Material.GetShininess(entity) -> number","Read shininess."),
        Api("Material","SetShininess","Material.SetShininess(entity, value)","Set shininess.",true),
        Api("Material","GetTexture","Material.GetTexture(entity) -> AssetRef","Read albedo texture."),
        Api("Material","SetTexture","Material.SetTexture(entity, path)","Set albedo texture.",true),
        Api("Material","UseTexture","Material.UseTexture(entity) -> bool","Query texture usage."),
        Api("Material","SetUseTexture","Material.SetUseTexture(entity, enabled)","Set texture usage.",true),
        Api("Light","GetDirection","Light.GetDirection(entity) -> x, y, z","Read direction."),
        Api("Light","SetDirection","Light.SetDirection(entity, x, y, z)","Set direction.",true),
        Api("Light","GetColor","Light.GetColor(entity) -> r, g, b","Read colour."),
        Api("Light","SetColor","Light.SetColor(entity, r, g, b)","Set colour.",true),
        Api("Light","GetIntensity","Light.GetIntensity(entity) -> number","Read intensity."),
        Api("Light","SetIntensity","Light.SetIntensity(entity, value)","Set intensity.",true),
        Api("Audio","Play","Audio.Play(entity)","Play a source.",true), Api("Audio","Pause","Audio.Pause(entity)","Pause a source.",true),
        Api("Audio","Resume","Audio.Resume(entity)","Resume a source.",true), Api("Audio","Stop","Audio.Stop(entity)","Stop a source.",true),
        Api("Audio","PlayOneShot","Audio.PlayOneShot(asset)","Play one shot.",true), Api("Audio","SetVolume","Audio.SetVolume(entity, value)","Set volume.",true),
        Api("Audio","SetPitch","Audio.SetPitch(entity, value)","Set pitch.",true), Api("Audio","SetBusVolume","Audio.SetBusVolume(bus, value)","Set bus volume.",true),
        Api("Animation","Play","Animation.Play(entity, state, crossFadeSeconds)","Play or crossfade to a named animation state.",true),
        Api("Animation","SetParameter","Animation.SetParameter(entity, name, value)","Set a state-machine parameter.",true),
        Api("Animation","SetRootMotion","Animation.SetRootMotion(entity, enabled)","Choose whether the clip drives entity position.",true),
        Api("Scene","LoadByBuildIndex","Scene.LoadByBuildIndex(index)","Queue scene transition.",true), Api("Scene","LoadByName","Scene.LoadByName(name)","Queue scene transition.",true),
        Api("Save","SetBool","Save.SetBool(key, value)","Set boolean."), Api("Save","GetBool","Save.GetBool(key, default) -> bool","Read boolean."),
        Api("Save","SetNumber","Save.SetNumber(key, value)","Set number."), Api("Save","GetNumber","Save.GetNumber(key, default) -> number","Read number."),
        Api("Save","SetString","Save.SetString(key, value)","Set string."), Api("Save","GetString","Save.GetString(key, default) -> string","Read string."),
        Api("Save","WriteSlot","Save.WriteSlot(name) -> bool","Write save slot."), Api("Save","LoadSlot","Save.LoadSlot(name) -> bool","Load save slot."),
        Api("Dialogue","GetEntryCount","Dialogue.GetEntryCount(entity) -> integer","Read entry count."),
        Api("Dialogue","GetEntryByIndex","Dialogue.GetEntryByIndex(entity, index) -> id, text","Read ordered entry."),
        Api("Dialogue","GetEntryText","Dialogue.GetEntryText(entity, id) -> string","Read entry text."),
        Api("Input","Pressed","Input.Pressed(action) -> bool","Query pressed.",true), Api("Input","Held","Input.Held(action) -> bool","Query held.",true),
        Api("Input","Released","Input.Released(action) -> bool","Query released.",true), Api("Input","MouseDX","Input.MouseDX() -> number","Read mouse delta X."),
        Api("Input","MouseDY","Input.MouseDY() -> number","Read mouse delta Y."), Api("Input","MoveForward","Input.MoveForward() -> number","Read forward axis."),
        Api("Input","MoveRight","Input.MoveRight() -> number","Read right axis."), Api("Input","JumpPressed","Input.JumpPressed() -> bool","Read jump."),
        Api("Input","ToggleCameraPressed","Input.ToggleCameraPressed() -> bool","Read camera toggle."),
        Api("Graph","Publish","Graph.Publish(name, payload)","Publish an event to visual graphs.",true,2),
        Api("Engine","ApiVersion","Engine.ApiVersion() -> integer","Return shared API version.",false,2)
    };

    bool OpenOutput(const std::filesystem::path& path, std::ofstream& file)
    {
        std::error_code ec;
        if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path(), ec);
        file.open(path, std::ios::binary | std::ios::trunc);
        return file.is_open();
    }
}

const std::vector<ScriptApiFunctionMetadata>& ScriptApiRegistry::Functions() { return kFunctions; }
const ScriptApiFunctionMetadata* ScriptApiRegistry::Find(const std::string& name)
{
    const auto found = std::find_if(kFunctions.begin(), kFunctions.end(), [&name](const Function& function) { return function.QualifiedName() == name; });
    return found == kFunctions.end() ? nullptr : &*found;
}
std::vector<const ScriptApiFunctionMetadata*> ScriptApiRegistry::GraphCallableFunctions()
{
    std::vector<const ScriptApiFunctionMetadata*> result;
    for (const auto& function : kFunctions) if (function.graphCallable && function.versionDeprecated == 0) result.push_back(&function);
    return result;
}
bool ScriptApiRegistry::GenerateDocumentation(const std::filesystem::path& path, const std::vector<ComponentMetadata>& components)
{
    std::ofstream file; if (!OpenOutput(path, file)) return false;
    file << "# MiniEngine Lua API v" << CurrentVersion << "\n\nGenerated from runtime registration metadata. Do not edit by hand.\n\n";
    std::string module;
    for (const auto& function : kFunctions)
    {
        if (module != function.module) { module = function.module; file << "## " << module << "\n\n"; }
        file << "- `" << function.signature << "` — " << function.description << (function.graphCallable ? " GraphCallable." : "") << "\n";
    }
    file << "\n## Reflected components\n\n";
    for (const auto& component : components) if (component.scriptExposed)
    {
        file << "### " << component.displayName << "\n\n";
        for (const auto& field : component.fields) if (field.luaReadable || field.luaWritable)
            file << "- `" << field.name << "` (stable field " << field.id << ")\n";
    }
    return file.good();
}
bool ScriptApiRegistry::GenerateLanguageServerStub(const std::filesystem::path& path, const std::vector<ComponentMetadata>& components)
{
    std::ofstream file; if (!OpenOutput(path, file)) return false;
    file << "---@meta MiniEngine\n---@class EntityRef\n---@field id integer\n---@field generation integer\n\n";
    std::map<std::string, std::vector<const Function*>> modules;
    for (const auto& function : kFunctions) modules[function.module].push_back(&function);
    for (const auto& [module, functions] : modules)
    {
        file << "---@class MiniEngine." << module << "\n" << module << " = {}\n";
        for (const auto* function : functions) file << "---" << function->description << "\nfunction " << module << "." << function->name << "(...) end\n";
        file << "\n";
    }
    for (const auto& component : components) if (component.scriptExposed)
    {
        file << "---@class " << component.displayName << "\n";
        for (const auto& field : component.fields) if (field.luaReadable || field.luaWritable) file << "---@field " << field.name << " any\n";
        file << "\n";
    }
    return file.good();
}
