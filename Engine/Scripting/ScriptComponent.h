#pragma once
#include "../ECS/Entity.h"
#include <string>

enum class ScriptLogicMode { Lua = 0, Visual };
enum class ScriptPackageMode { Source = 0, Bytecode };

struct ScriptComponent
{
    std::string ScriptPath;
    ScriptLogicMode LogicMode = ScriptLogicMode::Lua;
    ScriptPackageMode PackageMode = ScriptPackageMode::Source;
    std::string VisualGraphPath;
    bool UseOnCreate = true;
    bool UseOnEnable = true;
    bool UseOnStart = true;
    bool UseOnUpdate = true;
    bool UseOnFixedUpdate = true;
    bool UseOnDisable = true;
    bool UseOnDestroy = true;
    bool UseOnCollision = true;
    bool UseOnTrigger = true;
    bool UseOnInput = true;
    bool UseOnEvent = true;
    bool UseOnSceneLoaded = true;
    bool PreserveStateOnReload = true;

    int OnCreate = -1;
    int OnEnable = -1;
    int OnStart = -1;
    int OnUpdate = -1;
    int OnFixedUpdate = -1;
    int OnDisable = -1;
    int OnDestroy = -1;
    int OnCollisionEnter = -1;
    int OnCollisionStay = -1;
    int OnCollisionExit = -1;
    int OnTriggerEnter = -1;
    int OnTriggerStay = -1;
    int OnTriggerExit = -1;
    int OnInput = -1;
    int OnEvent = -1;
    int Environment = -1;

    Entity Owner{};
    bool Enabled = true;
    bool Created = false;
    bool EnableNotified = false;
    bool Started = false;
    bool HasError = false;
    std::string LastError;
    std::string LastErrorFunction;
    int LastErrorLine = -1;
};
