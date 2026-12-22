#include "audio.hpp"
#include "campaign.hpp"
#include "fpsCounter.hpp"
#include "mainMenu.hpp"
#include "menuState.hpp"
#include "savePaths.hpp"
#include "textures.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using Action = MainMenu::Action;
using namespace campaign;

namespace {
int key = -1, pad = -1, mouse = -1, x = 0, y = 0;
bool moved = false;
}
bool IsKeyPressed(int code) { return key == code; }
bool IsMouseButtonPressed(int button) { return mouse == button; }
int GetMouseX() { return x; }
int GetMouseY() { return y; }
Vector2 GetMouseDelta() { return {moved ? 1.f : 0.f, 0}; }
bool IsGamepadAvailable(int id) { return id == 1; }
bool IsGamepadButtonPressed(int id, int button) { return id == 1 && pad == button; }
void PlaySfx(SfxId) {}

// Isolate settings from the pilot's Arcade profile and window.
float masterVolume = .5f, musicVolume = .5f, sfxVolume = .5f;
bool audioMuted = false, directionPointerOn = true, showFps = false;
ShipStyle shipStyle = ShipStyle::Modern;
int settingsSaves = 0;
void SaveGameData() { ++settingsSaves; }
bool IsWindowState(unsigned int) { return false; }
void ToggleBorderlessWindowed() { assert(false); }

