#pragma once
#include "buildProgression.hpp"
#include "cardDraft.hpp"
#include "flightFrames.hpp"
#include "riftEquipment.hpp"
#include "savePaths.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace passage {

struct CareerFilter {
    std::string mode, difficulty, ship; // Empty means all.
};

struct CareerRow {
    std::string name, detail, file, date, timeUtc;
    int flights=0, decided=0, wins=0, deaths=0, quit=0, legacy=0;
    int bestWave=0, bestScore=0, kills=0, bosses=0, wave=0, waveFlights=0, scoreFlights=0;
    int boostDeaths=0, fullHullDeaths=0, survivalDeaths=0, shots=0, hits=0;
    int breakoutEligible=0, breakouts=0, breakoutWaveSum=0;
    int breakoutWave=0; // On individual form rows only.
    float breakoutSeconds=0;
    // Wave entry condition is separate from hull immediately before death.
    int entrySamples=0, hurtEntries=0, hurtDecided=0, fullDecided=0, hurtDeaths=0, fullDeaths=0;
    float entryHullSum=0;
    float seconds=0, damage=0;
    int waveSum=0;
    float winRate() const { return decided ? 100.f*wins/decided : 0; }
    float risk() const { return decided ? 100.f*deaths/decided : 0; }
    float meanWave() const { return waveFlights ? float(waveSum)/waveFlights : 0; }
    float meanBreakoutWave() const { return breakouts ? float(breakoutWaveSum)/breakouts : 0; }
    float damagePerFlight() const { return flights ? damage/flights : 0; }
    float meanEntryHull() const { return entrySamples ? entryHullSum/entrySamples : 0; }
    float hurtEntryRate() const { return entrySamples ? 100.f*hurtEntries/entrySamples : 0; }
    float hurtRisk() const { return hurtDecided ? 100.f*hurtDeaths/hurtDecided : 0; }
    float fullRisk() const { return fullDecided ? 100.f*fullDeaths/fullDecided : 0; }
};

struct CareerReport {
    struct Pace {
        float openingKills=0, openingLoss=0, kills=0, loss=0; // Per minute and per kill, respectively.
        std::string upgrades;
    };
    struct Flight {
        std::string started,ship,mode,difficulty,setup;
        bool won,decided;
        int lastWave,breakoutWave;
        float breakoutSeconds;
        Pace pace;
    };
    CareerRow total, lifetime, recent;
    std::vector<Flight> eligible;
    std::vector<CareerRow> form; // Up to ten matching decisions, newest first.
    std::vector<CareerRow> ships, builds, loadouts, setups, causes, sources, spikes;
};

// Summarise the event CSV once. Filtering works on these small per-flight
// records and never loads actor frames, maps, or the replay's event path.
class FlightCareer {
    struct Wave {
        float damage=0, entryHull=-1;
    };
    struct Run {
        std::string ship, mode, difficulty="Unknown", file;
        std::string cause, source, setup;
        int schema=0, score=0, kills=0, shots=0, hits=0, bosses=0, victoryWave=0;
        bool breakoutEligible=false;
        CareerReport::Pace pace;
        int breakoutWave=0;
        float breakoutSeconds=0;
        float seconds=0, damage=0, fatalLoss=0;
        bool won=false, died=false, boosted=false, fullHull=false;
        std::string started;
        unsigned micros=0, serial=0;
        std::map<int,Wave> waves;
        std::map<std::string,std::string> picks;
        std::set<std::string> pairs;
        bool resolved() const { return won || died; }
        int peak() const { return waves.empty() ? 0 : waves.rbegin()->first; }
    };
    std::vector<Run> runs;
    std::set<std::string> indexed;

