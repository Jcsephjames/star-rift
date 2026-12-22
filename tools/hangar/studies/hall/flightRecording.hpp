#pragma once
#include "flightAnalysis.hpp"
#include "buildProgression.hpp"
#include "flightFrames.hpp"
#include "savePaths.hpp"
#include <raylib.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <string>
#include <vector>

namespace passage {
struct FlightRecording {
    enum Cue { None, Hit, Kill, Shot };
    struct Sample {
        float time, heading, health;
        Vector2 pos, target;
        int score, wave;
        Cue cue;
    };
    // The contact row follows player_hit on the same tick, even if both
    // ships were destroyed before the next five-Hz sample.
    struct Contact {
        bool valid=false;
        Vector2 position{}, velocity{};
    } impact;
    unsigned attacker=0;
    std::string file, ship, mode, started, outcome, difficulty;
    std::vector<Sample> path;
    std::vector<float> hits;
    FlightAnalysis analysis;
    BuildProgression build;
    flightFrames::Track frames;
    float duration() const { return path.empty() ? 0 : path.back().time; }

    // Older events end with resolved_damage. Ignore extra columns appended by
    // newer recorders, which do not move the prefix used by this reader.
    bool read(const std::string& source) {
        std::ifstream input(source);
        char line[2048];
        std::array<std::string,54> row;
        if (!input.getline(line,sizeof line) || !flightFrames::split(line,row) ||
            row[0]!="time_s" || row[15]!="schema" || row[17]!="player_x" ||
            row[21]!="heading_deg" || row[53]!="resolved_damage") return false;
        const bool hasIds=std::string_view(line).find(",draft_scrap,enemy_id")!=std::string_view::npos;
        return hasIds?readEvents<56>(source,input):readEvents<54>(source,input);
    }

private:
    template<size_t N>
    bool readEvents(const std::string& source,std::istream& input) {
        using flightFrames::value;
        char line[2048];
        std::array<std::string,N> row;
        FlightAnalyser analyser;
        BuildAnalyser builder;
        size_t pilotIndex=0;
        float lethalTime=-1;
        std::string lethalSource,contactKind;
        float width=0, height=0;
        while (input.getline(line,sizeof line)) {
            if (!flightFrames::split(line,row) || (row[15]!="5" && row[15]!="4")) return false;
            const auto& event=row[2];
            if (mode.empty()) {
                if (event!="run_start" || row[4].empty() || row[4].size()>64) return false;
                if (row[3]=="rift") mode="Rift Fight";
                else if (row[3]=="asteroids") mode="Asteroids";
                else if (row[3]=="wing_leader") mode="Wing Leader";
                else return false;
                ship=row[4];
                started=row[41];
            }
            if (event=="settings") {
                if (row[3]=="arena") {
                    width=value(row[5]);
                    height=value(row[6]);
                    if (!(width>=1 && height>=1) || !path.empty()) return false;
                    frames.load(source.c_str(),width,height);
                }
                if (row[3]=="draft" && row[4]=="classic" && mode=="Rift Fight") mode="Classic Rift";
                if (row[3]=="difficulty") difficulty=row[4];
            }
            // A truncated old trace has no reliable final segment.
            if (event=="log_limit") return false;
            const float time=value(row[0]);
            if (!(time>=0) || (!path.empty() && time<path.back().time)) return false;
            unsigned enemyId=0;
            if constexpr (N>=56) {
                const float id=value(row[55]);
                if (id>0) enemyId=unsigned(id);
            }
            builder.add(row,time,enemyId);
            if (!width) {
                analyser.add(row,time,0,0);
                continue;
            }
            const float maxHull=value(row[10]);
            if (!(maxHull>0)) return false;
            const float heading=value(row[21]), health=value(row[9])/maxHull;
            const float score=value(row[13]), wave=value(row[1]);
            const Vector2 pos{value(row[17])/width,value(row[18])/height};
            if (!std::isfinite(pos.x+pos.y+heading+health+score+wave)) return false;
            // Merge pilot observations between event timestamps. Use the same
            // motion for the map, the dwell-time heatmap and boost accounting.
            while (pilotIndex<frames.pilotCount()) {
                const auto p=frames.pilot(pilotIndex);
                if (p.time>=time) break;
                ++pilotIndex;
                if (path.empty() || p.time<=path.back().time) continue;
                path.push_back({p.time,p.heading,p.hull,p.pos,{},path.back().score,path.back().wave,None});
                analyser.sample(p.time,p.pos,p.hull,p.boosting);
            }
            const Vector2 target{value(row[23])/width,value(row[24])/height};
            Cue cue=None;
            if (event=="player_hit" && value(row[5])>0) {
                cue=Hit;
                hits.push_back(time);
                if (health<=0 && lethalTime<0) {
                    lethalTime=time;
                    lethalSource=row[4];
                    if (row[3]=="ship_collision") contactKind="ship_open";
                    if (row[3]=="asteroid_collision") contactKind="rock_open";
                    attacker=enemyId;
                }
            } else if (event=="contact" && time==lethalTime && row[4]==lethalSource &&
                       !contactKind.empty() && row[3]==contactKind && !impact.valid) {
                const Vector2 velocity{value(row[25])/width,value(row[26])/height};
                if (std::isfinite(target.x+target.y+velocity.x+velocity.y)) impact={true,target,velocity};
            } else if (event=="kill") cue=Kill;
            else if (event=="volley" && row[3]=="player") cue=Shot;
            path.push_back({time,heading,std::clamp(health,0.f,1.f),pos,target,int(score),int(wave),cue});
            analyser.add(row,time,pos.x,pos.y);
            if (event=="run_end") {
                if (time<=0 || path.size()<2) return false;
                outcome=row[3];
                file=source;
                analysis=analyser.finish();
                build=builder.finish();
                if (build.spike>=0) {
                    const auto& w=build.windows[build.spike];
                    char detail[96];
                    std::snprintf(detail,sizeof detail,"%s   ·   %.1f → %.1f DPS",
                                  w.label.c_str(),build.baseline.dps,w.dps);
                    // Keep the fatal replay first and include the lead-in
                    // before the rise, so the change in pace is visible.
                    const auto pos=analysis.highlights.begin()+
                        (!analysis.highlights.empty() && analysis.highlights.front().fatal);
                    analysis.highlights.insert(pos,{"Power surge",detail,w.start-5,w.end,false,w.start});
                }
                if (build.breakout>=0) {
                    const auto& w=build.breakoutMinute;
                    char detail[96];
                    std::snprintf(detail,sizeof detail,"W%d–%d   ·   %.0f → %.0f kills/min",
                                  w.firstWave,w.lastWave,build.opening.kpm,w.kpm);
                    const auto pos=analysis.highlights.begin()+
                        (!analysis.highlights.empty() && analysis.highlights.front().fatal);
                    analysis.highlights.insert(pos,{"Build breakout",detail,w.start-5,w.end,false,w.start});
                }
                return true;
            }
        }
        return false;
    }

public:
    auto after(float t) const {
        return std::upper_bound(path.begin(),path.end(),t,[](float at,const Sample& s){return at<s.time;});
    }
    const Sample& at(float t) const {
        auto next=after(t);
        return next==path.begin()?path.front():*(next-1);
    }
};

// Read just the tail for the flight counter. In particular, a run in
// progress must not be advertised as selectable until run_end is flushed.
inline bool finishedRecording(const char* path) {
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    const std::streamoff length=file.tellg();
    if (length<=0) return false;
    char data[4096];
    const auto bytes=std::min<std::streamoff>(length,sizeof data);
    file.seekg(length-bytes);
    if (!file.read(data,bytes)) return false;
    std::string_view tail(data,bytes);
    if (tail.find("\"log_limit\"")!=tail.npos) return false;
    while (!tail.empty() && (tail.back()=='\n' || tail.back()=='\r')) tail.remove_suffix(1);
    const auto start=tail.rfind('\n');
    if (start==tail.npos) return false;
    std::array<std::string,16> row;
    if (!flightFrames::split(tail.substr(start+1),row) || row[2]!="run_end" ||
        (row[15]!="4" && row[15]!="5")) return false;
    const float t=flightFrames::value(row[0]);
    return t>0 && (t>=2 || row[3]=="death");
}

inline std::vector<std::string> recordings() {
    const auto directory=std::string(savePaths::directory)+"playtest-logs";
    std::vector<std::string> files;
    if (!DirectoryExists(directory.c_str())) return files;
    auto logs=LoadDirectoryFilesEx(directory.c_str(),".csv",false);
    for (unsigned i=0;i<logs.count;++i) {
        std::string_view name=GetFileName(logs.paths[i]);
        if (name.substr(0,4)!="run-" || name.find(".frames.csv")!=name.npos) continue;
        if ((name.find("-rift-")!=name.npos || name.find("-asteroids-")!=name.npos ||
             name.find("-wing_leader-")!=name.npos) && finishedRecording(logs.paths[i]))
            files.emplace_back(logs.paths[i]);
    }
    UnloadDirectoryFiles(logs);
    std::sort(files.rbegin(),files.rend());
    return files;
}
} // namespace passage
