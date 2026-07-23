-- MiniEngine beta template: trigger interactable
local playerInside = false
local used = false

function OnTriggerEnter(self, other)
    if Entity.GetTag(other) == "Player" then
        playerInside = true
        print("Press Interact")
    end
end

function OnTriggerExit(self, other)
    if Entity.GetTag(other) == "Player" then
        playerInside = false
    end
end

function OnUpdate(self, dt)
    Transform.Rotate(self, 0, 35 * dt, 0)

    if used or not playerInside then
        return
    end

    if Input.Pressed("Interact") then
        used = true
        Save.SetBool("tutorial_interactable_used", true)
        Save.WriteSlot("slot1")
        print("Interaction saved")
    end
end
