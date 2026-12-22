#pragma once

namespace academy {
enum Lesson { FirstFlight, Evasive, Target, Salvage, Engineering, Final, count };
inline constexpr const char* titles[count] = {
    "First Flight", "Evasive Manoeuvres", "Target Practice",
    "Salvage Operations", "Engineering Trial", "Final Examination"
};
inline constexpr const char* descriptions[count] = {
    "Steer, boost, brake and wrap across the arena.",
    "Dodge, roll and recharge your boost.",
    "Get behind a moving fighter and land a tailshot.",
    "Collect repairs and scrap, then choose an upgrade.",
    "Activate equipment and assemble a fusion.",
    "Defeat a wing leader in a solo dogfight."
};

inline unsigned completedLessons = 0;
inline bool completed(int index) {
    return index >= 0 && index < count && (completedLessons & (1u << index));
}

inline Lesson lesson = count;
inline bool active() { return lesson != count; }
inline int tailHits = 0;
inline bool leaderDefeated = false;
inline bool upgradeChosen = false;
inline bool wrapped = false;
inline int evasion = 0;

void start(int index);
void leave();
void update(float dt);
void fail();
void updateResult(float dt);
void drawMarkers();
void drawHud();
}
