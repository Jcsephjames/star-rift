#pragma once

#include "flightFrames.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace passage {

struct BuildProgression {
    struct Pick {
        float time;
        int wave;
        std::string name;
        bool fusion, recent=false, nearBreakout=false;
    };
    struct Entry {
        float time;
        int wave;
        float hull; // Percentage at wave start, -1 if unknown.
    };
    struct Window {
        float start=0, end=0, damage=0, hullLost=0, dps=0, kpm=0;
        int kills=0, firstWave=0, lastWave=0, entryWave=0;
        float entryHull=-1;
        bool reliable=false, boss=false;
        std::string label;
    };
    std::vector<Window> windows;
    std::vector<Pick> picks, recent, breakoutRecent;
    std::vector<Entry> entries;
    bool asteroids=false, comparable=false;
    Window early, late, baseline;
    int spike=-1; // Index in windows. Its preceding window is the baseline.
    // Each summary covers two full windows. The opening skips boss fights,
    // so its two windows need not be adjacent on the flight clock.
    std::array<int,2> openingIndices{-1,-1};
    Window opening, breakoutMinute;
    bool breakoutEligible=false;
    int breakout=-1; // First of two consecutive non-boss windows.
};

// Measure output during active flight, including quiet approaches. More
// targets or a flagship can raise it independently of the pilot's choices.
class BuildAnalyser {
public:
    static constexpr float span=30;
    static float windowStart(float time) {
        return std::max(0.f,(std::ceil(time/span)-1)*span);
    }

private:
    using Window=BuildProgression::Window;
    BuildProgression result;
    float duration=0;
    // object_slot is reused. Each enemy_spawn starts a fresh HP budget.
    struct Target { std::string name; float hp=0; bool boss=false; unsigned id=0; };
    std::array<Target,24> ships;
    Window current;
    float firstHalf=0, firstHit=-1, lastHit=-1, bestGain=0;
    bool previousActive=false, earlyActive=false, rift=false, bossWave=false;

    static std::string waves(int first,int last) {
        if (!first) return "Flight";
        return "W"+std::to_string(first)+(last==first?"":"-"+std::to_string(last));
    }

    static Window minute(const Window& a,const Window& b) {
        Window w;
        w.start=a.start;
        w.end=b.end;
        w.firstWave=a.firstWave;
        w.lastWave=b.lastWave;
        w.label=waves(w.firstWave,w.lastWave);
        w.damage=a.damage+b.damage;
        w.hullLost=a.hullLost+b.hullLost;
        w.kills=a.kills+b.kills;
        w.dps=w.damage/(2*span);
        w.kpm=float(w.kills);
        w.reliable=true;
        return w;
    }

    void findBreakout() {
        if (!rift) return;
        const auto& bins=result.windows;
        const auto eligible=[](const Window& w){return !w.boss && w.end-w.start==span;};
        int first=-1;
        for (int i=0;i<int(bins.size());++i) {
            if (!eligible(bins[i])) continue;
            if (first<0) { first=i; continue; }
            // Use the actual opening, never cherry-pick a later slow minute.
            if (!bins[first].kills || !bins[i].kills || bins[first].kills+bins[i].kills<4) return;
            result.openingIndices={first,i};
            result.opening=minute(bins[first],bins[i]);
            break;
        }
        const auto& opening=result.opening;
        if (!opening.reliable) return;
        const float threshold=std::max(opening.kpm*1.5f,opening.kpm+6);
        for (int i=result.openingIndices[1]+1;i+1<int(bins.size());++i) {
            const auto& a=bins[i];
            const auto& b=bins[i+1];
            if (!eligible(a) || !eligible(b) || a.end!=b.start) continue;
            result.breakoutEligible=true;
            if (a.kpm<threshold || b.kpm<threshold) continue;
            const auto candidate=minute(a,b);
            if (candidate.hullLost*opening.kills>opening.hullLost*candidate.kills) continue;
            result.breakout=i;
            result.breakoutMinute=candidate;
            return;
        }
    }

    void markNearby(int index,bool BuildProgression::Pick::*flag) {
        if (index<0) return;
        const float start=result.windows[index].start;
        int count=0;
        for (auto it=result.picks.rbegin();it!=result.picks.rend() && count<3;++it) {
            if (it->time<start-span) break;
            if (it->time>start+10) continue;
            (*it).*flag=true;
            ++count;
        }
    }

    void finishWindow(float end) {
        auto& w=current;
        w.end=end;
        const float seconds=end-w.start;
        if (seconds<=0) return;
        w.label=result.asteroids?"Rocks":waves(w.firstWave,w.lastWave);
        w.reliable=seconds>=span/2;
        if (w.reliable) {
            w.dps=w.damage/seconds;
            w.kpm=60.f*w.kills/seconds;
        }
        if (seconds==span) {
            const float weakerHalf=std::min(firstHalf,w.damage-firstHalf)/(span/2);
            // Two hits on either side of a bin midpoint can be one barrage.
            const bool active=weakerHalf>0 && lastHit-firstHit>=10;
            if (w.start==0) {
                result.early=w;
                earlyActive=active && w.dps>=1;
            } else {
                result.late=w;
                result.comparable=earlyActive && active;
            }
            if (previousActive && active && !result.windows.empty()) {
                const auto& before=result.windows.back();
                // Rank by the weaker half's gain so a single huge volley
                // cannot beat a sustained improvement across both halves.
                const float gain=weakerHalf-before.dps;
                if (before.end==w.start && before.dps>=1 &&
                    w.dps>=before.dps*1.5f && w.dps>=before.dps+2 &&
                    weakerHalf>=before.dps*1.25f && gain>bestGain) {
                    bestGain=gain;
                    result.spike=int(result.windows.size());
                    result.baseline=before;
                }
            }
            previousActive=active;
        }
        result.windows.push_back(std::move(w));
    }

