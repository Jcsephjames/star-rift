#pragma once
#include <raylib.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>

namespace passage {

// One sample clock drives all four instruments, even across different records.
// Long stereo originals stay on raylib's streaming path.
struct Mixer {
    Mixer() = default;
    Mixer(const Mixer&) = delete;
    Mixer& operator=(const Mixer&) = delete;
    ~Mixer() { unload(); }

    bool load(const char* path, bool stems, unsigned variants = 0) {
        unload();
        if (!IsAudioDeviceReady() || !path || owner) return false;
        if (stems) {
            prefix = path;
            for (int i = 0; i < channels; ++i) {
                if (!selectSide(i, path, i < 3 && (variants & (1u << i)))) {
                    unload();
                    return false;
                }
            }
        } else {
            original = LoadMusicStream(path);
            if (!IsMusicValid(original)) {
                unload();
                return false;
            }
            original.looping = true;
        }
        return connect();
    }

    bool loadMix(const std::array<std::string,4>& prefixes, unsigned variants = 0) {
        unload();
        if (!IsAudioDeviceReady() || owner) return false;
        mixing = true;
        totalFrames = 32 * stemRate; // Every mix source is 16 bars at 120 BPM.
        for (int i = 0; i < channels; ++i) {
            if (!selectSide(i, prefixes[i].c_str(), i < 3 && (variants & (1u << i)))) {
                unload();
                return false;
            }
        }
        return connect();
    }

    bool swapSource(int i, const char* path, bool alt) {
        if (!valid() || original.ctxData || i < 0 || i >= channels || !path) return false;
        if (!mixing && prefix != path) return false;
        return selectSide(i, path, i < 3 && alt);
    }

    bool swap(int i, const char* path, bool alt) {
        return i < 3 && swapSource(i, path, alt);
    }

    void unload() {
        // Disconnect under raylib's audio lock before freeing callback data.
        if (IsAudioDeviceReady()) {
            if (owner == this) {
                if (original.ctxData) DetachAudioStreamProcessor(output, process);
                else SetAudioStreamCallback(output, nullptr);
            }
            if (original.ctxData) UnloadMusicStream(original);
            else if (output.buffer) UnloadAudioStream(output);
        }
        if (owner == this) owner = nullptr;
        for (auto& deck : decks) deck.clear();
        prefix.clear();
        mixing = false;
        totalFrames = 0;
        original = {};
        output = {};
        started = live = false;
        position = 0;
        frame = 0;
        looped = false;
        resetFilters();
    }

    bool valid() const { return owner == this; }
    bool playing() const { return live; }
    bool takeLoop() { return looped.exchange(false); }
    float length() const {
        return original.ctxData ? GetMusicTimeLength(original) : float(totalFrames) / stemRate;
    }
    float elapsed() const {
        return original.ctxData ? position : float(frame.load()) / stemRate;
    }

    void play() {
        if (!valid() || live) return;
        if (started) ResumeAudioStream(output);
        else {
            if (original.ctxData) UpdateMusicStream(original);
            PlayAudioStream(output);
        }
        started = live = true;
    }

    void pause() {
        if (live) PauseAudioStream(output);
        live = false;
    }

    void seek(float seconds) {
        if (!valid() || !std::isfinite(seconds)) return;
        const bool resume = live;
        const float target = std::clamp(seconds, 0.f, std::max(0.f, length() - .001f));
        if (original.ctxData) {
            // SeekMusicStream alone leaves both pre-seek buffers queued.
            // raylib only flushes an active stream when it is stopped.
            if (started) {
                if (!live) {
                    SetAudioStreamVolume(output, 0);
                    ResumeAudioStream(output);
                }
                StopMusicStream(original);
                SetAudioStreamVolume(output, volume);
            }
            started = live = false;
            SeekMusicStream(original, target);
            position = target;
        } else {
            // PauseAudioStream and StopMusicStream take raylib's audio mutex,
            // so an in-flight callback has finished before the transport reset.
            pause();
            frame = unsigned(target * stemRate);
        }
        looped = false;
        resetFilters();
        if (resume) play();
    }

    void update(float masterVolume) {
        volume = std::clamp(masterVolume, 0.f, 1.f);
        if (!valid()) return;
        SetAudioStreamVolume(output, volume);
        if (mixing) for (auto& deck : decks) deck.collect();
        if (live && original.ctxData) {
            UpdateMusicStream(original);
            const float next = GetMusicTimePlayed(original);
            if (position - next > length() * .5f) looped = true;
            position = next;
        }
    }

