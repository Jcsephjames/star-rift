#include "arcadeInput.hpp"
#include "audio.hpp"
#include "bridge.hpp"
#include "campaignFleet.hpp"
#include "flightDeck.hpp"
#include "hangarSystems.hpp"
#include "marketMenu.hpp"
#include "researchMenu.hpp"
#include <array>
#include <cassert>
#include <cmath>

// Exercise the campaign menus and bay projection without a window or audio device.
namespace {
int key = -1, button = -1;
float wheel = 0;
constexpr Vector2 fit{1105,727};
}
bool IsKeyPressed(int code) { return code == key; }
float GetMouseWheelMove() { return wheel; }
bool IsGamepadAvailable(int pad) { return pad == 1 && button != -1; }
bool IsGamepadButtonPressed(int pad, int code) { return pad == 1 && code == button; }
double GetTime() { return 0; }
void PlaySfx(SfxId) {}

static void checkMarketMenu() {
    using namespace campaign;
    // Bridge tiles and the clickable consoles must open the same destinations.
    assert(bridgeAt({216,680})==missionsStation && bridgeAt({852,282})==missionsStation);
    assert(bridgeAt({529,680})==fleetStation && bridgeAt({550,500})==fleetStation);
    assert(bridgeAt({720,500})==fleetStation);
    assert(bridgeAt({781,680})==researchStation && bridgeAt({1050,500})==researchStation);
    assert(bridgeAt({1033,680})==marketStation && bridgeAt({1340,565})==marketStation);
    assert(bridgeAt({1285,680})==commanderStation && bridgeAt({1340,490})==commanderStation);
    Profile p;
    MarketMenu menu;
    auto tick = [&](Vector2 point = {-1,-1}) {
        const bool traded = menu.update(p,MenuVerticalStep(),point.x>=0,point);
        key = button = -1;
        return traded;
    };
    auto press = [&](int code) { key=code; return tick(); };
    auto pad = [&](int code) { button=code; return tick(); };
    constexpr Vector2 confirm{1144,627};
    assert(!press(KEY_ENTER) && !tick(confirm));
    p.credits=180;
    assert(!press(KEY_E) && !press(KEY_E) && !press(KEY_Q));
    assert(press(KEY_ENTER) && p.scrap==40 && p.credits==60);
    // A completed bulk order resets to one lot. Selecting a price never trades.
    assert(press(KEY_ENTER) && p.scrap==60 && !p.credits);
    assert(!tick({750,249}) && !tick({750,249}) && !p.credits);
    assert(!tick({1318,274}) && tick(confirm) && !p.scrap && p.credits==45);
    assert(!tick(confirm));

    p.aether=173;
    assert(!pad(GAMEPAD_BUTTON_LEFT_FACE_DOWN));
    assert(!pad(GAMEPAD_BUTTON_RIGHT_TRIGGER_1) && !pad(GAMEPAD_BUTTON_RIGHT_FACE_LEFT));
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) && p.credits==75 && p.aether==23);
    assert(!pad(GAMEPAD_BUTTON_LEFT_FACE_LEFT) && !press(KEY_X));
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) && p.credits==35 && p.aether==73);
    // Change goods with a bulk selection active and confirm only the new quote.
    p.credits=480;
    assert(!press(KEY_X) && !tick({579,535}) && p.credits==480);
    assert(tick(confirm) && p.stone==1 && p.credits==320);
    assert(!press(KEY_RIGHT) && press(KEY_ENTER) && !p.stone && p.credits==360);
    assert(!press(KEY_DOWN) && !press(KEY_LEFT)); // Wrap to Scrap / Buy.
    assert(!tick({1222,274}) && !tick({950,274}) && tick(confirm));
    assert(p.scrap==20 && p.credits==300);

    // Those last 100 credits now buy two lots instead of one.
    for (int r=0;r<5;++r)
        for (int a=0;a<areasPerRegion;++a)
            if (facilityAt(r,a)==Facility::Trading) p.map.regions[r].areas[a]=Side::Friendly;
    p.credits=100;
    assert(!pad(GAMEPAD_BUTTON_RIGHT_FACE_LEFT) && pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    assert(p.scrap==60 && !p.credits);
    assert(!tick({750,249}) && !tick({1318,274}) && tick(confirm));
    assert(!p.scrap && p.credits==60);
}

