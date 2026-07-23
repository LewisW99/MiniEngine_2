local used = false

function OnStart(self)
    used = Save.GetBool("retropsx_sample_used", false)
end

function OnUpdate(self, dt)
    Transform.Rotate(self, 0, 40 * dt, 0)

    if used then
        return
    end

    if Input.Pressed("Interact") then
        used = true
        Save.SetBool("retropsx_sample_used", true)
        Save.WriteSlot("slot1")
        Audio.Play(self)
        print("Retro PSX sample collected and progress saved")
    end
end
