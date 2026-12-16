// Dead Center, one local player and five bots. Mark health by identity
// before swapping; verify both participants immediately and after settling.
if (!("c6Step" in getroottable())) ::c6Step <- 0;
++::c6Step;
local models = ["gambler", "producer", "coach", "mechanic", null, "teenangst", null, "manager"];
local mask = 0, human = -1, p = null;
while ((p = Entities.FindByClassname(p, "player")) != null) {
    if (NetProps.GetPropInt(p, "m_iTeamNum") != 2) continue;
    local id = NetProps.GetPropInt(p, "m_survivorCharacter");
    if (id < 0 || id >= models.len() || !models[id] || (mask & (1 << id)))
        throw "Invalid or repeated survivor ID: " + id;
    mask = mask | (1 << id);
    if (!IsPlayerABot(p)) human = id;
    if (p.GetModelName() != "models/survivors/survivor_" + models[id] + ".mdl")
        throw "Wrong model for ID " + id;
    if (::c6Step == 1) p.SetHealth(80 + id);
    else if (p.GetHealth() != 80 + id) throw "Wrong health for ID " + id;
}
if (mask != 0xaf || human < 0 || (::c6Step == 2 && human != 5) || (::c6Step >= 3 && human != 7))
    throw "Wrong survivor roster or takeover";
printl("C6 handoff " + ::c6Step + ": OK");