    // The old log name is run-<epoch microseconds>.csv. Newer recordings
    // include a human-readable date and mode before the same timestamp.
    // Compare ISO UTC seconds first, then the subsecond part and clock
    // collision suffix. This is independent of directory and import order.
    static void startTime(Run& run,const std::string& path,const char* line) {
        std::array<std::string,42> fields;
        if (run.schema>=4 && flightFrames::split(line,fields)) {
            const auto& utc=fields[41];
            if (utc.size()==20 && utc[4]=='-' && utc[7]=='-' && utc[10]=='T' &&
                utc[13]==':' && utc[16]==':' && utc[19]=='Z') run.started=utc;
        }
        const auto file=path.substr(path.find_last_of("/\\")+1);
        if (file.compare(0,4,"run-")!=0) return;
        size_t start=4;
        if (file.size()>23 && file[14]=='_' && file[21]=='Z' && file[22]=='-') {
            if (run.started.empty())
                run.started=file.substr(4,10)+"T"+file.substr(15,2)+":"+file.substr(17,2)+":"+file.substr(19,3);
            const auto modeEnd=file.find('-',23);
            if (modeEnd==file.npos) return;
            start=modeEnd+1;
        }
        const auto token=file.c_str()+start;
        char* end=nullptr;
        const auto stamp=std::strtoull(token,&end,10);
        if (end==token || (*end!='-' && std::strcmp(end,".csv")!=0)) return;
        run.micros=unsigned(stamp%1000000);
        if (*end=='-') run.serial=unsigned(std::strtoul(end+1,nullptr,10));
        if (!run.started.empty()) return;
        const auto seconds=std::time_t(stamp/1000000);
        const auto utc=std::gmtime(&seconds);
        char date[24];
        if (utc && std::strftime(date,sizeof date,"%Y-%m-%dT%H:%M:%SZ",utc)) run.started=date;
    }

    static float entryHealth(std::string_view event,const std::string* row) {
        // The first observed row is run_start on wave 1 and normally
        // wave_start thereafter. If the first observation is itself a
        // change, undo only the actual hull delta recorded on that row.
        if (event=="run_end" || event=="death") return -1;
        const float maximum=flightFrames::value(row[10]);
        float hull=flightFrames::value(row[9]);
        if (!(maximum>0) || !std::isfinite(hull)) return -1;
        if (event=="player_hit") hull=std::max(0.f,hull)+flightFrames::value(row[5]);
        if (event=="repair" || event=="healing" || event=="healing_pickup")
            hull-=flightFrames::value(row[5]);
        if (!(hull>0 && hull<=maximum+.001f)) return -1;
        return hull>=maximum-.001f ? 100.f : 100.f*hull/maximum;
    }

    static std::string shipName(const std::string& name) {
        return name=="Quick Draft" ? "Dispatch" : name;
    }
    static std::string causeName(const std::string& kind) {
        if (kind=="enemy_laser") return "Enemy lasers";
        if (kind=="ship_collision") return "Ship collisions";
        if (kind=="asteroid_collision") return "Rock impacts";
        if (kind=="enemy_bomb") return "Enemy bombs";
        if (kind=="own_bomb") return "Own bombs";
        if (kind=="own_exhaust") return "Own exhaust";
        if (kind=="phase_exit") return "Phase exit";
        if (kind=="off_arena") return "Rift boundary";
        if (kind=="graveyard") return "Graveyard cores";
        return kind.empty() ? "Unknown" : kind;
    }

