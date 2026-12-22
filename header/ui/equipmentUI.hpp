#pragma once
#include "arcadeInput.hpp"
#include "campaignDraw.hpp"
#include "equipment.hpp"

namespace campaign {
inline bool navigateEquipmentSlot(int& slot, bool click, Vector2 mouse, Rectangle (*slotBox)(int)) {
    const int horizontal=int(IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) -
                         int(IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
    for (int i=0;i<equipmentSlotCount;++i) {
        if (IsKeyPressed(KEY_ONE+i) || (click && CheckCollisionPointRec(mouse,slotBox(i)))) {
            slot=i;
            return true;
        }
    }
    if (horizontal) {
        slot=(slot+horizontal+equipmentSlotCount)%equipmentSlotCount;
        return true;
    }
    return false;
}

inline const char* moduleDetail(Module module) {
    switch (module) {
    case Module::Drones: return TextFormat("%d drones repair %d hull HP every %.0f seconds.",
        ShipSystems::dronesPerShip,ShipSystems::repairHp,ShipSystems::repairSeconds);
    case Module::Laser: return TextFormat("Extra bolt adds %d%% volley damage.",moduleDef(module).volleyPercent);
    case Module::Shield:return TextFormat("+%d shield HP. Recharges after %.0fs without a hit.",
        moduleDef(module).shieldHp,ShipSystems::delay);
    case Module::Tractor:return TextFormat("Pulls pickups from %.0f m. Extra beams add %.0f m.",tractorRange,extraTractorRange);
    case Module::Mining:return TextFormat("Harvests Aether every %.2f s instead of %.2f s.",miningSeconds,harvestSeconds);
    case Module::Salvage:return TextFormat("+%d%% scrap from pickups collected by this ship.",salvageBonusPercent);
    default: return "";
    }
}

inline void gearIcon(Module m,int x,int y,Color c) {
    auto line=[&](int ax,int ay,int bx,int by) {
        DrawLineEx({float(x+ax),float(y+ay)},{float(x+bx),float(y+by)},3,c);
    };
    if (m==Module::Drones) {
        for (int dx:{-13,13}) for (int dy:{-13,13}) {
            DrawPoly({float(x+dx),float(y+dy)},6,6,30,c);
            line(dx,dy,dx/2,dy/2);
        }
        cross(x,y,8,c);
    } else if (m==Module::Laser || m==Module::Mining) {
        line(-14,6,0,-8); line(-6,14,8,0); line(-15,4,-4,15);
        line(-2,-6,6,2); line(4,-4,17,-17);
        if (m==Module::Mining) { line(8,-18,18,-8); line(-15,11,-18,14); }
        else { line(10,-18,17,-18); line(18,-17,18,-10); }
    } else if (m==Module::Shield) {
        for (int side:{-1,1}) {
            line(0,-12,side*16,-17); line(side*16,-17,side*13,5);
            line(side*13,5,0,19); line(side*9,-7,side*7,3); line(side*7,3,0,10);
        }
    } else if (m==Module::Tractor) {
        line(-10,-15,10,-15);
        for (int side:{-1,1}) {
            line(side*8,-11,side*18,14);
            line(side*10,2,0,-4); line(side*10,11,0,5);
        }
        DrawPoly({float(x),float(y+16)},4,5,15,c);
    } else {
        for (int i:{-1,1}) {
            line(i*3,-17,i*16,-4); line(i*16,-4,i*13,9);
            line(i*13,9,i*6,3);
        }
        DrawPoly({float(x),float(y+11)},4,8,0,c);
    }
}
}
