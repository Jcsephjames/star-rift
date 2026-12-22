// Deterministic flight playtest. The only inputs to combat are
// steering and throttle commands. All purchases and captures use the actual
// campaign API. This program never reads or writes campaign slots.
#include "campaignProfile.hpp"
#include "minePilot.hpp"
#include "assaultPilot.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <string>

namespace playtest {
using namespace campaign;
constexpr int fps=60;

float distance(Vector2 a,Vector2 b) { return std::hypot(a.x-b.x,a.y-b.y); }

Input steer(const Flight& f,Vector2 target,bool accelerate) {
    const Vector2 p=f.player.pos;
    const float error=std::remainder(std::atan2(target.y-p.y,target.x-p.x)*RAD2DEG+90-f.heading,360.f);
    const bool boost=accelerate && std::abs(error)<15 && distance(p,target)>320 &&
                     f.boost>(f.boosting ? .2f : .65f);
    return {std::clamp(error*10,-175.f,175.f),boost,std::abs(error)>55};
}

Input controls(const Flight& f,bool huntRelics,bool& orbit) {
    if (f.riftTarget()) return steer(f,f.rift,f.complete());
    if (huntRelics && f.relicPosition && f.elapsed<7) return steer(f,*f.relicPosition,false);
    if (f.mineMission()) return mineInput(f);
    const auto p=f.player.pos;
    if (f.factionId()==Faction::Outcasts) {
        for (auto wreck:f.wrecks)
            if (distance(p,wreck)<660) return steer(f,wreck,false);
    }
    const auto target=f.waypoint();
    if (f.operation.retrieval) return steer(f,target,false);
    const bool patrol=f.mission==2;
    const auto range=distance(target,p);
    // Stay close to the patrol zone. Otherwise only turn off course for
    // nearby threats. Do not leave a rescue/harvest channel to chase them.
    if (!patrol) {
        if (range>rescueRadius) orbit=false;
        if (range<25) orbit=true;
        if (orbit) return {175.f,false,true};
        if (range<155) return steer(f,target,false);
    }
    float best=patrol ? 530 : 495;
    const Enemy* closest=nullptr;
    for (const auto& e : f.enemies) {
        if (patrol && distance(e.pos,target)>patrolRadius+100) continue;
        const float d=distance(e.pos,p);
        if (d<best) { best=d; closest=&e; }
    }
    if (closest && (!patrol || range<patrolRadius)) return steer(f,closest->pos,false);
    if (patrol && range<125) return {120.f,false,true};
    return steer(f,target,range>850);
}

void compareEquipment() {
    constexpr struct { const char* name; Loadout fit; } builds[] = {
        {"Empty",{}}, {"Extra laser",{Module::Laser}}, {"Basic shield",{Module::None,Module::Shield}},
        {"Laser + shield",{Module::Laser,Module::Shield}},
        {"Laser + shield + tractor",{Module::Laser,Module::Shield,Module::Tractor}},
        {"Repair drones",{Module::Drones}},
        {"Full shop loadout",{Module::Laser,Module::Shield,Module::Tractor,Module::Drones}}
    };
    std::puts("faction,opponent,layout,module,flight,win,seconds,pylons_seconds,hull_damage,absorbed,escorts_lost");
    for (Faction side : {Faction::Relay,Faction::Foundry,Faction::Outcasts})
    for (bool second : {false,true})
    for (unsigned layout=0;layout<12;++layout)
    for (auto build : builds)
    for (int trial=0;trial<3;++trial) {
        const bool finale=trial!=0, dodge=trial==2;
        auto f=fleetTrial(side,second,layout,finale,build.fit);
        AssaultPilot pilot;
        Input in{};
        bool orbit=false;
        float pylons=0;
        int damage=0, absorbed=0, frames=0;
        for (;frames<fps*180 && !f.failed && !f.extracted;++frames) {
            if (!(frames%6)) {
                const bool noticed=f.mothership.timer<=Mothership::warningSeconds-.35f;
                in=finale ? pilot.controls(f,dodge && noticed) : controls(f,false,orbit);
            }
            f.update(1.f/fps,in);
            for (const auto& e:f.events) {
                if (e.type==Effect::PylonDown && e.amount==Mothership::pylons) pylons=f.elapsed;
                if (e.type==Effect::Damage) {
                    damage+=e.amount;
                    absorbed+=e.absorbed;
                }
            }
        }
        std::printf("%s,%s,%u,%s,%s,%d,%.2f,%.2f,%d,%d,%d\n",
                    roster(side).saveKey,roster(f.opponent()).saveKey,layout,build.name,
                    !finale ? "patrol" : dodge ? "evade" : "direct",f.extracted,float(frames)/fps,
                    pylons,damage,absorbed,3-f.liveWings());
    }
}

int technologies(const Profile& p) {
    return std::accumulate(p.researchTiers.begin(),p.researchTiers.end(),0);
}

struct Run {
    Profile p;
    unsigned seed;
    bool explore;
    int purchases=0, upgrades=0, firstRegion=0, fullFleet=0;
    int losses=0, relics=0, raids=0, dispatches=0, firstTech=0, lastTech=0;
    float seconds=0;
    std::array<std::array<int,areasPerRegion>,regionCount> failures{};

