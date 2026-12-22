#include "audio.hpp"
#include "globals.hpp"
#include "score.hpp"
#include <cmath>
#include <atomic>
#include <cstring>

static const int SAMPLE_RATE = 44100;
static AudioStream boostStream{};
static AudioStream legendaryDraftStream{};
static std::atomic<float> legendaryDraftTarget{0.0f};

static void FillLegendaryDraftAudio(void* output, unsigned int frames) {
    static unsigned int cursor = 0;
    static float gain = 0.0f;
    const float target = legendaryDraftTarget.load(std::memory_order_relaxed);
    auto* samples = static_cast<short*>(output);
    // Avoid four sine evaluations per sample for the entire time the draft is closed.
    if (target == 0.0f && gain < 0.0001f) {
        std::memset(samples, 0, frames * sizeof(short));
        return;
    }
    for (unsigned int i = 0; i < frames; ++i) {
        gain += (target - gain) * 0.001f;
        const float phase = 2.0f * PI * float(cursor) / SAMPLE_RATE;
        cursor = (cursor + 1) % (4 * SAMPLE_RATE);
        const float hum = 0.54f * sinf(55.0f * phase) + 0.25f * sinf(82.5f * phase)
            + 0.16f * sinf(110.0f * phase);
        samples[i] = short(32767.0f * gain * hum * (0.82f + 0.18f * sinf(0.5f * phase)));
    }
}

static std::atomic<float> boostTargetHz{0.0f};
static bool boostWasStalled = false;

static void FillBoostAudio(void* output, unsigned int frames) {
    // Only the audio thread touches the oscillator. A zero target fades it out.
    static float phase = 0.0f, frequency = 130.0f, gain = 0.0f;
    auto* samples = static_cast<short*>(output);
    const float target = boostTargetHz.load(std::memory_order_relaxed);
    for (unsigned int i = 0; i < frames; ++i) {
        if (target > 0.0f) frequency += (target - frequency) * 0.0015f;
        gain += ((target > 0.0f ? 1.0f : 0.0f) - gain) * 0.006f;
        if (gain < 0.001f) { samples[i] = 0; continue; }
        phase += 2.0f * PI * frequency / SAMPLE_RATE;
        if (phase >= 2.0f * PI) phase -= 2.0f * PI;
        const float signal = 0.48f * sinf(phase) + 0.26f * sinf(2.0f * phase)
            + 0.13f * sinf(3.0f * phase) + 0.08f * sinf(5.0f * phase);
        samples[i] = short(32767.0f * gain * signal);
    }
}

static Sound sfx[(int)SfxId::COUNT] = {};
static bool sfxLoaded[(int)SfxId::COUNT] = {};

static Music musicTracks[(int)MusicId::COUNT] = {};
static bool musicLoaded[(int)MusicId::COUNT] = {};
static Sound ambientLoops[(int)MusicId::COUNT] = {};
static bool ambientLoaded[(int)MusicId::COUNT] = {};

static MusicId currentMusic = MusicId::COUNT;
static score::Player riftScore;

// Raylib mixes into interleaved stereo floats. Keep normal levels linear,
// then soften only overlapping peaks with the same gain in both channels.
static void ProtectMix(void* output, unsigned int frames) {
    auto* samples = static_cast<float*>(output);
    constexpr float knee = 0.78f, headroom = 0.14f;
    for (unsigned int i = 0; i < 2 * frames; i += 2) {
        const float peak = fmaxf(fabsf(samples[i]), fabsf(samples[i + 1]));
        if (peak <= knee) continue;
        const float excess = peak - knee;
        const float gain = (knee + headroom * excess / (headroom + excess)) / peak;
        samples[i] *= gain;
        samples[i + 1] *= gain;
    }
}

