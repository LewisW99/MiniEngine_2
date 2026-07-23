-- MiniEngine beta template: save/load checkpoint
local slot = "slot1"
local saveCount = 0

function OnStart(self)
    Save.LoadSlot(slot)
    saveCount = Save.GetNumber("save_count", 0)
    print("Loaded save_count=" .. tostring(saveCount))
end

function OnUpdate(self, dt)
    Transform.Rotate(self, 0, 45 * dt, 0)

    if Input.Pressed("Interact") then
        saveCount = saveCount + 1
        Save.SetNumber("save_count", saveCount)
        Save.SetString("last_checkpoint", "tutorial_checkpoint")

        if Save.WriteSlot(slot) then
            print("Saved checkpoint to " .. slot)
        end
    end
end
