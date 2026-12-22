#pragma once
#include "flightCareer.hpp"
#include "savePaths.hpp"
#include <cerrno>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <locale>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace passage {
namespace careerExport {

// Names in the event log may contain commas or quotes. Answer unavailable
// rates with an empty CSV cell, keeping a measured zero distinct.
inline auto field(const std::string& name) { return std::quoted(name,'"','"'); }

inline void results(std::ostream& out,const CareerReport& report) {
    out << "group,name,detail,flights,decided,wins,win_pct,quit,deaths,survival_deaths,"
           "rift_decisions,best_wave,mean_wave,scored_flights,best_score,kills,bosses,flight_s,hull_lost_hp,"
           "primary_hits,primary_bolts,accuracy_pct,boost_deaths,full_hull_deaths,legacy_flights,"
           "kills_per_min,hull_lost_hp_per_min,recent_order,date_utc,breakout_eligible,breakouts,"
           "breakout_pct,mean_breakout_wave,breakout_wave,breakout_time_s,start_hhmm_utc\n";
    auto write=[&](const char* group,const CareerRow& r,int order=0) {
        out << group << ',' << field(r.name) << ',' << field(r.detail) << ','
            << r.flights << ',' << r.decided << ',' << r.wins << ',';
        if (r.decided) out << r.winRate();
        out << ',' << r.quit << ',' << r.deaths << ',' << r.survivalDeaths << ',' << r.waveFlights << ',';
        if (r.waveFlights) out << r.bestWave;
        out << ',';
        if (r.waveFlights) out << r.meanWave();
        out << ',' << r.scoreFlights << ',';
        if (r.scoreFlights) out << r.bestScore;
        out << ',' << r.kills << ',' << r.bosses << ',' << r.seconds << ','
            << r.damage << ',' << r.hits << ',' << r.shots << ',';
        if (r.shots) out << 100.0*r.hits/r.shots;
        out << ',' << r.boostDeaths << ',' << r.fullHullDeaths << ',' << r.legacy << ',';
        if (r.seconds>0) out << 60.0*r.kills/r.seconds;
        out << ',';
        if (r.seconds>0) out << 60.0*r.damage/r.seconds;
        out << ',';
        if (order) out << order;
        out << ',';
        if (order && !r.date.empty()) out << field(r.date);
        out << ',' << r.breakoutEligible << ',' << r.breakouts << ',';
        if (r.breakoutEligible) out << 100.0*r.breakouts/r.breakoutEligible;
        out << ',';
        if (r.breakouts) out << r.meanBreakoutWave();
        out << ',';
        if (order && r.breakoutWave) out << r.breakoutWave;
        out << ',';
        if (order && r.breakoutWave) out << r.breakoutSeconds;
        out << ',';
        if (order && !r.timeUtc.empty()) out << field(r.timeUtc);
        out << '\n';
    };
    write("total",report.total);
    write("lifetime",report.lifetime);
    write("recent",report.recent);
    int order=0;
    for (const auto& row:report.form) write("form",row,++order);
    for (const auto& row:report.ships) write("ship",row);
    for (const auto& row:report.setups) write("final_build",row);
    for (const auto& row:report.builds) write("build",row);
    for (const auto& row:report.loadouts) write("pair",row);
}

inline void breakouts(std::ostream& out,const CareerReport& report) {
    out << "started_utc,ship,mode,difficulty,final_build,result,last_wave,opening_kills_per_min,"
           "opening_hp_lost_per_kill,breakout_wave,breakout_time_s,breakout_kills_per_min,"
           "breakout_hp_lost_per_kill,nearby_upgrades\n";
    for (const auto& f:report.eligible) {
        out << field(f.started) << ',' << field(f.ship) << ',' << field(f.mode) << ',' << field(f.difficulty)
            << ',' << field(f.setup) << ',' << (f.won?"win":f.decided?"loss":"exit") << ',' << f.lastWave
            << ',' << f.pace.openingKills << ',' << f.pace.openingLoss << ',';
        if (f.breakoutWave)
            out << f.breakoutWave << ',' << f.breakoutSeconds << ',' << f.pace.kills << ',' << f.pace.loss
                << ',' << field(f.pace.upgrades);
        else out << ",,,,";
        out << '\n';
    }
}

inline void fatalities(std::ostream& out,const CareerReport& report) {
    out << "group,name,detail,deaths,share_pct,survival_deaths,boost_deaths,full_hull_deaths,lethal_hull_lost_hp\n";
    auto write=[&](const char* group,const CareerRow& r) {
        out << group << ',' << field(r.name) << ',' << field(r.detail) << ',' << r.deaths << ',';
        if (report.total.deaths) out << 100.0*r.deaths/report.total.deaths;
        out << ',' << r.survivalDeaths << ',' << r.boostDeaths << ',' << r.fullHullDeaths << ',' << r.damage << '\n';
    };
    for (const auto& row:report.causes) write("cause",row);
    for (const auto& row:report.sources) write("source",row);
}

inline void waves(std::ostream& out,const CareerReport& report) {
    out << "wave,reached,decided,cleared,deaths,death_pct,hull_lost_hp,hp_per_reach,"
           "entry_samples,mean_entry_hull_pct,damaged_entries,damaged_entry_pct,"
           "damaged_decided,damaged_deaths,damaged_death_pct,full_decided,full_deaths,full_death_pct\n";
    for (const auto& r:report.spikes) {
        out << r.wave << ',' << r.flights << ',' << r.decided << ',' << r.wins << ',' << r.deaths << ',';
        if (r.decided) out << r.risk();
        out << ',' << r.damage << ',';
        if (r.flights) out << r.damagePerFlight();
        out << ',' << r.entrySamples << ',';
        if (r.entrySamples) out << r.meanEntryHull();
        out << ',' << r.hurtEntries << ',';
        if (r.entrySamples) out << r.hurtEntryRate();
        out << ',' << r.hurtDecided << ',' << r.hurtDeaths << ',';
        if (r.hurtDecided) out << r.hurtRisk();
        out << ',' << r.fullDecided << ',' << r.fullDeaths << ',';
        if (r.fullDecided) out << r.fullRisk();
        out << '\n';
    }
}

inline void notes(std::ostream& out,const CareerReport& report,const CareerFilter& filter) {
    const auto& t=report.total;
    out << "RIFT WARS / BLACK BOX / CAREER\n"
        << "Mode    " << (filter.mode.empty()?"All":filter.mode) << "\nDifficulty    "
        << (filter.difficulty.empty()?"All":filter.difficulty) << "\nShip    "
        << (filter.ship.empty()?"All":filter.ship) << "\n\n"
        << "Recorded flights    " << t.flights << "    Decided    " << t.decided << "    Left early    " << t.quit << '\n'
        << "Wins    " << t.wins;
    if (t.decided) out << " (" << t.winRate() << "% of decisions)";
    out << "    Deaths    " << t.deaths << " (including " << t.survivalDeaths << " after victory)\n"
        << "Fatal hits while boosting    " << t.boostDeaths << "    At full hull    " << t.fullHullDeaths << '\n';
    if (t.waveFlights) out << "Best Rift wave    " << t.bestWave << "    Mean    " << t.meanWave() << '\n';
    if (t.scoreFlights) out << "Best score    " << t.bestScore << "    Scored flights    " << t.scoreFlights << '\n';
    if (t.shots) out << "Primary accuracy    " << t.hits << " / " << t.shots << " (" << 100.0*t.hits/t.shots << "%)\n";
    if (t.breakoutEligible) {
        out << "Rift breakouts    " << t.breakouts << '/' << t.breakoutEligible << " eligible flights ("
            << 100.0*t.breakouts/t.breakoutEligible << "%)";
        if (t.breakouts) out << "    Mean starting wave    " << t.meanBreakoutWave();
        out << '\n';
        int wins[2]{},decisions[2]{};
        for (const auto& f:report.eligible) if (f.decided) {
            ++decisions[f.breakoutWave>0];
            wins[f.breakoutWave>0]+=f.won;
        }
        if (decisions[0] && decisions[1])
            out << "Wins among eligible results    " << wins[1] << '/' << decisions[1] << " with a breakout    "
                << wins[0] << '/' << decisions[0] << " without one\n";
        out << "breakouts.csv includes every eligible flight. Longer runs have more chances to show a breakout.\n";
    }
    const auto& recent=report.recent;
    const auto& life=report.lifetime;
    if (recent.decided && life.decided) {
        out << "\nRECENT FORM / LAST " << recent.decided << " VS ALL " << life.decided << " DECIDED FLIGHTS\n"
            << "Win rate    " << recent.wins << '/' << recent.decided << " (" << recent.winRate() << "%) vs "
            << life.wins << '/' << life.decided << " (" << life.winRate() << "%)\n";
        if (recent.waveFlights && life.waveFlights)
            out << "Mean Rift wave    " << recent.meanWave() << " vs " << life.meanWave() << '\n';
        if (recent.breakoutEligible && life.breakoutEligible)
            out << "Breakouts in eligible flights    " << recent.breakouts << '/' << recent.breakoutEligible
                << " vs " << life.breakouts << '/' << life.breakoutEligible << '\n';
        if (recent.seconds>0 && life.seconds>0)
            out << "Kills per minute    " << 60.0*recent.kills/recent.seconds << " vs " << 60.0*life.kills/life.seconds << '\n'
                << "Hull lost per minute    " << 60.0*recent.damage/recent.seconds << " vs " << 60.0*life.damage/life.seconds << " HP\n";
    }
    out << '\n';
    auto leader=[&](const char* title,const auto& rows) {
        if (rows.empty() || !rows.front().wins) return;
        for (const auto& r:rows) {
            if (r.decided<3 || r.winRate()!=rows.front().winRate()) break;
            out << title << "    " << r.name << "    Won " << r.wins << " of " << r.decided << " decided flights\n";
        }
    };
    leader("Leading ship",report.ships);
    leader("Leading final build",report.setups);
    leader("Leading pick",report.builds);
    leader("Leading pair",report.loadouts);
    if (!report.causes.empty())
        out << "Most frequent fatal hit    " << report.causes.front().name << "    "
            << report.causes.front().deaths << " / " << t.deaths << '\n';
    if (!report.spikes.empty()) {
        const auto& r=report.spikes.front();
        if (r.decided>=5 && r.deaths) {
            out << "Highest death rate    Wave " << r.wave << "    Died on " << r.deaths << " of "
                << r.decided << " decided visits (" << r.risk() << "%)\n";
            if (r.entrySamples) {
                out << "    Mean hull on entry    " << r.meanEntryHull() << "% across " << r.entrySamples << " samples\n";
                if (r.hurtDecided) out << "    Entered damaged    " << r.hurtDeaths << '/' << r.hurtDecided << " fatal (" << r.hurtRisk() << "%)\n";
                if (r.fullDecided) out << "    Entered at full hull    " << r.fullDeaths << '/' << r.fullDecided << " fatal (" << r.fullRisk() << "%)\n";
            }
        }
        const CareerRow* costliest=nullptr;
        for (const auto& wave:report.spikes)
            if (wave.flights>=5 && (!costliest || wave.damagePerFlight()>costliest->damagePerFlight())) costliest=&wave;
        if (costliest && costliest->damage>0)
            out << "Most hull lost per visit    Wave " << costliest->wave << "    " << costliest->damagePerFlight()
                << " HP averaged over " << costliest->flights << " visits\n";
    }
    out << "\nREADING THE TABLES\n"
        << "Each table uses the filters above. Empty rates mean no eligible observations.\n"
        << "In results.csv, total includes early exits. Lifetime covers every decided flight on record,\n"
        << "including the most recent ten or fewer. Recent summarises those flights, and form lists them\n"
        << "individually, newest first (recent_order 1). Dates are UTC when known.\n"
        << "Rates per minute divide the combined counts by active flight time. The mix of modes, ships\n"
        << "and difficulty levels can change between samples. Narrow the filters for closer comparisons.\n"
        << "A win followed by a survival death counts as one win and one recorded fatal hit.\n"
        << "In Asteroids, reaching 100 clears counts as winning the sprint.\n"
        << "Win rate uses wins and losses only. Treat fewer than three decisions as preliminary.\n"
        << "Totals for time, damage and kills include early exits. Best score uses schema 5 only.\n"
        << "Earlier recordings stored kills as score. An empty best score means no scored flights.\n"
        << "Older recordings can lack boss identification. Boss counts use schema 4 and later.\n"
        << "Rift wave averages exclude Wing Leader and Asteroids. Accuracy uses recorded primary bolts only.\n"
        << "Final builds use equipment at the first victory or flight end, grouped across ranks.\n"
        << "A fusion occupies one slot. Build rows refer to individual picks and pair rows to items fitted together.\n"
        << "A flight can contribute to multiple choices and equipment pairs. Later choices require survival,\n"
        << "so their win rates alone cannot establish which gear caused a win.\n";
    if (t.waveFlights || t.breakoutEligible)
        out << "Breakout rate uses only Rift and Classic flights with a measurable opening and a later\n"
            << "uninterrupted minute outside boss encounters, from schema 4 onwards. The first two full\n"
            << "30s windows outside boss encounters must contain at least one kill each and four in total.\n"
            << "In each half of a later minute, kills per minute must rise at least 50% and 6 above the\n"
            << "opening rate, with equal or lower hull loss per kill over the whole minute. The mean wave\n"
            << "uses each qualifying flight's first breakout. Form rows give its starting wave and time.\n"
            << "A breakout in a build's results can precede that pick. Group totals include eligible exits.\n";
    if (!report.causes.empty() || !report.sources.empty())
        out << "In deaths.csv, cause and source are two views of the same deaths. Shares use all deaths.\n"
            << "Damage here counts hull lost to the fatal hit only.\n";
    if (!report.spikes.empty())
        out << "In waves.csv, death rate uses clears and deaths. Quitting on a wave leaves it undecided.\n"
            << "Only waves with at least five decisions qualify for the highest death rate above.\n"
            << "Average hull loss includes partial visits. The peak above requires at least five visits.\n"
            << "Entry hull uses the first observed pre-damage state on each wave as a percentage of maximum.\n"
            << "Damaged means below full hull on entry. Missing observations are excluded from the split.\n"
            << "Each group uses its own decided visits for death rate, regardless of any later repairs.\n"
            << "This differs from full_hull_deaths in the other tables, measured just before the fatal hit.\n";
}

template<class Writer>
inline bool write(const std::string& path,Writer writer) {
    std::ofstream out(path);
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(2);
    writer(out);
    out.close();
    return bool(out);
}
} // namespace careerExport