static float laserSfxCooldown = 0.0f;
static float impactSfxCooldown = 0.0f;
static float carrierSfxCooldown = 0.0f;
static float draftDuckTime = 0.0f;
static Sound radioVoice{};
static bool radioPaused = false;
static float radioDuck = 0.0f;
// Wing leaders speak during live fire. Preserve the quieter inflections in
// their recordings by making space in the mix for the length of the call.
struct RadioLevels { float voice, effectsDuck, musicDuck; };
static constexpr RadioLevels standardRadio{.50f, .40f, .48f};
static constexpr RadioLevels wingRadio{.65f, .61f, .66f};
static RadioLevels radioLevels = standardRadio;

static const char* SFX_PATHS[(int)SfxId::COUNT] = {
    "assets/audio/laser_fire.wav",
    "assets/audio/enemy_laser_fire.wav",
    "assets/audio/laser_impact.wav",
    "assets/audio/explosion_small.wav",
    "assets/audio/explosion_large.wav",
    "assets/audio/ship_explosion.wav",
    "assets/audio/player_hit.wav",
    "assets/audio/health_pickup.wav",
    "assets/audio/scrap_pickup.wav",
    "assets/audio/wave_announce.wav",
    nullptr, // Use the procedural draft chime.
    "assets/audio/upgrade_select.wav",
    "assets/audio/emp_pulse.wav",
    "assets/audio/game_over.wav",
    "assets/audio/menu_navigate.wav",
    "assets/audio/menu_confirm.wav",
    "assets/audio/boost_stall.wav",
    nullptr, // Use the procedural Death Star charge cue.
    nullptr, nullptr, nullptr,
    nullptr, // Use the procedural enemy bomb tick.
    nullptr, // Escort rocket ignition.
};

static const char* MUSIC_PATHS[(int)MusicId::COUNT] = {
    "assets/audio/menu_music.ogg",
    "assets/audio/game_music.ogg",
};

static Wave MakeProceduralWave(int sampleCount, float duration, float (*sampleFn)(float t, float duration)) {
    Wave wave = { 0 };
    wave.frameCount = sampleCount;
    wave.sampleRate = SAMPLE_RATE;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = MemAlloc((unsigned int)sampleCount * sizeof(short));
    if (!wave.data) return {};

    short* samples = (short*)wave.data;
    for (int i = 0; i < sampleCount; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float value = sampleFn(t, duration);
        if (value > 1.0f) value = 1.0f;
        if (value < -1.0f) value = -1.0f;
        samples[i] = (short)(value * 32767.0f);
    }
    return wave;
}

static Wave GenLaserFireWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.08f), 0.08f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            float freq = 1800.0f - t * 6000.0f;
            return sinf(2.0f * PI * freq * t) * env * 0.35f;
        });
}

static Wave GenEnemyLaserFireWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.07f), 0.07f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            float freq = 900.0f - t * 2500.0f;
            return sinf(2.0f * PI * freq * t) * env * 0.28f;
        });
}

static float NoiseSample(float t, float duration) {
    (void)t;
    (void)duration;
    return (float)GetRandomValue(-1000, 1000) / 1000.0f;
}

static Wave GenLaserImpactWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.05f), 0.05f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            return NoiseSample(t, duration) * env * 0.25f;
        });
}

static Wave GenExplosionSmallWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.18f), 0.18f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            return NoiseSample(t, duration) * env * 0.45f;
        });
}

static Wave GenExplosionLargeWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.35f), 0.35f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            float noise = ((float)GetRandomValue(-1000, 1000) / 1000.0f) * env;
            float bass = sinf(2.0f * PI * 80.0f * t) * env * 0.35f;
            return (noise * 0.55f + bass) * env;
        });
}

static Wave GenShipExplosionWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.28f), 0.28f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            float noise = ((float)GetRandomValue(-1000, 1000) / 1000.0f) * env;
            float tone = sinf(2.0f * PI * (140.0f - t * 120.0f) * t) * env * 0.3f;
            return (noise * 0.5f + tone) * env;
        });
}

static Wave GenPlayerHitWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.15f), 0.15f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            return sinf(2.0f * PI * 110.0f * t) * env * 0.55f;
        });
}

static Wave GenHealthPickupWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.2f), 0.2f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            float freq = 520.0f + t * 900.0f;
            return sinf(2.0f * PI * freq * t) * env * 0.35f;
        });
}