    // A card may immediately combine with a component on the same tick.
    // Commit the rack only after all replacements and fusions at that time.
    struct Rack {
        std::set<std::string> fitted;
        bool changed=false, partial=false, summary=false;
        bool equipmentDraft=false, survival=false;
        void commit(Run& run) {
            if (!changed) return;
            changed=false;
            for (auto a=fitted.begin();a!=fitted.end();++a)
                for (auto b=std::next(a);b!=fitted.end();++b)
                    run.pairs.insert(*a+" + "+*b);
        }
        void finish(Run& run) {
            commit(run);
            // Schema 3 predates the equipment draft. Only some of its later
            // recordings explicitly identify that ruleset.
            if (partial || (run.schema==3 && !equipmentDraft)) return;
            for (const auto& item:fitted) {
                if (!run.setup.empty()) run.setup+=" + ";
                run.setup+=item;
            }
        }
        void event(Run& run,std::string_view event,const std::string& kind,
                   const std::string& subject,float amount) {
            // A victory summary can be written on the winning tick. From
            // the first survival tick onwards the loadout is frozen.
            if (run.won && (survival || event!="equipment_summary")) return;
            std::string item;
            if (event=="card_chosen" || event=="salvage_chosen") {
                if (!(amount>=0) || amount!=std::floor(amount)) return;
                const int id=int(amount);
                if (id>=UPGRADE_MOMENTUM && id<=UPGRADE_RELENTLESS && !subject.empty())
                    run.picks[subject]="Build card";
                if (!riftGear::isGear(id)) return;
                item=subject.empty()?riftGear::name(riftGear::kind(id)):subject;
                // A component rank-up upgrades the existing fusion in place.
                const auto fusion=riftGear::fusionFor(riftGear::kind(id));
                if (riftGear::validFusion(fusion) && fitted.count(riftGear::name(fusion))) return;
            } else if (event=="fusion_combined") {
                item=kind;
            } else if (event=="equipment_replaced") {
                if (!fitted.erase(kind)) partial=true;
                changed=true;
                item=subject;
            } else if (event=="equipment_installed") {
                item=subject;
            } else if (event=="equipment_used" && kind!="prototype") {
                // Activation alone proves a pick but cannot reconstruct the
                // other slots, replacements or their order.
                if (!subject.empty() && !run.picks.count(subject)) {
                    run.picks[subject]="Equipment";
                    partial=true;
                }
                return;
            } else if (event=="equipment_summary") {
                if (!summary) {
                    summary=true;
                    partial=false;
                    fitted.clear();
                }
                if (subject!="fitted") return;
                item=kind;
            } else return;
            if (item.empty() || item.size()>64 || fitted.count(item)) return;
            bool fusion=event=="fusion_combined";
            for (const auto& recipe:riftGear::fusionRecipes) if (item==recipe.name) {
                fitted.erase(riftGear::name(recipe.primary));
                fitted.erase(riftGear::name(recipe.partner));
                fusion=true;
                break;
            }
            run.picks[item]=fusion?"Fusion":"Equipment";
            if (fitted.size()<riftGear::slotCount) {
                fitted.insert(item);
                changed=true;
            } else partial=true;
        }
    };

