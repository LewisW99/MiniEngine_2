function OnStart()
    State = State or { portals = 0 }
    print("Runtime gameplay acceptance player started")
end

function OnTriggerEnter(other)
    State.portals = State.portals + 1
    Event.Publish("AcceptancePortalEntered", tostring(State.portals))
end
