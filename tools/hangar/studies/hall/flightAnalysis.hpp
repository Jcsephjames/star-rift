#pragma once

#include "flightFrames.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace passage {

struct FlightAnalysis {
    struct Highlight {
        std::string title, detail;
        float time = 0, end = 0; // Playback bounds including lead-in.
        bool fatal = false;
        float moment = 0; // Event marker on the flight timeline.
    };
    struct Death {
        bool valid = false, boosting = false;
        std::string source, kind;
        float time = 0, closing = -1, raw = 0, resolved = 0, before = 0, lost = 0, shield = 0;
    };
    struct Damage {
        std::string name;
        float amount = 0;
    };
    struct Equipment {
        std::string name;
        int uses = 0, kills = 0;
        float damage = 0, healing = 0;
        int scrap = 0;
    };
    static constexpr int columns = 24, rows = 14;
    std::array<float, columns * rows> heat{}; // Seconds spent in each arena cell.
    float duration = 0, boostSeconds = 0, fullHullSeconds = 0;
    float healing = 0, healingPotential = 0, healingShield = 0, damageTaken = 0;
    int shots = 0, hits = 0, kills = 0;
    bool equipmentSummary = false;
    Death death;
    std::vector<Damage> damage;
    std::vector<Equipment> equipment;
    std::vector<Highlight> highlights;
};

// Single pass over the same rows as the flight trace. A flight with more
// volleys should not appear to spend more time in one part of the arena.
class FlightAnalyser {
    FlightAnalysis result;
    bool boosting = false, fullHull = false, asteroids = false, died = false;
    float x = 0, y = 0;
    float cleanStart = 0, longestStart = 0, longest = 0;
    float chainStart = 0, previousKill = 0, bestStart = 0, bestEnd = 0;
    int chain = 0, bestChain = 0;
    struct Event { float time, amount; };
    std::deque<Event> burst, escapes;
    double burstDamage = 0, peak = 0;
    float burstStart = 0;
    Event escape{0,0};
    std::string firstFusion;
    float fusionTime = 0;
    std::vector<FlightAnalysis::Highlight> bosses;

    static float number(const std::string& field, float fallback = 0) {
        const auto value = flightFrames::value(field);
        return std::isfinite(value) ? value : fallback;
    }

    static std::string decimal(float value) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.1f", value);
        return buf;
    }

    void advance(float t, float nx, float ny) {
        const float dt = t - result.duration;
        if (dt > 0) {
            if (boosting) result.boostSeconds += dt;
            if (fullHull) result.fullHullSeconds += dt;
            const int width = FlightAnalysis::columns, height = FlightAnalysis::rows;
            // Use the same short path across the seam as the replay.
            const float dx = std::remainder(nx-x, 1.f), dy = std::remainder(ny-y, 1.f);
            const int samples = std::max(1, int(std::ceil(std::max(std::abs(dx)*width, std::abs(dy)*height))));
            for (int i=0; i<samples; ++i) {
                const float f = (i+.5f)/samples;
                const int col = int(std::floor((x+f*dx)*width)+width)%width;
                const int row = int(std::floor((y+f*dy)*height)+height)%height;
                result.heat[row*width+col] += dt/samples;
            }
            // Exclude a low-health frame immediately followed by a lethal hit.
            while (!escapes.empty() && escapes.front().time+2 <= t) {
                if (!escape.amount || escapes.front().amount < escape.amount) escape = escapes.front();
                escapes.pop_front();
            }
        }
        x = nx;
        y = ny;
        result.duration = t;
    }

    void closeStreak(float t) {
        if (t-cleanStart > longest) {
            longestStart = cleanStart;
            longest = t-cleanStart;
        }
        cleanStart = t;
    }

    static std::string damageName(const std::string& kind) {
        if (kind=="enemy_laser") return "Enemy lasers";
        if (kind=="ship_collision") return "Ship collisions";
        if (kind=="asteroid_collision") return "Rock impacts";
        if (kind=="enemy_bomb") return "Enemy bombs";
        if (kind=="own_bomb") return "Own bombs";
        if (kind=="own_exhaust") return "Own exhaust";
        if (kind=="phase_exit") return "Phase exit";
        if (kind=="off_arena") return "Rift boundary";
        if (kind=="graveyard") return "Graveyard cores";
        return "Other";
    }

    void hit(float t, const std::string& kind, const std::string& source, float amount, float hull,
             float raw, float shield, float context, float resolved) {
        if (amount<=0) return;
        closeStreak(t);
        result.damageTaken += amount;
        const auto label = damageName(kind);
        auto it = std::find_if(result.damage.begin(),result.damage.end(),
                               [&](const auto& d) { return d.name==label; });
        if (it==result.damage.end()) result.damage.push_back({label,amount});
        else it->amount += amount;
        if (hull>0) {
            escapes.push_back({t,hull});
        } else if (!result.death.valid) {
            // amount is clamped to remaining HP. resolved_damage retains
            // overkill, while the hull recorded on this row can be negative.
            const bool collision = kind=="ship_collision" || kind=="asteroid_collision";
            result.death = {true,boosting,source.empty()?label:source,kind,t,
                            collision?context:-1.f,raw,resolved,amount,amount,shield};
        }
    }

    void recordKill(float t) {
        ++result.kills;
        // CombatScore awards a chain if each consecutive ship falls within 2s.
        if (!chain || t-previousKill>2.f) {
            chain = 0;
            chainStart = t;
        }
        previousKill = t;
        if (++chain > bestChain) {
            bestChain = chain;
            bestStart = chainStart;
            bestEnd = t;
        }
    }

    void recordBurst(float t, float amount) {
        while (!burst.empty() && t-burst.front().time>1.f) {
            burstDamage -= burst.front().amount;
            burst.pop_front();
        }
        burst.push_back({t,amount});
        burstDamage += amount;
        if (burstDamage>peak) {
            peak = burstDamage;
            burstStart = burst.front().time;
        }
    }

    // Older logs have no final performance report. Only attribute actions
    // with explicit equipment tags: 'laser' includes unrelated projectiles.
    FlightAnalysis::Equipment& gear(const std::string& name) {
        for (auto& item : result.equipment) if (item.name==name) return item;
        result.equipment.push_back({name});
        return result.equipment.back();
    }

    void highlight(const std::string& title, const std::string& detail, float moment, float end) {
        result.highlights.push_back({title,detail,std::max(0.f,moment-2.f),
                                     std::min(result.duration,end+2.f),false,moment});
    }

