#include "../src/plugin/campaign.hpp"
#include "../src/plugin/finale.hpp"
#include "../src/plugin/layout.hpp"
#include "../src/plugin/invite.hpp"
#include "../src/plugin/survivors.hpp"
#include "../src/plugin/defib.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace campaign;

static int additions(Fill& fill, Roster r, int polls = 100, int capacity = 6) {
    int n = 0;
    for (int i = 0; i < polls; ++i) if (fill.poll(r, capacity)) ++n;
    return n;
}
static void testCharacters() {
    assert(castFor("c6m1_riverbank") == Cast::Passing);
    assert(castFor("c6m3_port") == Cast::Passing);
    assert(castFor("c13m4_cutthroatcreek") == Cast::Sequel);
    assert(castFor("c14m2_lighthouse") == Cast::Original);
    assert(castFor("c8m1_apartment") == Cast::Original);
    Roster four;
    for (int i=0; i<4; ++i) four.player(i != 0, 2, i == 1, i);
    four.player(true, 4, false, 5); // scripted NPC, not a playable slot
    assert(four.characters == 0x0f && !four.repeated);
    auto changing = four;
    changing.player(true,2,false,8); // no identity yet
    Fill deferred;
    assert(!additions(deferred,changing));
    for (auto cast : {Cast::Original, Cast::Sequel, Cast::Passing}) {
        auto r = four;
        auto fifth = choose(r,cast);
        r.player(true,2,true,fifth.id); // even a dead bot owns its ID
        auto sixth = choose(r,cast);
        r.player(true,2,false,sixth.id);
        if (cast == Cast::Passing) {
            assert(fifth.id == 1 && sixth.id == 3 && r.characters == 0x0f);
            assert(!std::strcmp(fifth.name,"Rochelle") && !std::strcmp(sixth.name,"Ellis"));
        } else {
            assert(fifth.id == 5 && sixth.id == 7 && r.characters == 0xaf && !r.repeated);
            assert(!std::strcmp(fifth.name,"Zoey") && !std::strcmp(sixth.name,"Louis"));
        }
        r = four;
        r.player(false,2,false,sixth.id);
        assert(choose(r,cast).id == fifth.id); // slot five left, not six
    }
    Roster gap;
    for (int i : {0,1,3,5,7}) gap.player(false,2,false,i);
    assert(!std::strcmp(choose(gap,Cast::Original).name,"Louis"));
    assert(!std::strcmp(choose(gap,Cast::Sequel).name,"Coach"));
    // ID comes from the outgoing survivor, not the incoming slot's old
    // model. IDs are relative to the cast, and not all actors are playable.
    for (auto cast : {Cast::Original, Cast::Sequel, Cast::Passing}) {
        for (int i=-1; i<=8; ++i) {
            const auto who = identity(cast,i);
            if ((i >= 0 && i < 4) || (cast != Cast::Passing && (i == 5 || i == 7)))
                assert(who.id == i && who.model && who.name);
            else assert(!who.model && !who.name);
        }
    }
    assert(!std::strcmp(identity(Cast::Original,1).model,identity(Cast::Sequel,5).model));
    assert(!std::strcmp(identity(Cast::Original,2).model,identity(Cast::Sequel,7).model));
    assert(!std::strcmp(identity(Cast::Passing,1).name,"Rochelle"));
}
static void testDefib() {
    using namespace campaign6;
    assert(revivalKey(Cast::Sequel,5) == -1);
    assert(revivalKey(Cast::Original,1) == -1);
    assert(revivalKey(Cast::Original,5) == 1);
    assert(revivalKey(Cast::Original,7) == 2);
    assert(revivalKey(Cast::Passing,1) == 1);
    assert(revivalKey(Cast::Passing,3) == 3);
    assert(revivalKey(Cast::Passing,5) == -1);
    for (auto cast : {Cast::Original,Cast::Passing}) {
        for (int id : {1,3,5,7}) {
            const int key = revivalKey(cast,id);
            if (key == -1) continue;
            int other = key, target = id, untouched = 0;
            {
                RevivalLookup action;
                action.select(&other,false,key,id);
                action.select(&target,true,key,id);
                action.select(&untouched,false,key,id);
                assert(target == key && other != key && untouched == 0);
                if (cast == Cast::Passing) assert(other < 5);
            }
            assert(other == key && target == id);
        }
    }
}
static void testRescueGroups() {
    finale::Occupants cabin;
    for (int seat : {0,1,2,3}) cabin.record(seat,nullptr);
    assert(!cabin.canMove(4,6));
    cabin.record(1,nullptr);
    assert(cabin.canMove(5,5) && !cabin.canMove(6,6));
    cabin.record(3,nullptr);
    assert(cabin.canMove(6,6) && !cabin.canMove(6,5));
    finale::Occupants full;
    for (int seat : {1,1,2,3,4,5}) full.record(seat,nullptr);
    assert(full.canMove(6,6) && !(full.taken & 1)); // both extras already in use
    finale::Occupants truck;
    for (int seat : {0,1,-1,-1,2,3}) truck.record(seat,nullptr);
    assert(truck.canMove(6,6) && truck.misplaced == 2 && truck.taken == 15);
    assert(!truck.canMove(5,6)); // escape count doesn't agree with assignments
    finale::Group stock;
    for (int i=0; i<3; ++i) stock.original(nullptr);
    auto incomplete = stock;
    incomplete.extra("5");
    assert(incomplete.count() == 4 && !incomplete.needsSeats(6));
    stock.original(nullptr);
    assert(stock.needsSeats(5) && stock.needsSeats(6) && !stock.needsSeats(3));
    for (auto order : {"5","6"}) {
        auto group = stock;
        group.extra(order);
        assert(group.needsSeats(6) && !group.needsSeats(5));
        assert(group.fifth == (*order == '5') && group.sixth == (*order == '6'));
        auto duplicate = group;
        duplicate.extra(order);
        assert(!duplicate.needsSeats(6) && duplicate.count() == -1);
        group.extra(group.fifth ? "6" : "5");
        assert(group.count() == 6 && !group.needsSeats(6));
    }
    auto unknown = stock;
    unknown.extra("");
    assert(!unknown.needsSeats(6));
    stock.original(nullptr);
    assert(!stock.needsSeats(6));
}
static void testHud() {
    hud::Team team;
    for (int id : {1,3,7,8}) team.add(id);
    assert(!team.bindings({1,3,7,8}).extra[0]);
    assert((team.bindings({1,3,7,5}).extra == std::array<int,2>{8,0}));
    assert((team.unlisted(2,{1,3,7,8}) == std::array<int,2>{2,0}));
    team.add(32);
    assert((team.unlisted(2,{1,3,7,8}) == std::array<int,2>{2,32}));
    assert((team.unlisted(0,{1,3,7,8}) == std::array<int,2>{0,0}));
    assert((team.unlisted(32,{1,3,7,8}) == std::array<int,2>{0,0}));
    assert((team.bindings({1,8,3,-1}).extra == std::array<int,2>{7,32}));
    assert(team.bindings({8,32,1,7}).extra[0] == 3);
    assert(team.bindings({8,3,1,7}).extra[0] == 32);
    for (int stale : {8,0,2,33}) {
        const auto rows = team.bindings({8,stale,3,1});
        assert((rows.stock == std::array<int,4>{8,0,3,1}));
        assert((rows.extra == std::array<int,2>{7,32}));
    }
    assert(!team.bindings({8,0,3,0}).extra[0]);
    hud::Team guest;
    for (int id : {2,3,4,6,7}) guest.add(id);
    // On Linux SRCDS, taking Zoey left slot 5 on the guest HUD.
    const auto swap = guest.bindings({7,3,4,5});
    assert((swap.stock == std::array<int,4>{7,3,4,0}));
    assert((swap.extra == std::array<int,2>{2,6}));
    assert((guest.bindings({7,3,4,2}).extra == std::array<int,2>{6,0}));
    assert(hud::layout(800,600,4).columns == 2);
    assert(hud::layout(1280,800,5).columns == 3);
    assert(hud::layout(1280,800,4).columns == 4);
    assert(hud::layout(1920,1080,5).columns == 5);
    for (int n : {4,5}) for (int h : {480,600,720,768,900,1080,1440,2160}) {
        for (int w : {h*5/4,h*4/3,h*16/10,h*16/9,h*21/9}) {
            auto g = hud::layout(w,h,n);
            for (int i = 0; i < n; ++i) {
                assert(g.y(i) + g.lift(n) >= 0);
                assert(g.x(i) + g.px(134) <= w - g.px(130));
                for (int j = 0; j < i; ++j)
                    assert(g.y(i) + g.px(68) <= g.y(j) || g.x(j) + g.px(134) <= g.x(i));
            }
        }
    }
}
int main() {
    Invite invite;
    assert(!invite.accepts("") && !invite.arm(nullptr) && !invite.arm("") && !invite.arm("1234"));
    assert(!invite.arm("0123456789abcdefg123") && !invite.arm("123456789012345678901"));
    assert(invite.arm("0123456789abcdef0123") && invite.accepts("0123456789abcdef0123"));
    assert(!invite.accepts(nullptr) && !invite.accepts("0123456789abcdef0124"));
    assert(!invite.accepts("0123456789abcdef") && !invite.accepts("0123456789abcdef01234"));
    assert(invite.arm("0123456789abcdef") && invite.accepts("0123456789abcdef"));
    testHud();
    testDefib();
    testCharacters();
    testRescueGroups();
    for (int capacity : {3,5,6}) {
        for (int n = 0; n <= 18; ++n) {
            assert(checkpointCount(n, capacity, false) == n);
            assert((checkpointCount(n, capacity, true) < vanilla) == (n < capacity));
        }
    }
    assert(parsePlayers(L"3") == 3 && parsePlayers(L"5") == 5 && parsePlayers(L"6") == 6);
    assert(!parsePlayers(nullptr));
    for (auto v : {L"4",L"7",L"5x",L"",L"-insecure"}) assert(!parsePlayers(v));
    Fill trio;
    for (int humans = 1; humans <= 3; ++humans)
        assert(!additions(trio, {humans,3,3-humans,3},100,3));
    Fill five;
    assert(additions(five, {1,4,3,4},6,5) == 1);
    for (int humans = 1; humans <= 5; ++humans)
        assert(!additions(five, {humans,5,5-humans,4},100,5));
    assert(supported("coop"));
    for (auto m : {"versus", "survival", "", "coop_extra"}) assert(!supported(m));
    assert(!supported(nullptr));
    assert(!remotePlayer(false,1,false));
    assert(remotePlayer(true,1,false));
    assert(remotePlayer(false,2,false));
    assert(!remotePlayer(true,1,true) && !remotePlayer(true,2,true));
    Fill empty;
    assert(!additions(empty,{0,0,0,0}));
    assert(!additions(empty,{0,4,4,4}));
    assert(!additions(empty,{1,4,4,4})); // only spectator, no takeover yet
    assert(additions(empty,{1,4,3,4},6) == 1);
    Roster r;
    r.player(false, 1, false);
    r.player(true, 3, false);
    r.player(false, 2, false, 0);
    r.player(true, 2, true, 1);
    assert((r == Roster{2,2,1,1,0,3}));
    r.player(true, 2, false, 2);
    assert((r == Roster{2,3,2,2,1,7}));
    assert(!(r == Roster{2,3,2,2,2,7}));
    Fill f;
    assert(!additions(f, {0,4,4,4}));
    assert(!additions(f, {1,3,2,3}));
    assert(!additions(f, {1,4,3,0}));
    assert(!additions(f, {1,4,3,4},1));
    assert(f.poll({1,4,3,4},6));
    assert(!additions(f, {1,5,4,5},1));
    assert(f.poll({1,5,4,5},6));
    for (int humans = 1; humans <= 6; ++humans)
        assert(!additions(f, {humans,6,6-humans,4}));
    assert(!additions(f, {6,7,1,7}));
    assert(additions(f, {5,5,0,5}) == 3);
    assert(!additions(f, {5,5,0,0}));
    assert(!additions(f, {5,5,0,5},5));
    assert(additions(f, {5,5,0,5},1) == 1);
    Fill swapped;
    assert(!swapped.poll({1,5,4,5,4,0x2f},6));
    assert(!swapped.poll({1,5,4,5,4,0x8f},6)); // another identity, not yet stable
    assert(swapped.poll({1,5,4,5,4,0x8f},6));
    Fill delayed;
    assert(!additions(delayed,{1,4,3,3},5));
    assert(additions(delayed,{1,4,3,3},1) == 1);
    assert(!additions(delayed,{1,4,3,3},5));
    Fill raced;
    assert(!additions(raced,{1,4,3,4},1));
    assert(!additions(raced,{1,6,5,6})); // filled by the Director before the next sample
    assert(!additions(raced,{1,5,4,5},5)); // a later drop is not fresh startup
    Arrival guest;
    Roster dead{6,6,1,5,0}, live{6,6,1,6,1};
    for (int i = 0; i < 50; ++i) assert(!guest.poll(9,1,{}));
    for (int i = 0; i < 7; ++i) assert(!guest.poll(9,1,dead));
    assert(!guest.poll(9,1,dead,false)); // another guest got this tick
    assert(!std::strcmp(guest.poll(9,1,dead), "jointeam 2"));
    for (int i = 0; i < 5; ++i) assert(!guest.poll(9,1,dead));
    assert(!std::strcmp(guest.poll(9,1,dead), "spec_next"));
    for (int i = 0; i < 7; ++i) assert(!guest.poll(9,1,dead));
    assert(!std::strcmp(guest.poll(9,1,dead), "spec_next"));
    for (int i = 0; i < 50; ++i) assert(!guest.poll(9,1,dead));
    for (int i = 0; i < 7; ++i) assert(!guest.poll(9,1,live));
    assert(!std::strcmp(guest.poll(9,1,live), "jointeam 2"));
    assert(!guest.poll(9,2,live));
    for (int i = 0; i < 50; ++i) assert(!guest.poll(9,1,i%2 ? dead : live));
    for (int i = 0; i < 7; ++i) assert(!guest.poll(11,0,live));
    assert(guest.poll(11,0,live));
    using finale::groupFor;
    using finale::matches;
    assert(!matches(groupFor("c1m1_hotel"), "", ""));
    assert(matches(groupFor("c8m5_rooftop"), "helicopter_survivor_pos1", ""));
    assert(!matches(groupFor("c9m2_lots"), "", ""));
    assert(matches(groupFor("c9m2_lots"), "truck_teleports", ""));
    assert(!matches(groupFor("c9m2_lots"), "survival_start", "survival"));
    assert(matches(groupFor("c14m2_lighthouse"), "", "coop"));
    assert(!matches(groupFor("c14m2_lighthouse"), "", "scavenge"));
    assert(!matches(groupFor("c6m3_port"), "zoey_station", ""));
    const finale::Point line[] = {{0,0,0},{4,0,0},{6,0,0},{2,0,0}};
    const finale::Point box[] = {{0,0,0},{4,2,0},{0,2,0},{4,0,0}};
    assert(finale::partner(line) == 3);
    assert(finale::partner(box) == 2);
    assert(box[0].midpoint(box[2]).y == 1);
    std::puts("Campaign6 roster, mode, finale and HUD tests passed.");
}