    void set(int channel, float level, float lowDB, float midDB, float highDB) {
        if (channel < 0 || channel >= channels) return;
        const float bands[] = {lowDB, midDB, highDB};
        for (int b = 0; b < 3; ++b) {
            const float db = std::clamp(bands[b], -12.f, 6.f);
            targetGains[channel][b].store(std::clamp(level, 0.f, 1.f) * std::pow(10.f, db / 20),
                                          std::memory_order_relaxed);
        }
    }

    float meter(int channel) const {
        return live && channel >= 0 && channel < channels ? peaks[channel].load() : 0;
    }
    float bass() const { return live ? bassPeak.load() : 0; }
    float treble() const { return live ? treblePeak.load() : 0; }

private:
    static constexpr int channels = 4;
    static constexpr unsigned stemRate = 32000;
    // raylib callbacks have no user data. The hall has one shared transport.
    inline static Mixer* owner = nullptr;
    Music original{};
    AudioStream output{};

    struct Clip {
        Wave wave{};
        std::atomic<bool> used{false};

        const int16_t* at(unsigned cursor) const {
            return static_cast<const int16_t*>(wave.data) + 2 * cursor;
        }
        void clear() {
            if (wave.data) UnloadWave(wave);
            wave = {};
            used = false;
        }
    };
    struct Deck {
        // Only the game thread decodes and frees PCM. At most two clips can
        // be fading together while the third waits for the next audio block.
        Clip slots[3]{};
        std::atomic<Clip*> pending{nullptr};
        std::string selected;
        Clip *current = nullptr, *previous = nullptr;
        static constexpr unsigned fadeFrames = 512;
        unsigned remaining = 0;

        void clear() {
            pending = current = previous = nullptr;
            remaining = 0;
            selected.clear();
            for (auto& slot : slots) slot.clear();
        }
        void collect() {
            for (auto& slot : slots)
                if (!slot.used.load(std::memory_order_acquire) && slot.wave.data) slot.clear();
        }
        Clip* replaceable() {
            // A newer selection supersedes an unplayed request. After this
            // exchange the audio thread can only release slots, never claim one.
            if (auto* slot = pending.exchange(nullptr)) return slot;
            for (auto& slot : slots)
                if (!slot.used.load(std::memory_order_acquire)) return &slot;
            return nullptr;
        }
        void publish(Clip* slot, bool live) {
            slot->used = true;
            if (live) pending.store(slot, std::memory_order_release);
            else {
                pending = previous = nullptr;
                current = slot;
                remaining = 0;
                for (auto& other : slots) other.used = &other == slot;
            }
        }
        void beginBlock() {
            if (previous || !pending.load(std::memory_order_relaxed)) return;
            auto* next = pending.exchange(nullptr);
            if (!next || next == current) return;
            previous = current;
            current = next;
            remaining = fadeFrames;
        }
        void read(unsigned cursor, float* stereo) {
            const auto* active = current->at(cursor);
            const auto* old = previous ? previous->at(cursor) : nullptr;
            const float fade = float(remaining) / fadeFrames;
            for (int s = 0; s < 2; ++s) {
                const float value = old ? active[s] + (old[s] - active[s]) * fade : active[s];
                stereo[s] = value / 32768.f;
            }
            if (old && !--remaining) {
                previous->used.store(false, std::memory_order_release);
                previous = nullptr;
            }
        }
    };
    Deck decks[channels]{};
    std::string prefix;
    unsigned totalFrames = 0;
    bool started = false, live = false, mixing = false;
    float volume = .43f, position = 0;
    std::atomic<unsigned> frame{0};
    std::atomic<bool> looped{false};
    std::atomic<float> targetGains[channels][3]{}, peaks[channels]{};
    std::atomic<float> bassPeak{0}, treblePeak{0};

    struct Strip {
        float gain[3]{};
        float low[2]{}, belowHigh[2]{};
    };
    Strip filters[channels]{};
    float lowCut = 0, highCut = 0, slew = 0;

    bool connect() {
        const bool stems = !original.ctxData;
        output = stems ? LoadAudioStream(stemRate, 32, 2) : original.stream;
        if (!IsAudioStreamValid(output)) {
            unload();
            return false;
        }
        for (int i = 0; i < channels; ++i) set(i, 1, 0, 0, 0);
        owner = this;
        SetAudioStreamVolume(output, volume);
        // The processor sees the device mix rate, typically 44.1 or 48 kHz.
        const float rate = stems ? stemRate : 48000.f;
        lowCut = 1 - std::exp(-2 * PI * 200 / rate);
        highCut = 1 - std::exp(-2 * PI * 3200 / rate);
        slew = 1 - std::exp(-1 / (.006f * rate));
        if (stems) SetAudioStreamCallback(output, fill);
        else AttachAudioStreamProcessor(output, process);
        return true;
    }

