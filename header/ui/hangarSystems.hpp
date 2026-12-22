#pragma once
#include "campaignProfile.hpp"
#include "shipInspection.hpp"

namespace campaign::hangar {
inline constexpr int dockTop=660, dockBottom=784;
inline constexpr Rectangle openUpgrades{978,670,255,36}, changeRole{978,712,255,36};
inline constexpr Rectangle takeLead{218,748,244,30};
inline constexpr Rectangle openModules{146,135,208,82};
inline constexpr Rectangle install{978,710,255,34}, done{978,749,255,29};
inline constexpr Rectangle buildSpare{1072,594,256,38}, storeSlot{1072,348,256,34};
inline constexpr Rectangle slotBox(int i) { return {1072,170.f+44*i,256,40}; }
// A second click on Upgrades should never spend the player's credits.
static_assert(openUpgrades.y+openUpgrades.height < install.y);

Vector2 mountPoint(const Profile& p,int berth,float focus,System system,const ShipInspection& pose = {});
bool onCallout(Vector2 mouse);
System systemAt(const Profile& p,int berth,float focus,Vector2 mouse,const ShipInspection& pose = {});
System adjacent(System current,int step);

struct ModuleCatalogue {
    int group=0, index=0, slot=0;
    const char* feedback="";
    Module selected() const;
    void open(const Berth& bay,const Inventory& inventory);
    bool navigate(int step,bool click,Vector2 mouse);
};
bool onCatalogue(Vector2 mouse);
void drawSystems(const Profile& p,int berth,float focus,System selection,System hover,float fittedTime,
                 const ShipInspection& pose,const ModuleCatalogue* catalogue=nullptr);
}
