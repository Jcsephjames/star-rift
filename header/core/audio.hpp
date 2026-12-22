#pragma once
#ifndef AUDIO_HPP
#define AUDIO_HPP

namespace score { struct Cue; }

enum class SfxId {
    LASER_FIRE,
    ENEMY_LASER_FIRE,
    LASER_IMPACT,
    EXPLOSION_SMALL,
    EXPLOSION_LARGE,
    SHIP_EXPLOSION,
    PLAYER_HIT,
    HEALTH_PICKUP,
    SCRAP_PICKUP,
    WAVE_ANNOUNCE,
    CARD_DRAFT_OPEN,
    UPGRADE_SELECT,
    EMP_PULSE,
    GAME_OVER,
    MENU_NAVIGATE,
    MENU_CONFIRM,
    BOOST_STALL,
    BOSS_CHARGE,
    CARD_DRAFT_MOVE,
    LEGENDARY_DRAFT_OPEN,
    LEGENDARY_DRAFT_MOVE,
    ENEMY_BOMB_TICK,
    CARRIER_LAUNCH,
    COUNT
};

enum class MusicId {
    MENU,
    GAME,
    COUNT
};

void InitAudio();
void CloseAudio();
void UpdateAudio();

void PlaySfx(SfxId id);
enum class RadioMix { Standard, WingLeader };
void PlayRadioVoice(const char* path, RadioMix mix = RadioMix::Standard);
void PauseRadioVoice(bool paused);
void StopRadioVoice();
void UpdateLegendaryDraftAudio(bool active);
void UpdateBoostAudio(bool inFlight, bool boosting, bool stalled, float reserve);
void PlayMusic(MusicId id);
void PlayRiftMusic(score::Cue cue, bool held);
void StopMusic();

float GetEffectiveSfxVolume();
float GetEffectiveMusicVolume();

#endif
