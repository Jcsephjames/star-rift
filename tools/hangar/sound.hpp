#pragma once
#include "globals.hpp"
#include "platform.hpp"
#include <vector>

namespace hangarPreview {
// The engine falls in pitch as the ship settles. Two separate impacts mark
// the weight reaching the supports and the outer guides locking back down.
inline float dockingSound(float time, float noise, float rumble) {
    const float t=time-touchdown;
    const float approach=ramp(0,3,time)*(1-ramp(-.65f,.45f,t));
    const float spool=2*PI*(115*time-5*time*time);
    float sound=approach*(.24f*rumble+.07f*sinf(spool)+.028f*sinf(3.04f*spool));
    if (t<0) return sound;
    const float hiss=ramp(.19f,.45f,t)*(1-ramp(1.56f,2.08f,t));
    sound+=hiss*(.044f*noise+.037f*sinf(2*PI*(218*t-22*t*t)));
    for (float hit : {0.f,.32f,2.07f}) {
        const float age=t-hit;
        if (age<0) continue;
        const float gain=hit==0 ? 1.f : .42f;
        sound+=gain*(.3f*expf(-6*age)*sinf(2*PI*(53*age+2*ramp(0,.09f,age)))
                     +.25f*expf(-24*age)*noise+.1f*expf(-11*age)*sinf(2*PI*352*age));
    }
    return sound;
}

struct Soundtrack {
    Sound arrival{};
    Music music{};
    void load() {
        if (audioMuted || masterVolume<=0) return;
        InitAudioDevice();
        if (!IsAudioDeviceReady()) return;
        constexpr unsigned rate=24000;
        std::vector<short> samples(rate*9);
        float rumble=0;
        unsigned seed=76;
        for (unsigned i=0;i<samples.size();++i) {
            seed=1664525*seed+1013904223;
            const float noise=(seed>>8)/8388608.f-1.f;
            rumble=rumble*.94f+.06f*noise;
            samples[i]=short(32000*Clamp(dockingSound(float(i)/rate,noise,rumble),-1,1));
        }
        arrival=LoadSoundFromWave({unsigned(samples.size()),rate,16,1,samples.data()});
        if (IsSoundValid(arrival)) SetSoundVolume(arrival,masterVolume*sfxVolume);
        music=LoadMusicStream("assets/audio/menu_music.ogg");
        if (IsMusicValid(music)) {
            SetMusicVolume(music,masterVolume*musicVolume*.34f);
            PlayMusicStream(music);
        }
    }

    void update(bool restart) {
        if (IsMusicValid(music)) UpdateMusicStream(music);
        if (restart && IsSoundValid(arrival)) PlaySound(arrival);
    }

    void unload() {
        if (IsMusicValid(music)) UnloadMusicStream(music);
        if (IsSoundValid(arrival)) UnloadSound(arrival);
        if (IsAudioDeviceReady()) CloseAudioDevice();
    }
};
} // namespace hangarPreview
