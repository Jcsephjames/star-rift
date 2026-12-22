#pragma once

#include <raylib.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace flightFrames {
inline constexpr float interval = .2f;
inline constexpr char header[] =
    "time_s,wave,id,ship,x,y,vx,vy,heading_deg,hull,max_hull,slot,tier,entering,boosting,braking,shield_hp";

inline std::string fileName(const std::string& events) {
    return events.substr(0, events.rfind('.')) + ".frames.csv";
}

// Both files quote names and escape double quotes by doubling them. Callers
// specify how many columns they need so trailing extensions remain compatible.
template<size_t N>
bool split(std::string_view line, std::array<std::string, N>& fields) {
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    size_t column = 0;
    bool quoted = false;
    for (auto& field : fields) field.clear();
    for (size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (c == '"') {
            if (quoted && i + 1 < line.size() && line[i + 1] == '"') ++i;
            else {
                quoted = !quoted;
                continue;
            }
        } else if (c == ',' && !quoted) {
            if (++column == N) return true;
            continue;
        }
        fields[column] += c;
    }
    return !quoted && column + 1 == N;
}

inline float value(const std::string& field) {
    char* end = nullptr;
    const float n = std::strtof(field.c_str(), &end);
    return !field.empty() && !*end && std::isfinite(n) && std::abs(n) < 1e8f ? n : NAN;
}

struct Actor {
    unsigned id;
    Vector2 pos;
    float heading, hull;
};

struct Pilot {
    float time;
    Vector2 pos;
    float heading, hull;
    bool boosting;
};

// One index into a flat actor array per timestamp. The pilot (id 0) starts
// each frame, including empty stretches between squadrons.
class Track {
    struct Frame {
        size_t first;
        float time;
        bool boosting;
    };
    std::vector<Frame> frames;
    std::vector<Actor> actors;
    std::unordered_map<unsigned, std::string> names;

    bool read(std::istream& file, float width, float height) {
        char line[1024];
        if (!file.getline(line, sizeof line)) return false;
        std::string_view labels(line);
        if (!labels.empty() && labels.back() == '\r') labels.remove_suffix(1);
        if (labels != header || !(width >= 1 && height >= 1)) return false;
        std::array<std::string, 17> fields;
        while (file.getline(line, sizeof line)) {
            if (!split(line, fields)) return false;
            const float time = value(fields[0]);
            char* end = nullptr;
            const auto id = std::strtoul(fields[2].c_str(), &end, 10);
            if (fields[2].empty() || *end || fields[2].front() == '-' ||
                id > std::numeric_limits<unsigned>::max()) return false;
            const Vector2 pos{value(fields[4]) / width, value(fields[5]) / height};
            const float heading = value(fields[8]), health = value(fields[9]), maximum = value(fields[10]);
            if (!(time >= 0 && maximum > 0) || !std::isfinite(pos.x + pos.y + heading + health)) return false;
            if (!id) {
                if (!frames.empty() && time <= frames.back().time) return false;
                if (fields[14] != "0" && fields[14] != "1") return false;
                frames.push_back({actors.size(), time, fields[14] == "1"});
            } else {
                // The current format has at most 24 enemy slots plus the pilot.
                if (frames.empty() || time != frames.back().time ||
                    actors.size() - frames.back().first > 24) return false;
                for (auto i = frames.back().first; i < actors.size(); ++i)
                    if (actors[i].id == id) return false;
            }
            names.try_emplace(unsigned(id), fields[3]);
            actors.push_back({unsigned(id), pos, heading, std::clamp(health / maximum, 0.f, 1.f)});
        }
        return file.eof() && !frames.empty();
    }

public:
    bool empty() const { return frames.empty(); }
    const char* name(unsigned id) const {
        const auto it = names.find(id);
        return it == names.end() ? "" : it->second.c_str();
    }
    size_t pilotCount() const { return frames.size(); }
    Pilot pilot(size_t index) const {
        const auto& frame = frames[index];
        const auto& actor = actors[frame.first];
        return {frame.time, actor.pos, actor.heading, actor.hull, frame.boosting};
    }

    bool load(const char* eventFile, float width, float height) {
        std::ifstream file(fileName(eventFile));
        frames.clear();
        actors.clear();
        names.clear();
        if (read(file, width, height)) return true;
        frames.clear();
        actors.clear();
        names.clear();
        return false;
    }

    template<class Visitor>
    void visit(float cursor, Visitor draw) const {
        const auto after = std::upper_bound(frames.begin(), frames.end(), cursor,
            [](float t, const Frame& frame) { return t < frame.time; });
        if (after == frames.begin()) return;
        const auto& before = *(after - 1);
        if (cursor - before.time > interval * 2) return; // Missing tail on an interrupted write.
        const auto end = after == frames.end() ? actors.size() : after->first;
        const auto nextEnd = after == frames.end() || after + 1 == frames.end()
                           ? actors.size() : (after + 1)->first;
        const float fraction = after == frames.end() ? 0 : (cursor - before.time) / (after->time - before.time);
        auto interpolate = [fraction](float a, float b) {
            // Offscreen arrivals have coordinates outside the arena until entry.
            if (a < 0 || a > 1 || b < 0 || b > 1) return a + fraction * (b - a);
            const float v = a + fraction * std::remainder(b - a, 1.f);
            return v - std::floor(v);
        };
        for (auto i = before.first; i < end; ++i) {
            Actor actor = actors[i];
            // Slots are recycled. A different spawn must never inherit the
            // previous occupant's trajectory, even if they use the same hull.
            for (auto j = end; j < nextEnd; ++j) {
                const auto& next = actors[j];
                if (next.id != actor.id) continue;
                actor.pos.x = interpolate(actor.pos.x, next.pos.x);
                actor.pos.y = interpolate(actor.pos.y, next.pos.y);
                actor.heading += fraction * std::remainder(next.heading - actor.heading, 360.f);
                break;
            }
            draw(actor);
        }
    }
};
}