    static bool read(std::istream& in,const std::string& path,bool modern,bool hasIds,Run& run) {
        using flightFrames::value;
        std::array<std::string,16> prefix;
        std::array<std::string,28> actor;
        std::array<std::string,56> identified;
        BuildAnalyser builder;
        float windowStart=0;
        bool trackBuild=false;
        char line[2048];
        Rack rack;
        bool arena=false;
        int lastWave=0;
        while (in.getline(line,sizeof line)) {
            // The logger writes numeric time and wave first. Most rows are
            // volleys, movement or contacts and need no other fields.
            char* end=nullptr;
            const float time=std::strtof(line,&end);
            if (end==line || *end!=',' || !(time>=run.seconds && time<1e8f)) return false;
            const char* stage=end+1;
            const long number=std::strtol(stage,&end,10);
            if (end==stage || *end!=',' || number<0 || number>=100000000) return false;
            const int wave=int(number);
            const char* name=end+1;
            const char* comma=std::strchr(name,',');
            if (!comma) return false;
            std::string_view event(name,comma-name);
            if (event.size()>=2 && event.front()=='"' && event.back()=='"') {
                event.remove_prefix(1);
                event.remove_suffix(1);
            }
            if (time>run.seconds) {
                rack.commit(run);
                if (run.won) rack.survival=true;
            }
            run.seconds=time;
            // Include the first observation in every right-closed interval
            // so its wave label and quiet windows agree with full playback.
            const bool newWindow=trackBuild && time>windowStart+BuildAnalyser::span;
            const bool object=trackBuild && (event=="enemy_spawn" || event=="target_hit" || event=="kill");
            const bool buildEvent=newWindow || object || (trackBuild && event=="wave_start");
            if (run.schema && !buildEvent && event!="run_start" && event!="run_end" && event!="victory" && event!="milestone" &&
                event!="player_hit" && event!="death" && event!="kill" && event!="settings" &&
                event!="accuracy" && event!="fusion_combined" && event!="card_chosen" &&
                event!="salvage_chosen" && event.substr(0,10)!="equipment_" && event!="log_limit") {
                if (wave==lastWave || run.mode=="Wing Leader" || run.mode=="Asteroids") continue;
            }
            // Only actors need the slot and (when present) spawn ID, to
            // recognise contact with a boss even across a window boundary.
            const std::string* row=prefix.data();
            if (object && hasIds) {
                if (!flightFrames::split(line,identified)) return false;
                row=identified.data();
                const float id=value(identified[55]);
                builder.add(identified,time,id>0?unsigned(id):0);
            } else if (object) {
                if (!flightFrames::split(line,actor)) return false;
                row=actor.data();
                builder.add(actor,time);
            } else if (!flightFrames::split(line,prefix)) return false;
            const auto& kind=row[3];
            const auto& subject=row[4];
            if (row[15]!="3" && row[15]!="4" && row[15]!="5") return false;
            const int schema=row[15][0]-'0';
            if ((schema!=3)!=modern) return false;
            if (!run.schema) {
                if (event!="run_start" || subject.empty() || subject.size()>64) return false;
                run.schema=schema;
                startTime(run,path,line);
                run.ship=shipName(subject);
                if (kind=="rift") {
                    run.mode="Rift Fight";
                    trackBuild=modern; // Schema 3 has no individual kill credit.
                }
                else if (kind=="wing_leader") run.mode="Wing Leader";
                else if (kind=="asteroids") run.mode="Asteroids";
                else return false;
            } else if (run.schema!=schema || event=="run_start") return false;
            if (newWindow) windowStart=BuildAnalyser::windowStart(time);
            if (trackBuild && !object) builder.add(prefix,time);
            // Wing Leader briefly uses formation 19, and has its own objective.
            if (wave>0 && (run.mode=="Rift Fight" || run.mode=="Classic Rift")) {
                if (lastWave>wave) return false;
                if (wave!=lastWave) run.waves[wave].entryHull=entryHealth(event,row);
                lastWave=wave;
            }
            if (event=="settings") {
                if (kind=="spawns" && value(row[8])>0) return false; // Debug flight.
                if (kind=="arena") arena=value(row[5])>=1 && value(row[6])>=1;
                if (kind=="difficulty" && !subject.empty()) run.difficulty=subject;
                if (kind=="draft" && subject=="equipment") rack.equipmentDraft=true;
                if (kind=="draft" && subject=="classic" && run.mode=="Rift Fight") run.mode="Classic Rift";
            } else if (event=="log_limit") return false;
            else if (event=="player_hit") {
                const float loss=value(row[5]), hull=value(row[9]), maximum=value(row[10]);
                if (!(loss>=0 && maximum>0 && std::isfinite(hull))) return false;
                run.damage+=loss;
                if (wave && lastWave==wave) run.waves[wave].damage+=loss;
                if (loss>0 && hull<=0 && !run.fatalLoss) {
                    run.cause=causeName(kind);
                    run.source=subject.empty()?run.cause:shipName(subject);
                    run.boosted=row[11]=="1";
                    run.fullHull=loss>=maximum-.001f;
                    run.fatalLoss=loss;
                }
            } else if (event=="death" && !run.fatalLoss) {
                run.cause="Unknown";
                run.source=subject.empty()?run.cause:subject;
            } else if (!run.won && (event=="victory" ||
                       (run.mode=="Asteroids" && event=="milestone" && kind=="asteroids_100"))) {
                run.won=true;
                run.victoryWave=wave;
            } else if (event=="kill") {
                const float tier=value(row[8]);
                if (value(row[5])>0 || run.mode=="Asteroids") ++run.kills;
                if (tier>=3 && tier<=6) ++run.bosses;
            } else if (event=="accuracy" && kind=="primary") {
                const float hits=value(row[5]), shots=value(row[6]);
                if (hits>=0 && shots>=hits) {
                    run.hits=int(hits);
                    run.shots=int(shots);
                }
            } else if (event=="run_end") {
                if (!(time>0) || (schema>=4 && !arena)) return false;
                std::array<std::string,41> legacyRow;
                std::array<std::string,54> modernRow;
                if (!(modern ? flightFrames::split(line,modernRow) : flightFrames::split(line,legacyRow))) return false;
                if (kind!="death" && kind!="victory" && kind!="exit" &&
                    kind!="abandoned" && kind!="restart") return false;
                rack.finish(run);
                run.died=kind=="death";
                if (kind=="victory" && !run.won) {
                    run.won=true;
                    run.victoryWave=wave;
                }
                if (run.died && run.cause.empty()) run.cause=run.source="Unknown";
                const float score=value(row[13]);
                if (!(score>=0)) return false;
                // Schema 3/4 used the score column for credited ship kills.
                if (schema<5) run.kills=int(score);
                else run.score=int(score);
                if (trackBuild) {
                    const auto build=builder.finish();
                    run.breakoutEligible=build.breakoutEligible;
                    if (build.breakoutEligible) {
                        run.pace.openingKills=build.opening.kpm;
                        run.pace.openingLoss=build.opening.hullLost/build.opening.kills;
                    }
                    if (build.breakout>=0) {
                        run.breakoutWave=build.breakoutMinute.firstWave;
                        run.breakoutSeconds=build.breakoutMinute.start;
                        run.pace.kills=build.breakoutMinute.kpm;
                        run.pace.loss=build.breakoutMinute.hullLost/build.breakoutMinute.kills;
                        for (const auto& pick:build.breakoutRecent) {
                            if (!run.pace.upgrades.empty()) run.pace.upgrades+=" + ";
                            run.pace.upgrades+=pick.name;
                        }
                    }
                }
                if (schema>=4 && (time>=2 || run.died)) run.file=path;
                return true;
            } else if (event.compare(0,10,"equipment_")==0 || event=="fusion_combined" ||
                       event=="card_chosen" || event=="salvage_chosen")
                rack.event(run,event,kind,subject,value(row[5]));
        }
        return false;
    }

