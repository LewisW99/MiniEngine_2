-- MiniEngine beta template: runtime UI prompt callbacks
local promptVisible = true

function OnStart(self)
    print("Runtime UI prompt ready")
end

function OnUpdate(self, dt)
    if Input.Pressed("Interact") then
        promptVisible = not promptVisible
        print(promptVisible and "Prompt visible" or "Prompt hidden")
    end
end

function OnPlayButtonClicked(self, buildIndex)
    Scene.LoadByBuildIndex(buildIndex or 0)
end

function OnSceneButtonClicked(self, sceneName)
    Scene.LoadByName(sceneName or "Main")
end