int main() {
    // Refuse to run over real saves, even if the binary is invoked directly.
    if (!fs::is_empty(".")) return 1;
    savePaths::prepare(); // Normally done by LoadGameData before the menu loads.
    Command command;
    command.refreshSlots(); // Skip GPU portrait loading.
    MainMenu menu;
    auto press = [&](int k, int button=-1, int pointer=-1, int w=1440, int h=810) {
        key=k; pad=button; mouse=pointer;
        const auto result=menu.Update(command,w,h);
        moved=false;
        return result;
    };
    auto confirm = [&] { return press(KEY_ENTER); };
    auto back = [&] { assert(press(KEY_ESCAPE)==Action::None); };

    assert(menu.Load(command));
    menu.IntroFinished();
    assert(!MainMenu{}.Load(command));

    // Navigate from the end of Settings so the optional desktop Display row
    // doesn't change the path to the FPS counter on Vita.
    auto button = [&](int code) { return press(-1,code,-1,960,544); };
    button(GAMEPAD_BUTTON_LEFT_FACE_UP);
    button(GAMEPAD_BUTTON_LEFT_FACE_UP);
    button(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    for (int i=0; i<3; ++i) button(GAMEPAD_BUTTON_LEFT_FACE_UP);
    assert(!showFps);
    button(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    assert(showFps && settingsSaves==1);
    button(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
    assert(!showFps && settingsSaves==2);
    button(GAMEPAD_BUTTON_LEFT_FACE_UP);
    button(GAMEPAD_BUTTON_LEFT_FACE_UP);
    assert(ArcadeModelsEnabled());
    for (auto style:{ShipStyle::Modern,ShipStyle::Steampunk,ShipStyle::Retro,ShipStyle::Classic}) {
        button(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
        assert(shipStyle==style && !ArcadeModelsEnabled());
    }
    button(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
    assert(ArcadeModelsEnabled());
    button(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
    assert(shipStyle==ShipStyle::Classic && !ArcadeModelsEnabled());
    button(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
    assert(ArcadeModelsEnabled() && settingsSaves==9);
    back();
    menu=MainMenu{};
    menu.Load(command);

    FpsCounter counter;
    assert(counter.sample(1)==-1);
    for (int i=1; i<30; ++i) assert(counter.sample(1+i/60.)==-1);
    assert(counter.sample(1.5)==60);
    for (int i=1; i<15; ++i) assert(counter.sample(1.5+i/30.)==60);
    assert(counter.sample(2)==30);
    counter.reset();
    assert(counter.sample(120)==-1);
    assert(counter.sample(120.5)==2); // Count a long frame in full.

    assert(confirm()==Action::Campaign && command.inSetup() && command.slotIndex()==0);
    menu.ReturnFromCampaign(command);
    assert(!fs::exists(savePaths::slot(0)));

    // A damaged first save must never be resumed or overwritten.
    std::ofstream(savePaths::slot(0)) << "unreadable";
    command.refreshSlots();
    assert(command.campaignSlot(0).state==SlotState::Unreadable);
    assert(!command.enterSlot(0,true,true) && !command.enterSlot(0,false,true));
    assert(confirm()==Action::Campaign && command.inSetup() && command.slotIndex()==1);
    menu.ReturnFromCampaign(command);

    // An existing installation has saves but no opening or last-played marker.
    fs::remove(menuState::path);
    Profile p;
    p.startMap(7);
    assert(saveSlot(1,p) && saveSlot(3,p));
    fs::last_write_time(savePaths::slot(1),fs::file_time_type::clock::now()-std::chrono::hours(1));
    command.refreshSlots();
    assert(!menu.Load(command));
    assert(confirm()==Action::Campaign && !command.inSetup() && command.slotIndex()==3);
    assert(!command.returningToSlots() && !command.enterSlot(3,true,true));
    menu.ReturnFromCampaign(command);
    menu.RememberSlot(1);
    menu=MainMenu{};
    assert(!menu.Load(command));
    assert(confirm()==Action::Campaign && command.slotIndex()==1);
    menu.ReturnFromCampaign(command);

    // Opening a slot from Campaigns returns to that same row.
    press(KEY_DOWN);
    confirm();
    press(KEY_UP);
    assert(confirm()==Action::None);
    std::string intact;
    std::ifstream(savePaths::slot(0)) >> intact;
    assert(intact=="unreadable");
    press(KEY_DOWN);
    assert(confirm()==Action::Campaign && command.returningToSlots() && command.slotIndex()==1);
    menu.ReturnFromCampaign(command);
    assert(confirm()==Action::Campaign && command.returningToSlots() && command.slotIndex()==1);
    menu.ReturnFromCampaign(command);
    back();

    // Arcade leaves the main menu directly. Returning keeps its home row focused.
    press(-1,GAMEPAD_BUTTON_LEFT_FACE_DOWN);
    assert(confirm()==Action::Arcade);
    assert(press(-1,GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==Action::Arcade);
    x=200; y=505;
    assert(press(-1,-1,MOUSE_BUTTON_LEFT)==Action::Arcade);
    x=380; y=1100;
    assert(press(-1,-1,MOUSE_BUTTON_LEFT,760,1350)==Action::Arcade);

    // Home Back opens confirmation, with Cancel focused by default.
    back();
    assert(confirm()==Action::None);
    back();
    press(KEY_DOWN);
    assert(confirm()==Action::Quit);

    // A preview is not permission to overwrite a save changed on disk.
    menu=MainMenu{};
    assert(!menu.Load(command));
    std::ofstream(savePaths::slot(1)) << "changed";
    assert(confirm()==Action::None);
    assert(command.campaignSlot(1).state==SlotState::Unreadable);
    back();
    assert(confirm()==Action::Campaign && command.slotIndex()==3);

    // Slots 0 and 1 are damaged. Of the two alternatives to slot 3, slot 4
    // is newer, even though slot 2 comes first in the list.
    std::ofstream(savePaths::arcade) << "arcade-progress";
    assert(saveSlot(2,p) && saveSlot(4,p));
    const auto now=fs::file_time_type::clock::now();
    fs::last_write_time(savePaths::slot(2),now-std::chrono::hours(2));
    fs::last_write_time(savePaths::slot(4),now-std::chrono::hours(1));
    auto reloadMenu=[&] {
        command.refreshSlots();
        menu=MainMenu{};
        assert(!menu.Load(command));
    };
    auto secondHomeItem=[&] {
        assert(press(KEY_DOWN)==Action::None);
        assert(confirm()==Action::None);
    };
    auto checkDeleted=[&](int slot,int expectedRecent) {
        assert(!fs::exists(savePaths::slot(slot)));
        assert(command.campaignSlot(slot).state==SlotState::Empty);
        int recent;
        assert(menuState::load(recent) && recent==expectedRecent);
    };
    reloadMenu();
    secondHomeItem(); // Campaigns, on the last played slot.
    assert(press(KEY_DELETE)==Action::None && confirm()==Action::None); // Cancel by default.
    press(KEY_DELETE);
    press(KEY_RIGHT);
    press(KEY_LEFT);
    assert(confirm()==Action::None);
    press(KEY_X);
    press(KEY_RIGHT);
    back();
    button(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
    button(GAMEPAD_BUTTON_LEFT_FACE_DOWN);
    button(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    assert(confirm()==Action::Campaign && command.slotIndex()==3 && !command.inSetup());
    menu.ReturnFromCampaign(command);

    // A new valid save can have the same size, slot state and timestamp.
    // Confirming a preview of the old contents must not erase it.
    const auto stamp=fs::last_write_time(savePaths::slot(3));
    press(KEY_DELETE);
    Profile replacement=p;
    replacement.credits=7;
    assert(saveSlot(3,replacement));
    fs::last_write_time(savePaths::slot(3),stamp);
    press(KEY_RIGHT);
    assert(confirm()==Action::None);
    Profile kept;
    assert(loadSlot(3,kept)==SlotState::Occupied && kept.credits==7);

    reloadMenu();
    secondHomeItem();
    button(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
    button(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
    assert(button(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==Action::None);
    checkDeleted(3,4);
    // Focus stays on the freed row. Delete on an empty row opens no modal.
    press(KEY_DELETE);
    assert(confirm()==Action::Campaign && command.slotIndex()==3 && command.inSetup());
    menu.ReturnFromCampaign(command);
    reloadMenu();
    assert(confirm()==Action::Campaign && command.slotIndex()==4 && !command.inSetup());
    menu.ReturnFromCampaign(command);
    secondHomeItem();
    press(KEY_UP);
    press(KEY_UP);
    press(KEY_X);
    press(KEY_DOWN);
    assert(confirm()==Action::None);
    checkDeleted(2,4); // Removing another save retains the current Continue target.
    press(KEY_DOWN);
    press(KEY_DOWN);
    press(KEY_DELETE);
    press(KEY_RIGHT);
    assert(confirm()==Action::None);
    checkDeleted(4,-1);

    // Unreadable saves still need a way to free their rows. Continue has
    // become New campaign, which must skip both of the damaged files.
    reloadMenu();
    assert(confirm()==Action::Campaign && command.slotIndex()==2 && command.inSetup());
    menu.ReturnFromCampaign(command);
    secondHomeItem();
    for (int i=0;i<2;++i) {
        if (i) press(KEY_DOWN);
        assert(command.campaignSlot(i).state==SlotState::Unreadable);
        press(KEY_DELETE);
        press(KEY_RIGHT);
        assert(confirm()==Action::None);
        checkDeleted(i,-1);
    }
    reloadMenu();
    press(KEY_DOWN); // With every row empty, Arcade is second again.
    assert(confirm()==Action::Arcade);

    // Clicking another row's bin targets that row without launching it.
    // Clicking outside the modal cannot select an underlying slot.
    assert(saveSlot(0,p) && saveSlot(1,p));
    menu.RememberSlot(1);
    reloadMenu();
    secondHomeItem();
    auto clickAt=[&](int px,int py,int w=1440,int h=810) {
        x=px; y=py;
        assert(press(-1,-1,MOUSE_BUTTON_LEFT,w,h)==Action::None);
    };
    clickAt(500,275);
    clickAt(180,375);
    clickAt(550,480); // Cancel
    assert(fs::exists(savePaths::slot(0)) && fs::exists(savePaths::slot(1)));
    clickAt(500,275);
    clickAt(860,480); // Delete
    checkDeleted(0,1);
    clickAt(670,968,760,1350); // Second row in the stacked layout
    clickAt(515,750,760,1350);
    checkDeleted(1,-1);
    std::string arcade;
    std::getline(std::ifstream(savePaths::arcade),arcade);
    assert(arcade=="arcade-progress");
    puts("Main menu saves, input and navigation passed");
}