static Wave GenScrapPickupWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.1f), 0.1f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            return sinf(2.0f * PI * 760.0f * t) * env * 0.3f
                 + sinf(2.0f * PI * 1140.0f * t) * env * 0.15f;
        });
}

static Wave GenWaveAnnounceWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.35f), 0.35f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            float freq = (t < 0.12f) ? 440.0f : 660.0f;
            return sinf(2.0f * PI * freq * t) * env * 0.35f;
        });
}

static Wave GenCardDraftOpenWave() {
    constexpr float length = 0.46f;
    return MakeProceduralWave(int(SAMPLE_RATE * length), length, [](float t, float) {
        const float notes[] = {659.25f, 830.61f, 987.77f};
        float sample = 0.0f;
        for (int i = 0; i < 3; ++i) {
            const float local = t - i * 0.075f;
            if (local < 0.0f || local >= 0.30f) continue;
            const float envelope = fminf(1.0f, local / 0.009f) * powf(1.0f - local / 0.30f, 2.0f);
            const float phase = 2.0f * PI * notes[i] * local;
            sample += envelope * (0.32f * sinf(phase) + 0.10f * sinf(phase * 2.0f));
        }
        return sample;
    });
}

static Wave GenCardDraftMoveWave() {
    constexpr float length = 0.085f;
    return MakeProceduralWave(int(SAMPLE_RATE * length), length, [](float t, float duration) {
        const float phase = 2.0f * PI * (650.0f * t + 1700.0f * t * t);
        return 0.23f * sinf(phase) * fminf(1.0f, t / 0.006f) * powf(1.0f - t / duration, 2.0f);
    });
}

static Wave GenLegendaryDraftMoveWave() {
    constexpr float length = 0.14f;
    return MakeProceduralWave(int(SAMPLE_RATE * length), length, [](float t, float duration) {
        const float phase = 2.0f * PI * (440.0f * t + 1450.0f * t * t);
        return (0.22f * sinf(phase) + 0.09f * sinf(phase * 1.5f))
            * fminf(1.0f, t / 0.008f) * powf(1.0f - t / duration, 2.0f);
    });
}

static Wave GenLegendaryDraftOpenWave() {
    constexpr float length = 0.62f;
    return MakeProceduralWave(int(SAMPLE_RATE * length), length, [](float t, float) {
        const float notes[] = {392.0f, 587.33f, 783.99f, 1174.66f};
        float signal = 0.0f;
        for (int i = 0; i < 4; ++i) {
            const float local = t - 0.068f * i;
            if (local < 0.0f || local >= 0.40f) continue;
            const float phase = 2.0f * PI * notes[i] * local;
            signal += (0.27f * sinf(phase) + 0.07f * sinf(2.0f * phase))
                * fminf(1.0f, local / 0.012f) * powf(1.0f - local / 0.40f, 2.0f);
        }
        return signal;
    });
}

static Wave GenBossChargeWave() {
    constexpr float length = 0.65f;
    return MakeProceduralWave(int(SAMPLE_RATE * length), length, [](float t, float duration) {
        const float progress = t / duration;
        const float phase = 2.0f * PI * (380.0f * t + 510.0f * t * t);
        const float ramp = fminf(1.0f, t / 0.025f) * fminf(1.0f, (duration - t) / 0.018f);
        return ramp * (0.40f + 0.60f * progress) * (0.30f * sinf(phase) + 0.15f * sinf(2.0f * phase));
    });
}

static Wave GenUpgradeSelectWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.25f), 0.25f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            float freq = 500.0f + t * 700.0f;
            return sinf(2.0f * PI * freq * t) * env * 0.38f;
        });
}

static Wave GenEmpPulseWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.45f), 0.45f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            float freq = 220.0f - t * 180.0f;
            return sinf(2.0f * PI * freq * t) * env * 0.42f;
        });
}

static Wave GenGameOverWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.6f), 0.6f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            float freq = 420.0f - t * 500.0f;
            return sinf(2.0f * PI * freq * t) * env * 0.4f;
        });
}

