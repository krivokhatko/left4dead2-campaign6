// A second loopback client keeps the campaign running while the host is
// a spectator. Do not use sb_takecontrol to fake either half of going idle.
::c6Host <- GetListenServerHost();
::c6Models <- {};
::c6After <- function(delay,code) {
    DoEntFire("!self","RunScriptCode",code,delay,null,c6Host);
};
::c6Check <- function(id,idle) {
    local p = null, mask = 0, humans = 0, owner = null;
    while (p = Entities.FindByClassname(p,"player")) {
        if (NetProps.GetPropInt(p,"m_iTeamNum") != 2) continue;
        local who = NetProps.GetPropInt(p,"m_survivorCharacter");
        if (mask & (1 << who)) throw "Repeated character";
        mask = mask | (1 << who);
        if (!IsPlayerABot(p)) ++humans;
        if (id == -1) {
            p.SetHealth(80+who);
            c6Models[who] <- p.GetModelName();
        } else if (p.GetHealth() != 80+who || p.GetModelName() != c6Models[who])
            throw "Wrong model or health";
        if (who == id) owner = p;
    }
    if (mask != 0xaf || humans != (idle ? 1 : 2)) throw "Wrong idle roster";
    if (idle) {
        if (NetProps.GetPropInt(c6Host,"m_iTeamNum") != 1 || !IsPlayerABot(owner) ||
            GetPlayerFromUserID(NetProps.GetPropInt(owner,"m_humanSpectatorUserID")) != c6Host)
            throw "Wrong idle owner";
    } else if (id != -1 && owner != c6Host) throw "Wrong returning player";
};
::c6Idle <- function(id) {
    c6Check(id,false);
    SendToConsole("go_away_from_keyboard");
    // Stay idle beyond the last automatic join attempt (22 host polls).
    c6After(7,"c6Return("+id+")");
};
::c6Return <- function(id) {
    c6Check(id,true);
    printl("C6 idle " + id + ": OK");
    SendToConsole("spec_next");
    c6After(2,"c6Returned("+id+")");
};
::c6Returned <- function(id) {
    c6Check(id,false);
    printl("C6 return " + id + ": OK");
    if (id == 5) {
        SendToConsole("sb_takecontrol Louis");
        c6After(3,"c6Idle(7)");
    } else {
        SendToConsole("ss_enable 0");
        SendToConsole("quit");
    }
};
c6Check(-1,false);
SendToConsole("sb_takecontrol Zoey");
c6After(3,"c6Idle(5)");
