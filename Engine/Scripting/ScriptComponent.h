#pragma once
#include <string>

enum class ScriptLogicMode
{
    Lua = 0,
    Visual
};

struct ScriptComponent
{
    std::string ScriptPath;
    ScriptLogicMode LogicMode = ScriptLogicMode::Lua;
    std::string VisualGraphPath;
    bool UseOnStart = true;
    bool UseOnUpdate = true;
    bool UseOnCollision = true;
    bool UseOnTrigger = true;
    bool UseOnInput = true;
    bool UseOnSceneLoaded = true;

    int OnStart = -1;
    int OnUpdate = -1;
    int OnDestroy = -1;
    int OnTriggerEnter = -1;
    int OnTriggerStay = -1;
    int OnTriggerExit = -1;
    int Environment = -1;

    bool Enabled = true;
    bool Started = false;
    bool HasError = false;
    std::string LastError;
    std::string LastErrorFunction;
    int LastErrorLine = -1;
};