static void checkResearchMenu() {
    using namespace campaign;
    Profile p;
    ResearchMenu menu;
    auto tick = [&](int vertical = 0, Vector2 point = {-1,-1}) {
        const bool changed = menu.update(p,vertical,point.x >= 0,point);
        key = button = -1;
        return changed;
    };
    auto press = [&](int code) { key = code; return tick(); };
    auto pad = [&](int code) { button = code; return tick(); };
    auto click = [&](Vector2 point) { return tick(0,point); };
    constexpr Vector2 start{1214,420}, aether{1115,541}, stone{1313,541}, buy{1214,645};

    // Free research is available with empty stores.
    menu.open(p);
    assert(click(start) && p.project==Tech::Beacons && !p.aether && !p.stone);
    assert(!press(KEY_F) && !pad(GAMEPAD_BUTTON_RIGHT_FACE_UP));

    // Confirm starts a free project even when an instant unlock is affordable.
    p=Profile{};
    p.aether=1000;
    p.stone=10;
    menu.open(p);
    assert(press(KEY_ENTER) && p.project==Tech::Beacons && !p.researched(Tech::Beacons));
    assert(p.researchRemaining==researchDuration(Tech::Beacons) && p.aether==1000 && p.stone==10);
    p.advanceResearch();
    const int remaining=p.researchRemaining;
    key=KEY_ENTER; // Both confirm inputs in one frame must not rush the active project.
    assert(!pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    assert(!tick(1) && !press(KEY_ENTER) && !pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    assert(!click(start) && !press(KEY_R) && !pad(GAMEPAD_BUTTON_RIGHT_TRIGGER_1));
    assert(p.project==Tech::Beacons && p.researchRemaining==remaining && p.aether==1000 && p.stone==10);

    // Explicit purchases leave a different project intact. Rushing bills only unfinished work.
    assert(press(KEY_F) && p.researched(Tech::Refinery) && p.aether==500);
    assert(p.project==Tech::Beacons && p.researchRemaining==remaining && !press(KEY_ENTER));
    menu.open(p);
    const int afterRush=p.stone-rushCost(Tech::Beacons,true,p.project,remaining);
    assert(!press(KEY_TAB) && pad(GAMEPAD_BUTTON_RIGHT_FACE_UP));
    assert(p.researched(Tech::Beacons) && p.project==Tech::Count && p.stone==afterRush);
    assert(!press(KEY_ENTER) && !press(KEY_F)); // Focus stays on the completed node.
    assert(!press(KEY_RIGHT) && pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    assert(p.project==Tech::Drive && p.aether==500 && p.stone==afterRush);

    // A locked map destination can focus its prerequisite chain without buying it.
    p=Profile{};
    p.aether = 3750;
    p.stone = 25;
    menu.open(p,Tech::Network);
    assert(!click(buy) && !press(KEY_ENTER) && !pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    assert(!press(KEY_F) && !pad(GAMEPAD_BUTTON_RIGHT_FACE_UP) && p.project==Tech::Count);
    assert(!press(KEY_RIGHT)); // Wrap to Survey beacons.
    assert(!press(KEY_TAB) && press(KEY_F));
    assert(p.researched(Tech::Beacons) && p.aether == 3750 && p.stone == 22);
    assert(!press(KEY_ENTER)); // Holding focus on completed research cannot rebuy it.
    assert(!pad(GAMEPAD_BUTTON_LEFT_FACE_RIGHT));
    assert(!pad(GAMEPAD_BUTTON_RIGHT_FACE_LEFT) && pad(GAMEPAD_BUTTON_RIGHT_FACE_UP));
    assert(p.researched(Tech::Drive) && p.aether == 3750 && p.stone == 13);

    // Reopening selects the first available node. Hovering over another node
    // while travelling to the purchase button must leave that selection intact.
    menu.open(p);
    assert(!menu.update(p,0,false,{331,395}));
    assert(click(buy) && p.researched(Tech::Network) && p.aether == 250 && p.stone == 13);
    assert(!click({331,395}) && !click(aether) && !click(buy));
    assert(!p.researched(Tech::Refinery) && p.aether == 250 && p.stone == 13);
    assert(!click(stone) && !click(stone)); // Clicking the active payment keeps it selected.
    assert(click(buy) && p.researched(Tech::Refinery) && p.aether == 250 && p.stone == 10);

    menu.open(p,Tech::Beacons);
    assert(!tick(-1) && !tick(-1)); // Wrap through Engineering to Crew. Only Veilstone is affordable.
    assert(press(KEY_F) && p.researched(Tech::Triage) && p.stone == 7);
    assert(!tick(1) && !tick(1) && !press(KEY_ENTER)); // Back to the completed navigation row.
    assert(!p.credits && p.aether == 250 && p.stone == 7);

    for (Faction faction : {Faction::Relay,Faction::Foundry,Faction::Outcasts}) {
        p=Profile{};
        p.faction=faction;
        p.aether=10000;
        const Tech doctrine=techAt(faction,sharedBranches,0);
        const Tech specialist=techAt(faction,sharedBranches+1,0);
        const Tech design=techAt(faction,sharedBranches+1,1);
        menu.open(p,techAt(p.opponent(),sharedBranches,0)); // Ignore a rival's technology.
        assert(!press(KEY_E) && pad(GAMEPAD_BUTTON_RIGHT_TRIGGER_1) && p.project==doctrine);
        menu.open(p,Tech::Network); // Map focus takes precedence over the faction project.
        assert(!press(KEY_ENTER) && p.project==doctrine);
        menu.open(p); // Reopen on the active faction project, then rush it.
        assert(click(buy) && p.researched(doctrine) && p.project==Tech::Count);
        assert(!tick(1) && !press(KEY_R) && !click(buy)); // Engineering is missing.
        assert(!click({1140,402}) && click(buy) && p.researched(Tech::Engineering));
        assert(!pad(GAMEPAD_BUTTON_LEFT_TRIGGER_1) && press(KEY_F) && p.researched(specialist));
        assert(!press(KEY_RIGHT) && !press(KEY_ENTER)); // A second shared prerequisite is missing.
        assert(!click({1140,402}) && !press(KEY_Q) && !press(KEY_R)); // Remember the locked design.
        assert(!click({110,117}) && !click({415,117}) && !click(buy));
        assert(!p.knowsBlueprint(techDef(design).reward.blueprintId));
        assert(!click({331,262}) && !press(KEY_RIGHT) && press(KEY_R));
        // Follow the remaining requirement, then return to buy the design
        // without interrupting the other project.
        menu.open(p,design);
        assert(!click({1140,402}));
        if (faction==Faction::Foundry) // Stone sifters first require the Refinery.
            assert(!click({1140,402}) && click(buy) && !press(KEY_RIGHT));
        assert(click(buy) && !press(KEY_E) && click(buy));
        assert(p.knowsBlueprint(techDef(design).reward.blueprintId));
        assert(p.project==techAt(faction,sharedBranches,1));
    }
}

static void checkModules(campaign::Faction faction,int craft) {
    using namespace campaign;
    using Result=FleetMenu::Result;
    Profile p;
    p.faction=faction;
    p.berths[0].craft=p.berths[1].craft=craft;
    FleetMenu menu;
    menu.open(p,false);
    auto tick=[&](int step=0,Vector2 mouse={-1,-1}) {
        auto result=menu.update(p,step,ConfirmPressed(),BackPressed(),mouse.x>=0,mouse,1.f/60);
        key=button=-1;
        return result;
    };
    auto press=[&](int code) { key=code; return tick(); };
    auto pad=[&](int code) { button=code; return tick(MenuVerticalStep()); };
    auto click=[&](Vector2 point) { return tick(0,point); };
    const auto& lead=p.berths[0].loadout;
    const auto& wing=p.berths[1].loadout;
    // On every hull and faction the four shop items work straight out of the box.
    p.credits=moduleDef(Module::Drones).price.credits-1;
    assert(click({220,164})==Result::None && menu.fitting());
    assert(click({220,164})==Result::None && lead.empty());
    assert(click(fit)==Result::None && press(KEY_F)==Result::None && lead.empty());
    ++p.credits;
    assert(press(KEY_FOUR)==Result::None && click(fit)==Result::Changed);
    assert(!p.credits && lead.slots[3]==Module::Drones && wing.empty());
    p.credits=moduleDef(Module::Laser).price.credits+moduleDef(Module::Shield).price.credits+
              moduleDef(Module::Tractor).price.credits;
    assert(click({200,367})==Result::None && click(fit)==Result::Changed);
    assert(lead.slots[0]==Module::Laser);
    assert(pad(GAMEPAD_BUTTON_LEFT_FACE_DOWN)==Result::None);
    assert(pad(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)==Result::None);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==Result::Changed && lead.slots[2]==Module::Shield);
    assert(tick(1)==Result::None && press(KEY_ENTER)==Result::Changed && lead.slots[1]==Module::Tractor);
    assert(!p.credits && !p.stone && !p.scrap && !p.aether && lead.draw()==4);
    assert(lead.valid(craftFor(faction,craft),p.berths[0].upgrades));

    // Explicit slot clicks never spend money, and failed swaps preserve both items.
    assert(click({1180,190})==Result::None && click(fit)==Result::None && lead.slots[0]==Module::Laser);
    p.credits=moduleDef(Module::Tractor).price.credits;
    assert(click(fit)==Result::Changed && !p.credits && p.inventory[Module::Laser]==1);
    assert(lead.slots[0]==Module::Tractor && lead.count(Module::Tractor)==2);
    assert(press(KEY_X)==Result::Changed && lead.slots[0]==Module::None && lead.slots[1]==Module::Tractor);
    assert(p.inventory[Module::Tractor]==1);
    assert(click(fit)==Result::Changed && !p.inventory[Module::Tractor]);
    assert(click({1105,763})==Result::None && !menu.fitting());
    tick(1);
    assert(pad(GAMEPAD_BUTTON_LEFT_FACE_UP)==Result::None && menu.fitting());
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==Result::Changed && wing.has(Module::Laser));
    assert(!p.inventory[Module::Laser] && lead.has(Module::Shield) && !p.credits);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)==Result::None && !menu.fitting());
    tick(-1);
    assert(press(KEY_M)==Result::None && menu.fitting());
    assert(press(KEY_LEFT)==Result::None); // Wrap around to the drones in slot four.
    assert(click({1170,362})==Result::Changed && p.inventory[Module::Drones]==1);
    assert(lead.slots[3]==Module::None && lead.count(Module::Tractor)==2);

    // A workshop item may require more power. A spare never needs a blueprint to fit.
    p.credits=p.scrap=p.aether=p.stone=5000;
    assert(press(KEY_E)==Result::None);
    const auto& model=craftFor(faction,craft);
    auto& u=p.berths[0].upgrades;
    const bool enough=model.baseReactor()>=5;
    const auto mining=moduleDef(Module::Mining).price;
    assert((click(fit)==Result::Changed)==enough);
    assert(p.credits==5000-(enough ? mining.credits : 0));
    assert(lead.has(Module::Mining)==enough && lead.has(Module::Tractor));
    press(KEY_BACKSPACE);
    for (int i=0;i<45;++i) tick();
    assert(click({236,390})==Result::None && menu.upgrading());
    for (int i=1;i<=3;++i) {
        assert(press(KEY_ENTER)==Result::Changed && u.reactor==i);
        assert(u.reactorCapacity(model)==model.baseReactor()+i);
    }
    press(KEY_BACKSPACE);
    press(KEY_M);
    press(KEY_E);
    press(KEY_FOUR);
    if (!enough) assert(click(fit)==Result::Changed);
    assert(lead.slots[3]==Module::Mining && lead.has(Module::Shield) && lead.valid(model,u));
    assert(press(KEY_ENTER)==Result::Changed && p.inventory[Module::Mining]==1);
    assert(!lead.has(Module::Mining) && lead.has(Module::Tractor));
    press(KEY_BACKSPACE);
    tick(1);
    press(KEY_M);
    const int credits=p.credits;
    assert(press(KEY_E)==Result::None && click(fit)==Result::Changed);
    assert(p.credits==credits && !p.inventory[Module::Mining] && wing.has(Module::Mining) && wing.has(Module::Laser));
    press(KEY_BACKSPACE);
    tick(-1);
    tick(-1); // Empty or locked berth.
    assert(press(KEY_M)==Result::None && !menu.fitting());
    menu.open(p,true);
    assert(press(KEY_M)==Result::None && menu.inBarracks());
}