static Wave GenMenuNavigateWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.04f), 0.04f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            return sinf(2.0f * PI * 620.0f * t) * env * 0.2f;
        });
}

static Wave GenMenuConfirmWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 0.12f), 0.12f,
        [](float t, float duration) -> float {
            float env = 1.0f - (t / duration);
            return sinf(2.0f * PI * 520.0f * t) * env * 0.3f
                 + sinf(2.0f * PI * 780.0f * t) * env * 0.2f;
        });
}

static float AmbientSample(float t, float duration, float baseFreq) {
    float env = 0.5f + 0.5f * sinf(2.0f * PI * (1.0f / duration) * t);
    float tone = sinf(2.0f * PI * baseFreq * t) * 0.12f;
    float pad = sinf(2.0f * PI * (baseFreq * 1.5f) * t) * 0.06f;
    return (tone + pad) * env;
}

static Wave GenMenuAmbientWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 4.0f), 4.0f,
        [](float t, float duration) -> float {
            return AmbientSample(t, duration, 110.0f);
        });
}

static Wave GenGameAmbientWave() {
    return MakeProceduralWave((int)(SAMPLE_RATE * 4.0f), 4.0f,
        [](float t, float duration) -> float {
            return AmbientSample(t, duration, 82.0f);
        });
}

static Wave GenBoostStall() {
    constexpr float duration = 1.22f;
    Wave wave = MakeProceduralWave(int(SAMPLE_RATE * duration), duration, [](float, float) { return 0.0f; });
    auto* samples = static_cast<short*>(wave.data);
    unsigned int noiseState = 0xa482539du;
    float air = 0.0f;
    for (unsigned int i = 0; i < wave.frameCount; ++i) {
        const float t = float(i) / SAMPLE_RATE;
        noiseState = noiseState * 1664525u + 1013904223u;
        const float white = float(noiseState >> 8) / 8388608.0f - 1.0f;
        air += (white - air) * 0.08f;
        const float press = fminf(1.0f, t / 0.025f) * expf(-11.0f * t);
        const float motor = 0.44f * sinf(2.0f * PI * (96.0f * t - 18.0f * t * t))
                          + 0.11f * sinf(2.0f * PI * 211.0f * t);
        const float release = fmaxf(0.0f, t - 0.12f);
        const float steam = fminf(1.0f, release / 0.055f) * expf(-3.1f * release)
                          * fminf(1.0f, (duration - t) / 0.15f);
        const float valveTime = fabsf(t - 0.135f);
        const float clack = 0.34f * (white + air) * fmaxf(0.0f, 1.0f - valveTime * 160.0f);
        const float signal = press * motor + steam * (0.32f * white + 0.74f * air) + clack;
        samples[i] = short(32767.0f * fminf(1.0f, fmaxf(-1.0f, signal)));
    }
    return wave;
}

static Wave GenEnemyBombTickWave() {
    constexpr float length = 0.06f;
    return MakeProceduralWave(int(SAMPLE_RATE * length), length, [](float t, float duration) {
        const float envelope = fminf(1.0f, t / 0.002f) * expf(-75.0f * t) * (1.0f - t / duration);
        return envelope * (0.46f * sinf(2.0f * PI * 1100.0f * t)
                         + 0.22f * sinf(2.0f * PI * 2370.0f * t));
    });
}

static Wave GenCarrierLaunchWave() {
    constexpr float length = .26f;
    Wave wave = MakeProceduralWave(int(SAMPLE_RATE*length),length,[](float,float) { return 0.f; });
    auto* samples = static_cast<short*>(wave.data);
    unsigned noise = 0x247619u;
    float air=0;
    for (unsigned i=0;i<wave.frameCount;++i) {
        const float t=float(i)/SAMPLE_RATE;
        noise=noise*1664525u+1013904223u;
        const float hiss=float(noise>>8)/8388608.f-1.f;
        air+=(hiss-air)*.17f;
        const float motor=sinf(2*PI*(204*t-320*t*t));
        const float envelope=fminf(1.f,t/.006f)*expf(-10*t)*(1.f-t/length);
        samples[i]=short(32767*envelope*(.36f*motor+.51f*air+.11f*hiss));
    }
    return wave;
}