    struct Group {
        CareerRow row;
        // Prefer the most successful playable run, even if a legacy run set
        // the all-time record. Ties go to the newest recording.
        std::tuple<bool,bool,int,int,int> featured{};
        void add(const Run& run) {
            ++row.flights;
            row.legacy+=run.schema==3;
            row.decided+=run.resolved();
            row.wins+=run.won;
            row.quit+=!run.resolved();
            row.deaths+=run.died;
            row.survivalDeaths+=run.died && run.won;
            row.breakoutEligible+=run.breakoutEligible;
            row.breakouts+=run.breakoutWave>0;
            row.breakoutWaveSum+=run.breakoutWave;
            row.boostDeaths+=run.died && run.boosted;
            row.fullHullDeaths+=run.died && run.fullHull;
            row.damage+=run.damage;
            row.seconds+=run.seconds;
            row.kills+=run.kills;
            row.bosses+=run.bosses;
            row.shots+=run.shots;
            row.hits+=run.hits;
            row.scoreFlights+=run.schema>=5;
            row.bestScore=std::max(row.bestScore,run.score);
            if (run.peak() && run.resolved()) {
                ++row.waveFlights;
                row.bestWave=std::max(row.bestWave,run.peak());
                row.waveSum+=run.peak();
            }
            if (run.file.empty()) return;
            const auto rank=std::make_tuple(run.won,run.resolved(),run.peak(),run.score,run.kills);
            if (rank>featured || (rank==featured && run.file>row.file)) {
                featured=rank;
                row.file=run.file;
            }
        }
    };

    static void fatal(CareerRow& row,const Run& run) {
        ++row.flights;
        ++row.deaths;
        ++row.decided;
        row.legacy+=run.schema==3;
        row.damage+=run.fatalLoss;
        row.survivalDeaths+=run.won;
        row.boostDeaths+=run.boosted;
        row.fullHullDeaths+=run.fullHull;
        row.file=std::max(row.file,run.file);
    }