static void checkCatalogueFilters() {
    using namespace campaign;
    hangar::ModuleCatalogue catalogue;
    std::array<bool,int(Module::Count)> seen{};
    for (int tab=0;tab<2;++tab) {
        assert(catalogue.group==tab);
        const Module start=catalogue.selected();
        do {
            const Module selected=catalogue.selected();
            assert(validModule(selected) && !seen[int(selected)]);
            seen[int(selected)]=true;
            if (!tab) {
                const auto& def=moduleDef(selected);
                assert(!def.blueprintId && !def.price.scrap && !def.price.stone && !def.price.aether);
            }
            assert(catalogue.navigate(0,true,{180,265.f+100*catalogue.index}) && catalogue.selected()==selected);
            assert(catalogue.navigate(1,false,{}));
        } while (catalogue.selected()!=start);
        key=KEY_E;
        assert(catalogue.navigate(0,false,{}));
        key=-1;
    }
    for (int id=1;id<int(Module::Count);++id) assert(seen[id]);
    assert(catalogue.group==0);
}

static void checkCatalogue(campaign::Faction faction,int craft) {
    using namespace campaign;
    using Result=FleetMenu::Result;
    Profile p;
    p.faction=faction;
    p.berths[0].craft=craft;
    p.credits=p.scrap=p.aether=p.stone=5000;
    FleetMenu menu;
    menu.open(p,false);
    auto input=[&](int k=-1,int pad=-1,Vector2 pos={-1,-1}) {
        key=k;
        button=pad;
        auto result=menu.update(p,MenuVerticalStep(),ConfirmPressed(),BackPressed(),pos.x>=0,pos,.016f);
        key=button=-1;
        return result;
    };
    auto click=[&](Vector2 point) { return input(-1,-1,point); };
    constexpr Vector2 workshop{1190,613};
    const auto& lead=p.berths[0].loadout;
    const auto module=Module::Salvage;
    const auto price=moduleDef(module).price;
    assert(input(KEY_M)==Result::None);
    assert(click({370,182})==Result::None && click({190,367})==Result::None);
    assert(menu.moduleResearch(faction)==Tech::Salvage);
    assert(click(fit)==Result::None && input(KEY_F)==Result::None);
    assert(click(workshop)==Result::ViewResearch && input(KEY_T)==Result::ViewResearch);
    assert(input(-1,GAMEPAD_BUTTON_RIGHT_FACE_LEFT)==Result::ViewResearch);
    assert(!p.inventory[module] && p.credits==5000 && lead.empty());
    assert(input(KEY_Q)==Result::None && menu.moduleResearch(faction)==Tech::Count);
    assert(input(-1,GAMEPAD_BUTTON_LEFT_TRIGGER_1)==Result::None);
    wheel=-1;
    assert(menu.update(p,0,false,false,false,{200,350},.016f)==Result::None);
    wheel=0;
    assert(menu.moduleResearch(faction)==Tech::Salvage);
    p.inventory[module]=1;
    assert(click(fit)==Result::Changed && lead.slots[0]==module && p.credits==5000);
    assert(click(workshop)==Result::ViewResearch && !p.inventory[module]);
    assert(p.research(Tech::Refinery,true) && p.research(Tech::Sifting,true) && p.research(Tech::Salvage,true));
    assert(input(KEY_F)==Result::Changed && p.inventory[module]==1 && lead.has(module));
    assert(click(workshop)==Result::Changed && p.inventory[module]==2);
    assert(input(-1,GAMEPAD_BUTTON_RIGHT_FACE_LEFT)==Result::Changed && p.inventory[module]==3);
    assert(p.credits==5000-3*price.credits && p.scrap==5000-3*price.scrap && p.aether==5000-3*price.aether);
    assert(input(KEY_ONE)==Result::None && click(fit)==Result::Changed && p.inventory[module]==4 && lead.empty());
    p.credits=p.scrap=p.aether=p.stone=0;
    assert(input(KEY_F)==Result::None && p.inventory[module]==4);
    assert(input(KEY_BACKSPACE)==Result::None && input(KEY_M)==Result::None);
    assert(input(KEY_E)==Result::None && input(KEY_UP)==Result::None);
    assert(input(KEY_ENTER)==Result::Changed && lead.has(module) && p.inventory[module]==3);
    assert(input(KEY_ONE)==Result::None && input(KEY_ENTER)==Result::Changed && lead.empty());
}

