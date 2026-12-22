#include "campaignFlight.hpp"
#include "scrap.hpp"
#include <cassert>
#include <cmath>

using namespace campaign;

static_assert(GetEnemyScrapDrop(EnemyTier::GRUNT)==20);
static_assert(GetEnemyScrapDrop(EnemyTier::RARE)==44);
static_assert(GetEnemyScrapDrop(EnemyTier::ELITE)==76);
static_assert(GetEnemyScrapDrop(EnemyTier::FALCON)==92);
static_assert(GetEnemyScrapDrop(EnemyTier::DEATH_STAR)==200);
static_assert(wreckScrap==40);

static Flight deploy(Faction faction, int mission, bool secondary, int patrols, bool escort = false, int lead = 0) {
    Flight f;
    Operation offer{};
    offer.outcasts = secondary;
    offer.defenders = patrols;
    std::vector<Escort> wings;
    if (escort) wings.push_back({{},1,lead==0 ? 1 : 0,0});
    f.start(mission,73,{},faction,lead,wings,offer);
    for (int i=0; i<360 && f.approaching(); ++i) f.update(1.f/60,{});
    assert(!f.approaching() && !f.failed);
    assert(f.opponent()==(secondary ? secondaryRival(faction) : primaryRival(faction)));
    assert(f.opponent()!=faction);
    f.player.pos = {600,300};
    return f;
}

static void strike(Flight& f, Vector2 pos, bool enemy = false) {
    f.bolts.emplace_back(pos,Vector2{1,0},200,Vector2{2,4},100,200,enemy);
    f.update(.005f,{});
}

static void raids(Faction faction) {
    for (int mission=0; mission<=mineContract; ++mission) {
        auto f = deploy(faction,mission,true,4);
        int raiders = 0, salvagers = 0;
        for (const auto& e : f.enemies) {
            if (!e.fighter) continue;
            assert(e.hp==(e.tier==EnemyTier::RARE ? 8 : 4) && !e.bombs.ammo);
            if (e.magpieHull()) ++salvagers;
            else if (e.tier==EnemyTier::GRUNT) {
                assert(e.pilot.playstyle!=EnemyPlaystyle::STALKER);
                ++raiders;
            }
        }
        assert(salvagers && raiders>salvagers);
        if (mission!=mineContract) assert(raiders+salvagers==6);
        else {
            assert(f.enemies[0].model==1 && f.enemies[1].model==0);
            assert(f.enemies[3].model==2 && f.enemies[5].model==3);
            auto normal = deploy(faction,mission,false,4);
            assert(f.enemies.size()==normal.enemies.size()+2);
            strike(normal,normal.enemies.front().pos);
            assert(normal.kills==1 && normal.wrecks.empty() && normal.scrapDrops.size()==1 && !normal.scrap);
        }
    }
}

static void salvage() {
    auto f = deploy(Faction::Relay,mineContract,true,0);
    // Leave a single rig, initially flying away from a fallen raider and
    // far from the commander. It must actually fly to and recover the wreck.
    f.enemies.resize(2);
    f.enemies[0].pos = {2150,1450};
    f.enemies[1].pos = {2150,1000};
    f.enemies[1].pilot.direction = 0;
    strike(f,f.enemies[0].pos);
    assert(f.wrecks.size()==1 && f.enemies.size()==1 && !f.salvaged);
    const auto wreck = f.wrecks.front();
    for (int i=0; i<600 && !f.salvaged; ++i) f.update(1.f/60,{});
    assert(f.salvaged==1 && f.wrecks.empty() && f.enemies.size()==2);
    // Enemy Magpies consume the wreck, leaving the loose scrap collectible.
    assert(!f.salvageCredits() && !f.scrap && f.scrapDrops.size()==1);
    assert(std::hypot(wreck.x-f.enemies[0].pos.x,wreck.y-f.enemies[0].pos.y)<90);
    assert(std::count_if(f.events.begin(),f.events.end(),[](const Event& e){
        return e.type==Effect::Salvage;
    })==1);
    assert(f.enemies[1].tier==EnemyTier::GRUNT && f.enemies[1].objective==-1);

    // Recycled attackers cannot feed an unlimited reinforcement loop.
    for (int i=0; i<3; ++i) {
        f.enemies[1].pos = {f.enemies[0].pos.x+74,f.enemies[0].pos.y};
        strike(f,f.enemies[1].pos);
    }
    assert(f.kills==4 && f.salvaged==3 && f.wrecks.empty() && f.enemies.size()==1);
    f.start(0,73,{},Faction::Relay,0,{});
    assert(f.salvaged==0 && f.wrecks.empty() && f.opponent()==Faction::Foundry);
}

