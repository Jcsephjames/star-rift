#pragma once
#include "hangarSystems.hpp"

class FlightDeck;
namespace campaign {
class FleetMenu {
public:
    enum class Screen { Hangar, Shipyard, ShipRole, Upgrades, Modules, Barracks, AssignShip };
    enum class Result { None, BackToBridge, Changed, ViewResearch };
    void open(const Profile& profile, bool barracks);
    void openEquipment(const Profile& profile);
    Result update(Profile& profile, int step, bool confirm, bool back, bool click, Vector2 mouse, float dt,
                  bool held = false, const FlightDeck* deck = nullptr);
    void draw(const Profile& profile) const;
    bool inHangar() const { return screen==Screen::Hangar || shopping() || choosingRole() || upgrading() || fitting(); }
    bool inBarracks() const { return screen==Screen::Barracks; }
    bool shopping() const { return screen==Screen::Shipyard; }
    bool choosingRole() const { return screen==Screen::ShipRole; }
    bool upgrading() const { return screen==Screen::Upgrades; }
    bool fitting() const { return screen==Screen::Modules; }
    Tech moduleResearch(Faction faction) const {
        const char* id=moduleDef(catalogue.selected()).blueprintId;
        return id ? blueprintResearch(faction,id) : Tech::Count;
    }
    int portrait() const { return pilot; }
    float bayFocus() const { return focus; }
    bool hasModel(const Profile& p) const { return shopping() || p.berths[berth].craft!=vacant; }
    const ShipInspection& pose() const { return inspection; }
    void cancelDrag() { inspection.cancel(); }
    void preview(Profile& profile) const;

private:
    Screen screen = Screen::Hangar;
    int berth = 0, model = 0, pilot = 0, roleChoice = 0;
    System selectedSystem = System::Hull, hover = System::Count;
    hangar::ModuleCatalogue catalogue;
    float focus = 0, fittedTime = 0;
    ShipInspection inspection;
    int& selection();
    void chooseShip(const Profile& profile);
    Result confirmSelection(Profile& profile);
};
}