static void checkMounts(campaign::Faction faction, int craft) {
    using namespace campaign;
    using Result = FleetMenu::Result;
    Profile p;
    p.faction = faction;
    // Fit two identical models, first the commander, then a crewed Wing.
    p.berths[0].craft = p.berths[1].craft = craft;
    FleetMenu menu;
    menu.open(p,false);
    auto click = [&](Vector2 point) { return menu.update(p,0,false,false,true,point,.016f); };
    for (int berth : {0,1}) {
        if (berth == 1) {
            assert(p.berths[1].upgrades.empty());
            menu.update(p,1,false,false,false,{},.016f);
            for (int frame=0; frame<45; ++frame) menu.update(p,0,false,false,false,{},.016f);
        }
        const auto& upgrades = p.berths[berth].upgrades;
        for (System system : {System::Engine, System::Reactor, System::Bombs, System::Radar, System::Hull, System::Weapon}) {
            const auto marker = hangar::mountPoint(p,berth,menu.bayFocus(),system);
            assert(marker.x > 0 && marker.x < 1440 && marker.y > 84 && marker.y < hangar::dockTop);
            assert(hangar::systemAt(p,berth,menu.bayFocus(),marker) == system);
            const bool electronic = system == System::Weapon || system == System::Radar;
            const bool extra = system!=System::Reactor && (electronic ? faction==Faction::Relay : faction==Faction::Foundry);
            const int limit = extra ? 4 : 3;
            assert(maxUpgradeLevel(faction,system) == limit);
            for (int level = 1; level <= limit; ++level) {
                assert(click(marker) == Result::None && menu.upgrading());
                const auto price=upgradePrice(faction,system,level-1);
                p.credits=price.credits;
                p.aether=price.aether;
                p.stone=price.stone;
                p.scrap=price.scrap;
                // The menu must reject a shortfall in any single ingredient without spending the others.
                for (int* stock : {&p.credits, &p.aether, &p.stone, &p.scrap}) {
                    if (!*stock) continue;
                    --*stock;
                    assert(click(fit)==Result::None && upgrades.level(system)==level-1);
                    ++*stock;
                    assert(p.credits==price.credits && p.scrap==price.scrap &&
                           p.aether==price.aether && p.stone==price.stone);
                }
                assert(click(fit) == Result::Changed && upgrades.level(system) == level);
                assert(!p.credits && !p.aether && !p.stone && !p.scrap);
            }
            p.credits=p.aether=p.stone=p.scrap=5000;
            const int credits = p.credits, stone = p.stone, aether = p.aether, scrap = p.scrap;
            assert(click(marker) == Result::None && click(fit) == Result::None);
            assert(upgrades.level(system) == limit);
            assert(p.credits == credits && p.stone == stone && p.aether == aether && p.scrap == scrap);
        }
        menu.update(p,0,false,true,false,{},.016f);
    }
    if (faction == Faction::Foundry) {
        // U must skip maxed systems and find the Wing's last fourth-level part.
        p.berths[1].upgrades.bombs = 3;
        key = KEY_U;
        assert(menu.update(p,0,false,false,false,{},.016f) == Result::None && menu.upgrading());
        key = -1;
        assert(menu.update(p,0,true,false,false,{},.016f) == Result::Changed);
        assert(p.berths[1].upgrades.bombs == 4 && p.leadUpgrades().bombs == 4);
    }
}