static Wave (*PROCEDURAL_GENERATORS[(int)SfxId::COUNT])() = {
    GenLaserFireWave,
    GenEnemyLaserFireWave,
    GenLaserImpactWave,
    GenExplosionSmallWave,
    GenExplosionLargeWave,
    GenShipExplosionWave,
    GenPlayerHitWave,
    GenHealthPickupWave,
    GenScrapPickupWave,
    GenWaveAnnounceWave,
    GenCardDraftOpenWave,
    GenUpgradeSelectWave,
    GenEmpPulseWave,
    GenGameOverWave,
    GenMenuNavigateWave,
    GenMenuConfirmWave,
    GenBoostStall,
    GenBossChargeWave,
    GenCardDraftMoveWave,
    GenLegendaryDraftOpenWave,
    GenLegendaryDraftMoveWave,
    GenEnemyBombTickWave,
    GenCarrierLaunchWave,
};

static void LoadSfx(SfxId id) {
    int idx = (int)id;
    if (sfxLoaded[idx]) return;

    if (SFX_PATHS[idx] && FileExists(SFX_PATHS[idx])) {
        sfx[idx] = LoadSound(SFX_PATHS[idx]);
    }
    if (!IsSoundValid(sfx[idx])) {
        Wave wave = PROCEDURAL_GENERATORS[idx]();
        sfx[idx] = LoadSoundFromWave(wave);
        UnloadWave(wave);
    }
    sfxLoaded[idx] = IsSoundValid(sfx[idx]);
}

static void LoadMusicTrack(MusicId id) {
    int idx = (int)id;
    if (musicLoaded[idx] || ambientLoaded[idx]) return;

    if (FileExists(MUSIC_PATHS[idx])) {
        musicTracks[idx] = LoadMusicStream(MUSIC_PATHS[idx]);
        musicLoaded[idx] = IsMusicValid(musicTracks[idx]) && IsAudioStreamValid(musicTracks[idx].stream);
        if (musicLoaded[idx]) return;
        UnloadMusicStream(musicTracks[idx]);
        musicTracks[idx] = {};
    }
    Wave wave = (id == MusicId::MENU) ? GenMenuAmbientWave() : GenGameAmbientWave();
    ambientLoops[idx] = LoadSoundFromWave(wave);
    UnloadWave(wave);
    ambientLoaded[idx] = IsSoundValid(ambientLoops[idx]);
}

float GetEffectiveSfxVolume() {
    if (audioMuted) return 0.0f;
    return masterVolume * sfxVolume;
}

float GetEffectiveMusicVolume() {
    if (audioMuted) return 0.0f;
    return masterVolume * musicVolume;
}

MusicPlayback GetBackgroundMusic() {
    if (currentMusic==MusicId::COUNT || !IsAudioDeviceReady()) return {};
    const int i=int(currentMusic);
    const auto state=GetEffectiveMusicVolume()>0 ? MusicPlayback::Playing : MusicPlayback::Muted;
    if (musicLoaded[i] && IsMusicStreamPlaying(musicTracks[i])) {
        return {MusicTitle(currentMusic),state,GetMusicTimePlayed(musicTracks[i]),GetMusicTimeLength(musicTracks[i])};
    }
    if (ambientLoaded[i] && IsSoundPlaying(ambientLoops[i])) return {"Ambience",state};
    return {};
}

// Balance the source recordings before applying the shared slider gains.
// In particular, the repeating weapons overlap each other and the engine.
static float EffectTrim(SfxId id) {
    switch (id) {
        case SfxId::LASER_FIRE:
        case SfxId::WAVE_ANNOUNCE: return 0.50f;
        case SfxId::ENEMY_LASER_FIRE:
        case SfxId::EXPLOSION_SMALL: return 0.44f;
        case SfxId::EXPLOSION_LARGE: return 0.58f;
        case SfxId::SHIP_EXPLOSION: return 0.54f;
        case SfxId::PLAYER_HIT: return 0.72f;
        case SfxId::HEALTH_PICKUP:
        case SfxId::CARD_DRAFT_OPEN:
        case SfxId::LEGENDARY_DRAFT_OPEN:
        case SfxId::BOSS_CHARGE: return 0.80f;
        case SfxId::MENU_CONFIRM: return 0.62f;
        case SfxId::EMP_PULSE: return 0.65f;
        default: return 1.0f;
    }
}