    bool selectSide(int i, const char* path, bool alt) {
        constexpr const char* normal[] = {"-relay.ogg", "-foundry.ogg", "-outcasts.ogg", "-drums.ogg"};
        constexpr const char* alternate[] = {"-brass.ogg", "-slap.ogg", "-keys.ogg"};
        const std::string file = std::string(path) + (alt ? alternate[i] : normal[i]);
        auto& deck = decks[i];
        if (file == deck.selected) return true;
        // Regular records keep their two fixed sides cached. In a multi-song
        // mix we reclaim each retired source after its crossfade.
        Clip* slot = mixing ? nullptr : &deck.slots[alt];
        if (!slot || !slot->wave.data) {
            Wave decoded = LoadWave(file.c_str());
            if (!IsWaveValid(decoded) || decoded.channels != 2 || decoded.sampleSize != 16 ||
                decoded.sampleRate != stemRate || (totalFrames && decoded.frameCount != totalFrames)) {
                if (decoded.data) UnloadWave(decoded);
                return false;
            }
            if (!slot) slot = deck.replaceable();
            if (!slot) {
                UnloadWave(decoded);
                return false;
            }
            if (!totalFrames) totalFrames = decoded.frameCount;
            slot->clear();
            slot->wave = decoded;
        }
        deck.publish(slot, live);
        deck.selected = file;
        if (mixing) deck.collect();
        return true;
    }

    void resetFilters() {
        for (auto& filter : filters) filter = {};
        for (auto& peak : peaks) peak = 0;
        bassPeak = treblePeak = 0;
    }

    static void fill(void* samples, unsigned frames) {
        owner->render(static_cast<float*>(samples), frames, channels);
    }
    static void process(void* samples, unsigned frames) {
        owner->render(static_cast<float*>(samples), frames, 1);
    }

    // No allocation, decoder calls or locks in the audio callback. Smooth
    // gain changes here so moving a fader never steps the waveform.
    void render(float* stereo, unsigned frames, int count) {
        float gains[channels][3];
        float peak[channels]{}, bass = 0, treble = 0;
        for (int i = 0; i < count; ++i) {
            if (count > 1) decks[i].beginBlock();
            for (int b = 0; b < 3; ++b)
                gains[i][b] = targetGains[i][b].load(std::memory_order_relaxed);
        }

        unsigned cursor = frame.load();
        for (unsigned n = 0; n < frames; ++n) {
            float mix[2]{}, bottom[2]{}, top[2]{};
            for (int i = 0; i < count; ++i) {
                auto& eq = filters[i];
                float pair[2];
                if (count > 1) decks[i].read(cursor, pair);
                for (int b = 0; b < 3; ++b)
                    eq.gain[b] += (gains[i][b] - eq.gain[b]) * slew;
                for (int side = 0; side < 2; ++side) {
                    const float sample = count == 1 ? stereo[2*n+side] : pair[side];
                    // Complementary crossovers sum back to the dry sample at flat EQ.
                    eq.low[side] += lowCut * (sample - eq.low[side]);
                    eq.belowHigh[side] += highCut * (sample - eq.belowHigh[side]);
                    const float low = eq.low[side] * eq.gain[0];
                    const float mid = (eq.belowHigh[side] - eq.low[side]) * eq.gain[1];
                    const float high = (sample - eq.belowHigh[side]) * eq.gain[2];
                    const float signal = low + mid + high;
                    mix[side] += signal;
                    bottom[side] += low;
                    top[side] += high;
                    peak[i] = std::max(peak[i], std::abs(signal));
                }
            }
            // Leave normal levels alone. Above the knee, ease EQ peaks
            // towards full scale with one gain for both stereo channels.
            constexpr float knee = .90f;
            const float maximum = std::max(std::abs(mix[0]), std::abs(mix[1]));
            float gain = 1;
            if (maximum > knee) {
                const float excess = maximum - knee;
                gain = (knee + excess / (1 + excess / (1 - knee))) / maximum;
            }
            for (int side = 0; side < 2; ++side) {
                bass = std::max(bass, std::abs(bottom[side]));
                treble = std::max(treble, std::abs(top[side]));
                stereo[2*n+side] = mix[side] * gain;
            }
            if (count > 1 && ++cursor == totalFrames) {
                cursor = 0;
                looped = true;
            }
        }
        if (count > 1) frame = cursor;
        const float decay = std::exp(-float(frames) / (count > 1 ? 4200.f : 6300.f));
        auto publish = [decay](std::atomic<float>& out, float value) {
            out.store(std::min(1.f, std::max(value, out.load(std::memory_order_relaxed) * decay)),
                      std::memory_order_relaxed);
        };
        for (int i = 0; i < count; ++i) publish(peaks[i], peak[i] * 2);
        publish(bassPeak, bass * 2);
        publish(treblePeak, treble * 4);
    }
};
} // namespace passage