inline std::string exportCareer(const CareerReport& report,const CareerFilter& filter) {
    const std::string logs=std::string(savePaths::directory)+"playtest-logs";
    const auto root=logs+"/exports";
    if (mkdir(logs.c_str(),0777)!=0 && errno!=EEXIST) return {};
    if (mkdir(root.c_str(),0777)!=0 && errno!=EEXIST) return {};
    const auto now=std::time(nullptr);
    const auto* utc=std::gmtime(&now);
    char stamp[40];
    if (!utc || !std::strftime(stamp,sizeof stamp,"career-%Y-%m-%d_%H%M%SZ",utc)) return {};

    // Reserve a fresh staging folder. A rapid second export may have different
    // filters even on the same clock tick. Never replace the previous report.
    const auto base=root+"/"+stamp;
    std::string dir,pending;
    for (unsigned n=0;;++n) {
        dir=n?base+"-"+std::to_string(n):base;
        pending=dir+".tmp";
        struct stat info{};
        if (stat(dir.c_str(),&info)==0) continue;
        if (errno!=ENOENT) return {};
        if (mkdir(pending.c_str(),0777)==0) break;
        if (errno!=EEXIST) return {};
    }
    auto save=[&](const char* name,auto writer) {
        return careerExport::write(pending+"/"+name,[&](std::ostream& out){writer(out,report);});
    };
    if (save("results.csv",careerExport::results) &&
        (report.eligible.empty() || save("breakouts.csv",careerExport::breakouts)) &&
        ((report.causes.empty() && report.sources.empty()) || save("deaths.csv",careerExport::fatalities)) &&
        (report.spikes.empty() || save("waves.csv",careerExport::waves)) &&
        careerExport::write(pending+"/report.txt",[&](std::ostream& out){careerExport::notes(out,report,filter);}) &&
        std::rename(pending.c_str(),dir.c_str())==0) return dir;
    for (const char* name:{"results.csv","breakouts.csv","deaths.csv","waves.csv","report.txt"})
        std::remove((pending+"/"+name).c_str());
    rmdir(pending.c_str());
    return {};
}
} // namespace passage
