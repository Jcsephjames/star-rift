#pragma once
#include "fusionMounts.hpp"
#include <raylib.h>
#include <cmath>

namespace passives {
enum class View { Select, Deck, Flight };

struct Effect {
    const char *title, *first, *second;
};
struct Faction {
    const char *name, *passive, *station;
    Color colour;
    int size, hulls[6];
    const char *summary[2];
    Effect effects[3];
};

// The Flight Deck lists the playable berths in a different order from the save IDs.
// This is a proposed Rift Fight ruleset, independent of the live run modifiers.
constexpr Faction factions[] = {
    {"The Relay","Perfect Execution","RESCUE DEPOT",{122,233,211,255},6,{0,1,4,5,8,13},
     {"Tailshots restore boost. Avoid hull","damage to power up your weapons."},
     {{"Tailshots","+25 boost when your lasers hit an","enemy from behind."},
      {"Dodge recovery","Recover 25% sooner after a dodge.",""},
      {"Clean flight","After 8 s without hull damage, deal 15%","more weapon damage until your hull is hit."}}},
    {"The Foundry","Heavy Industry","IRONWORKS",{255,176,115,255},4,{2,3,6,7},
     {"Hit harder with rams and explosives.","Take less damage at close range."},
     {{"Ramming","+20% damage when you ram an enemy.",""},
      {"Explosives","+15% damage from your bombs,","missiles and mines."},
      {"Close armour","Take 15% less damage from enemies","within 150 m of your ship."}}},
    {"The Outcasts","Waste Nothing","BREAKERS' YARD",{255,119,155,255},4,{9,10,11,12},
     {"Collect more scrap, recharge gear","and steal a captain's technology."},
     {{"Salvage","Collect 15% more scrap from each pickup.",""},
      {"Quick recharge","Each scrap pickup cuts 0.5 s from your","longest equipment cooldown."},
      {"Captured technology","Defeat the wave 5 wing leader to steal","one use of the rival captain's equipment."}}}
};
struct Hull {
    const char *role, *description;
    int ratings[3];
};
// Ship information here refers only to existing hardware. It changes with the
// current berth. The faction panel stays the same when browsing that fleet.
constexpr Hull hulls[] = {
    {"Rescue interceptor","While boosting, block 50% of incoming laser damage (up to 4 per hit).",{6,6,8}},
    {"Long-range escort","Launches with a Bomb Bay and two bombs.",{7,5,6}},
    {"Picket fighter","Twin guns flank a compact central cockpit.",{5,7,8}},
    {"Heavy bomber","Launches with a Bomb Bay and two bombs.",{8,4,6}},
    {"Heavy interceptor","Built around the convoy's last spare rail cannon.",{8,5,5}},
    {"Dispatch courier","Reverse course instantly with a 180° turn.",{5,7,7}},
    {"Pursuit fighter","Three forward guns cover a fast approach.",{6,8,9}},
    {"Boarding interceptor","Armoured prow for ramming. No stock lasers.",{6,6,8}},
    {"Convoy gunship","A deep boost reserve sustains long attack runs.",{10,4,10}},
    {"Light raider","The ivory wing came from its pilot's first wreck.",{4,8,7}},
    {"Salvage tug","Twin grab arms share a single drum of tow cable.",{6,4,6}},
    {"Interceptor","Swept blades protect a salvaged survey cockpit.",{5,7,8}},
    {"Heavy hauler","Launches with a Bomb Bay and two bombs.",{7,4,6}},
    {"Rescue cutter","Slide sideways 135 m while keeping your aim.",{5,6,4}}
};
constexpr bool rosterComplete() {
    int seen[std::size(hulls)]{};
    for (auto& f:factions) for (int j=0;j<f.size;++j) {
        int id=f.hulls[j];
        if (id<0 || id>=int(std::size(hulls)) || ++seen[id]!=1) return false;
    }
    for (int n:seen) if (n!=1) return false;
    return std::size(hulls)==fusion::mounts.size();
}
static_assert(rosterComplete());
struct State {
    View view=View::Select, from=View::Select;
    int faction=0, berth[3]{};
    float clock=0, elapsed=0, yaw=0, tilt=0;
    bool paused=false, dragging=false;
    int hull(int f) const { return factions[f].hulls[berth[f]]; }
    int ship() const { return hull(faction); }
    void reset() { yaw=tilt=elapsed=0; paused=dragging=false; }
    void choose(int f) { if (f!=faction) { faction=(f+3)%3; reset(); } }
    void browse(int step) {
        int count=factions[faction].size;
        berth[faction]=(berth[faction]+step+count)%count;
        reset();
    }
    void go(View next) {
        if (next==View::Flight) from=view;
        view=next;
        reset();
    }
    void back() { go(view==View::Flight?from:View::Select); }
};
} // namespace passives