static void checkInspection(campaign::Faction faction, int craft) {
    using namespace campaign;
    Profile p;
    p.faction=faction;
    p.berths[0].craft=craft;
    const auto price=upgradePrice(faction,System::Weapon,0);
    p.credits=price.credits;
    p.aether=price.aether;
    p.scrap=price.scrap;
    FleetMenu menu;
    menu.open(p,false);
    auto pointer=[&](Vector2 mouse,bool pressed,bool down) {
        return menu.update(p,0,false,false,pressed,mouse,.016f,down);
    };
    auto pin=[&](System part) { return hangar::mountPoint(p,0,0,part,menu.pose()); };
    const auto hull=pin(System::Hull), original=pin(System::Weapon);
    pointer(hull,true,true);
    assert(menu.pose().captured && !menu.upgrading());
    const Vector2 turn{hull.x+157,hull.y+40};
    pointer(turn,false,true);
    assert(menu.pose().dragging && !menu.upgrading());
    pointer(turn,false,false);
    assert(!menu.pose().captured && !menu.upgrading());
    assert(std::abs(menu.pose().yaw-1.57f)<.001f && menu.pose().pitch>0);
    const auto rotated=pin(System::Weapon);
    assert(std::abs(rotated.x-original.x)+std::abs(rotated.y-original.y)>10);
    assert(hangar::systemAt(p,0,0,rotated,menu.pose())==System::Weapon);
    // Small hand movement on a tap still selects the pin at its rotated position.
    pointer(rotated,true,true);
    pointer({rotated.x+2,rotated.y+1},false,false);
    assert(menu.upgrading());
    pointer(pin(System::Engine),true,true);
    pointer(fit,false,false); // Even a fast drag released over Fit must not spend.
    assert(p.credits==price.credits && p.scrap==price.scrap && p.aether==price.aether && p.berths[0].upgrades.empty());
    pointer(fit,true,true);
    assert(p.berths[0].upgrades.weapon==1 && !p.credits && !p.scrap && !p.aether);
    key=KEY_R;
    pointer({},false,false);
    key=-1;
    assert(menu.pose().yaw==0 && menu.pose().pitch==0 && pin(System::Weapon).x==original.x);
    menu.update(p,0,false,true,false,{},.016f);
    pointer(hull,true,true);
    pointer(turn,false,true);
    menu.update(p,1,false,false,false,turn,.016f,true);
    assert(!menu.pose().captured && menu.pose().yaw==0 && menu.pose().pitch==0);
}