    // Rock impacts log the rock slot. Match the victim by spawn ID or, on
    // older recordings, only when one live ship has that name.
    Target* rockVictim(const std::string& name,unsigned id) {
        Target* match=nullptr;
        for (auto& ship:ships) {
            if (ship.hp<=0 || ship.name!=name || (id && ship.id!=id)) continue;
            if (match) return nullptr;
            match=&ship;
        }
        return match;
    }

    void targetHit(float time,const std::string& kind,const std::string& name,float amount,Target* ship) {
        // Rock hits have no object slot or remaining health. In Asteroids
        // the only damage measure available includes overkill. In ship
        // modes keep rocks out of the numerator entirely.
        if (!result.asteroids) {
            if (!ship || ship->name!=name) return;
            amount=std::min(amount,ship->hp);
            ship->hp-=amount;
        }
        if (amount<=0 || kind=="asteroid_collision" || kind=="enemy_laser" ||
            kind=="graveyard" || kind=="enemy_bomb") return;
        if (ship && ship->boss) current.boss=true;
        if (firstHit<0) firstHit=time;
        lastHit=time;
        if (time<=current.start+span/2) firstHalf+=amount;
        current.damage+=amount;
    }

public:
    template<size_t N>
    void add(const std::array<std::string,N>& row,float time,unsigned enemyId=0) {
        // Career scans can use the event prefix to calculate kill pace and
        // risk. Matched ship damage requires the extended object_slot field.
        static_assert(N>=16,"Build analysis requires the event prefix");
        using flightFrames::value;
        if (!std::isfinite(time) || time<duration) return;
        duration=time;
        // Right-closed intervals keep a kill on the final tick with its
        // flight, even when run_end is exactly on a 30-second boundary.
        if (time>current.start+span) {
            finishWindow(current.start+span);
            current={};
            current.boss=bossWave;
            current.start=windowStart(time);
            firstHalf=0;
            firstHit=lastHit=-1;
        }
        const auto& event=row[2];
        const auto& kind=row[3];
        const auto& name=row[4];
        const float recordedWave=value(row[1]);
        const int wave=recordedWave>0 ? int(recordedWave) : 0;
        if (wave) {
            if (!current.firstWave) current.firstWave=wave;
            current.lastWave=wave;
        }
        if (event=="run_start") {
            result.asteroids=kind=="asteroids";
            rift=kind=="rift";
        } else if (event=="wave_start" && wave>0) {
            bossWave=kind=="boss";
            current.boss|=bossWave;
            const float hp=value(row[9]), maximum=value(row[10]);
            const float percent=maximum>0 && std::isfinite(hp) ? std::clamp(100*hp/maximum,0.f,100.f) : -1;
            result.entries.push_back({time,wave,percent});
            if (!current.entryWave) {
                current.entryWave=wave;
                current.entryHull=percent;
            }
        } else if (event=="enemy_spawn" || event=="target_hit" || event=="kill") {
            const float amount=value(row[5]);
            Target* ship=nullptr;
            if constexpr (N>27) {
                const float slot=value(row[27]);
                if (slot>=0 && slot<ships.size() && slot==std::floor(slot)) ship=&ships[size_t(slot)];
            }
            if (event=="enemy_spawn") {
                const float tier=value(row[6]);
                const bool boss=tier>=3 && tier<=6;
                current.boss|=boss;
                if (ship) *ship={name,std::max(0.f,amount),boss,enemyId};
            } else if (event=="kill") {
                if (result.asteroids || amount>0) ++current.kills;
                const float tier=value(row[8]);
                current.boss|=tier>=3 && tier<=6;
                if (ship && ship->name==name) ship->hp=0;
            } else if (amount>0) {
                if (kind=="asteroid_collision") ship=rockVictim(name,enemyId);
                targetHit(time,kind,name,amount,ship);
            }
        } else if (event=="player_hit") {
            current.hullLost+=std::max(0.f,value(row[5]));
        } else if (event=="fusion_combined" && !kind.empty()) {
            result.picks.push_back({time,wave,kind,true});
        } else if (!name.empty() && (event=="equipment_installed" || event=="equipment_replaced" ||
                   event=="salvage_chosen" || (event=="card_chosen" && value(row[5])>0))) {
            // Full Repair (card 0) changes hull only. An offer or an
            // unclaimed captain's item never enters the installed build.
            result.picks.push_back({time,wave,name,false});
        }
    }

    BuildProgression finish() {
        finishWindow(duration);
        findBreakout();
        markNearby(result.spike,&BuildProgression::Pick::recent);
        markNearby(result.breakout,&BuildProgression::Pick::nearBreakout);
        for (const auto& pick:result.picks) {
            if (pick.recent) result.recent.push_back(pick);
            if (pick.nearBreakout) result.breakoutRecent.push_back(pick);
        }
        return std::move(result);
    }
};

} // namespace passage
