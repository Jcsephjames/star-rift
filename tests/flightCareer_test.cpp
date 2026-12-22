#include "../tools/hangar/studies/hall/careerExport.hpp"
#include <sstream>
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <unistd.h>

using namespace passage;

namespace {
using Fields=std::vector<std::string>;
struct Recording {
    std::ofstream out;
    int schema, width;
    std::string started;
    Recording(const std::string& path,const char* ship="Kestrel",int version=5,
              const char* mode="rift",const char* difficulty="Rift",const std::string& utc="")
        :out(path),schema(version),width(version==3?41:version==4?54:56),started(utc) {
        Fields header(width);
        header[0]="time_s"; header[1]="wave"; header[2]="event";
        header[15]="schema"; header[17]="player_x"; header[21]="heading_deg";
        header[40]="melee_dr";
        if (version>=4) { header[41]="started_utc"; header[53]="resolved_damage"; }
        if (version>=5) { header[54]="draft_scrap"; header[55]="enemy_id"; }
        write(header);
        row(0,1,"run_start",mode,ship);
        row(0,1,"settings","difficulty",difficulty);
        if (version>=4) row(0,1,"settings","arena","",1920,1080);
    }
    void write(const Fields& fields) {
        for (int i=0;i<width;++i) out<<(i?",":"")<<fields[i];
        out<<'\n';
    }
    void row(float time,int wave,std::string event,std::string kind="",std::string subject="",
             int amount=0,int raw=0,int hull=100,int context=0,int boost=0,int score=0,int maximum=100,
             int slot=-1) {
        Fields fields(width);
        fields[0]=std::to_string(time); fields[1]=std::to_string(wave);
        fields[2]="\""+event+"\""; fields[3]="\""+kind+"\""; fields[4]="\""+subject+"\"";
        fields[5]=std::to_string(amount); fields[6]=std::to_string(raw);
        fields[8]=std::to_string(context); fields[9]=std::to_string(hull); fields[10]=std::to_string(maximum);
        fields[11]=std::to_string(boost); fields[13]=std::to_string(score); fields[15]=std::to_string(schema);
        fields[27]=std::to_string(slot);
        if (schema>=4) fields[41]=started;
        if (schema>=5 && slot>=0) fields[55]="25";
        write(fields);
    }
    void finish(float time,int wave,const char* outcome,int score=0) {
        row(time,wave,"run_end",outcome,"",0,0,0,0,0,score);
        out.close();
        assert(out);
    }
};

const CareerRow& row(const std::vector<CareerRow>& rows,const std::string& name) {
    auto it=std::find_if(rows.begin(),rows.end(),[&](const auto& r){return r.name==name;});
    assert(it!=rows.end());
    return *it;
}

void checkCareer(const std::string& dir) {
    const std::string win=dir+"a.csv", loss=dir+"b.csv", old=dir+"c.csv", quit=dir+"d.csv",
        wing=dir+"e.csv",classic=dir+"f.csv";
    {
        Recording a(win);
        a.row(1,1,"card_chosen","COMMON","Repair Drones",47);
        a.row(2,1,"card_chosen","RARE","Repair Drones",47);
        a.row(3,1,"card_chosen","RARE","Overdrive Boost",100);
        a.row(4,1,"card_chosen","RARE","Flamethrower Exhaust",109);
        a.row(4,1,"fusion_combined","Solar Engine");
        a.row(5,1,"equipment_captured","Admiral","Ignored salvage");
        a.row(5,1,"card_chosen","RARE","Overdrive Boost",100); // Existing fusion rank.
        a.row(6,1,"equipment_used","prototype","Sample");
        a.row(7,1,"equipment_replaced","Repair Drones","Siege Field");
        a.row(8,1,"salvage_chosen","RARE","Momentum",70);
        a.row(9,1,"player_hit","enemy_laser","Shrike",17,25,83);
        a.row(10,2,"wave_start","boss");
        a.row(11,2,"kill","laser","Boss",1,360,100,3);
        a.row(12,2,"victory","objective");
        a.row(13,3,"card_chosen","RARE","Missile Swarm",104);
        a.row(14,3,"player_hit","ship_collision","Soot Moth",100,151,-8,644,1);
        a.row(14,3,"player_hit","enemy_laser","Rook",0,8,-8);
        a.row(14,3,"equipment_summary","Missile Swarm","fitted");
        a.row(14,3,"accuracy","primary","bolts",7,10);
        a.finish(14,3,"death",6300);
    }
    {
        Recording b(loss,"Kestrel",4);
        b.row(3,1,"player_hit","enemy_laser","Soot Moth",30,30,70);
        b.row(4,1,"player_hit","enemy_laser","Soot Moth",70,95,-25);
        b.finish(4,1,"death",22);
    }
    {
        Recording c(old,"Quick Draft",3);
        c.row(1,1,"wave_start","patrol");
        c.row(2,2,"player_hit","enemy_laser","Quick Draft",43,47,-4);
        c.finish(2,2,"death",4);
    }
    Recording(quit).finish(.8f,1,"abandoned");
    {
        Recording e(wing,"Shrike",5,"wing_leader","Surge");
        e.row(1,19,"state");
        e.row(4,5,"wave_start","boss");
        e.finish(8,5,"victory",2000);
    }
    {
        Recording f(classic,"Kestrel");
        f.row(0,1,"settings","draft","classic");
        f.finish(4,1,"victory");
    }
    FlightCareer career;
    career.load({win,loss,old,quit,wing,classic,win});
    const auto r=career.report();
    const auto& t=r.total;
    assert(t.flights==6 && t.decided==5 && t.wins==3 && t.quit==1 && t.legacy==1);
    assert(t.deaths==3 && t.survivalDeaths==1 && t.boostDeaths==1 && t.fullHullDeaths==1);
    assert(t.winRate()==60 && t.bestWave==3 && t.waveFlights==4 && t.meanWave()==1.75f);
    assert(t.kills==27 && t.bosses==1 && t.damage==260 && t.scoreFlights==4 && t.bestScore==6300);
    assert(t.shots==10 && t.hits==7 && r.ships.front().name=="Kestrel");
    assert(r.ships.front().file==win && row(r.ships,"Dispatch").file.empty());
    assert(r.causes.size()==2 && r.causes.front().deaths==2 && r.causes.front().damage==113);
    assert(r.sources.size()==3 && row(r.sources,"Dispatch").detail=="Enemy lasers");
    assert(row(r.causes,"Ship collisions").file==win && row(r.causes,"Ship collisions").boostDeaths==1);
    assert(r.builds.size()==6 && row(r.builds,"Repair Drones").flights==1);
    assert(row(r.builds,"Solar Engine").detail=="Fusion" && row(r.builds,"Momentum").detail=="Build card");
    assert(r.loadouts.size()==3 && row(r.loadouts,"Overdrive Boost + Repair Drones").wins==1);
    assert(row(r.loadouts,"Repair Drones + Solar Engine").wins==1);
    assert(row(r.loadouts,"Siege Field + Solar Engine").wins==1);
    assert(r.setups.size()==1 && r.setups.front().name=="Siege Field + Solar Engine");
    assert(r.spikes.size()==3);
    const auto& one=row(r.spikes,"Wave 1");
    assert(one.flights==5 && one.decided==4 && one.deaths==1 && one.quit==1 && one.risk()==25);
    assert(one.damage==117 && one.file==loss && row(r.spikes,"Wave 2").file==win);
    assert(row(r.spikes,"Wave 3").deaths==1 && row(r.spikes,"Wave 3").survivalDeaths==1);
    const auto filtered=career.report({"Rift Fight","Rift","Kestrel"});
    assert(filtered.total.flights==3 && filtered.total.decided==2 && filtered.total.winRate()==50);
    assert(career.report({"","Surge",""}).spikes.empty());
    assert(career.report({"Classic Rift","",""}).total.wins==1);
    assert(career.report({"Rift Fight","","Dispatch"}).total.scoreFlights==0);
    assert(career.report({"","Surge","Kestrel"}).total.flights==0);
    assert(career.modes.size()==3 && career.ships.size()==3 && career.difficulties.size()==2);
    // Wave three has one death from one visit. Keep it behind waves with
    // at least five decisions, even if its raw percentage looks worse.
    Recording(dir+"g.csv").finish(5,1,"victory");
    assert(career.addFile(dir+"g.csv") && !career.addFile(dir+"g.csv"));
    assert(career.report().spikes.front().wave==1);
    career.load({});
    assert(career.report().ships.empty() && career.modes.empty());
}

void checkSetups(const std::string& dir) {
    const auto summary=dir+"summary.csv", legacy=dir+"legacy.csv", activation=dir+"activation.csv";
    {
        Recording a(summary);
        a.row(1,1,"card_chosen","COMMON","Orbital Blades",44);
        a.row(4,2,"victory","objective");
        a.row(4,2,"equipment_summary","Repair Drones","fitted");
        a.row(4,2,"equipment_summary","Bomb Bay","fitted");
        a.row(4,2,"equipment_summary","Orbital Blades","earlier");
        a.finish(4,2,"victory");
    }
    {
        Recording b(legacy,"Kestrel",3);
        b.row(0,1,"settings","draft","equipment");
        b.row(1,1,"card_chosen","RARE","Bomb Bay",69);
        b.row(2,1,"card_chosen","RARE","Repair Drones",47);
        b.finish(7,2,"victory");
    }
    {
        Recording c(activation,"Kestrel",4);
        c.row(2,1,"equipment_used","A","Orbital Blades");
        c.finish(7,1,"death");
    }
    FlightCareer career;
    career.load({legacy,summary,activation});
    const auto report=career.report();
    assert(report.setups.size()==1 && report.setups.front().name=="Bomb Bay + Repair Drones");
    assert(report.setups.front().flights==2 && report.setups.front().wins==2);
    assert(report.setups.front().file==summary && report.setups.front().legacy==1);
    assert(report.loadouts.size()==1 && report.loadouts.front().flights==2);
    assert(row(report.builds,"Orbital Blades").flights==2);
}

void checkAsteroidsSprint(const std::string& dir) {
    Recording r(dir+"sprint.csv","Kestrel",5,"asteroids");
    r.row(15,0,"milestone","asteroids_100");
    r.row(21,0,"player_hit","asteroid_collision","Large asteroid",100,150,0);
    r.finish(21,0,"death");
    FlightCareer career;
    career.load({dir+"sprint.csv"});
    const auto report=career.report();
    assert(report.total.wins==1 && report.total.decided==1 && report.total.survivalDeaths==1);
    assert(report.total.deaths==1 && report.spikes.empty());
}

void checkWaveEntries(const std::string& dir) {
    std::vector<std::string> paths;
    for (int i=0;i<6;++i) paths.push_back(dir+"wave-"+std::to_string(i)+".csv");
    {
        Recording r(paths[0]);
        // A second row on the same tick cannot overwrite the first observation.
        r.row(3,2,"state","","",0,0,90,0,0,0,120);
        r.row(3,2,"wave_start","boss");
        r.row(4,2,"player_hit","ship_collision","Shrike",100,105,-5);
        r.finish(4,2,"death");
    }
    {
        Recording r(paths[1]);
        r.row(2,2,"wave_start","patrol","",0,0,125,0,0,0,125);
        r.row(3,2,"player_hit","enemy_laser","Rook",25,25,100,0,0,0,125);
        r.row(4,2,"player_hit","ship_collision","Shrike",100,105,-5,0,0,0,125);
        r.finish(4,2,"death");
    }
    {
        Recording r(paths[2]);
        r.row(3,2,"wave_start","patrol","",0,0,80,0,0,0,160);
        r.finish(4,2,"abandoned"); // Known entry but no outcome on wave 2.
    }
    {
        Recording r(paths[3],"Kestrel",3);
        r.row(3,2,"player_hit","ship_collision","Shrike",20,50,-30);
        r.finish(3,2,"death");
    }
    {
        Recording r(paths[4]);
        r.row(3,2,"wave_start","boss","",0,0,15,0,0,0,0); // Unknown maximum.
        r.finish(4,2,"victory");
    }
    {
        Recording r(paths[5]);
        r.row(3,2,"healing_pickup","health","",15,25,75);
        r.finish(5,3,"abandoned");
    }
    FlightCareer career;
    career.load(paths);
    const auto report=career.report();
    const auto& w=row(report.spikes,"Wave 2");
    assert(w.flights==6 && w.entrySamples==5 && w.hurtEntries==4);
    assert(w.meanEntryHull()==61 && w.hurtEntryRate()==80);
    assert(w.hurtDecided==3 && w.hurtDeaths==2 && std::abs(w.hurtRisk()-200.f/3)<.001f);
    assert(w.fullDecided==1 && w.fullDeaths==1 && w.fullRisk()==100);
    assert(w.fullHullDeaths==1 && w.deaths==3 && w.decided==5);
    assert(row(report.spikes,"Wave 3").entrySamples==0);
    assert(row(report.spikes,"Wave 1").hurtDecided==0);
}

void checkRecent(const std::string& dir) {
    // Alternate old epoch names, modern date names and renamed imports that
    // carry started_utc. The order of ingestion must not determine recency.
    std::vector<std::string> files;
    for (int day=1;day<=12;++day) {
        const auto date="2024-01-"+std::string(day<10?"0":"")+std::to_string(day);
        const auto stamp=std::to_string(1704067200000000LL+(day-1)*86400000000LL);
        const int schema=day%2?3:day%4?5:4;
        files.push_back(dir+(schema==3?"run-"+stamp:schema==4?"run-"+date+"_000000Z-rift-"+stamp:
                                 "renamed-"+std::to_string(day))+".csv");
        Recording r(files.back(),"Kestrel",schema,"rift","Rift",schema==5?date+"T00:00:00Z":"");
        if (day==10) r.row(8,day,"victory","objective");
        r.finish(10,day,day<=3?"victory":"death");
    }
    files.push_back(dir+"quit.csv");
    Recording(files.back(),"Kestrel",5,"rift","Rift","2024-01-30T00:00:00Z").finish(1000,50,"abandoned");
    files.push_back(dir+"other-ship.csv");
    Recording(files.back(),"Shrike",5,"rift","Rift","2024-01-31T00:00:00Z").finish(8,2,"death");
    files.push_back(dir+"other-mode.csv");
    Recording(files.back(),"Kestrel",5,"wing_leader","Rift","2024-02-01T00:00:00Z").finish(9,5,"victory");
    files.push_back(dir+"other-difficulty.csv");
    Recording(files.back(),"Kestrel",5,"rift","Surge","2024-02-02T23:09:08Z").finish(6,1,"victory");
    FlightCareer career;
    std::reverse(files.begin(),files.end());
    career.load(files);
    const auto filtered=career.report({"Rift Fight","Rift","Kestrel"});
    assert(filtered.total.flights==13 && filtered.total.seconds==1120);
    assert(filtered.lifetime.flights==12 && filtered.lifetime.wins==4 && filtered.lifetime.seconds==120);
    assert(filtered.recent.flights==10 && filtered.recent.seconds==100 && filtered.recent.wins==2);
    assert(filtered.recent.survivalDeaths==1 && filtered.recent.deaths==9 && filtered.recent.meanWave()==7.5f);
    assert(filtered.form.size()==10 && filtered.form.front().date=="2024-01-12");
    assert(filtered.form.back().date=="2024-01-03" && filtered.form.back().file.empty());
    assert(filtered.form.back().timeUtc=="00:00");
    for (size_t i=0;i<filtered.form.size();++i) assert(filtered.form[i].bestWave==12-int(i));
    const auto all=career.report();
    assert(all.form.front().date=="2024-02-02" && all.form[1].detail=="Wing Leader");
    assert(all.form.front().timeUtc=="23:09");
    assert(all.form[2].name=="Shrike" && all.form[3].date=="2024-01-12");
    const auto only=career.report({"Wing Leader","",""});
    assert(only.form.size()==1 && only.recent.wins==1 && only.lifetime.wins==1);
    assert(career.report({"Classic Rift","",""}).form.empty());

    const auto tie=dir+"run-2024-02-03_000000Z-rift-170691840000";
    for (const auto* suffix:{"0100-10.csv","0100-9.csv","0200.csv"}) {
        Recording(tie+suffix).finish(5,1,"death");
        assert(career.addFile(tie+suffix));
    }
    const auto tied=career.report();
    assert(tied.form[0].file==tie+"0200.csv");
    assert(tied.form[1].file==tie+"0100-10.csv" && tied.form[2].file==tie+"0100-9.csv");
}

void checkBreakouts(const std::string& dir) {
    const auto minute=[](Recording& r,int wave,int loss) {
        // The first observation of this window precedes the next wave.
        r.row(60.1f,wave,"state");
        r.row(62,wave+1,"wave_start","patrol");
        for (int t:{65,95})
            for (int i=0;i<5;++i) r.row(t+i,wave+1,"kill","laser","Rook",1);
        r.row(110,wave+1,"player_hit","enemy_laser","Rook",loss,loss,96-loss);
    };
    const auto opening=[](Recording& r,int wave) {
        r.row(1,1,"card_chosen","COMMON","Orbital Blades",44);
        r.row(2,1,"card_chosen","COMMON","Repair Drones",47);
        r.row(5,1,"kill","laser","Rook",1);
        r.row(25,1,"player_hit","enemy_laser","Rook",4,4,96);
        r.row(30,1,"kill","laser","Rook",1);
        r.row(31,wave,"wave_start","patrol");
        r.row(35,wave,"kill","laser","Rook",1);
        r.row(60,wave,"kill","laser","Rook",1);
    };
    FlightCareer career;
    const auto record=[&](const char* name,int schema,int wave,int loss,int end,const char* outcome,
                          const char* mode="rift") {
        const auto path=dir+name+".csv";
        Recording r(path,"Kestrel",schema,mode);
        if (schema==4) r.row(0,1,"settings","draft","classic");
        opening(r,wave);
        minute(r,wave,loss);
        r.finish(end,wave+1,outcome);
        assert(career.addFile(path));
    };
    record("surge",5,2,10,120,"victory");
    record("classic",4,4,0,120,"death");
    record("costly",5,2,11,120,"death"); // Eligible but more hull lost per kill.
    record("quit",5,3,10,120,"exit");
    record("short",5,2,0,119,"death");
    record("legacy",3,2,0,120,"death");
    record("other",5,2,0,120,"death","wing_leader");
    for (int schema:{4,5}) {
        const auto path=dir+"boss-"+std::to_string(schema)+".csv";
        Recording r(path,"Kestrel",schema);
        opening(r,2);
        // A long boss encounter marks two windows even when the wave
        // itself wasn't labelled as a boss. Only the final 30s are clear.
        r.row(61,2,"enemy_spawn","enemy","Titan",100,3,96,0,0,0,100,2);
        r.row(92,2,"target_hit","laser","Titan",10,0,96,0,0,0,100,2);
        for (int t:{95,125})
            for (int i=0;i<5;++i) r.row(t+i,2,"kill","laser","Rook",1);
        r.finish(150,2,"death");
        assert(career.addFile(path));
    }
    const auto report=career.report();
    assert(report.total.flights==9 && report.total.breakoutEligible==4 && report.total.breakouts==3);
    assert(report.eligible.size()==4 && report.eligible.front().pace.openingKills==4);
    assert(report.eligible.front().pace.kills==10 && report.eligible.front().pace.loss==1);
    std::ostringstream csv;
    careerExport::breakouts(csv,report);
    std::istringstream rows(csv.str());
    std::string line;
    int lines=0;
    while (std::getline(rows,line)) {
        std::array<std::string,14> columns;
        assert(flightFrames::split(line,columns));
        if (++lines==4) assert(columns[5]=="loss" && columns[9].empty() && columns[13].empty());
    }
    assert(lines==5);
    assert(report.total.breakoutWaveSum==9 && report.total.meanBreakoutWave()==3);
    for (auto group:{&report.ships,&report.builds,&report.loadouts,&report.setups}) {
        assert(!group->empty());
        for (const auto& item:*group) assert(item.breakoutEligible==4 && item.breakouts==3);
    }
    for (auto group:{&report.lifetime,&report.recent}) {
        assert(group->breakoutEligible==3 && group->breakouts==2 && group->meanBreakoutWave()==3);
    }
    const auto rift=career.report({"Rift Fight","",""});
    assert(rift.recent.breakoutEligible==2 && rift.recent.breakouts==1);
    assert(rift.eligible.size()==3);
    for (const auto& flight:rift.form) {
        assert(flight.timeUtc.empty());
        const bool surge=flight.file==dir+"surge.csv";
        assert(flight.breakoutWave==(surge?2:0) && flight.breakoutSeconds==(surge?60:0));
        assert(flight.breakoutEligible==(surge || flight.file==dir+"costly.csv"));
    }
    assert(career.report({"Wing Leader","",""}).total.meanBreakoutWave()==0);
}

void checkExclusions(const std::string& dir) {
    Recording(dir+"campaign.csv","Ship",5,"campaign").finish(1,1,"victory");
    Recording(dir+"hunt.csv","Ship",5,"raider_hunt").finish(1,1,"death");
    Recording(dir+"zero.csv").finish(0,1,"restart");
    Recording(dir+"partial.csv").row(2,1,"state");
    {
        Recording r(dir+"debug.csv");
        r.row(0,1,"settings","spawns","",1,1,100,1);
        r.finish(12,1,"victory");
    }
    {
        Recording r(dir+"truncated.csv");
        r.row(2,1,"log_limit","rows_omitted");
        r.finish(12,1,"victory");
    }
    {
        Recording r(dir+"reversed.csv");
        r.row(14,1,"state");
        r.finish(12,1,"victory");
    }
    std::ofstream(dir+"bad.csv")<<"bad\n";
    FlightCareer career;
    for (const char* file:{"campaign.csv","hunt.csv","zero.csv","partial.csv","debug.csv",
                           "truncated.csv","reversed.csv","bad.csv","missing.csv"})
        assert(!career.addFile(dir+file));
    assert(career.report().total.flights==0);
}
} // namespace

int main() {
    auto temp=(std::filesystem::temp_directory_path()/"rift-career.XXXXXX").string();
    if (!mkdtemp(temp.data())) return 1;
    checkCareer(temp+"/");
    checkSetups(temp+"/");
    checkAsteroidsSprint(temp+"/");
    checkWaveEntries(temp+"/");
    checkRecent(temp+"/");
    checkBreakouts(temp+"/");
    checkExclusions(temp+"/");
    std::filesystem::remove_all(temp);
    std::puts("Black Box career, legacy logs, loadouts, survival, filters, waves and breakouts passed");
}