static void checkOutcastRefit() {
    using namespace campaign;
    using Result = FleetMenu::Result;
    Profile p;
    p.faction = Faction::Outcasts;
    p.chooseStarter(true);
    p.berths[1] = {}; // A Shrike can upgrade even after losing its Magpie.
    assert(p.leadCraft().id == shrike.id && p.escorts().empty());
    FleetMenu menu;
    menu.open(p,false);
    auto confirm = [&] { return menu.update(p,0,true,false,false,{},.016f); };
    assert(confirm() == Result::None && menu.upgrading());
    for (int level = 1; level <= 3; ++level) {
        const auto price=upgradePrice(p.faction,System::Hull,level-1);
        p.credits=price.credits;
        p.stone=price.stone;
        p.scrap=price.scrap-1;
        assert(confirm() == Result::None && p.leadUpgrades().hull == level-1);
        assert(p.scrap==price.scrap-1 && p.credits==price.credits && p.stone==price.stone);
        ++p.scrap;
        assert(confirm() == Result::Changed && p.leadUpgrades().hull == level && !p.credits && !p.stone && !p.scrap);
    }
}

static void checkOutcastShipyard() {
    using namespace campaign;
    using Result = FleetMenu::Result;
    Profile p;
    p.faction = Faction::Outcasts;
    p.startMap(19);
    p.credits = p.shipCost(2) + p.shipCost(3);
    p.scrap = jackdaw.scrapPrice-1;
    FleetMenu menu;
    menu.open(p,false);
    auto step = [&](int offset, bool confirm=false) {
        return menu.update(p,offset,confirm,false,false,{},1.f/60);
    };
    step(1);
    step(1);
    assert(step(0,true)==Result::None && menu.shopping());
    for (int index : {3,0,1,2}) {
        Profile preview=p;
        menu.preview(preview);
        assert(preview.berths[2].craft==index && p.berths[2].craft==vacant);
        if (index!=2) step(1);
    }
    assert(step(0,true)==Result::None && menu.shopping() && p.berths[2].craft==vacant);
    assert(p.credits==p.shipCost(2)+p.shipCost(3) && p.scrap==jackdaw.scrapPrice-1);
    ++p.scrap;
    assert(step(0,true)==Result::Changed && p.berths[2].craft==2 && !p.scrap);
    step(1);
    // Outcasts get their fourth berth before researching Flight drills.
    assert(!p.researched(Tech::Drills) && p.berthLimit()==4);
    assert(step(0,true)==Result::None && menu.shopping());
    p.scrap=rook.scrapPrice;
    --p.credits;
    assert(step(0,true)==Result::None && menu.shopping() && p.scrap==rook.scrapPrice);
    ++p.credits;
    assert(step(0,true)==Result::Changed && p.berths[3].craft==3);
    assert(!p.credits && !p.scrap);
}

