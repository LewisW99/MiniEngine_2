-- MiniEngine beta template: player controller
local speed = 4.5

function OnStart(self)
    Entity.SetTag(self, "Player")
    print("Player controller ready")
end

function OnUpdate(self, dt)
    local x = Input.MoveRight()
    local z = Input.MoveForward()

    if x ~= 0 or z ~= 0 then
        Transform.Translate(self, x * speed * dt, 0, z * speed * dt)
    end

    if Input.JumpPressed() and Entity.HasComponent(self, "Physics") then
        Physics.AddImpulse(self, 0, 4, 0)
    end
end
