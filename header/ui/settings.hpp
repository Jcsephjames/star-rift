#pragma once
#include "globals.hpp"
#include "saveData.hpp"
#include "textures.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// These options use the same row layout and input handling as the rest of the menu.
namespace settingsMenu {
enum class Setting { Master, Music, Effects, Mute, Display, Style, Pointer, Fps, Controls, Intro,
                     Debug, Ship, Asteroids, Interval, EnemyDebug };
struct Option { Setting id; const char* name; std::string value; };

inline std::vector<Option> options() {
    using S = Setting;
    const auto percent=[](float n){ return std::to_string(int(std::round(n*100)))+"%"; };
    const auto toggle=[](bool n){return n ? "On" : "Off";};
    const char* styles[]={"Modern","Steampunk","Retro","Classic"};
    std::vector<Option> list{
        {S::Master,"Master volume",percent(masterVolume)},
        {S::Music,"Music",percent(musicVolume)},
        {S::Effects,"Effects",percent(sfxVolume)},
        {S::Mute,"Mute",toggle(audioMuted)},
#if !defined(STAR_RIFT_KODI_BUILD) && !defined(STAR_RIFT_VITA)
        {S::Display,"Display",IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)?"Fullscreen":"Windowed"},
#endif
        {S::Style,"Ship style",ArcadeModelsEnabled() ? "2.5D" : styles[int(shipStyle)]},
        {S::Pointer,"Direction pointer",toggle(directionPointerOn)},
        {S::Fps,"FPS counter",toggle(showFps)},
        {S::Controls,"Controls",{}},
        {S::Intro,"Replay intro",{}}
    };
#ifdef DEV_BUILD
    if (debugging) {
        list.push_back({S::Debug,"Debug mode","On"});
        list.push_back({S::Ship,"Ship",player.GetStarshipName(player.starshipType)});
        list.push_back({S::Asteroids,"Asteroids",toggle(asteroidsOn)});
        if (asteroidsOn)
            list.push_back({S::Interval,"Spawn interval",TextFormat("%.1f s",asteroidSpawnInterval)});
        list.push_back({S::EnemyDebug,"Enemy debug",toggle(enemyDebugging)});
    }
#endif
    return list;
}

inline void adjust(Setting setting,int step) {
    auto volume=[step](float& value){value=std::clamp(std::round(value*10)+step,0.f,10.f)/10.f;};
    switch (setting) {
        case Setting::Master: volume(masterVolume); break;
        case Setting::Music: volume(musicVolume); break;
        case Setting::Effects: volume(sfxVolume); break;
        case Setting::Mute: audioMuted=!audioMuted; break;
        case Setting::Display: ToggleBorderlessWindowed(); return;
        case Setting::Style: {
            constexpr int count = 5;
            const int current = ArcadeModelsEnabled() ? 0 : int(shipStyle) + 1;
            const int next = (current + count + step) % count;
            arcadeModels = next == 0;
            shipStyle = ShipStyle(std::max(0, next - 1));
            break;
        }
        case Setting::Pointer: directionPointerOn=!directionPointerOn; break;
        case Setting::Fps: showFps=!showFps; break;
#ifdef DEV_BUILD
        case Setting::Debug: debugging=!debugging; break;
        case Setting::Ship: player.SetStarshipType((player.starshipType+step+MAX_SHIPS)%MAX_SHIPS); break;
        case Setting::Asteroids: asteroidsOn=!asteroidsOn; break;
        case Setting::Interval:
            asteroidSpawnInterval=std::clamp(asteroidSpawnInterval+step*.5f,.5f,10.f);
            break;
        case Setting::EnemyDebug: enemyDebugging=!enemyDebugging; break;
#endif
        default: return;
    }
    SaveGameData();
}
}
