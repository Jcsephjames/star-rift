#pragma once
#include "buildProgression.hpp"
#include "flightRecording.hpp"
#include <cstdio>
#include <iomanip>
#include <locale>
#include <unistd.h>

namespace passage {
inline void describeProgression(std::ostream& out,const FlightRecording& record) {
    const auto& b=record.build;
    const bool rift=record.mode=="Rift Fight" || record.mode=="Classic Rift";
    if (b.windows.empty()) return;
    out << "\nBUILD PROGRESSION / ACTIVE FLIGHT TIME\n";
    if (b.comparable) {
        out << "First vs last complete 30s    " << b.early.dps << " vs " << b.late.dps << " DPS    "
            << b.early.kpm << " vs " << b.late.kpm << " kills/min\n";
    } else out << "Insufficient sustained activity to compare the first and last complete windows.\n";
    auto choices=[&](const auto& picks) {
        if (!picks.empty()) out << "Nearby choices\n";
        for (const auto& p:picks)
            out << "    " << p.time << " s    " << p.name << (p.fusion?" (fusion)":"") << '\n';
    };
    if (b.spike>=0) {
        const auto& w=b.windows[b.spike];
        out << "Power spike    " << w.start << " to " << w.end << " s    " << w.label << '\n'
            << "Previous 30s vs spike    " << b.baseline.dps << " to " << w.dps << " DPS    "
            << b.baseline.kpm << " to " << w.kpm << " kills/min\n";
        if (w.boss) out << "This window includes a boss encounter.\n";
        choices(b.recent);
    } else out << "No sustained power spike met the threshold.\n";
    if (b.breakout>=0) {
        const auto& first=b.windows[b.openingIndices[0]];
        const auto& second=b.windows[b.openingIndices[1]];
        const auto& opening=b.opening;
        const auto& later=b.breakoutMinute;
        out << "Breakout    " << later.start << " to " << later.end << " s    " << later.label << '\n'
            << "Opening reference    " << first.start << " to " << first.end << " s and "
            << second.start << " to " << second.end << " s\n"
            << "Opening vs breakout    " << opening.kpm << " vs " << later.kpm << " kills/min    "
            << opening.hullLost/opening.kills << " vs " << later.hullLost/later.kills << " HP lost per kill\n";
        choices(b.breakoutRecent);
    } else if (rift) out << (b.breakoutEligible ? "No qualifying breakout minute recorded.\n" :
                            "Insufficient combat outside boss encounters to assess breakout pace.\n");
    out << "progression.csv groups events into 30s windows. Boundary events count in the earlier window.\n"
        << "Damage per second (DPS) and kills per minute include quiet time. Both are blank below 15s.\n"
        << "early and late mark the comparison windows. spike_baseline precedes the power_spike window.\n";
    if (b.asteroids)
        out << "Asteroids uses reported rock damage, including overkill, and counts destroyed rocks.\n";
    else
        out << "Ship damage estimates HP removed from matched enemy spawns, capped by recorded remaining HP.\n"
            << "Unmatched targets and rock hits are excluded. Kills count credited ship kills.\n";
    out << "DPS comparisons require damage in both halves of each full window, hits at least 10s apart,\n"
        << "and at least 1 DPS in the earlier window. A spike needs a rise of at least 50% and 2 DPS\n"
        << "from the preceding window, with each 15s half at least 25% above that earlier average.\n"
        << "Of qualifying spikes, the largest gain in the weaker half wins. Target density and boss HP\n"
        << "can change output, so nearby choices alone cannot explain a spike.\n";
    if (rift)
        out << "Rift breakout measures the first sustained increase in kills outside boss fights. The opening\n"
            << "uses the first two complete non-boss windows, with a kill in each and at least four overall.\n"
            << "Each of two consecutive later windows must beat that opening rate by at least 50% and 6 kills/min.\n"
            << "Combined HP lost per kill cannot rise. Divide total HP lost by total kills across each pair.\n"
            << "opening_baseline and breakout each flag the two windows used for the comparison.\n";
    if (!b.picks.empty())
        out << "picks.csv lists choices, installed items and fusions, excluding offers and Full Repair.\n"
            << "near_spike and near_breakout each mark up to three latest changes from 30s before to 10s after onset.\n";
    if (!b.entries.empty())
        out << "wave-entries.csv lists hull at each recorded wave start. progression.csv shows the first\n"
            << "wave start in each window. Blank hull values mean no measurement was available.\n";
}

inline bool writeProgression(const std::string& dir,const BuildProgression& b) {
    if (b.windows.empty()) return true;
    auto write=[&](const char* name,auto rows) {
        std::ofstream out(dir+"/"+name);
        out.imbue(std::locale::classic());
        out << std::setprecision(9); // Keep the original float times for event joins.
        rows(out);
        out.close();
        return bool(out);
    };
    if (!write("progression.csv",[&](std::ostream& out) {
        out << "start_s,end_s,label,first_wave,last_wave,damage_hp,kills,hull_lost_hp,dps,kills_per_min,"
               "reliable,boss_window,entry_wave,entry_hull_pct,early,late,spike_baseline,power_spike,"
               "opening_baseline,breakout,breakout_eligible,hull_lost_hp_per_kill\n";
        for (int i=0;i<int(b.windows.size());++i) {
            const auto& w=b.windows[i];
            out << w.start << ',' << w.end << ',' << std::quoted(w.label,'"','"') << ',';
            if (w.firstWave) out << w.firstWave;
            out << ',';
            if (w.lastWave) out << w.lastWave;
            out << ',' << w.damage << ',' << w.kills << ',' << w.hullLost << ',';
            if (w.reliable) out << w.dps;
            out << ',';
            if (w.reliable) out << w.kpm;
            out << ',' << w.reliable << ',' << w.boss << ',';
            if (w.entryWave) out << w.entryWave;
            out << ',';
            if (w.entryHull>=0) out << w.entryHull;
            out << ',' << (b.comparable && w.start==b.early.start) << ',' << (b.comparable && w.start==b.late.start)
                << ',' << (i+1==b.spike) << ',' << (i==b.spike)
                << ',' << (i==b.openingIndices[0] || i==b.openingIndices[1])
                << ',' << (b.breakout>=0 && (i==b.breakout || i==b.breakout+1)) << ',' << b.breakoutEligible << ',';
            if (w.kills>0) out << w.hullLost/w.kills;
            out << '\n';
        }
    })) return false;
    if (!b.picks.empty() && !write("picks.csv",[&](std::ostream& out) {
        out << "time_s,wave,name,fusion,near_spike,near_breakout\n";
        for (const auto& p:b.picks)
            out << p.time << ',' << p.wave << ',' << std::quoted(p.name,'"','"') << ',' << p.fusion
                << ',' << p.recent << ',' << p.nearBreakout << '\n';
    })) return false;
    return b.entries.empty() || write("wave-entries.csv",[&](std::ostream& out) {
        out << "time_s,wave,hull_pct\n";
        for (const auto& e:b.entries) {
            out << e.time << ',' << e.wave << ',';
            if (e.hull>=0) out << e.hull;
            out << '\n';
        }
    });
}

inline void describeFlight(std::ostream& out,const FlightRecording& record) {
    const auto& a=record.analysis;
    const auto& d=a.death;
    const auto& last=record.path.back();
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(2)
        << "RIFT WARS / BLACK BOX\n" << record.started << "   " << record.mode
        << "   " << record.difficulty << "   " << record.ship << '\n'
        << "End: " << record.outcome << "   Wave: " << last.wave << "   Score: " << last.score
        << "   Duration: " << record.duration() << " s\n"
        << "Boost: " << a.boostSeconds << " s   Full hull: " << a.fullHullSeconds << " s\n"
        << "Hull lost: " << a.damageTaken << " HP   Restored: " << a.healing << " HP\n"
        << "Recorded healing offered: " << a.healingPotential << " HP   Granted as shield: " << a.healingShield << " HP\n";
    if (a.shots>0) out << "Primary bolt hits: " << a.hits << " of " << a.shots
                       << " (" << 100.f*a.hits/a.shots << "%)\n";
    else out << "Primary bolt accuracy unavailable\n";
    if (d.valid) {
        out << "\nFINAL HIT / " << d.source << " (" << d.kind << ") at " << d.time << " s\n"
            << "Hull before: " << d.before << " HP   Hull lost: " << d.lost << " HP\n"
            << "Incoming: " << d.raw << "   Shield: " << d.shield << "   Resolved: " << d.resolved
            << "   Boost: " << (d.boosting?"on":"off") << '\n';
        if (d.closing>=0) out << "Closing speed: " << d.closing << " m/s\n";
        if (record.attacker) out << "Enemy id: " << record.attacker << '\n';
    }
    if (!a.highlights.empty()) out << "\nHIGHLIGHTS / event time and playback range in seconds\n";
    for (const auto& h:a.highlights)
        out << h.moment << " [" << h.time << " - " << h.end << "]  " << h.title << "  " << h.detail << '\n';
    if (!a.damage.empty()) out << "\nHULL LOSS BY SOURCE (HP)\n";
    for (const auto& damage:a.damage) out << damage.name << "  " << damage.amount << '\n';
    if (!a.equipment.empty()) out << (a.equipmentSummary?"\nEQUIPMENT TOTALS\n":"\nEQUIPMENT / directly tagged events only\n");
    for (const auto& gear:a.equipment) {
        out << gear.name << "  Uses: " << gear.uses << "  Kills: " << gear.kills
            << "  Healing: " << gear.healing << " HP";
        if (a.equipmentSummary) {
            out << "  Scrap: " << gear.scrap;
            if (gear.uses) out << "  Kills/use: " << float(gear.kills)/gear.uses;
        } else out << "  Tagged damage: " << gear.damage;
        out << '\n';
    }
    describeProgression(out,record);
    out << "\nHOW TO READ THE RECORDING\n"
        << "flight.csv is the event stream. Sort by seq. time_s is active flight time, excluding menus.\n"
        << "settings/arena records width and height in amount and raw. Coordinates start at top left,\n"
        << "x right, y down, headings clockwise from up. Use the shortest wrapped distance.\n"
        << "player_hit: amount = hull lost, raw = incoming, shield = absorbed, resolved_damage includes overkill.\n"
        << "An enemy pool slot can be reused. A victory event can be followed by survival and death.\n"
        << "Use actual event times for durations. Multiple rows can share a timestamp.\n"
        << "Chain gap <= 2 s. Closest escape requires 2 s of survival. Burst includes logged overkill.\n"
        << "Heat and time at full hull or boost are estimates between observations.\n"
        << "heatmap.csv is a 24 by 14 grid in seconds, indexed from the top left starting at zero.\n";
    if (a.shots) out << "accuracy/primary: amount = hits on ships or rocks, raw = primary bolts fired.\n";
    if (a.equipmentSummary)
        out << "equipment_summary: kind = item, subject = fitted or earlier, amount = uses, raw = kills,\n"
            << "shield = HP restored, context = scrap. Fusions include their components' totals.\n";
    if (!record.frames.empty())
        out << "flight.frames.csv samples active ships at 5 Hz. Join id to enemy_id where present.\n"
            << "Player id = 0. Group by id and time_s. Interpolate only between adjacent observations.\n"
            << "Positions are arena units, velocities are units per second. Frames are sampled, not exact hit times.\n";
    else out << "This flight only has event telemetry. Enemy orientations between events are unknown.\n";
}

inline bool writeHeatmap(const std::string& path,const FlightAnalysis& a) {
    std::ofstream out(path);
    out.imbue(std::locale::classic());
    out << "column,row,seconds\n" << std::setprecision(8);
    for (int row=0;row<a.rows;++row)
        for (int col=0;col<a.columns;++col)
            out << col << ',' << row << ',' << a.heat[row*a.columns+col] << '\n';
    out.close();
    return bool(out);
}

inline bool copyRecording(const std::string& source,const std::string& dest) {
    std::ifstream in(source,std::ios::binary);
    if (!in) return false;
    std::ofstream out(dest,std::ios::binary);
    std::array<char,8192> data;
    while (out && in.read(data.data(),data.size())) out.write(data.data(),data.size());
    if (in.gcount()) out.write(data.data(),in.gcount());
    out.close();
    return in.eof() && !in.bad() && out;
}

// Keep the original recordings together. A folder is published only once all
// its files are closed, so a failed export can be retried safely.
inline std::string exportRecording(const FlightRecording& record) {
    const auto logs=std::string(savePaths::directory)+"playtest-logs";
    const auto root=logs+"/exports";
    if (mkdir(logs.c_str(),0777)!=0 && errno!=EEXIST) return {};
    if (mkdir(root.c_str(),0777)!=0 && errno!=EEXIST) return {};
    const auto stem=record.file.substr(0,record.file.size()-4);
    const std::string name=GetFileName(stem.c_str());
    const auto base=root+"/"+name;
    auto dir=base;
    // Preserve older bundles, including any notes added by the pilot. A
    // second press reuses the complete bundle even after an upgrade.
    for (int i=1;DirectoryExists(dir.c_str());++i) {
        const auto has=[&](const char* path){return FileExists((dir+"/"+path).c_str());};
        if (has("report.txt") && has("flight.csv") && has("heatmap.csv") &&
            (record.frames.empty() || has("flight.frames.csv")) &&
            (record.build.windows.empty() || has("progression.csv")) &&
            (record.build.picks.empty() || has("picks.csv")) &&
            (record.build.entries.empty() || has("wave-entries.csv"))) return dir;
        dir=base+"-analysis-"+std::to_string(i);
    }
    std::string pending=dir+".tmp";
    for (int i=1;mkdir(pending.c_str(),0777)!=0;++i) {
        if (errno!=EEXIST || i>100) return {};
        pending=dir+".tmp-"+std::to_string(i);
    }
    const auto events=pending+"/flight.csv",frames=pending+"/flight.frames.csv",report=pending+"/report.txt";
    const auto heat=pending+"/heatmap.csv";
    if (copyRecording(record.file,events) && writeHeatmap(heat,record.analysis) &&
        writeProgression(pending,record.build) &&
        (record.frames.empty() || copyRecording(stem+".frames.csv",frames))) {
        std::ofstream out(report);
        describeFlight(out,record);
        out.close();
        if (out && std::rename(pending.c_str(),dir.c_str())==0) return dir;
    }
    std::remove(events.c_str());
    std::remove(frames.c_str());
    std::remove(report.c_str());
    std::remove(heat.c_str());
    for (const char* name:{"progression.csv","picks.csv","wave-entries.csv"})
        std::remove((pending+"/"+name).c_str());
    rmdir(pending.c_str());
    return {};
}
} // namespace passage