static float VoiceVolume() {
    return radioLevels.voice * GetEffectiveSfxVolume();
}

// Keep only the current transmission decoded. A new call replaces even a paused one.
void StopRadioVoice() {
    if (IsSoundValid(radioVoice)) UnloadSound(radioVoice);
    radioVoice = {};
    radioPaused = false;
}

void PlayRadioVoice(const char* path, RadioMix mix) {
    StopRadioVoice();
    if (GetEffectiveSfxVolume() <= 0 || !IsAudioDeviceReady() || !path || !FileExists(path)) return;
    radioVoice = LoadSound(path);
    if (!IsSoundValid(radioVoice)) return;
    radioLevels = mix == RadioMix::WingLeader ? wingRadio : standardRadio;
    SetSoundVolume(radioVoice, VoiceVolume());
    PlaySound(radioVoice);
}

void PauseRadioVoice(bool paused) {
    if (paused == radioPaused || !IsSoundValid(radioVoice)) return;
    if (paused) {
        if (!IsSoundPlaying(radioVoice)) return;
        PauseSound(radioVoice);
    } else {
        SetSoundVolume(radioVoice, VoiceVolume());
        ResumeSound(radioVoice);
    }
    radioPaused = paused;
}

static float EffectsVolume() {
    return GetEffectiveSfxVolume() * (1.0f - radioLevels.effectsDuck * radioDuck);
}

void UpdateLegendaryDraftAudio(bool active) {
    if (!IsAudioStreamValid(legendaryDraftStream)) return;
    // Fade the oscillator in and out, but apply mute and slider changes
    // immediately to the whole stream, including the trailing hum.
    SetAudioStreamVolume(legendaryDraftStream, EffectsVolume());
    legendaryDraftTarget.store(active ? 0.085f : 0.0f, std::memory_order_relaxed);
}

static float MusicVolume() {
    const float draftDuck = fminf(1.0f, draftDuckTime / 0.27f);
    return GetEffectiveMusicVolume() * (1.0f - fmaxf(.48f * draftDuck, radioLevels.musicDuck * radioDuck));
}

void InitAudio() {
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;
    AttachAudioMixedProcessor(ProtectMix);
    legendaryDraftStream = LoadAudioStream(SAMPLE_RATE, 16, 1);
    if (IsAudioStreamValid(legendaryDraftStream)) {
        SetAudioStreamCallback(legendaryDraftStream, FillLegendaryDraftAudio);
        PlayAudioStream(legendaryDraftStream);
    }
    boostStream = LoadAudioStream(SAMPLE_RATE, 16, 1);
    if (IsAudioStreamValid(boostStream)) {
        SetAudioStreamCallback(boostStream, FillBoostAudio);
        PlayAudioStream(boostStream);
    }

    for (int i = 0; i < (int)SfxId::COUNT; i++) {
        LoadSfx((SfxId)i);
        if (sfxLoaded[i]) SetSoundVolume(sfx[i], EffectsVolume() * EffectTrim((SfxId)i));
    }

#if defined(STAR_RIFT_VITA) || defined(__vita__)
    // Leave enough buffered music for slow frames during scene transitions.
    SetAudioStreamBufferSizeDefault(4096);
#endif
    for (int i = 0; i < (int)MusicId::COUNT; i++) {
        LoadMusicTrack((MusicId)i);
        if (musicLoaded[i]) {
            SetMusicVolume(musicTracks[i], GetEffectiveMusicVolume());
        } else if (ambientLoaded[i]) {
            SetSoundVolume(ambientLoops[i], GetEffectiveMusicVolume() * 0.6f);
        }
    }
}

