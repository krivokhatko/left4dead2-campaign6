// Local loopback only. Use real death models, item actions, the entire-team
// rescue trigger, the map's outro and finale_win. Skip combat, not departure.
::c6Map <- Director.GetMapName();
::c6Port <- c6Map == "c6m3_port";
::c6Truck <- c6Map == "c9m2_lots";
::c6Medic <- GetListenServerHost();
::c6Team <- [];
::c6Victims <- [];
::c6Revived <- 0;
::c6Escaping <- false;
::c6Leaving <- false;
::c6Seats <- false;
::c6Id <- function(p) { return NetProps.GetPropInt(p,"m_survivorCharacter"); };
::c6After <- function(delay,code) {
    DoEntFire("!self","RunScriptCode",code,delay,null,c6Medic);
};
::c6Setup <- function() {
    local p = null;
    while (p = Entities.FindByClassname(p,"player")) {
        if (NetProps.GetPropInt(p,"m_iTeamNum") != 2) continue;
        c6Team.append({player=p,id=c6Id(p),model=p.GetModelName()});
    }
    if (c6Team.len() != 6) throw "Need all six survivors";
    if (c6Truck) { c6Finale(); return; }
    // Simultaneous deaths. On The Passing target the higher-index bot
    // first; the stock lookup mistakenly returns the first one twice.
    if (c6Port) {
        local repeated = c6Id(c6Medic) == 1 ? 3 : 1;
        foreach (s in c6Team) if (s.id == repeated) c6Victims.append(s.player);
        c6Victims.sort(function(a,b) { return b.GetEntityIndex()-a.GetEntityIndex(); });
    } else {
        foreach (id in [5,7]) foreach (s in c6Team) if (s.id == id) c6Victims.append(s.player);
    }
    if (c6Victims.len() != 2) throw "Missing pair";
    foreach (i,p in c6Victims) {
        if (!IsPlayerABot(p)) throw "Expected a bot";
        p.SetOrigin(c6Spot(i));
        NetProps.SetPropInt(p,"m_currentReviveCount",2);
        p.TakeDamage(300,0,null);
    }
    c6After(7,"c6Approach()");
};
::c6Spot <- function(i) {
    if (c6Port) return i ? Vector(-2340,-399,-254) : Vector(-2340,-530,-254);
    return i ? Vector(5450,8300,5540) : Vector(5450,8410,5540);
};
::c6Approach <- function() {
    // The two corpses must not have snapped to the other player's origin.
    local target = c6Spot(c6Revived), body = null, found = 0;
    while (body = Entities.FindByClassname(body,"survivor_death_model"))
        if ((body.GetOrigin() - target).Length() < 12) ++found;
    if (found != 1 || !c6Victims[c6Revived].IsDead()) throw "Body not at the death site";
    c6Medic.SetOrigin(target - Vector(50,0,0));
    SendToConsole("give defibrillator");
    SendToConsole("setang 50 0 0");
    c6After(0.4,"SendToConsole(\"use weapon_defibrillator\")");
    c6After(1.3,"c6Use()");
};
::c6Use <- function() {
    if (c6Medic.GetActiveWeapon().GetClassname() != "weapon_defibrillator") throw "Not holding defib";
    SendToConsole("+attack");
    c6After(3.6,"SendToConsole(\"-attack\")");
};
::c6Check <- function() {
    foreach (s in c6Team) {
        local p = s.player;
        local dead = c6Revived == 1 && p == c6Victims[1];
        if (p.IsDead() != dead || c6Id(p) != s.id || p.GetModelName() != s.model)
            throw "Wrong teammate revived or changed identity";
    }
    printl("C6 defib " + c6Revived + ": OK");
    if (c6Revived == 1) c6Approach();
    else c6Finale();
};
::c6Finale <- function() {
    SendToConsole("god 1");
    SendToConsole("warp_all_survivors_to_finale");
    if (c6Port) {
        EntFire("l4d1_survivors_relay","Trigger");
        EntFire("trigger_finale","ForceFinaleStart","",0.5);
        EntFire("relay_car_ready","Trigger","",1);
        c6After(5,"c6Board()");
    } else {
        local radio = c6Truck ? "finale_lever" : "radio";
        if (c6Truck) EntFire("finale_elevator","Open");
        EntFire(radio,"Enable");
        EntFire(radio,"ForceFinaleStart","",0.5);
        c6After(2,"c6Advance()");
    }
};
::c6Advance <- function() {
    if (c6Escaping) return;
    Director.ForceNextStage();
    c6After(1,"c6Advance()");
};
::c6Board <- function() {
    local trigger = c6Truck ? "escape_vehicle_trigger" : c6Port ? "trigger_escape" : "chopper_trigger_continue";
    local pos = Entities.FindByName(null,trigger).GetOrigin();
    foreach (i,s in c6Team) s.player.SetOrigin(pos+Vector((i%3-1)*22,(i/3-0.5)*24,-15));
};
::c6Passengers <- function() {
    local seats = {}, extras = 0;
    local prefix = c6Truck ? "truck_teleports" : c6Port ? "train_survivor_pos" : "helicopter_survivor_pos";
    foreach (s in c6Team) {
        local seat = s.player.GetMoveParent();
        if (s.player.IsDead() || !seat || seat.GetClassname() != "info_survivor_position")
            throw "Passenger not on vehicle";
        if (seat.GetName() == "campaign6_rescue") ++extras;
        else if (seat.GetName().find(prefix) != 0) throw "Wrong group: " + seat.GetName() + " at " + seat.GetOrigin();
        seats[seat.GetEntityIndex()] <- true;
    }
    if (seats.len() != 6 || extras != 2) throw "Overlapping passengers";
    if (c6Port) {
        foreach (name in ["!francis","!louis","!zoey"]) {
            local actor = Entities.FindByName(null,name);
            if (!actor || NetProps.GetPropInt(actor,"m_iTeamNum") != 4 ||
                actor.GetMoveParent().GetName() != name.slice(1)+"_outro") throw "Wrong scripted actor";
        }
    }
    ::c6Seats = true;
    printl("C6 passengers: six distinct rescue positions");
};
::c6Events <- {
    function OnGameEvent_defibrillator_begin(t) {
        if (GetPlayerFromUserID(t.subject) != c6Victims[c6Revived]) throw "Wrong defib subject";
        printl("C6 defib target " + (c6Revived+1) + ": OK");
    }
    function OnGameEvent_defibrillator_used(t) {
        SendToConsole("-attack");
        if (GetPlayerFromUserID(t.subject) != c6Victims[c6Revived]) throw "Wrong revive subject";
        ++::c6Revived;
        c6After(4,"c6Check()");
    }
    function OnGameEvent_finale_start(t) { printl("C6 finale: started"); }
    function OnGameEvent_finale_escape_start(t) {
        ::c6Escaping = true;
        printl("C6 finale: escape phase");
    }
    function OnGameEvent_finale_vehicle_ready(t) {
        printl("C6 finale: vehicle ready");
        if (!c6Port) c6After(1,"c6Board()");
    }
    function OnGameEvent_finale_vehicle_leaving(t) {
        if (t.survivorcount != 6) throw "Left a teammate behind";
        ::c6Leaving = true;
        printl("C6 finale: six escaped");
        c6After(1,"c6Passengers()");
    }
    function OnGameEvent_finale_win(t) {
        if (!c6Leaving || !c6Seats || t.map_name != c6Map) throw "Incomplete evacuation";
        printl("C6 finale: won " + c6Map);
        c6After(1,"SendToConsole(\"quit\")");
    }
};
__CollectGameEventCallbacks(c6Events);
c6Setup();
