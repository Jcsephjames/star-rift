#include "../tools/hangar/studies/hall/flightAnalysis.hpp"
#include <cassert>
#include <numeric>

using namespace passage;

// The 54-column prefix is shared by the original schema 4 and current events.
using Row = std::array<std::string,54>;
static Row event(const char* action, const char* kind, const char* source,
                 float amount=0, float raw=0, float hull=100) {
    Row row{};
    row[2]=action;
    row[3]=kind;
    row[4]=source;
    row[5]=std::to_string(amount);
    row[6]=std::to_string(raw);
    row[9]=std::to_string(hull);
    row[10]="100";
    return row;
}

static void highlightsAndFatalHit() {
    FlightAnalyser analyser;
    auto push = [&](const Row& row, float time) { analyser.add(row,time,.5f,.5f); };
    push(event("run_start","rift","Cinder Kestrel"),0);
    push(event("fusion_combined","Solar Engine",""),1);
    push(event("fusion_combined","Juggernaut",""),1);
    push(event("kill","laser","Shrike",1,10),2);
    push(event("kill","laser","Small asteroid"),2.5f);
    push(event("kill","enemy_bomb","Shrike",0,10),3);
    push(event("target_hit","enemy_laser","Small asteroid",300),3);
    push(event("target_hit","blades","Jackdaw",10),3);
    push(event("target_hit","laser","Jackdaw",20),3.5f);
    Row boss=event("kill","blades","Short Count",4,120);
    boss[8]="3";
    push(boss,4);
    push(event("target_hit","laser","Shrike",1),5);
    push(event("player_hit","enemy_laser","Shrike",0,7),5);
    push(event("player_hit","enemy_laser","Shrike",90,90,10),7);
    push(event("healing","equipment","Repair Drones",10,15,20),9);
    push(event("healing_pickup","health","",80,100),10);
    Row impact=event("player_hit","ship_collision","Shrike",100,150.64f,-8.067f);
    impact[8]="644.078";
    impact[11]="1";
    impact[53]="108.067";
    push(impact,12);
    push(event("player_hit","enemy_laser","Rook",0,7,-8.067f),12);
    push(event("death","cause","Collision with Shrike",0,0,0),12);
    push(event("run_end","death","",0,0,0),12);

    const auto a=analyser.finish();
    assert(a.kills==2 && a.shots==0);
    assert(a.death.valid && a.death.source=="Shrike" && a.death.boosting);
    assert(a.death.before==100 && a.death.lost==100);
    assert(a.death.resolved==108.067f && a.death.raw==150.64f && a.death.closing==644.078f);
    assert(a.damageTaken==190 && a.damage.size()==2 && a.damage[0].amount==100);
    assert(a.healing==90 && a.healingPotential==115 && a.fullHullSeconds==9);
    assert(!a.equipmentSummary && a.equipment.front().kills==1);
    const auto& clips=a.highlights;
    assert(clips.size()==7);
    assert(clips[0].fatal && clips[0].time==4 && clips[0].end==12);
    assert(clips[1].detail=="2 ships" && clips[1].moment==2);
    assert(clips[2].moment==7 && clips[2].detail=="10.0 HP left");
    assert(clips[3].detail=="30.0 in 1s" && clips[3].moment==3);
    assert(clips[4].detail=="Solar Engine" && clips[4].moment==1);
    assert(clips[5].detail=="7.0s unhurt" && clips[5].moment==0);
    assert(clips[6].detail=="Short Count" && clips[6].moment==4);
}

static void timedStatsAndWrap() {
    FlightAnalyser analyser;
    auto start=event("run_start","rift","Kestrel");
    start[11]="1";
    analyser.add(start,0,.98f,.5f);
    // A wrap should keep all dwell time along the two edges of the heatmap.
    analyser.add(event("boost","stop",""),1,.02f,.5f);
    analyser.add(event("equipment_used","A","Orbital Blades"),1,.02f,.5f);
    for (int i=0;i<100;++i) analyser.add(event("volley","player",""),1,.02f,.5f);
    Row item=event("equipment_summary","Juggernaut","fitted",5,11);
    item[7]="18";
    item[8]="22";
    analyser.add(item,6,.02f,.5f);
    analyser.add(event("accuracy","primary","bolts",3,10),6,.02f,.5f);
    analyser.add(event("run_end","victory",""),6,.02f,.5f);
    auto a=analyser.finish();
    assert(a.boostSeconds==1 && a.fullHullSeconds==6 && a.duration==6);
    assert(a.hits==3 && a.shots==10);
    assert(a.equipmentSummary && a.equipment.size()==1 && a.equipment[0].name=="Juggernaut");
    assert(a.equipment[0].uses==5 && a.equipment[0].kills==11 &&
           a.equipment[0].healing==18 && a.equipment[0].scrap==22);
    assert(!a.death.valid && a.highlights.size()==1);
    assert(std::accumulate(a.heat.begin(),a.heat.end(),0.f)==6);
    for(int row=0;row<a.rows;++row)
        for(int col=1;col<a.columns-1;++col) assert(a.heat[row*a.columns+col]==0);
}

int main() {
    highlightsAndFatalHit();
    timedStatsAndWrap();
    std::puts("Black Box highlights, fatal impacts, time-weighted heat, equipment and accuracy passed");
}