    Run(Faction faction,unsigned layout,bool alternate) : seed(layout), explore(alternate) {
        p.faction=faction;
        p.startMap(layout);
        p.chooseStarter(alternate);
    }
    void prepare() {
        // Maintain the squadron, invest in its lead ship and keep one project running.
        if (p.credits>=350 && p.missingPilot()!=vacant) p.retrieve(p.missingPilot());
        for (int i=1;i<p.berthLimit();++i) {
            if (p.berths[i].craft==vacant) {
                const bool needTug=p.faction==Faction::Outcasts &&
                    std::none_of(std::begin(p.berths),std::end(p.berths),[](const Berth& b){return b.craft==0;});
                if (!p.buyShip(i,needTug ? 0 : i==1 ? 1 : 2) && !needTug) p.buyShip(i,1);
            }
            if (p.berths[i].craft!=vacant && p.berths[i].pilot==vacant) {
                for (int j=0;j<pilotCount;++j) {
                    if (p.pilotBerth(j)!=vacant || p.pilots[j].recovering) continue;
                    if (!p.pilots[j].hired) p.recruit(j);
                    if (p.assign(i,j)) break;
                }
            }
        }
        if (!fullFleet && p.escorts().size()==3) fullFleet=p.map.rounds+1;
        const auto doctrine=[&](int tier){ return techAt(p.faction,sharedBranches,tier); };
        const auto specialty=[&](int tier){ return techAt(p.faction,sharedBranches+1,tier); };
        const Tech plan[]={Tech::Beacons, Tech::Refinery, doctrine(0), Tech::Triage, Tech::Drills,
            Tech::Drive, doctrine(1), Tech::Sifting, Tech::Network, Tech::Engineering, specialty(0),
            Tech::Mining, doctrine(2), Tech::Salvage, Tech::Academy, specialty(1), Tech::Compression, specialty(2)};
        static_assert(std::size(plan)==techsPerCampaign);
        for (Tech t:plan) if (p.canResearch(t)) { p.startResearch(t); break; }
        for (auto sys:{System::Hull,System::Weapon,System::Engine,System::Radar,System::Bombs}) {
            if (p.upgrade(p.leadBerth(),sys)) { ++upgrades; break; }
        }
        if (!explore) for (Tech t:plan) {
            if (p.project==t || !p.canResearch(t)) continue;
            if ((p.aether>=researchCost(t,false)+250 && p.research(t,false)) ||
                (p.stone>=researchCost(t,true)+4 && p.research(t,true))) { ++purchases; break; }
        }
        for (auto wing:p.escorts()) {
            if (p.credits<350) break;
            for (auto sys:{System::Weapon,System::Hull,System::Radar,System::Engine,System::Bombs})
                if (p.upgrade(wing.berth,sys)) { ++upgrades; break; }
        }
    }

    Target choose() const {
        if (!p.map.rounds) return p.map.opening();
        // Concentrate on one region. Score visible sites by strategic value,
        // risk, faction goals and rewards. Switch targets after repeated losses.
        Target best;
        int high=-100000;
        for (int r=0;r<regionCount;++r) {
            if (!p.charted(r)) continue;
            const auto& region=p.map.regions[r];
            if (region.owner()==Side::Friendly) continue;
            for (int a=0;a<areasPerRegion;++a) {
                if (region.areas[a]==Side::Friendly) continue;
                const auto op=p.operation(r,a);
                const auto type=facilityAt(r,a);
                const int held=region.count(Side::Friendly);
                int score=held*45-6*op.difficulty-4*op.defenders+op.credits/100;
                if (r==p.home) score+=7;
                if (type==Facility::Trading) score+=10;
                if (type==Facility::Lab && !p.holdings().count(type)) score+=12;
                if (type==Facility::Mine && p.faction==Faction::Foundry && p.factionProgress()<p.factionGoal()) score+=32;
                if (type==Facility::Rescue && p.faction==Faction::Relay) score+=25;
                if (p.faction==Faction::Outcasts && p.factionProgress()<p.factionGoal() && op.defenders) score+=19;
                if (!explore && hasRelic(op,op.round) && technologies(p)<techsPerCampaign) score+=18;
                if (explore && op.contested) score+=12;
                if (p.completed()<3 && op.mission==mineContract) score-=35;
                if (!p.escorts().size()) score-=op.defenders*25+op.difficulty*15;
                score-=failures[r][a]*45;
                if (score>high) { best={r,a}; high=score; }
            }
        }
        return best;
    }

