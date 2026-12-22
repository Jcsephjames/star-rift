#pragma once

#include <raylib.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace cosmox {

class TransferAudio {
    enum Cue { Power, Rail, Shutters, Latch, Count };
    Sound sounds[Count]{};
    bool ownsDevice=false, running=false, returning=false;
    float previous=0;
    float returnPitch=4.4f/3.2f;

    static float effectsVolume() {
        std::ifstream save("starrift_save.txt");
        float master=.8f, effects=.8f;
        bool muted=false;
        std::string line;
        while (std::getline(save,line)) {
            char key[32];
            float value;
            if (std::sscanf(line.c_str(),"%31[^=]=%f",key,&value)!=2 || !std::isfinite(value)) continue;
            const std::string_view setting(key);
            if (setting=="masterVolume") master=std::clamp(value,0.f,1.f);
            if (setting=="sfxVolume") effects=std::clamp(value,0.f,1.f);
            if (setting=="audioMuted") muted=value==1.f;
        }
        return muted ? 0 : master*effects;
    }

    // Generate the four short, mono effects once. Each cue starts at its
    // own animation marker so a slow frame cannot delay the next mechanism.
    static Sound make(Cue cue,float seconds) {
        constexpr unsigned rate=24000;
        const float lengths[]{.51f,seconds*(.765f-.035f),seconds*(.80f-.59f),.32f};
        const float duration=lengths[cue];
        std::vector<short> samples(unsigned(duration*rate));
        unsigned seed=319+cue;
        float low=0, air=0, phase=0;
        for (unsigned i=0;i<samples.size();++i) {
            const float t=float(i)/rate, x=t/duration, speed=4*x*(1-x);
            seed=seed*1664525u+1013904223u;
            const float noise=float(seed>>8)/8388608.f-1;
            low+=.055f*(noise-low);
            air+=.34f*(noise-air);
            float sample=0;
            if (cue==Power) {
                // A coil winds up under the platform as its running lights turn amber.
                phase+=2*PI*(115+282*x)/rate;
                sample=speed*speed*(.046f*sinf(phase)+.018f*sinf(2.02f*phase)+.054f*air);
            } else if (cue==Rail) {
                phase+=2*PI*(49+52*speed)/rate;
                const float motor=.058f*sinf(phase)+.027f*sinf(2.01f*phase)+.013f*sinf(4*phase);
                const float rollers=.19f*low*(1+.15f*sinf(phase*.13f));
                sample=speed*(motor+rollers+.026f*air);
            } else if (cue==Shutters) {
                phase+=2*PI*(122+70*speed)/rate;
                sample=speed*(.13f*(air-low)+.038f*sinf(phase)+.013f*sinf(3*phase));
            } else {
                // The carriage seats first, followed by a lighter metal catch.
                sample=.19f*expf(-18*t)*sinf(2*PI*(103-90*t)*t)+.15f*air*expf(-32*t);
                const float catchTime=t-.067f;
                if (catchTime>0)
                    sample+=expf(-31*catchTime)*(.08f*sinf(2*PI*493*catchTime)+.12f*air);
            }
            const float edge=std::min({1.f,t/.003f,(duration-t)/.015f});
            samples[i]=short(32000*edge*std::clamp(sample,-1.f,1.f));
        }
        return LoadSoundFromWave({unsigned(samples.size()),rate,16,1,samples.data()});
    }

    void stop() {
        for (auto sound:sounds) if (IsSoundValid(sound)) StopSound(sound);
        running=false;
    }

public:
    void open(float volume=effectsVolume(),float toWorkshop=4.4f,float toHangar=3.2f) {
        close();
        returnPitch=toWorkshop/toHangar;
        if (volume<=0) return;
        if (!IsAudioDeviceReady()) {
            InitAudioDevice();
            if (!IsAudioDeviceReady()) return;
            ownsDevice=true;
        }
        for (int i=0;i<Count;++i) {
            sounds[i]=make(Cue(i),toWorkshop);
            if (IsSoundValid(sounds[i])) SetSoundVolume(sounds[i],volume);
        }
    }

    void update(float progress, bool moving, bool reverse) {
        if (running && (!moving || returning!=reverse)) stop();
        if (!moving) return;
        auto play=[&](Cue cue,float pitch) {
            if (!IsSoundValid(sounds[cue])) return;
            SetSoundPitch(sounds[cue],pitch);
            PlaySound(sounds[cue]);
        };
        if (!running) {
            running=true;
            returning=reverse;
            previous=reverse ? 1.f : 0.f;
            play(Power,reverse ? .84f : 1.f);
        }
        auto passes=[&](float marker) {
            return reverse ? previous>marker && progress<=marker : previous<marker && progress>=marker;
        };
        const float pitch=reverse ? returnPitch : 1.f;
        // Back may reverse the tram before it ever reaches the shutters.
        if (progress>=.035f && progress<=.765f && passes(reverse ? .765f : .035f)) play(Rail,pitch);
        if (progress>=.59f && progress<=.80f && passes(reverse ? .80f : .59f)) play(Shutters,pitch);
        if (passes(reverse ? .065f : .80f)) play(Latch,reverse ? 1.09f : 1.f);
        previous=progress;
    }

    void close() {
        for (auto& sound:sounds) {
            if (IsSoundValid(sound)) UnloadSound(sound);
            sound={};
        }
        if (ownsDevice) CloseAudioDevice();
        ownsDevice=running=false;
    }
};

} // namespace cosmox