static void playerSalvage() {
    for (bool secondary : {false,true}) {
        auto f = deploy(Faction::Outcasts,mineContract,secondary,0);
        assert(f.opponent()==(secondary ? Faction::Foundry : Faction::Relay));
        assert(f.enemies.size()==4 && f.player.hp==magpie.hull);
        for (const auto& e : f.enemies) {
            assert(e.hp==(e.tier==EnemyTier::RARE ? 14 : 7));
            assert(e.model==(e.tier==EnemyTier::RARE ? 0 : 1));
            assert(e.bombs.ammo==craftFor(f.opponent(),e.model).bombs);
        }
        // A regular heavy near scrap cannot rebuild a raider or steal our cargo.
        f.enemies[0].pos = {1650,700};
        f.enemies[1].pos = {1710,700};
        strike(f,f.enemies[0].pos);
        assert(f.wrecks.size()==1 && !f.salvaged && f.enemies.size()==3);
        assert(!f.scrap && f.scrapDrops.size()==1);
        f.player.pos=f.wrecks.front();
        f.update(.005f,{});
        assert(f.wrecks.empty() && f.salvageCredits()==50 && f.enemies.size()==3);
        assert(f.scrapDrops.empty() && f.scrap==20+wreckScrap);
        assert(std::count_if(f.events.begin(),f.events.end(),[](const Event& e) {
            return e.type==Effect::Salvage && e.amount==50;
        })==1);
        while (!f.enemies.empty()) {
            f.enemies.front().pos={f.player.pos.x+70,f.player.pos.y};
            strike(f,f.enemies.front().pos);
        }
        assert(f.kills==4 && f.wrecks.empty() && f.salvaged==3 && f.salvageCredits()==150);
        assert(f.scrap==3*20+44+3*wreckScrap); // Parts still drop after three wrecks.
    }

    auto solo=deploy(Faction::Outcasts,mineContract,false,0,false,1);
    strike(solo,solo.enemies.front().pos);
    assert(solo.wrecks.empty() && !solo.salvaged);

    auto fleet=deploy(Faction::Outcasts,mineContract,true,0,true,1);
    auto& rig=fleet.wings.front();
    rig.ship.pos={620,400};
    rig.ship.dir={1,0};
    fleet.enemies.resize(1);
    fleet.enemies.front().pos={870,470};
    strike(fleet,fleet.enemies.front().pos);
    assert(fleet.wrecks.size()==1);
    for (int frame=0; frame<180 && !fleet.salvaged; ++frame) fleet.update(1.f/60,{});
    assert(fleet.wrecks.empty() && fleet.salvageCredits()==50);
    // A lost pilot's pod remains available to the commander.
    rig.ship.hp=1;
    strike(fleet,rig.ship.pos,true);
    assert(rig.pod && fleet.wrecks.empty());
    fleet.player.pos=rig.ship.pos;
    fleet.update(.005f,{});
    assert(rig.rescued && fleet.salvageCredits()==50);
}

static void sharedDrops() {
    for (auto faction : {Faction::Relay,Faction::Foundry,Faction::Outcasts}) {
        for (auto tier : {EnemyTier::GRUNT,EnemyTier::RARE,EnemyTier::ELITE}) {
            // The Shrike, Soot Moth and Quick Draft have no salvage rig.
            auto f=deploy(faction,0,false,0,false,1);
            f.enemies.front().tier=tier;
            strike(f,f.enemies.front().pos);
            assert(!f.scrap && !f.salvaged && f.wrecks.empty() && f.scrapDrops.size()==1);
            const auto drop=f.scrapDrops.front();
            assert(drop.amount==GetEnemyScrapDrop(tier));
            assert(drop.remaining>27.99f && drop.remaining<=28.f);
            f.player.pos=drop.pos;
            f.update(.005f,{});
            assert(f.scrapDrops.empty() && f.scrap==drop.amount && !f.salvageCredits());
            assert(std::count_if(f.events.begin(),f.events.end(),[&](const Event& e) {
                return e.type==Effect::Scrap && e.amount==drop.amount;
            })==1);
            f.update(.005f,{});
            assert(f.scrap==drop.amount);
        }
    }
}