    void fly(Target t,bool finale=false) {
        Flight f;
        const unsigned missionSeed=73u+2654435761u*p.sorties+t.region*areasPerRegion+t.area;
        const bool launched=finale ? p.launchFinale(f,missionSeed) : p.launch(f,t.region,t.area,missionSeed);
        assert(launched);
        const auto op=f.operation;
        int frames=0;
        Input in{};
        bool orbit=false;
        AssaultPilot assault;
        int equipped=0;
        for (int i=0;i<int(System::Count);++i) {
            equipped+=p.leadUpgrades().level(System(i));
            for (const auto& wing:f.wings) equipped+=wing.upgrades.level(System(i));
        }
        for (;frames<fps*240 && !f.extracted && !f.failed;++frames) {
            // Reconsider aim ten times per second. The alternate route also
            // tries the faster starter and takes relics only by chance.
            if (!(frames%6)) {
                in=finale ? assault.controls(f) : controls(f,!explore,orbit);
                in.turnRate=std::clamp(in.turnRate,-175.f,175.f);
            }
            f.update(1.f/fps,in);
        }
        const bool timeout=!f.extracted && !f.failed;
        const float duration=float(frames)/fps;
        seconds+=duration;
        losses+=int(f.wings.size())-f.liveWings();
        relics+=f.extracted && f.relic;
        if (!f.extracted && !op.defence && !finale) ++failures[op.region][op.area];
        const auto turn=p.settle(f,timeout);
        assert(turn.actor!=Side::Neutral);
        std::printf("%s,%u,%d,%d,%s,%d,%d,%d,%d,%d,%d,%d,%.2f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
            roster(p.faction).saveKey,seed,explore,op.round+1,contractFor(op).type,op.region,op.area,
            op.difficulty,op.defenders,op.defence,f.extracted,timeout,duration,f.player.hp,f.player.maxHp,
            int(f.wings.size()),f.liveWings(),f.kills,f.relic&&f.extracted,f.salvaged,p.credits,p.aether,p.stone,
            technologies(p),purchases,upgrades,p.map.count(Side::Friendly),p.factionProgress(),raids,dispatches,
            losses,p.map.won(),f.extracted ? f.scrap : 0,p.scrap,equipped);
    }

    bool run(bool conquest) {
        while (!p.map.won() && p.map.rounds<90) {
            const int before=p.map.rounds;
            prepare();
            if (!conquest && p.assaultReady()) fly(p.map.opening(),true);
            else {
                const auto t=choose();
                // Repeat the home rescue while Navigation opens the next route.
                fly(t.valid() ? t : p.map.opening());
            }
            while (p.map.phase!=Side::Friendly) {
                p.advanceAI();
                if (!p.map.defending()) continue;
                ++raids;
                if (!explore && p.squadronChance()>=80) {
                    ++dispatches;
                    const int wings=int(p.escorts().size());
                    p.respond(true);
                    losses+=wings-int(p.escorts().size());
                } else fly(p.map.pending);
            }
            assert(p.map.rounds==before+1 && p.map.valid(p.sorties));
            if (!firstRegion && p.map.count(Side::Friendly)) firstRegion=p.map.rounds;
            if (!firstTech && technologies(p)) firstTech=p.map.rounds;
            if (!lastTech && technologies(p)==techsPerCampaign) lastTech=p.map.rounds;
        }
        std::fprintf(stderr,"%s %u %s %s  %dr %d/%d flights %.1fm  firstRegion=%d fleet=%d tech=%d..%d (%d bought, %d relics) fits=%d  lost=%d raids=%d sent=%d goal=%d regions=%d\n",
            roster(p.faction).saveKey,seed,explore?"alternate":"focused",p.map.won()?"WIN":"STOP",p.map.rounds,
            p.completed(),p.sorties,seconds/60,firstRegion,fullFleet,firstTech,lastTech,purchases,relics,upgrades,
            losses,raids,dispatches,p.factionProgress(),p.map.count(Side::Friendly));
        return conquest ? p.map.conquered() : p.map.won();
    }
};
}
int main(int argc,char** argv) {
    if (argc==2 && std::string(argv[1])=="--equipment") {
        playtest::compareEquipment();
        return 0;
    }
    std::puts("faction,seed,alternate,round,mission,region,area,level,defenders,defence,win,timeout,seconds,hp,maxhp,wings,surviving,kills,relic,wrecks,credits,aether,stone,tech,bought,upgrades,regions,goal,raids,sent,lost,victory,scrap_banked,scrap_balance,equipped");
    bool won=true;
    const bool conquest=argc>1 && std::string(argv[1])=="--conquest";
    const int first=conquest ? 2 : 1;
    for (int i=first;i<std::max(argc,first+1);++i) {
        unsigned seed=i<argc ? unsigned(std::stoul(argv[i])) : 17u;
        for (bool alternate:{false,true})
            for (int side=0;side<campaign::playableFactionCount;++side)
                won&=playtest::Run(campaign::Faction(side),seed,alternate).run(conquest);
    }
    return won ? 0 : 1;
}
