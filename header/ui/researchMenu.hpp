#pragma once
#include "campaignProfile.hpp"

namespace campaign {
class ResearchMenu {
public:
    void open(const Profile& profile, Tech focus=Tech::Count);
    void prompt(const Profile& profile);
    void returnToProjects(const Profile& profile);
    bool choosing() const { return picker; }
    // Returns true when the profile needs saving, including acknowledging the last unlock.
    bool update(Profile& profile, int vertical, bool click, Vector2 mouse);
    void draw(const Profile& profile) const;
private:
    Tech selected = Tech::Beacons, otherTab = Tech::Count, hover = Tech::Count;
    bool useStone = false, hoverTab = false;
    bool picker = false;
    Tech lastChoice = Tech::Count;
    std::array<Tech,researchBranches> options{};
    int optionCount = 0;
    void select(const Profile& profile, Tech tech);
    bool updatePicker(Profile& profile, int vertical, bool click, Vector2 mouse);
    void drawPicker(const Profile& profile) const;
};
}