    static bool performance(const CareerRow& a,const CareerRow& b) {
        if ((a.decided>=3)!=(b.decided>=3)) return a.decided>=3;
        if (a.winRate()!=b.winRate()) return a.winRate()>b.winRate();
        if (a.wins!=b.wins) return a.wins>b.wins;
        if (a.meanWave()!=b.meanWave()) return a.meanWave()>b.meanWave();
        if (a.bestScore!=b.bestScore) return a.bestScore>b.bestScore;
        return a.name<b.name;
    }

    static void option(std::vector<std::string>& options,const std::string& value) {
        auto pos=std::lower_bound(options.begin(),options.end(),value);
        if (pos==options.end() || *pos!=value) options.insert(pos,value);
    }
public:
    std::vector<std::string> modes, difficulties, ships;

    static std::vector<std::string> files() {
        const auto directory=std::string(savePaths::directory)+"playtest-logs";
        std::vector<std::string> result;
        if (!DirectoryExists(directory.c_str())) return result;
        auto entries=LoadDirectoryFilesEx(directory.c_str(),".csv",false);
        for (unsigned i=0;i<entries.count;++i) {
            const std::string_view name=GetFileName(entries.paths[i]);
            // Schema 3 filenames contain just a timestamp. Check mode inside.
            if (name.substr(0,4)=="run-" && name.find(".frames.csv")==name.npos &&
                name.find("-campaign-")==name.npos && name.find("-raider_hunt-")==name.npos)
                result.emplace_back(entries.paths[i]);
        }
        UnloadDirectoryFiles(entries);
        std::sort(result.rbegin(),result.rend());
        return result;
    }
    bool addFile(const std::string& path) {
        if (indexed.count(path)) return false;
        std::ifstream in(path);
        char line[2048];
        std::array<std::string,41> header;
        if (!in.getline(line,sizeof line) || !flightFrames::split(line,header) ||
            header[0]!="time_s" || header[2]!="event" || header[15]!="schema" ||
            header[17]!="player_x" || header[21]!="heading_deg") return false;
        Run run;
        std::array<std::string,54> extended;
        const bool modern=flightFrames::split(line,extended) && extended[53]=="resolved_damage";
        const bool hasIds=std::string_view(line).find(",draft_scrap,enemy_id")!=std::string_view::npos;
        if (!read(in,path,modern,hasIds,run)) return false;
        indexed.insert(path);
        option(modes,run.mode);
        option(difficulties,run.difficulty);
        option(ships,run.ship);
        runs.push_back(std::move(run));
        return true;
    }
    void load(const std::vector<std::string>& paths) {
        *this=FlightCareer{};
        for (const auto& path:paths) addFile(path);
    }
    void load() { load(files()); }

