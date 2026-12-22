// Host-only test. Build with -DSTAR_RIFT_VITA and run in an empty directory.
#if !defined(STAR_RIFT_VITA) || defined(__vita__)
#error Run this test on a host with STAR_RIFT_VITA defined.
#endif
#include "campaignProfile.hpp"
#include "menuState.hpp"
#include "savePaths.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
int main() {
    if (!fs::is_empty(".")) return 1;
    savePaths::prepare();
    const fs::path root("ux0:data/StarRift");
    assert(fs::is_directory(root));
    assert(root / "starrift_save.txt" == savePaths::arcade);

    int recent = -1;
    menuState::save(0);
    menuState::save(3);
    assert(menuState::load(recent) && recent == 3);
    assert(fs::exists(root / "menu_state.txt"));
    assert(!fs::exists("menu_state.txt"));

    campaign::Profile profile, loaded;
    profile.startMap(7);
    assert(campaign::saveSlot(4, profile));
    profile.credits = 1234;
    assert(campaign::saveSlot(4, profile));
    const auto slot = root / "campaign_5.txt";
    assert(fs::exists(slot) && !fs::exists("campaign_5.txt"));
    assert(menuState::modified(4) > 0);

    // Simulate a shutdown between moving the old save and installing the new one.
    fs::rename(slot, slot.string() + ".bak");
    std::ofstream(slot.string() + ".tmp") << "partial";
    assert(campaign::loadSlot(4, loaded) == campaign::SlotState::Occupied);
    assert(loaded.credits == 1234 && fs::exists(slot));
    assert(!savePaths::replace("missing.tmp", slot.c_str()));
    assert(campaign::loadSlot(4, loaded) == campaign::SlotState::Occupied);
    assert(loaded.credits == 1234);

    std::ofstream(slot) << "invalid";
    assert(!campaign::saveSlot(4, profile));
    assert(campaign::loadSlot(4, loaded) == campaign::SlotState::Unreadable);
    // A stale backup alongside a damaged primary must not resurrect the
    // campaign after the player explicitly clears this slot.
    assert(profile.save((slot.string()+".bak").c_str()));
    assert(campaign::deleteSlot(4,campaign::slotRevision(4)));
    assert(!fs::exists(slot) && !fs::exists(slot.string()+".bak") && !fs::exists(slot.string()+".tmp"));
    assert(campaign::loadSlot(4,loaded)==campaign::SlotState::Empty);
    assert(campaign::saveSlot(4,profile));
    fs::rename(slot,slot.string()+".bak");
    assert(campaign::deleteSlot(4,campaign::slotRevision(4)));
    assert(campaign::loadSlot(4,loaded)==campaign::SlotState::Empty);
    puts("Vita campaign and menu save paths, replacement and recovery passed");
}