int main() {
    using namespace campaign;
    using Result = FleetMenu::Result;
    checkMarketMenu();
    checkResearchMenu();
    checkCatalogueFilters();
    checkOutcastRefit();
    checkOutcastShipyard();
    for (int i = 0; i < playableFactionCount; ++i)
        for (int craft = 0; craft < craftCountFor(Faction(i)); ++craft) {
            checkModules(Faction(i),craft);
            checkCatalogue(Faction(i),craft);
            checkMounts(Faction(i),craft);
            checkInspection(Faction(i),craft);
        }
    Profile p;
    FleetMenu menu;
    menu.open(p, false);
    auto tick = [&](int step = 0, Vector2 mouse = {-1,-1}) {
        auto result = menu.update(p,step,ConfirmPressed(),BackPressed(),mouse.x >= 0,mouse,1.f/60);
        key = button = -1;
        return result;
    };
    auto press = [&](int code) { key = code; return tick(); };
    auto click = [&](Vector2 point) { return tick(0,point); };
    auto settle = [&] { for (int i=0; i<45; ++i) tick(); };
    auto back = [&] { assert(press(KEY_BACKSPACE) == Result::None); };
    const auto& lead = p.berths[0].upgrades;
    const auto& escort = p.berths[1].upgrades;

    assert(press(KEY_ENTER) == Result::None && menu.upgrading());
    assert(press(KEY_ENTER) == Result::None && lead.empty()); // No supplies.
    p.credits = p.aether = p.scrap = 5000;
    p.stone = 25;
    back();
    assert(!menu.upgrading() && menu.inHangar());
    assert(press(KEY_ENTER) == Result::None && lead.empty() && p.credits == 5000);
    const auto frame=upgradePrice(p.faction,System::Hull,0);
    assert(press(KEY_ENTER) == Result::Changed && lead.hull == 1);
    assert(p.credits==5000-frame.credits && p.stone==25-frame.stone && p.aether==5000 && p.scrap==5000-frame.scrap);
    tick(1); // Hull -> Lasers.
    tick(1); // Wrap to Engine.
    assert(press(KEY_ENTER) == Result::Changed && lead.engine == 1);
    back();

    // Click the Kestrel's body beside the hull marker, then cancel.
    const auto body = FlightDeck::CampaignShipPoint(0,0,{.35f,.5f,.1f});
    assert(hangar::systemAt(p,0,0,body) == System::Hull);
    assert(click(body) == Result::None);
    assert(menu.upgrading() && lead.hull == 1);
    back();

    tick(1);
    settle();
    press(KEY_ENTER);
    assert(menu.choosingRole());
    back();
    button = GAMEPAD_BUTTON_RIGHT_FACE_LEFT;
    assert(tick() == Result::None && menu.upgrading() && escort.empty());
    button = GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
    assert(tick() == Result::Changed && escort.hull == 1);
    back();
    assert(press(KEY_U) == Result::None && menu.upgrading());
    back();

    // A callout selects its part without charging for it. Only the fit button spends.
    struct Part { Vector2 point; System system; };
    for (const auto& part : {Part{{236,296},System::Engine}, Part{{236,390},System::Reactor}, Part{{236,486},System::Bombs},
                             Part{{1184,223},System::Radar}, Part{{1184,364},System::Hull},
                             Part{{1184,505},System::Weapon}}) {
        const int credits = p.credits, level = escort.level(part.system);
        assert(click(part.point) == Result::None && menu.upgrading());
        assert(p.credits == credits && escort.level(part.system) == level);
        assert(click(fit) == Result::Changed && escort.level(part.system) == level+1);
    }
    assert(lead.hull == 1 && lead.engine == 1 && !lead.bombs && !lead.radar && !lead.weapon);
    click({1184,364});
    assert(click(fit) == Result::Changed && escort.hull == maxUpgradeLevel(p.faction,System::Hull));
    const int credits = p.credits;
    assert(click(fit) == Result::None && p.credits == credits);
    back();

    // Opening the panel again skips maxed hull plating. A double-click on
    // Upgrades must never count as confirmation.
    assert(click({1105,688}) == Result::None && menu.upgrading());
    assert(click({1105,688}) == Result::None && p.credits == credits);
    assert(click(fit) == Result::Changed && escort.weapon == 2);
    assert(click({1105,763}) == Result::None && !menu.upgrading());
    assert(click({1105,730}) == Result::None && menu.choosingRole());
    back();

    click({752,754}); // Empty third berth.
    settle();
    press(KEY_U);
    assert(!menu.upgrading());
    click({720,709});
    assert(menu.shopping());
    assert(press(KEY_ENTER) == Result::Changed && p.berths[2].upgrades.empty());
    press(KEY_U); // An uncrewed ship can be fitted before assigning a pilot.
    assert(menu.upgrading() && press(KEY_ENTER) == Result::Changed);
    assert(p.berths[2].upgrades.hull == 1 && p.berths[2].pilot == vacant);
    back();
    assert(press(KEY_L)==Result::Changed && p.leadBerth()==2);
    tick(-1);
    assert(click({325,760})==Result::Changed && p.leadBerth()==1);
    assert(p.berths[2].pilot==0 && p.berths[2].role==Role::Wing);
    assert(press(KEY_BACKSPACE) == Result::BackToBridge);
    menu.open(p, true);
    press(KEY_U);
    assert(menu.inBarracks() && !menu.upgrading());
    // Barracks must enable recruitment and retrieval at the discounted prices.
    p.researchTiers[branchOf(Tech::Academy)] = tiersPerBranch;
    const int advertisedGrade = p.pilotLevel(1);
    p.credits = p.recruitPrice(1)-1;
    assert(press(KEY_ENTER) == Result::None && !p.pilots[1].hired);
    ++p.credits;
    assert(press(KEY_ENTER) == Result::Changed && p.pilots[1].hired && !p.credits);
    assert(p.pilotLevel(1) == advertisedGrade);
    p.pilots[1].recovering = true;
    p.credits = p.retrievalPrice();
    assert(press(KEY_ENTER) == Result::Changed && !p.pilots[1].recovering && !p.credits);
}