void CloseAudio() {
    if (!IsAudioDeviceReady()) return;
    StopRadioVoice();
    radioDuck = 0.0f;
    draftDuckTime = 0.0f;
    StopMusic();
    DetachAudioMixedProcessor(ProtectMix);
    UpdateLegendaryDraftAudio(false);
    if (IsAudioStreamValid(legendaryDraftStream)) UnloadAudioStream(legendaryDraftStream);
    legendaryDraftStream = {};
    if (IsAudioStreamValid(boostStream)) UnloadAudioStream(boostStream);
    boostStream = {};
    boostTargetHz.store(0.0f, std::memory_order_relaxed);
    boostWasStalled = false;

    for (int i = 0; i < (int)SfxId::COUNT; i++) {
        if (sfxLoaded[i]) {
            UnloadSound(sfx[i]);
            sfx[i] = {};
            sfxLoaded[i] = false;
        }
    }

    for (int i = 0; i < (int)MusicId::COUNT; i++) {
        if (musicLoaded[i]) {
            UnloadMusicStream(musicTracks[i]);
            musicTracks[i] = {};
            musicLoaded[i] = false;
        }
        if (ambientLoaded[i]) {
            UnloadSound(ambientLoops[i]);
            ambientLoops[i] = {};
            ambientLoaded[i] = false;
        }
    }

    CloseAudioDevice();
}

void UpdateAudio() {
    if (!IsAudioDeviceReady()) return;
    float deltaTime = GetFrameTime();
    if (laserSfxCooldown > 0.0f) laserSfxCooldown -= deltaTime;
    if (impactSfxCooldown > 0.0f) impactSfxCooldown -= deltaTime;
    if (carrierSfxCooldown > 0.0f) carrierSfxCooldown -= deltaTime;

    if (IsSoundValid(radioVoice) && !radioPaused) {
        if (IsSoundPlaying(radioVoice)) SetSoundVolume(radioVoice, VoiceVolume());
        else StopRadioVoice();
    }
    // Fade down during the opening chirp, then ease back over a quarter second.
    const bool speaking = IsSoundValid(radioVoice) && !radioPaused && VoiceVolume() > 0;
    radioDuck = speaking ? fminf(1.0f, radioDuck + deltaTime * 12.0f)
                         : fmaxf(0.0f, radioDuck - deltaTime * 4.0f);
    const float sfxVol = EffectsVolume();
    draftDuckTime = fmaxf(0.0f, draftDuckTime - deltaTime);
    const float musicVol = MusicVolume();

    for (int i = 0; i < (int)SfxId::COUNT; i++) {
        if (sfxLoaded[i]) {
            SetSoundVolume(sfx[i], sfxVol * EffectTrim((SfxId)i));
        }
    }

    if (riftScore.active()) {
        riftScore.update(deltaTime, musicVol);
    } else if (currentMusic != MusicId::COUNT) {
        int idx = (int)currentMusic;
        if (musicLoaded[idx]) {
            SetMusicVolume(musicTracks[idx], musicVol);
            UpdateMusicStream(musicTracks[idx]);
        } else if (ambientLoaded[idx]) {
            SetSoundVolume(ambientLoops[idx], musicVol * 0.6f);
            if (!IsSoundPlaying(ambientLoops[idx])) {
                PlaySound(ambientLoops[idx]);
            }
        }
    }
}

static void PlaySfxInternal(SfxId id, float pitch, float cooldown) {
    if (audioMuted || GetEffectiveSfxVolume() <= 0.0f) return;

    if (cooldown > 0.0f) {
        if (id == SfxId::ENEMY_LASER_FIRE) {
            if (laserSfxCooldown > 0.0f) return;
            laserSfxCooldown = cooldown;
        } else if (id == SfxId::LASER_IMPACT) {
            if (impactSfxCooldown > 0.0f) return;
            impactSfxCooldown = cooldown;
        } else if (id == SfxId::CARRIER_LAUNCH) {
            if (carrierSfxCooldown > 0.0f) return;
            carrierSfxCooldown = cooldown;
        }
    }

    int idx = (int)id;
    if (!sfxLoaded[idx]) return;
    // A menu click can happen in the frame that changed the slider.
    SetSoundVolume(sfx[idx], EffectsVolume() * EffectTrim(id));
    SetSoundPitch(sfx[idx], pitch);
    PlaySound(sfx[idx]);
}