static void looseScrap() {
    // The opening rescue pays parts even with just the Shrike and no tug.
    auto f=deploy(Faction::Outcasts,0,false,0,false,1);
    assert(f.enemies.front().fighter && !f.enemies.back().fighter);
    strike(f,f.enemies.back().pos);
    assert(f.kills==1 && f.scrapDrops.empty()); // Creatures have no parts.
    strike(f,f.enemies.front().pos);
    assert(f.kills==2 && !f.scrap && f.wrecks.empty() && f.scrapDrops.size()==1);
    auto expired=f;
    expired.scrapDrops.front().remaining=.01f;
    expired.update(.02f,{});
    assert(expired.scrapDrops.empty() && !expired.scrap);
    f.scrap=20;
    f.start(0,73,{},Faction::Outcasts,1,{});
    assert(f.scrapDrops.empty() && !f.scrap);

    auto patrol=deploy(Faction::Outcasts,mineContract,true,0,true);
    patrol.wings.front().ship.pos={1500,700}; // Shrike wing, Magpie commander far away.
    patrol.enemies.front().pos={1560,700};
    strike(patrol,patrol.enemies.front().pos);
    assert(patrol.scrap==20 && !patrol.salvaged && patrol.wrecks.size()==1);

    // A destroyed Magpie leaves the loose parts available to the commander,
    // even though the wreck is no longer towable.
    auto fleet=deploy(Faction::Outcasts,mineContract,false,0,true,1);
    auto& tug=fleet.wings.front().ship;
    tug.pos={1500,700};
    fleet.enemies.front().pos={1560,700};
    strike(fleet,fleet.enemies.front().pos);
    assert(fleet.scrap==20+wreckScrap && fleet.salvaged==1);
    const int before=fleet.scrap;
    strike(fleet,fleet.enemies.front().pos);
    assert(fleet.scrapDrops.size()==1 && fleet.wrecks.size()==1);
    tug.pos=fleet.scrapDrops.front().pos;
    tug.hp=1;
    strike(fleet,tug.pos,true);
    assert(!tug.hp && fleet.scrap==before && fleet.wrecks.empty() && fleet.scrapDrops.size()==1);
    fleet.player.pos=tug.pos;
    fleet.update(.005f,{});
    assert(fleet.scrap==before+44 && fleet.scrapDrops.empty() && fleet.salvaged==1);
}

static void escortLoss() {
    auto f = deploy(Faction::Foundry,mineContract,true,0,true);
    f.enemies.resize(1); // A light raider cannot salvage even at point-blank range.
    f.wings.front().ship.pos = {1800,1000};
    f.enemies[0].pos = {1875,1000};
    strike(f,f.wings.front().ship.pos,true);
    assert(f.wings.front().pod && f.wrecks.size()==1 && f.salvaged==0);
    f.enemies[0].tier = EnemyTier::RARE;
    f.enemies[0].model = 0;
    f.update(.005f,{});
    assert(f.salvaged==1 && f.wrecks.empty() && f.wings.front().pod);
    f.player.pos = f.wings.front().ship.pos;
    f.update(.005f,{});
    assert(f.wings.front().rescued);
}

static void limits() {
    auto f = deploy(Faction::Relay,mineContract,true,5);
    f.update(.005f,{});
    assert(f.canReturn());
    // A full field postpones collection. Remove one fighter and salvage can
    // replace it, even when several rigs are in reach of the same wreck.
    const auto rig = f.enemies[1];
    const auto hauler = f.enemies[5];
    assert(hauler.tier==EnemyTier::RARE && !hauler.magpieHull());
    auto loneRook=f;
    loneRook.enemies={hauler};
    loneRook.wrecks.push_back(hauler.pos);
    loneRook.update(.005f,{});
    assert(!loneRook.salvaged && loneRook.wrecks.size()==1);
    f.enemies.resize(13,rig);
    f.wrecks.push_back(rig.pos);
    f.update(.005f,{});
    assert(f.salvaged==0 && f.enemies.size()==13 && f.wrecks.size()==1);
    f.enemies.pop_back();
    f.update(.005f,{});
    assert(f.salvaged==1 && f.enemies.size()==13 && f.wrecks.empty());
    f.enemies.pop_back();
    f.wrecks.push_back(f.enemies[1].pos);
    f.player.pos = f.rift;
    f.update(.005f,{});
    assert(f.crossing() && f.wrecks.empty() && f.salvaged==1 && f.enemies.size()==12);
}

int main() {
    raids(Faction::Relay);
    raids(Faction::Foundry);
    salvage();
    playerSalvage();
    sharedDrops();
    looseScrap();
    escortLoss();
    limits();
}