    CareerReport report(const CareerFilter& filter={}) const {
        CareerReport result;
        Group all, lifetime, recent;
        std::vector<const Run*> decisions;
        std::map<std::string,Group> hulls, items, pairs, setups;
        std::map<std::string,CareerRow> causes;
        std::map<std::pair<std::string,std::string>,CareerRow> sources;
        std::map<int,CareerRow> waves;
        std::map<int,std::string> examples;
        for (const auto& run:runs) {
            if ((!filter.mode.empty() && filter.mode!=run.mode) ||
                (!filter.difficulty.empty() && filter.difficulty!=run.difficulty) ||
                (!filter.ship.empty() && filter.ship!=run.ship)) continue;
            all.add(run);
            if (run.breakoutEligible)
                result.eligible.push_back({run.started,run.ship,run.mode,run.difficulty,run.setup,
                    run.won,run.resolved(),run.peak(),run.breakoutWave,run.breakoutSeconds,run.pace});
            if (run.resolved()) {
                lifetime.add(run);
                decisions.push_back(&run);
            }
            hulls[run.ship].add(run);
            for (const auto& pick:run.picks) {
                auto& group=items[pick.first];
                group.row.detail=pick.second;
                group.add(run);
            }
            for (const auto& pair:run.pairs) {
                auto& group=pairs[pair];
                group.row.detail="Pair";
                group.add(run);
            }
            if (!run.setup.empty()) {
                auto& group=setups[run.setup];
                group.row.detail="Setup";
                group.add(run);
            }
            if (run.died) {
                fatal(causes[run.cause],run);
                fatal(sources[{run.source,run.cause}],run);
            }
            for (const auto& [number,visit]:run.waves) {
                auto& row=waves[number];
                ++row.flights;
                row.legacy+=run.schema==3;
                row.damage+=visit.damage;
                examples[number]=std::max(examples[number],run.file);
                const bool died=number==run.peak() && run.died;
                const bool cleared=!died && (number<run.peak() || number==run.victoryWave);
                if (visit.entryHull>=0) {
                    ++row.entrySamples;
                    row.entryHullSum+=visit.entryHull;
                    const bool hurt=visit.entryHull<100;
                    row.hurtEntries+=hurt;
                    if (died || cleared) {
                        ++(hurt ? row.hurtDecided : row.fullDecided);
                        if (died) ++(hurt ? row.hurtDeaths : row.fullDeaths);
                    }
                }
                if (died) {
                    ++row.deaths;
                    row.boostDeaths+=run.boosted;
                    row.fullHullDeaths+=run.fullHull;
                    row.survivalDeaths+=run.won;
                    row.file=std::max(row.file,run.file);
                } else if (cleared) ++row.wins;
                else ++row.quit; // No observed clear or fatal hit on this wave.
            }
        }
        result.total=std::move(all.row);
        result.lifetime=std::move(lifetime.row);
        const auto limit=decisions.begin()+std::min<size_t>(10,decisions.size());
        std::partial_sort(decisions.begin(),limit,decisions.end(),[](const Run* a,const Run* b) {
            return std::tie(a->started,a->micros,a->serial,a->file)>
                   std::tie(b->started,b->micros,b->serial,b->file);
        });
        for (auto it=decisions.begin();it!=limit;++it) {
            const Run& run=**it;
            recent.add(run);
            Group single;
            single.add(run);
            single.row.name=run.ship;
            single.row.detail=run.mode;
            single.row.date=run.started.substr(0,10);
            if (run.started.size()>=16) single.row.timeUtc=run.started.substr(11,5);
            single.row.breakoutWave=run.breakoutWave;
            single.row.breakoutSeconds=run.breakoutSeconds;
            result.form.push_back(std::move(single.row));
        }
        result.recent=std::move(recent.row);
        auto rank=[](auto& groups,auto& rows) {
            for (auto& [name,group]:groups) {
                group.row.name=name;
                rows.push_back(std::move(group.row));
            }
            std::sort(rows.begin(),rows.end(),performance);
        };
        rank(hulls,result.ships);
        rank(items,result.builds);
        rank(pairs,result.loadouts);
        rank(setups,result.setups);
        for (auto& [name,row]:causes) {
            row.name=name;
            result.causes.push_back(std::move(row));
        }
        for (auto& [key,row]:sources) {
            row.name=key.first;
            row.detail=key.second;
            result.sources.push_back(std::move(row));
        }
        auto byDeaths=[](const CareerRow& a,const CareerRow& b) {
            if (a.deaths!=b.deaths) return a.deaths>b.deaths;
            return std::tie(a.name,a.detail)<std::tie(b.name,b.detail);
        };
        std::sort(result.causes.begin(),result.causes.end(),byDeaths);
        std::sort(result.sources.begin(),result.sources.end(),byDeaths);
        for (auto& [number,row]:waves) {
            row.wave=number;
            row.name="Wave "+std::to_string(number);
            row.decided=row.wins+row.deaths;
            if (row.file.empty()) row.file=examples[number];
            result.spikes.push_back(std::move(row));
        }
        std::sort(result.spikes.begin(),result.spikes.end(),[](const auto& a,const auto& b) {
            if ((a.decided>=5)!=(b.decided>=5)) return a.decided>=5;
            if (a.risk()!=b.risk()) return a.risk()>b.risk();
            if (a.damagePerFlight()!=b.damagePerFlight()) return a.damagePerFlight()>b.damagePerFlight();
            return a.wave<b.wave;
        });
        return result;
    }
};

} // namespace passage