void PlaySfx(SfxId id) {
    if (id == SfxId::CARRIER_LAUNCH) {
        PlaySfxInternal(id,1.f,.055f);
        return;
    }
    if (id == SfxId::CARD_DRAFT_MOVE || id == SfxId::LEGENDARY_DRAFT_MOVE || id == SfxId::ENEMY_BOMB_TICK) {
        PlaySfxInternal(id, 1.0f, 0.0f);
        return;
    }
    if (GetEffectiveSfxVolume() > 0.0f) {
        if (id == SfxId::CARD_DRAFT_OPEN) draftDuckTime = 0.57f;
        if (id == SfxId::LEGENDARY_DRAFT_OPEN) draftDuckTime = 0.73f;
    }
    float pitch = 0.95f + (float)GetRandomValue(0, 10) / 100.0f;
    float cooldown = 0.0f;

    switch (id) {
        case SfxId::ENEMY_LASER_FIRE:
            cooldown = 0.04f;
            break;
        case SfxId::CARD_DRAFT_OPEN:
        case SfxId::LEGENDARY_DRAFT_OPEN:
        case SfxId::BOSS_CHARGE:
            pitch = 1.0f;
            break;
        case SfxId::LASER_IMPACT:
            cooldown = 0.03f;
            pitch = 0.9f + (float)GetRandomValue(0, 20) / 100.0f;
            break;
        default:
            break;
    }

    PlaySfxInternal(id, pitch, cooldown);
}

void UpdateBoostAudio(bool inFlight, bool boosting, bool stalled, float reserve) {
    const bool justStalled = inFlight && stalled && !boostWasStalled;
    if (inFlight) boostWasStalled = stalled;
    const float volume = EffectsVolume();
    if (!IsAudioStreamValid(boostStream)) return;
    if (justStalled) PlaySfxInternal(SfxId::BOOST_STALL, 1.0f, 0.0f);

    reserve = fminf(1.0f, fmaxf(0.0f, reserve));
    const float depletion = 1.0f - reserve;
    const bool audible = inFlight && boosting && !stalled && volume > 0.0f;
    SetAudioStreamVolume(boostStream, volume * 0.31f);
    boostTargetHz.store(audible ? 130.0f + 230.0f * depletion * depletion : 0.0f,
        std::memory_order_relaxed);
}

static void StopBackgroundTrack() {
    if (currentMusic == MusicId::COUNT) return;

    int idx = (int)currentMusic;
    if (musicLoaded[idx]) {
        StopMusicStream(musicTracks[idx]);
    }
    if (ambientLoaded[idx]) {
        StopSound(ambientLoops[idx]);
    }
    currentMusic = MusicId::COUNT;
}

void PlayRiftMusic(score::Cue cue, bool held) {
    if (!IsAudioDeviceReady()) return;
    if (riftScore.play(cue, held, MusicVolume())) StopBackgroundTrack();
    else PlayMusic(MusicId::GAME);
}

void PlayMusic(MusicId id) {
    if (!IsAudioDeviceReady() || id == currentMusic) return;
    if (riftScore.active() || id == MusicId::MENU) riftScore.stop();
    StopBackgroundTrack();
    currentMusic = id;

    int idx = (int)id;
    LoadMusicTrack(id);

    if (musicLoaded[idx]) {
        SetMusicVolume(musicTracks[idx], MusicVolume());
#if defined(STAR_RIFT_VITA) || defined(__vita__)
        UpdateMusicStream(musicTracks[idx]);
#endif
        PlayMusicStream(musicTracks[idx]);
    } else if (ambientLoaded[idx]) {
        SetSoundVolume(ambientLoops[idx], MusicVolume() * 0.6f);
        PlaySound(ambientLoops[idx]);
    }
}

void StopMusic() {
    riftScore.stop();
    StopBackgroundTrack();
}