public:
    void sample(float time,Vector2 pos,float hull,bool boost) {
        advance(time,std::clamp(pos.x,0.f,1.f),std::clamp(pos.y,0.f,1.f));
        boosting=boost;
        fullHull=hull>=.99999f;
    }

    template<size_t N>
    void add(const std::array<std::string,N>& row, float t, float nx, float ny) {
        static_assert(N>=54, "Black Box requires the resolved_damage column");
        if (!std::isfinite(t) || t<result.duration || !std::isfinite(nx) || !std::isfinite(ny)) return;
        advance(t,std::clamp(nx,0.f,1.f),std::clamp(ny,0.f,1.f));
        const auto& event = row[2];
        const auto& kind = row[3];
        const auto& subject = row[4];
        const float amount = number(row[5]), raw = number(row[6]);
        const float hull = number(row[9]), maxHull = number(row[10]);
        boosting = row[11]=="1";
        fullHull = maxHull>0 && hull>=maxHull-.001f;
        if (event=="run_start") asteroids = kind=="asteroids";
        else if (event=="player_hit") {
            hit(t,kind,subject,amount,hull,raw,number(row[7]),number(row[8],-1),number(row[53],amount));
        } else if (event=="kill") {
            // Ship kills encode the credit method in amount and the tier in
            // context. Rocks have neither. The Asteroids sprint counts rocks.
            if (amount>0 || asteroids) recordKill(t);
            const int tier = int(number(row[8]));
            if (tier>=3 && tier<=6)
                bosses.push_back({"Boss destroyed",subject,std::max(0.f,t-4.f),t+1.f,false,t});
            if (amount>0 && !result.equipmentSummary) {
                if (kind=="blades") ++gear("Orbital Blades").kills;
                else if (kind=="bomb") ++gear("Bomb Bay").kills;
                else if (amount==5) ++gear(kind).kills;
            }
        } else if (event=="target_hit" && amount>0 && kind!="enemy_laser" &&
                   kind!="enemy_bomb" && kind!="asteroid_collision" && kind!="graveyard") {
            recordBurst(t,amount);
            if (!result.equipmentSummary && kind!="laser" && kind!="tailshot" &&
                kind!="ram" && kind!="Flashpoint") {
                if (kind=="blades") gear("Orbital Blades").damage += amount;
                else if (kind=="bomb") gear("Bomb Bay").damage += amount;
                else gear(kind).damage += amount;
            }
        } else if (event=="fusion_combined" && firstFusion.empty()) {
            firstFusion = kind;
            fusionTime = t;
        } else if (event=="equipment_used" && !result.equipmentSummary) {
            ++gear(subject).uses;
        } else if (event=="healing" || event=="healing_pickup" || event=="repair") {
            result.healing += std::max(0.f,amount);
            result.healingShield += std::max(0.f,number(row[7]));
            // A siphon logs damage drained, but restores at most 2 HP per hit.
            const float offered = subject=="Siphon Array" ? std::min(2.f,raw) : raw;
            result.healingPotential += std::max({0.f,amount,offered});
            if (kind=="equipment" && !result.equipmentSummary) gear(subject).healing += amount;
        } else if (event=="equipment_summary") {
            if (!result.equipmentSummary) result.equipment.clear();
            result.equipmentSummary = true;
            result.equipment.push_back({kind,int(amount),int(raw),0,number(row[7]),int(number(row[8]))});
        } else if (event=="accuracy" && kind=="primary" && amount>=0 && raw>=amount) {
            result.shots = int(raw);
            result.hits = int(amount);
        } else if (event=="death" || (event=="run_end" && kind=="death")) died = true;
    }

    FlightAnalysis finish() {
        closeStreak(result.duration);
        if (died) {
            const auto& death = result.death;
            result.highlights.push_back({"Final moments",death.source,std::max(0.f,result.duration-8.f),
                                         result.duration,true,death.valid?death.time:result.duration});
        }
        if (bestChain>=2)
            highlight("Largest multikill",std::to_string(bestChain)+(asteroids?" rocks":" ships"),bestStart,bestEnd);
        if (escape.amount)
            highlight("Closest escape",decimal(escape.amount)+" HP left",escape.time,escape.time);
        if (peak>0)
            highlight("Damage burst",decimal(float(peak))+" in 1s",burstStart,burstStart+1.f);
        if (!firstFusion.empty()) highlight("First fusion",firstFusion,fusionTime,fusionTime);
        if (longest>0) highlight("Clean streak",decimal(longest)+"s unhurt",longestStart,longestStart+longest);
        for (auto& boss : bosses) {
            boss.end = std::min(boss.end,result.duration);
            result.highlights.push_back(std::move(boss));
        }
        std::sort(result.damage.begin(),result.damage.end(),
                  [](const auto& a,const auto& b) { return a.amount>b.amount; });
        return std::move(result);
    }
};

} // namespace passage
