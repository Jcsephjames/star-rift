#include "../tools/hangar/studies/hall/buildProgression.hpp"
#include <cassert>
#include <cstdio>

using namespace passage;

namespace {
struct Log {
    BuildAnalyser builder;
    int wave=1;
    void push(float time,const char* event,const char* kind="",const char* name="",
              float amount=0,int slot=-1,float raw=0,float hp=100,float maximum=100,unsigned id=0) {
        std::array<std::string,54> row{};
        row[1]=std::to_string(wave);
        row[2]=event; row[3]=kind; row[4]=name;
        row[5]=std::to_string(amount); row[6]=std::to_string(raw);
        row[9]=std::to_string(hp); row[10]=std::to_string(maximum);
        if (slot>=0) row[27]=std::to_string(slot);
        builder.add(row,time,id);
    }
    void hit(float time,float amount) { push(time,"target_hit","laser","Shrike",amount,2); }
    void kills(float start,int count,float hullLost) {
        push(start,"player_hit","enemy_laser","Shrike",hullLost);
        for (int i=0;i<count;++i) push(start+i*2,"kill","laser","Shrike",1);
    }
    void start() {
        push(0,"run_start","rift","Kestrel");
        push(0,"enemy_spawn","initial","Shrike",1000,2);
    }
    BuildProgression end(float time) {
        push(time,"run_end","death");
        return builder.finish();
    }
};

void sustainedOutput() {
    Log log;
    log.start();
    log.push(0,"wave_start","patrol");
    log.hit(5,60);
    log.push(10,"card_chosen","COMMON","Gravity Well",114);
    log.wave=2;
    log.push(15,"wave_start","patrol","",0,-1,0,75,150);
    log.hit(20,60);
    log.push(25,"card_chosen","COMMON","Proximity Mines",115);
    log.push(25,"fusion_combined","Singularity Mine");
    log.push(29,"equipment_captured","Captain","Unclaimed");
    log.push(30,"card_chosen","COMMON","Full Repair",0);
    log.wave=3;
    log.push(31,"wave_start","boss","",0,-1,0,100,125);
    log.push(31,"enemy_spawn","entry","Carrier",240,2,4);
    log.push(32,"target_hit","enemy_bomb","Carrier",30,2);
    log.push(32,"target_hit","laser","Large asteroid",100);
    log.push(33,"target_hit","blades","Carrier",80,2);
    log.push(35,"equipment_installed","Captain","Siege");
    log.push(39,"fusion_offered","Not taken");
    log.push(42,"equipment_replaced","Siege","Phase");
    log.push(46,"player_hit","ship_collision","Carrier",18);
    log.push(55,"target_hit","ram","Carrier",400,2); // 130 HP left.
    log.push(55,"kill","ram","Carrier",4,2);
    log.push(55,"kill","enemy_bomb","Shrike",0,3);
    log.push(60,"player_hit","enemy_laser","Shrike",2);
    log.push(61,"salvage_chosen","RARE","Cooling",77);
    log.push(61,"enemy_spawn","entry","Shrike",10,2);
    log.hit(61,100);
    const auto build=log.end(61);
    assert(build.windows.size()==3 && build.comparable && build.spike==1);
    assert(build.early.start==0 && build.early.end==30 && build.early.label=="W1-2");
    assert(build.early.dps==4 && build.baseline.dps==4 && !build.baseline.boss);
    assert(build.late.boss && build.late.dps==7 && build.late.damage==210);
    assert(build.late.kills==1 && build.late.kpm==2 && build.late.hullLost==20);
    assert(build.entries.size()==3 && build.entries[1].wave==2 && build.entries[1].hull==50);
    assert(build.early.entryHull==100 && build.late.entryHull==80 && build.late.entryWave==3);
    assert(build.picks.size()==6 && build.recent.size()==3);
    assert(!build.picks[0].recent && !build.picks[4].recent);
    assert(build.recent[0].time==25 && build.recent[1].fusion && build.picks[2].recent);
    assert(build.recent[2].name=="Siege" && build.picks.back().name=="Cooling");
    const auto& tail=build.windows.back();
    assert(tail.start==60 && tail.end==61 && tail.damage==10);
    assert(!tail.reliable && tail.dps==0 && tail.entryHull==-1);
}

void noFalseSpikes() {
    for (int scenario=0;scenario<5;++scenario) {
        Log log;
        log.start();
        if (scenario!=0) {
            log.hit(5,scenario==1?1:30);
            log.hit(20,scenario==1?1:30);
        }
        if (scenario==2) {
            log.hit(44.95f,200); // One volley straddling the midpoint.
            log.hit(45.05f,200);
        } else {
            log.hit(33,200);
            log.hit(48,scenario==3?1:200);
        }
        const auto b=log.end(scenario==4?55:60);
        assert(b.windows.size()==2 && b.spike<0 && b.recent.empty());
        assert(b.comparable==(scenario==3));
    }
    Log shortLog;
    shortLog.start();
    shortLog.hit(1,100);
    const auto b=shortLog.end(3);
    assert(!b.comparable && b.spike<0 && !b.windows[0].reliable);
}

void asteroidDamage() {
    Log log;
    log.wave=0;
    log.push(0,"run_start","asteroids","Kestrel");
    log.push(1,"target_hit","laser","Small asteroid",30);
    log.push(2,"kill","laser","Small asteroid");
    const auto b=log.end(20);
    assert(b.asteroids && b.windows[0].label=="Rocks");
    assert(b.windows[0].dps==1.5f && b.windows[0].kpm==3 && !b.comparable);
}

void neutralDamage() {
    Log log;
    log.push(0,"run_start","rift","Kestrel");
    log.push(1,"enemy_spawn","entry","Shrike",100,1,0,100,100,41);
    log.push(1,"enemy_spawn","entry","Shrike",100,2,0,100,100,42);
    // The rock is in slot 1 but the target is ship 42, in slot 2.
    log.push(2,"target_hit","asteroid_collision","Shrike",60,1,0,100,100,42);
    log.push(3,"target_hit","enemy_bomb","Shrike",10,2);
    log.hit(5,100);
    // The sole remaining Shrike can also be identified in older logs.
    log.push(6,"target_hit","asteroid_collision","Shrike",25,9);
    log.push(7,"target_hit","laser","Shrike",100,1);
    const auto b=log.end(30);
    assert(b.windows[0].damage==30+75);
}

void breakoutThresholds() {
    for (int scenario=0;scenario<7;++scenario) {
        Log log;
        log.push(0,"run_start",scenario==1?"wing_leader":"rift","Kestrel");
        log.kills(1,scenario==2?0:2,2);
        log.kills(31,scenario==2?4:2,2);
        log.kills(61,scenario==3?4:5,5);
        if (scenario==4) log.push(75,"wave_start","boss");
        log.kills(91,scenario==3?9:5,scenario==5?6:5);
        auto b=log.end(scenario==6?119:120);
        // The absolute +6/min requirement is stronger than 1.5x at low
        // pace. Each half must qualify and the whole minute must be safe.
        assert(b.breakoutEligible==(scenario==0 || scenario==3 || scenario==5));
        assert((b.breakout>=0)==(scenario==0));
    }
    Log log;
    log.start();
    log.kills(1,8,20);
    log.push(32,"wave_start","boss");
    log.push(65,"wave_start","patrol"); // Bins 1 and 2 both overlap a boss.
    log.kills(91,8,20);
    log.kills(121,11,0); // +6/min but short of 1.5x.
    log.push(144,"fusion_combined","Solar Engine");
    log.kills(151,12,20);
    log.kills(181,13,20);
    log.kills(211,14,0); // An even faster later minute must not displace it.
    auto b=log.end(240);
    assert(b.openingIndices[0]==0 && b.openingIndices[1]==3 && b.opening.kpm==16);
    assert(b.breakoutEligible && b.breakout==5 && b.breakoutMinute.kpm==25);
    assert(b.breakoutMinute.start==150 && b.breakoutMinute.end==210);
    assert(b.breakoutRecent.size()==1 && b.picks[0].nearBreakout);
}
}

int main() {
    sustainedOutput();
    noFalseSpikes();
    asteroidDamage();
    neutralDamage();
    breakoutThresholds();
    std::puts("Build timeline, capped damage, wave entries and sustained output checks passed");
}
