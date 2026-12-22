#include "riftTraps.hpp"
#include "academy.hpp"
#include "playtestLog.hpp"
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include "cardDraft.hpp"
#include "classicRift.hpp"
#include "capturedTech.hpp"
#include "raiderHunt.hpp"
#include "fusionChoice.hpp"
#include "fusionCombat.hpp"
#include "buildCards.hpp"
#include "equipmentCards.hpp"
#include "runModifiers.hpp"
#include "globals.hpp"
#include "game.hpp"
#include "enemies.hpp"
#include "player.hpp"
#include "effects.hpp"
#include "audio.hpp"
#include "laserManager.hpp"
#include "textures.hpp"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <cstring>
#include "bombs.hpp"
#include "metaProgression.hpp"

extern Game game;

static bool draftOpen = false;
static double draftOpenedAt = 0;
static constexpr double DRAFT_ENTRANCE_SECONDS = 0.36;
static int draftSelection = 0;
static int lastCard = 0;
// Full Repair follows the last upgrade, including on the three-card Classic draft.
static int repairIndex = CARD_DRAFT_COUNT;
static constexpr float WING_LEADER_UPGRADE_REPAIR = .25f;
static int nextDraftMilestone = SCRAP_PER_DRAFT;
static UpgradeRarity currentDraftRarity = UpgradeRarity::COMMON;
static DraftCard draftCards[CARD_DRAFT_COUNT + 1] = { 0 };
static std::array<riftGear::Kind, riftGear::totalKinds> equipmentBag{};
static int equipmentLeft = 0;

static constexpr int DRAFT_WEIGHT_COMMON = 55;
static constexpr int DRAFT_WEIGHT_RARE = 28;
static constexpr int DRAFT_WEIGHT_EPIC = 14;
static constexpr int DRAFT_WEIGHT_LEGENDARY = 3;

static constexpr DraftCard upgradePool[] = {
    { 0, "Full Repair", "Restore hull to 100%", UpgradeRarity::COMMON },

    // Commons
    { UPGRADE_COMPOSITE_PLATING, "Composite Plating", "-4% all damage taken", UpgradeRarity::COMMON },
    { UPGRADE_RANGE_OPTICS, "Range Optics", "+10% laser range", UpgradeRarity::COMMON },
    { 1, "Focused Optics", "+10% laser damage", UpgradeRarity::COMMON },
    { 2, "Kinetic Ram", "+10% melee damage", UpgradeRarity::COMMON },
    { 3, "Hull Padding", "+10% melee damage reduction", UpgradeRarity::COMMON },
    { 4, "Deflector Coating", "+10% laser damage reduction", UpgradeRarity::COMMON },
    { 5, "Quick Trigger", "-5% shot cooldown", UpgradeRarity::COMMON },
    { 6, "Thruster Wash", "+10% ship speed", UpgradeRarity::COMMON },
    { 7, "Scrap Sifter", "+10% scrap gained", UpgradeRarity::COMMON },
    { 8, "Magnetic Rig", "+50% pickup range", UpgradeRarity::COMMON },
    { 9, "Reinforced Frame", "+10% max hull", UpgradeRarity::COMMON },
    { 10, "Tailshot Gyro", "+0.5x tailshot damage", UpgradeRarity::COMMON },
    { 11, "Extended Tanks", "+10% max boost", UpgradeRarity::COMMON },
    { 12, "Medkit Tuning", "+50% health pickup heal", UpgradeRarity::COMMON },

    // Rares
    { UPGRADE_ADAPTIVE_ARMOUR, "Adaptive Armour", "-7% all damage taken", UpgradeRarity::RARE },
    { 13, "Mirror Plating", "+10% laser reflect chance", UpgradeRarity::RARE },
    // { 14, "Erratic Turret", "Random laser every 4s", UpgradeRarity::RARE },
    { 15, "Rapid Cycle", "-10% shot cooldown", UpgradeRarity::RARE },
    { 16, "Field Surgeon", "Double pickup healing\nOverheal grants a 2s shield", UpgradeRarity::RARE },
    { 17, "Reinforced Ram", "+20% melee damage", UpgradeRarity::RARE },
    { 19, "Salvage Tuning", "+25% scrap gained", UpgradeRarity::RARE },
    { 20, "Boost Recovery", "-25% boost stall time", UpgradeRarity::RARE },

    { UPGRADE_RANGE_LENS, "Longshot Lens", "+20% laser range", UpgradeRarity::RARE },
    { UPGRADE_BRAKE_BARRAGE, "Brake Barrage", "75% fire rate while braking", UpgradeRarity::RARE },

    // Epics
    { 18, "Rear Gunner", "Tailshot kills double\nscrap and health drops", UpgradeRarity::EPIC },
    { UPGRADE_RANGE_ARRAY, "Sniper Array", "+35% laser range", UpgradeRarity::EPIC },
    { 21, "Reflect Matrix", "+20% laser reflect chance", UpgradeRarity::EPIC },
    { 22, "Overdrive Package", "+25% boost regen, -1s stall", UpgradeRarity::EPIC },
    { 23, "Scrap Hoarder", "+40% scrap gained", UpgradeRarity::EPIC },
    { 24, "Bulkhead Upgrade", "+20 max hull", UpgradeRarity::EPIC },
    { 25, "Ramming Speed", "+30% collision dmg, +10% speed", UpgradeRarity::EPIC },
    { 26, "Siege Lasers", "+30% laser dmg, -10% cooldown", UpgradeRarity::EPIC },

    // Legendaries
    { UPGRADE_RANGE_HORIZON, "Horizon Emitter", "+75% laser range, -10% laser damage", UpgradeRarity::LEGENDARY },
    { 27, "Juggernaut Protocol", "+100% collision dmg", UpgradeRarity::LEGENDARY },
    { 28, "Scrap Magnate", "+200% scrap, +100% pickup range", UpgradeRarity::LEGENDARY },
    { 29, "Fortress Hull", "+50% max hull", UpgradeRarity::LEGENDARY },
    { 30, "Mirror Fortress", "+50% reflect chance", UpgradeRarity::LEGENDARY },
    { 31, "Storm Turret", "Random laser every 0.75s", UpgradeRarity::LEGENDARY }
};

static const char* GetUpgradeTradeOffWarning(int upgradeId) {
    switch (upgradeId) {
        case UPGRADE_SIEGE_PAYLOAD: return "-15% ship speed";
        case 27: return "-50% laser damage";
        case 29: return "Cannot boost";
        case 30: return "+30% melee damage taken";
        default: return nullptr;
    }
}

Color GetUpgradeRarityColor(UpgradeRarity rarity) {
    switch (rarity) {
        case UpgradeRarity::COMMON:    return (Color){ 80, 255, 140, 255 };
        case UpgradeRarity::RARE:      return (Color){ 100, 180, 255, 255 };
        case UpgradeRarity::EPIC:      return (Color){ 180, 140, 255, 255 };
        case UpgradeRarity::LEGENDARY: return (Color){ 255, 210, 80, 255 };
    }
    return WHITE;
}

const char* GetUpgradeRarityName(UpgradeRarity rarity) {
    switch (rarity) {
        case UpgradeRarity::COMMON:    return "COMMON";
        case UpgradeRarity::RARE:      return "RARE";
        case UpgradeRarity::EPIC:      return "EPIC";
        case UpgradeRarity::LEGENDARY: return "LEGENDARY";
    }
    return "";
}

const char* GetUpgradeTitle(int upgradeId) {
    if (const auto* build = riftBuild::find(upgradeId)) return build->draft.title;
    if (riftGear::isGear(upgradeId)) return riftGear::name(riftGear::kind(upgradeId));
    if (const auto* perk = riftGear::perkCard(upgradeId)) return perk->title;
    if (const auto* card = riftGear::bombUpgrade(upgradeId)) return card->title;
    if (upgradeId == riftGear::retiredPhaseImpactId) return "Phase Impact";
    if (upgradeId == 14) return "Erratic Turret"; // Legacy run records.
    for (const auto& card : upgradePool) if (card.upgradeId == upgradeId) return card.title;
    return "Unknown";
}

static void DrawIconGrid(Vector2 p, float size, Color accent) {
    if (size <= 64) return;
    const float s = size / 2;
    DrawRectangleV({p.x-1.32f*s,p.y-1.32f*s}, {2.64f*s,2.64f*s}, {10,22,35,255});
    for (int i = -4; i <= 4; ++i) {
        const float d = i*.3f*s, edge = 1.3f*s;
        DrawLineEx({p.x-edge,p.y+d},{p.x+edge,p.y+d},1.4f,Fade(accent,.11f));
        DrawLineEx({p.x+d,p.y-edge},{p.x+d,p.y+edge},1.4f,Fade(accent,.11f));
    }
    for (int i = 0; i < 360; i+=90)
        DrawRing(p, 1.16f*s, 1.2f*s, i+3, i+87, 24, Fade(accent,.34f));
}

static void DrawEquipmentIcon(std::optional<riftGear::Kind> type, Vector2 p, float size, Color accent) {
    using riftGear::Kind;
    DrawIconGrid(p,size,accent);
    const float s = size / 2;
    const auto at = [&](float x, float y) { return Vector2{p.x + s*x, p.y + s*y}; };
    const auto line = [&](Vector2 a, Vector2 b, float w, Color c) {
        DrawLineEx(a, b, std::max(1.4f, s*w), c);
    };
    constexpr Color core{235,251,255,255}, dark{10,22,35,255};
    if (!type) {
        // A clock face for effects that span the entire loadout.
        DrawRing(p, .7f*s, .86f*s, -60, 240, 40, accent);
        line(p,at(0,-.5f),.14f,core);
        line(p,at(.4f,.2f),.14f,core);
        DrawCircleV(p,.12f*s,accent);
    } else if (type == Kind::Blades) {
        for (int i = 0; i < 360; i += 120) {
            const auto tip = at(std::cos(i*DEG2RAD), std::sin(i*DEG2RAD));
            const auto heel = at(.6f*std::cos((i-61)*DEG2RAD), .6f*std::sin((i-61)*DEG2RAD));
            DrawRing(p, s*.64f, s*.91f, i-62, i, 12, accent);
            line(heel, tip, .11f, core);
        }
        DrawPoly(p, 6, .34f*s, 30, accent);
        DrawCircleV(p, s*.16f, core);
    } else if (type == Kind::Shield) {
        for (int side : {-1,1}) {
            const auto rim = at(.76f*side, -.65f), hip = at(.65f*side,.33f);
            line(at(0,-.9f), rim, .18f, accent);
            line(rim, hip, .18f, accent);
            line(hip, at(0,.96f), .18f, accent);
            line(at(0,.4f), at(.32f*side,-.08f), .14f, core);
        }
        line(at(0,.38f), at(0,-.46f), .14f, core);
    } else if (type == Kind::Plasma) {
        line(at(-.8f,.45f),at(.79f,-.45f),.35f,accent);
        line(at(-.8f,.45f),at(.79f,-.45f),.11f,core);
        DrawCircleV(at(-.8f,.45f),s*.22f,core);
    } else if (type == Kind::Gravity) {
        riftGear::drawProjector(p,size,0);
    } else if (type == Kind::Mines) {
        riftGear::drawMineBody(p,size,1);
    } else if (type == Kind::Flame) {
        for (int side : {-1,0,1}) {
            const auto base = at(side*.4f,.35f);
            const auto tip = at(side*.7f,side ? -.48f : -.98f);
            DrawTriangle(tip,at(side*.4f-.3f,.38f),at(side*.4f+.3f,.38f),{255,92,30,255});
            DrawCircleV(base,.31f*s,{255,92,30,255});
        }
        DrawCircleV(at(0,.36f),.43f*s,{255,173,32,255});
        DrawTriangle(at(0,-.42f),at(-.35f,.33f),at(.35f,.33f),{255,186,46,255});
        DrawCircleV(at(0,.47f),.23f*s,core);
    } else if (type == Kind::Missiles) {
        for (int side : {-1,0,1}) {
            const float x = side*.55f, y = side ? .26f : -.22f;
            DrawTriangle(at(x,y-.7f),at(x-.17f,y-.36f),at(x+.17f,y-.36f),accent);
            line(at(x,y-.34f),at(x,y+.24f),.26f,core);
            for (int fin : {-1,1}) line(at(x,y+.05f),at(x+fin*.18f,y+.34f),.11f,accent);
            line(at(x,y+.34f),at(x,y+.64f),.1f,{255,158,65,255});
        }
    } else if (type == Kind::Overdrive) {
        for (float y : {-.86f,-.3f,.26f}) {
            const Color ink = y < -.5f ? core : accent;
            for (int side : {-1,1}) line(at(0,y),at(.64f*side,y+.44f),.2f,ink);
        }
    } else if (type == Kind::Decoy) {
        const auto sprite = StyledDecoyTexture();
        if (sprite.id) DrawCenteredSprite(sprite,p,size,0,WHITE);
        else {
            line(at(-.65f,.1f),at(0,-.75f),.18f,accent);
            line(at(.65f,.1f),at(0,-.75f),.18f,accent);
            line(at(-.52f,.6f),at(.52f,.6f),.24f,core);
        }
    } else if (type == Kind::Sniper) {
        DrawRing(p,.62f*s,.75f*s,42,135,18,accent);
        DrawRing(p,.62f*s,.75f*s,222,315,18,accent);
        line(at(-.9f,.9f),at(.9f,-.9f),.16f,core);
        DrawCircleV(p,.19f*s,accent);
    } else if (type == Kind::Phase) {
        DrawRing(p,.63f*s,.83f*s,35,145,14,accent);
        DrawRing(p,.63f*s,.83f*s,215,325,14,accent);
        line(at(-.85f,0),at(.85f,0),.15f,core);
        line(at(.85f,0),at(.37f,-.42f),.15f,core);
        line(at(.85f,0),at(.37f,.42f),.15f,core);
    } else if (type == Kind::Cloak) {
        for (int i = 0; i < 360; i += 120)
            DrawRing(p,.79f*s,.92f*s,i-18,i+66,16,accent);
        for (int side : {-1,1}) {
            line(at(0,-.61f),at(.5f*side,.5f),.1f,core);
            line(at(.5f*side,.5f),at(0,.26f),.1f,core);
        }
        line(at(-.8f,.45f),at(.8f,-.45f),.17f,dark);
        line(at(-.8f,.45f),at(.8f,-.45f),.07f,accent);
    } else if (type == Kind::Siege) {
        for (int i = 0; i < 5; ++i)
            DrawRing(at(0,.36f),1.04f*s,1.24f*s,215+i*23,235+i*23,6,accent);
        for (int side : {-1,1})
            line(at(0,-.3f),at(.5f*side,.64f),.14f,core);
        DrawCircleV(at(0,.6f),s*.17f,accent);
    } else if (type == Kind::Swarm) {
        DrawPoly(p,4,.29f*s,0,core);
        for (float a : {-90.f,30.f,150.f}) {
            const auto drone = at(.7f*std::cos(a*DEG2RAD),.7f*std::sin(a*DEG2RAD));
            DrawRing(p,.66f*s,.73f*s,a+23,a+82,12,accent);
            DrawPoly(drone,6,s*.29f,a,accent);
            DrawCircleV(drone,s*.12f,dark);
        }
    } else if (type == Kind::Relay) {
        const Vector2 nodes[] = {at(-.78f,.55f),at(-.15f,-.7f),at(.75f,.44f)};
        for (int i=0; i<2; ++i) {
            const int side = i ? 1 : -1;
            line(nodes[i],at(.30f*side,.1f),.15f,core);
            line(at(.30f*side,.1f),at(.6f*side,-.22f),.15f,core);
            line(at(.6f*side,-.22f),nodes[i+1],.15f,core);
        }
        for (auto node : nodes) DrawCircleV(node,.21f*s,accent);
    } else if (type == Kind::Drive) {
        for (int side : {-1,1}) {
            for (int i=0; i<3; ++i) {
                const float y = i*.49f-.85f;
                line(at(0,y),at(.64f*side,y+.42f),.18f,i == 0 ? core : accent);
            }
            line(at(.84f*side,.08f),at(.84f*side,.8f),.1f,core);
        }
    } else if (type == Kind::Siphon) {
        DrawRing(p,.78f*s,.92f*s,121,239,20,accent);
        DrawRing(p,.78f*s,.92f*s,-59,59,20,accent);
        for (int side : {-1,1}) {
            line(at(.48f*side,0),at(.85f*side,.29f),.11f,accent);
            line(at(.48f*side,0),at(.85f*side,-.29f),.11f,accent);
        }
        line(at(-.32f,0),at(.32f,0),.2f,core);
        line(at(0,-.32f),at(0,.32f),.2f,core);
    } else if (type == Kind::Interceptors) {
        for (int side : {-1,1}) {
            const float x = .53f * side;
            const float y = .23f * side;
            line(at(x-.34f,y+.47f),at(x,y-.6f),.15f,accent);
            line(at(x+.34f,y+.47f),at(x,y-.6f),.15f,accent);
            line(at(x-.3f,y+.37f),at(x+.3f,y+.37f),.12f,core);
        }
    } else if (type == Kind::Bomb) {
        const auto sprite = StyledBombTexture();
        if (sprite.id) DrawCenteredSprite(sprite, p, size, 0, WHITE);
        else {
            DrawRing(p, .48f*s, .74f*s, 0, 360, 32, accent);
            DrawCircleV(p, .28f*s, core);
        }
    } else {
        for (int side : {-1,1}) {
            line(at(.32f*side,0), at(.78f*side,0), .23f, core);
            line(at(.76f*side,-.48f), at(.76f*side,.48f), .28f, accent);
            line(at(.76f*side,.53f), at(.76f*side,.83f), .13f, core);
            if (type == Kind::Scrap) line(at(.76f*side,-.42f), at(.42f*side,-.84f), .14f, accent);
        }
        DrawPoly(p, 6, .56f*s, 30, accent);
        if (type == Kind::Repair) {
            line(at(-.36f,0), at(.36f,0), .22f, dark);
            line(at(0,-.36f), at(0,.36f), .22f, dark);
        } else DrawPoly(p, 4, .36f*s, 0, dark);
    }
}

void DrawEquipmentSlotIcon(const riftGear::Slot& slot, Vector2 p, float size, Color accent) {
    if (slot.fusion == riftGear::Fusion::None) {
        DrawEquipmentIcon(slot.type,p,size,accent);
        return;
    }
    // Keep both card silhouettes together within the space of one slot.
    const float shift = size * .21f;
    DrawEquipmentIcon(slot.type,{p.x-shift,p.y-shift},size*.72f,accent);
    const Vector2 second{p.x+shift,p.y+shift};
    DrawCircleV(second,size*.38f,{10,22,35,255});
    DrawEquipmentIcon(slot.partner.type,second,size*.62f,accent);
}

static void DrawBuildIcon(int id, Vector2 p, float size, Color accent) {
    const float s = size * .5f;
    auto at = [&](float x, float y) { return Vector2{p.x+s*x,p.y+s*y}; };
    auto line = [&](Vector2 a, Vector2 b, float width, Color color) {
        DrawLineEx(a,b,std::max(1.3f,width*s),color);
    };
    constexpr Color core{235,251,255,255}, dark{10,22,35,255};
    if (id == UPGRADE_VAMPIRIC_BLADES) {
        DrawEquipmentIcon(riftGear::Kind::Blades,p,size,accent);
        DrawCircleV(p,s*.45f,dark);
        line(at(-.34f,0),at(.34f,0),.21f,core);
        line(at(0,-.34f),at(0,.34f),.21f,core);
        return;
    }
    DrawIconGrid(p,size,accent);
    switch (id) {
        case UPGRADE_MOMENTUM:
            for (int i = 0; i < 3; ++i) {
                const float x = -.86f + .55f*i;
                const Color c = i == 2 ? core : Fade(accent,.5f + .5f*i);
                for (int side : {-1,1}) line(at(x,.63f*side),at(x+.49f,-.06f*side),.23f,c);
            }
            break;
        case UPGRADE_CHAIN_REACTION:
            for (int i = 0; i < 3; ++i) {
                const float angle = (120.f*i - 90.f)*DEG2RAD;
                const auto node = at(.73f*std::cos(angle), .73f*std::sin(angle));
                line(p,node,.11f,accent);
                DrawRing(node,s*.21f,s*.32f,0,360,24,accent);
                DrawCircleV(node,s*.12f,core);
            }
            DrawPoly(p,6,s*.23f,0,core);
            break;
        case UPGRADE_SALVAGED_PAYLOAD:
            DrawRing(p,s*.76f,s*.92f,-48,239,44,accent);
            DrawTriangle(at(.98f,-.25f),at(.82f,-.87f),at(.32f,-.45f),core);
            DrawEquipmentIcon(riftGear::Kind::Bomb,p,.58f*size,accent);
            break;
        case UPGRADE_REDLINE: {
            const auto pivot = at(0,.23f);
            for (int i = 0; i < 9; ++i)
                DrawRing(pivot,.69f*s,.94f*s,164+i*24,184+i*24,8,i<6 ? accent : Color{255,94,111,255});
            line(pivot,at(.54f,-.22f),.13f,core);
            DrawCircleV(pivot,s*.18f,core);
            break;
        }
        case UPGRADE_ADRENALINE: {
            DrawRing(p,.81f*s,.91f*s,24,156,28,accent);
            DrawRing(p,.81f*s,.91f*s,204,336,28,accent);
            const Vector2 pulse[] = {at(-1,0),at(-.48f,0),at(-.2f,-.53f),at(.15f,.53f),at(.45f,0),at(1,0)};
            for (int i=1; i<6; ++i) line(pulse[i-1],pulse[i],.14f,core);
            break;
        }
        case UPGRADE_RELENTLESS:
            for (int i : {-1,0,1}) {
                const float d = .36f*i, reach = i ? .48f : .77f;
                const auto tip = at(d+reach,d-reach);
                line(at(d-reach,d+reach),tip,.18f,accent);
                line(at(d+reach-.28f,d-reach+.28f),tip,.19f,core);
            }
            break;
    }
}

void DrawUpgradeIcon(int upgradeId, Vector2 center, float size, Color color) {
    if (riftBuild::find(upgradeId)) {
        DrawBuildIcon(upgradeId,center,size,color);
        return;
    }
    const auto* perk = riftGear::perkCard(upgradeId);
    if (perk || riftGear::bombUpgrade(upgradeId)) {
        DrawEquipmentIcon(perk ? perk->item : riftGear::Kind::Bomb, center, size, color);
        const float s = size*.14f;
        const Vector2 mark{center.x+size*.38f,center.y+size*.34f};
        DrawCircleV(mark,1.2f*s,{12,22,36,255});
        DrawLineEx({mark.x-s,mark.y},{mark.x+s,mark.y},s*.55f,color);
        DrawLineEx({mark.x,mark.y-s},{mark.x,mark.y+s},s*.55f,color);
        return;
    }
    if (riftGear::isGear(upgradeId)) {
        DrawEquipmentIcon(riftGear::kind(upgradeId), center, size, color);
        return;
    }
    float s = size * 0.5f;
    switch (upgradeId) {
        case 0: { // Full Repair
            DrawLineEx({ center.x - s, center.y }, { center.x + s, center.y }, 3.0f, color);
            DrawLineEx({ center.x, center.y - s }, { center.x, center.y + s }, 3.0f, color);
            DrawCircleLinesV(center, s * 0.7f, Fade(color, 0.5f));
            break;
        }
        case UPGRADE_RANGE_OPTICS: case UPGRADE_RANGE_LENS: case UPGRADE_RANGE_ARRAY: case UPGRADE_RANGE_HORIZON:
        case 1: case 26: { // Laser damage
            Vector2 bolt[] = {
                { center.x + s * 0.1f, center.y - s },
                { center.x - s * 0.3f, center.y + s * 0.05f },
                { center.x + s * 0.15f, center.y + s * 0.05f },
                { center.x - s * 0.1f, center.y + s }
            };
            for (int i = 0; i < 3; i++) DrawLineEx(bolt[i], bolt[i + 1], 3.0f, color);
            break;
        }
        case 2: case 17: case 27: { // Melee / collision
            DrawLineEx({ center.x - s * 0.8f, center.y + s * 0.4f }, { center.x + s * 0.9f, center.y - s * 0.5f }, 3.0f, color);
            DrawLineEx({ center.x + s * 0.5f, center.y - s * 0.2f }, { center.x + s * 0.9f, center.y - s * 0.5f }, 2.5f, color);
            break;
        }
        case UPGRADE_COMPOSITE_PLATING:
        case UPGRADE_ADAPTIVE_ARMOUR:
        case 3: case 30: { // Melee reduction / fortress
            DrawRectangleLines((int)(center.x - s * 0.75f), (int)(center.y - s * 0.55f), (int)(s * 1.5f), (int)(s * 1.1f), color);
            DrawLineEx({ center.x - s * 0.4f, center.y }, { center.x + s * 0.4f, center.y }, 2.0f, Fade(color, 0.7f));
            break;
        }
        case 4: case 13: case 21: { // Laser DR / reflect
            DrawCircleLinesV(center, s * 0.75f, color);
            DrawLineEx({ center.x - s * 0.5f, center.y - s * 0.5f }, { center.x + s * 0.5f, center.y + s * 0.5f }, 2.0f, color);
            break;
        }
        case 5: case 15: case UPGRADE_BRAKE_BARRAGE: { // Cooldown
            DrawCircleLinesV(center, s * 0.75f, color);
            DrawLineEx({ center.x, center.y }, { center.x + s * 0.45f, center.y - s * 0.35f }, 2.5f, color);
            break;
        }
        case 6: { // Speed
            for (int i = 0; i < 3; i++) {
                float offset = (float)i * s * 0.35f;
                DrawLineEx({ center.x - s * 0.6f + offset, center.y - s * 0.5f }, { center.x - s * 0.2f + offset, center.y }, 2.5f, color);
                DrawLineEx({ center.x - s * 0.2f + offset, center.y }, { center.x - s * 0.6f + offset, center.y + s * 0.5f }, 2.5f, color);
            }
            break;
        }
        case 7: case 19: case 23: { // Scrap
            Vector2 shard[] = {
                { center.x, center.y - s * 0.85f }, { center.x + s * 0.7f, center.y - s * 0.1f },
                { center.x + s * 0.45f, center.y + s * 0.8f }, { center.x - s * 0.45f, center.y + s * 0.8f },
                { center.x - s * 0.7f, center.y - s * 0.1f }
            };
            for (int i = 0; i < 5; i++) DrawLineEx(shard[i], shard[(i + 1) % 5], 2.5f, color);
            break;
        }
        case 8: { // Pickup range
            DrawCircleLinesV(center, s * 0.7f, color);
            DrawCircleV(center, s * 0.15f, color);
            break;
        }
        case 28: { // Scrap magnate — scrap + magnet
            Vector2 shard[] = {
                { center.x, center.y - s * 0.5f }, { center.x + s * 0.45f, center.y },
                { center.x, center.y + s * 0.5f }, { center.x - s * 0.45f, center.y }
            };
            for (int i = 0; i < 4; i++) DrawLineEx(shard[i], shard[(i + 1) % 4], 2.5f, color);
            DrawCircleLinesV(center, s * 0.85f, Fade(color, 0.45f));
            break;
        }
        case 25: { // Ramming speed — ram + chevron
            DrawLineEx({ center.x - s * 0.7f, center.y + s * 0.3f }, { center.x + s * 0.8f, center.y - s * 0.4f }, 3.0f, color);
            DrawLineEx({ center.x + s * 0.2f, center.y }, { center.x + s * 0.7f, center.y - s * 0.35f }, 2.5f, color);
            break;
        }
        case 9: case 24: case 29: { // Max hull
            Vector2 shield[] = {
                { center.x, center.y - s }, { center.x + s * 0.85f, center.y - s * 0.35f },
                { center.x + s * 0.7f, center.y + s * 0.6f }, { center.x, center.y + s },
                { center.x - s * 0.7f, center.y + s * 0.6f }, { center.x - s * 0.85f, center.y - s * 0.35f }
            };
            for (int i = 0; i < 6; i++) DrawLineEx(shield[i], shield[(i + 1) % 6], 2.5f, color);
            break;
        }
        case 10: case 18: { // Tailshot
            DrawCircleLinesV(center, s * 0.65f, color);
            DrawLineEx({ center.x, center.y + s * 0.35f }, { center.x, center.y + s * 0.95f }, 2.5f, color);
            break;
        }
        case 11: case 22: { // Boost
            DrawLineEx({ center.x, center.y - s }, { center.x, center.y + s * 0.4f }, 3.0f, color);
            DrawLineEx({ center.x, center.y + s * 0.4f }, { center.x - s * 0.45f, center.y + s }, 2.5f, color);
            DrawLineEx({ center.x, center.y + s * 0.4f }, { center.x + s * 0.45f, center.y + s }, 2.5f, color);
            break;
        }
        case 12: case 16: { // Health pickup
            DrawLineEx({ center.x - s * 0.5f, center.y }, { center.x + s * 0.5f, center.y }, 2.5f, color);
            DrawLineEx({ center.x, center.y - s * 0.5f }, { center.x, center.y + s * 0.5f }, 2.5f, color);
            DrawCircleLinesV(center, s * 0.65f, Fade(color, 0.6f));
            break;
        }
        case 14: case 31: { // Passive turret
            DrawCircleV(center, s * 0.25f, color);
            for (int i = 0; i < 8; i++) {
                float angle = (float)i * PI / 4.0f;
                DrawLineEx(center, { center.x + cosf(angle) * s * 0.85f, center.y + sinf(angle) * s * 0.85f }, 1.5f, Fade(color, 0.5f));
            }
            break;
        }
        case 20: { // Boost recovery
            DrawCircleLinesV(center, s * 0.55f, color);
            DrawLineEx({ center.x + s * 0.2f, center.y - s * 0.2f }, { center.x - s * 0.35f, center.y + s * 0.35f }, 2.5f, color);
            break;
        }
        default:
            DrawCircleV(center, s * 0.4f, color);
            break;
    }
}

static UpgradeRarity RollDraftRarity() {
    int roll = GetRandomValue(1, 100);
    if (roll <= DRAFT_WEIGHT_COMMON) return UpgradeRarity::COMMON;
    roll -= DRAFT_WEIGHT_COMMON;
    if (roll <= DRAFT_WEIGHT_RARE) return UpgradeRarity::RARE;
    roll -= DRAFT_WEIGHT_RARE;
    if (roll <= DRAFT_WEIGHT_EPIC) return UpgradeRarity::EPIC;
    return UpgradeRarity::LEGENDARY;
}

static bool IsDraftUpgradeEligible(int id) {
    // Brake Barrage was the first addition after the original 31 upgrade IDs.
    if (classicRiftFight && id >= UPGRADE_BRAKE_BARRAGE) return false;
    switch (id) {
        case 0: return false; // Full Repair has a reserved slot.
        case UPGRADE_BRAKE_BARRAGE: return !runMods.brakeBarrage;
        case 11: return !IsBoostDisabled() && player.ship.name != FalconShip.name;
        case 20: case 22: return !IsBoostDisabled();
        case 29: return !riftGear::level(riftGear::Kind::Overdrive) && !riftGear::level(riftGear::Kind::Flame);
        case 18: return !runMods.rearGunner;
        default: return true;
    }
}

static DraftCard NextEquipmentCard() {
    using namespace riftGear;
    Kind type;
    if (rack.count == slotCount) {
        // All matching perks are capped. New items cannot fit.
        const auto& slot = rack.slots[GetRandomValue(0, rack.count - 1)];
        type = slot.fusion != Fusion::None && GetRandomValue(0,1) ? slot.partner.type : slot.type;
    } else {
        // Every hull can complete all seven pairs. A boost-disable trade
        // still removes both boost cards for the remainder of this run.
        if (IsBoostDisabled()) {
            const auto end = equipmentBag.begin() + equipmentLeft;
            equipmentLeft = int(std::remove_if(equipmentBag.begin(),end,needsBoost) - equipmentBag.begin());
        }
        if (!equipmentLeft) {
            for (int i = 0; i < kindCount; ++i) equipmentBag[i] = Kind(i);
            equipmentLeft = kindCount;
            equipmentBag[equipmentLeft++] = Kind::Sniper;
            equipmentBag[equipmentLeft++] = Kind::Decoy;
            equipmentBag[equipmentLeft++] = Kind::Missiles;
            equipmentBag[equipmentLeft++] = Kind::Gravity;
            equipmentBag[equipmentLeft++] = Kind::Mines;
            if (!IsBoostDisabled()) {
                equipmentBag[equipmentLeft++] = Kind::Overdrive;
                equipmentBag[equipmentLeft++] = Kind::Flame;
            }
            equipmentBag[equipmentLeft++] = Kind::Plasma;
            equipmentBag[equipmentLeft++] = Kind::Interceptors;
        }
        const int pick = GetRandomValue(0, equipmentLeft - 1);
        type = equipmentBag[pick];
        equipmentBag[pick] = equipmentBag[--equipmentLeft];
    }
    return {id(type), name(type), "", currentDraftRarity};
}

namespace {
struct EquipmentPool {
    DraftCard cards[std::size(riftGear::perks) + std::size(riftGear::bombUpgrades) +
                    std::size(riftBuild::cards) + 2 * riftGear::slotCount];
    int count = 0;

    // A normal draft has one fixed rarity. Salvage can draw across the whole rack.
    EquipmentPool(std::optional<UpgradeRarity> rarity, bool specific, int exclude = -1) {
        using namespace riftGear;
        auto add = [&](DraftCard card) {
            if ((!rarity || card.rarity == *rarity) && card.upgradeId != exclude) cards[count++] = card;
        };
        for (const auto& card : perks) {
            if (specific && !card.item) continue;
            auto preview = rack.mods;
            if (improve(card,preview)) add({int(card.perk),card.title,card.effect,card.rarity});
        }
        if (level(Kind::Bomb)) for (const auto& card : bombUpgrades) add(card);
        for (const auto& build : riftBuild::cards)
            if (build.item && riftBuild::eligible(build)) add(build.draft);

        // Captures can level up in later drafts but are never dealt as new items.
        forEachComponent([&](const auto& component) {
            const auto type = component.type;
            if (!rarity || isCaptured(type))
                add({id(type), name(type), "", rarity ? *rarity : RollDraftRarity()});
        });
    }
};
}

static bool OfferEquipmentUpgrade(int index, bool specific, int exclude = -1) {
    EquipmentPool pool(currentDraftRarity, specific, exclude);
    if (!pool.count) return false;
    draftCards[index] = pool.cards[GetRandomValue(0,pool.count-1)];
    return true;
}

int DealEquipmentUpgrades(DraftCard* cards) {
    EquipmentPool pool(std::nullopt, false);
    const int count = std::min(CARD_DRAFT_COUNT, pool.count);
    for (int i = 0; i < count; ++i) {
        // Draw without replacement within a hand. The next hand starts fresh.
        const int index = GetRandomValue(0, pool.count-1);
        cards[i] = pool.cards[index];
        pool.cards[index] = pool.cards[--pool.count];
    }
    return count;
}

static void FillDraftCards() {
    repairIndex = classicRiftFight ? 3 : CARD_DRAFT_COUNT;
    currentDraftRarity = RollDraftRarity();

    const DraftCard* eligible[std::size(upgradePool) + std::size(riftGear::bombUpgrades) + std::size(riftBuild::cards)];
    int eligibleCount = 0;
    for (const auto& card : upgradePool) {
        if (card.rarity == currentDraftRarity && IsDraftUpgradeEligible(card.upgradeId))
            eligible[eligibleCount++] = &card;
    }
    if (!riftGear::rack.enabled && !classicRiftFight) {
        for (const auto& card : riftGear::bombUpgrades)
            if (card.rarity == currentDraftRarity && riftGear::canUpgradeBombs(card.upgradeId))
                eligible[eligibleCount++] = &card;
    } else if (riftGear::rack.enabled) {
        for (const auto& build : riftBuild::cards)
            if (!build.item && build.draft.rarity == currentDraftRarity && riftBuild::eligible(build))
                eligible[eligibleCount++] = &build.draft;
    }

    int picks = 0;
    const int regularCount = repairIndex - int(riftGear::rack.enabled);
    while (picks < regularCount && eligibleCount > 0) {
        int pickIdx = GetRandomValue(0, eligibleCount - 1);
        draftCards[picks++] = *eligible[pickIdx];

        eligible[pickIdx] = eligible[eligibleCount - 1];
        eligibleCount--;
    }

    if (riftGear::rack.enabled) {
        constexpr int right = CARD_DRAFT_COUNT - 1;
        const bool full = riftGear::rack.count == riftGear::slotCount;
        // Reserve the guaranteed upgrade first. If every special upgrade of
        // this rarity is capped, an owned item can still gain more levels.
        if (!full || !OfferEquipmentUpgrade(right,true)) draftCards[right] = NextEquipmentCard();
        // Protect two ordinary picks. The third can offer a different upgrade
        // for owned equipment or an improvement that applies across the rack.
        if (riftGear::rack.count && GetRandomValue(0,1))
            OfferEquipmentUpgrade(right-1,false,draftCards[right].upgradeId);
    }
    draftCards[repairIndex] = upgradePool[0];
}

void InitCardDraft() {
    riftGear::resetCaptures();
    riftGear::choice = {};
    draftOpen = false;
    equipmentLeft = 0;
    draftSelection = 0;
    nextDraftMilestone = SCRAP_PER_DRAFT;
}

void ResetCardDraftMilestone() {
    nextDraftMilestone = SCRAP_PER_DRAFT;
}

int GetNextDraftScrapTarget() {
    return nextDraftMilestone;
}

int GetNextUpgradeTotal() {
    const int spent = currentRun.totalScrap - currentRun.draftScrap;
    const int target = spent + nextDraftMilestone;
    // While choosing a card, preview the following target, including any overshoot.
    return draftOpen ? target + nextDraftMilestone + SCRAP_MILESTONE_STEP : target;
}

bool IsCardDraftOpen() {
    return draftOpen || riftGear::choice.open() || riftGear::captureOpen();
}

bool IsLegendaryDraftOpen() {
    return riftGear::captureOpen() || (draftOpen && currentDraftRarity == UpgradeRarity::LEGENDARY);
}

static void OpenDraft() {
    draftOpenedAt = GetTime();
    draftOpen = true;
    draftSelection = 0;
    lastCard = 0;
    game.cardDraftOpen = true;
    PlaySfx(IsLegendaryDraftOpen() ? SfxId::LEGENDARY_DRAFT_OPEN : SfxId::CARD_DRAFT_OPEN);
}

void OpenAcademyFusionDraft() {
    if (academy::lesson != academy::Engineering || IsCardDraftOpen() || game.gameOver) return;
    constexpr auto blades = riftGear::Kind::Blades;
    repairIndex = 1;
    currentDraftRarity = UpgradeRarity::COMMON;
    draftCards[0] = {riftGear::id(blades), riftGear::name(blades), "", currentDraftRarity};
    OpenDraft();
}

void CheckCardDraftTrigger() {
    if (IsCardDraftOpen() || game.gameOver) return;
    if (!enemiesOn || asteroidsMode) return;
    if (currentRun.draftScrap < nextDraftMilestone) return;

    if (academy::active()) {
        if (academy::lesson != academy::Salvage || academy::upgradeChosen) return;
        // The first common upgrades follow Full Repair in the normal pool.
        repairIndex = CARD_DRAFT_COUNT;
        currentDraftRarity = UpgradeRarity::COMMON;
        std::copy_n(upgradePool + 1, repairIndex - 1, draftCards);
        constexpr auto drones = riftGear::Kind::Repair;
        draftCards[repairIndex - 1] = {riftGear::id(drones), riftGear::name(drones), "", currentDraftRarity};
    } else {
        FillDraftCards();
        for (int i = 0; i <= repairIndex; ++i) {
            const auto& card = draftCards[i];
            LogPlaytestEvent("card_offered", GetUpgradeRarityName(card.rarity), card.title, card.upgradeId);
        }
    }
    OpenDraft();
}

static Rectangle GetDraftCardRect(int index) {
    constexpr int margin = 52, gap = 16;
    if (repairIndex == 1) return {(uiWidth - 340) / 2.f, 156, 340, 475};
    const float width = (uiWidth - 2 * margin - (repairIndex - 1) * gap) / float(repairIndex);
    if (index == repairIndex) return {margin, 653, uiWidth - 2 * margin, 68};
    return {margin + index * (width + gap), 156, width, 475};
}

static void FinishDraft() {
    game.cardDraftOpen = false;
    riftGear::openPendingCapture();
    // A large pickup or several pickups in one frame may fund another card.
    CheckCardDraftTrigger();
}

static void ConfirmDraftSelection() {
    const DraftCard& card = draftCards[draftSelection];
    // A level-up after "Keep separate" must not repeat the offer.
    const bool newItem = riftGear::isGear(card.upgradeId) && !riftGear::level(riftGear::kind(card.upgradeId));
    const bool applied = ApplyRunUpgrade(card.upgradeId, card.rarity);
    if (wingLeaderChallenge && applied && draftSelection != repairIndex && player.life > 0) {
        const float repair = player.maxHealth * WING_LEADER_UPGRADE_REPAIR;
        const float healed = fminf(repair, player.maxHealth - player.life);
        if (healed > 0) {
            player.life += healed;
            SpawnHealingText(player.position, healed);
            LogPlaytestEvent("repair", "upgrade_bonus", card.title, healed, repair);
        }
    }
    if (academy::lesson == academy::Salvage) academy::upgradeChosen = applied;
    // Engineering supplies the second component for free.
    if (academy::lesson != academy::Engineering) {
        if (campaign::raiderHuntActive()) currentRun.draftScrap = 0;
        else currentRun.draftScrap -= nextDraftMilestone;
        nextDraftMilestone += SCRAP_MILESTONE_STEP;
    }
    LogPlaytestEvent("card_chosen", GetUpgradeRarityName(card.rarity), card.title, card.upgradeId);
    PlaySfx(SfxId::UPGRADE_SELECT);
    TriggerEmpPulse(player.position);
    DestroyEnemyLasers();
    draftOpen = false;
    if (applied && newItem) {
        const auto recipe = riftGear::availableFusion(riftGear::kind(card.upgradeId));
        if (riftGear::validFusion(recipe)) {
            riftGear::choice = {recipe};
            LogPlaytestEvent("fusion_offered", riftGear::name(recipe), card.title, riftGear::rack.count);
            return;
        }
    }
    FinishDraft();
}

void UpdateCardDraft() {
    if (riftGear::choice.open()) {
        riftGear::updateFusionChoice();
        if (!riftGear::choice.open()) FinishDraft();
        return;
    }
    if (riftGear::captureOpen()) return riftGear::updateCapture();
    if (!draftOpen || GetTime() - draftOpenedAt < DRAFT_ENTRANCE_SECONDS) return;
    const int previousSelection = draftSelection;

    if (draftSelection != repairIndex) {
        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT))
            draftSelection = (draftSelection + repairIndex - 1) % repairIndex;
        if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
            draftSelection = (draftSelection + 1) % repairIndex;
        lastCard = draftSelection;
        if (!academy::active() && (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN)))
            draftSelection = repairIndex;
    } else if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_UP)) {
        draftSelection = lastCard;
    }
    if (draftSelection != previousSelection) {
        PlaySfx(IsLegendaryDraftOpen() ? SfxId::LEGENDARY_DRAFT_MOVE : SfxId::CARD_DRAFT_MOVE);
    }
    const int choiceCount = repairIndex + int(!academy::active());
    for (int i = 0; i < choiceCount; i++) {
        if (IsKeyPressed(KEY_ONE + i)) {
            draftSelection = i;
            ConfirmDraftSelection();
            return;
        }
    }
    if (ConfirmPressed()) {
        ConfirmDraftSelection();
        return;
    }

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return;
    const Vector2 mouse = Vector2Scale(GetMousePosition(), 1.0f / uiScale);
    for (int i = 0; i < choiceCount; i++) {
        if (!CheckCollisionPointRec(mouse, GetDraftCardRect(i))) continue;
        draftSelection = i;
        ConfirmDraftSelection();
        return;
    }
}

enum class StatUnit { Bonus, Count, Seconds, Factor, Toggle };

struct DraftStat {
    const char* name;
    float value;
    StatUnit unit = StatUnit::Bonus;
};

static DraftStat PrimaryStat(int id, const RunModifiers& m, bool after) {
    switch (id) {
        case 1: case 26: return {"Laser damage", 100 * (fmaxf(0.25f, m.laserDamageMult * m.laserDamagePenaltyMult) - 1)};
        case 2: case 17: case 25: case 27: return {"Collision damage", 100 * (m.meleeDamageMult * m.collisionDamageMult - 1)};
        case 3: return {"Melee damage reduction", 100 * (1 - m.allDamageTakenMult * (1 - m.meleeDamageReduction) * m.meleeDamageTakenMult)};
        case 4: return {"Laser damage reduction", 100 * (1 - m.allDamageTakenMult * (1 - m.laserDamageReduction))};
        case 5: case 15: return {"Shot cooldown", 100 * (fmaxf(0.45f, m.cooldownMult) - 1)};
        case 6: return {"Ship speed", 100 * (m.speedMult * m.speedPenaltyMult - 1)};
        case 7: case 19: case 23: case 28: return {"Scrap gained", 100 * (m.scrapMult - 1)};
        case 8: return {"Pickup range", 100 * (RunPickupScale(m) - 1)};
        case 9: case 24: case 29: return {"Max hull", RunMaxHealth(m), StatUnit::Count};
        case 10: return {"Tailshot damage", m.tailshotMult, StatUnit::Factor};
        case 11: {
            const float base = player.ship.maxBoost - runMods.maxBoostBonus;
            return {"Max boost", base > 0 ? 100 * m.maxBoostBonus / base : 0};
        }
        case 12: case 16: return {"Pickup healing", 100 * (m.healthPickupMult - 1)};
        case 13: case 21: case 30: return {"Reflect chance", 100 * fminf(0.75f, m.reflectChance)};
        case 18: return {"Double tailshot drops", float(m.rearGunner), StatUnit::Toggle};
        case 20: return {"Boost stall", fmaxf(0.5f, 2.5f - m.boostStallReduction), StatUnit::Seconds};
        case 22: return {"Boost regeneration", 100 * (m.boostRegenMult - 1)};
        case 31: return {"Turret interval", m.passiveLaserInterval, StatUnit::Seconds};
        case UPGRADE_BRAKE_BARRAGE: return {"Fire rate while braking", m.brakeBarrage ? 75.f : 50.f};
        case UPGRADE_RANGE_OPTICS: case UPGRADE_RANGE_LENS: case UPGRADE_RANGE_ARRAY: case UPGRADE_RANGE_HORIZON:
            return {"Laser range", 100 * (m.laserRangeMult - 1)};
        case UPGRADE_BOMB_RACK: case UPGRADE_BOMB_BAY:
            return {"Bomb capacity", float(GetBombCapacity() + (after ? (id == UPGRADE_BOMB_RACK ? 1 : 2) : 0)), StatUnit::Count};
        case UPGRADE_BLAST_LINING: case UPGRADE_BLAST_SHIELDING: case UPGRADE_SIEGE_PAYLOAD:
            return {"Bomb damage", 100 * (m.blastDamageMult - 1)};
        case UPGRADE_COMPOSITE_PLATING: case UPGRADE_ADAPTIVE_ARMOUR:
            return {"Damage taken", 100 * (m.allDamageTakenMult - 1)};
        default: return {"", 0};
    }
}

static void FormatStat(char (&out)[32], DraftStat stat) {
    if (stat.unit == StatUnit::Toggle || (stat.unit == StatUnit::Seconds && stat.value == 0)) {
        snprintf(out, sizeof(out), "%s", stat.value ? "On" : "Off");
        return;
    }
    const float value = roundf(stat.value * 100) / 100;
    const char* suffix = stat.unit == StatUnit::Bonus ? "%" : stat.unit == StatUnit::Factor ? "x" : stat.unit == StatUnit::Seconds ? "s" : "";
    const int digits = value == roundf(value) ? 0 : (fabsf(value * 10 - roundf(value * 10)) < 0.001f ? 1 : 2);
    snprintf(out, sizeof(out), "%s%.*f%s", stat.unit == StatUnit::Bonus && value > 0 ? "+" : "", digits, value, suffix);
}

static constexpr Color cardInk{241, 242, 235, 255}, quietInk{180, 199, 211, 255},
    gainInk{132, 235, 212, 255}, focusInk{247, 190, 105, 255};

static void Panel(Rectangle r, bool selected) {
    DrawRectangleRounded(r, 0.06f, 8, selected ? Color{28, 44, 55, 255} : Color{18, 32, 44, 255});
    DrawRectangleRoundedLinesEx(r, 0.06f, 8, selected ? 3 : 1, selected ? focusInk : Color{82, 103, 118, 255});
}

static void FitText(const char* text, int x, int y, int size, int width, Color color) {
    while (size > 10 && ArcadeWidth(text, size) > width) --size;
    DrawArcadeText(text, x, y, size, color);
}

static void DrawStatChange(DraftStat current, DraftStat next, int x, int y, int w) {
    DrawLine(x, y + 374, x + w, y + 374, {66, 85, 98, 255});
    DrawArcadeText("CURRENT", x, y + 391, 15, quietInk);
    const int right = x + w * 55 / 100;
    DrawArcadeText("AFTER PICK", right, y + 391, 15, quietInk);
    char before[32], after[32];
    FormatStat(before, current);
    FormatStat(after, next);
    FitText(before, x, y + 419, 29, w * 42 / 100, cardInk);
    DrawArcadeText("→", x + w * 44 / 100, y + 420, 24, quietInk);
    FitText(after, right, y + 419, 29, w * 45 / 100, gainInk);
}

static DraftStat EquipmentStat(const riftGear::PerkCard& card, const riftGear::Modifiers& m) {
    using namespace riftGear;
    const auto value = [&](float amount, StatUnit unit = StatUnit::Count) {
        return DraftStat{card.effect, amount, unit};
    };
    switch (card.perk) {
        case Perk::Edges: return value(GetEffectiveBladeDamage(bladeDamage(level(Kind::Blades),m)));
        case Perk::GravityCycle: case Perk::MineCycle:
        case Perk::MissileCycle: case Perk::DecoyCycle: case Perk::SniperCycle: case Perk::PhaseCycle: case Perk::Deployment:
        case Perk::ShieldSpeed: case Perk::Recall: case Perk::RepairSpeed: {
            auto type=*card.item;
            if (type==Kind::Missiles && fused(Fusion::CarrierGroup)) return value(carrierSalvoDelay(m), StatUnit::Seconds);
            if (type==Kind::Blades && fused(Fusion::Juggernaut)) type=Kind::Shield;
            if (type==Kind::Mines && fused(Fusion::SingularityMine)) type=Kind::Gravity;
            return value(cooldown(type,m), StatUnit::Seconds);
        }
        case Perk::DecoyRange: return value(decoyRange(m));
        case Perk::MissileRange: return value(missileRange(m));
        case Perk::GravityRange: return value(gravityRange(m));
        case Perk::MineBlast: return value(fused(Fusion::SingularityMine) ? singularityBlast(m) : mineBlast(m));
        case Perk::MinePower: return value(fused(Fusion::SingularityMine)
            ? singularityDamage(level(Kind::Mines),m) : mineDamage(level(Kind::Mines),m));
        case Perk::StickyFlames: return value(m.stickyFlames ? stickyDuration : 0.f,StatUnit::Seconds);
        case Perk::HotFuel: return value(fused(Fusion::SolarEngine)
            ? solarDamage(level(Kind::Flame),m) : flameDamage(level(Kind::Flame),m));
        case Perk::WideNozzles: return value(2*(fused(Fusion::SolarEngine)
            ? solarRadius(flameLifetime(m),m) : flameRadius(m)));
        case Perk::SlowBurn: return value(flameLifetime(m),StatUnit::Seconds);
        case Perk::Warheads: return value(missileDamage(level(Kind::Missiles),m));
        case Perk::MissilePods: return fused(Fusion::CarrierGroup)
            ? value(carrierSalvoDelay(m),StatUnit::Seconds) : value(missileCount(m));
        case Perk::OverdriveTank: return value(overdriveCapacity(m),StatUnit::Bonus);
        case Perk::OverdriveDodge: return value(overdriveDistance(m));
        case Perk::OverdriveThrust: return value(overdriveGain(m)*.01f,StatUnit::Factor);
        case Perk::GravityTime: case Perk::DecoyTime: case Perk::BladeTime: case Perk::ShieldTime: case Perk::ScrapTime:
            return value(duration(*card.item,level(*card.item),m), StatUnit::Seconds);
        case Perk::ExtraBlade: return value(bladeCount(m) + (fused(Fusion::Juggernaut) ? 2 : 0));
        case Perk::Orbit: return value(m.orbit);
        case Perk::Bloodthirsty: return value(m.bloodthirsty, StatUnit::Toggle);
        case Perk::Repairs: return value(repairAmount(level(Kind::Repair),m));
        case Perk::ExtraDrone: return value(repairDroneCount(m));
        case Perk::Conversion: return value(m.conversion, StatUnit::Toggle);
        case Perk::Reconstruction: return value(m.reconstruction, StatUnit::Toggle);
        case Perk::Ram: return value(m.ramPercent, StatUnit::Bonus);
        case Perk::Thrusters: return value(scrapSpeed(m));
        case Perk::PickupDrone: return value(m.pickupDrone, StatUnit::Toggle);
        case Perk::Winch: return value(scrapReach(m));
        case Perk::Recharge: return value(-m.allCooldown, StatUnit::Bonus);
        case Perk::Operation: return value(m.durationPercent, StatUnit::Bonus);
        case Perk::PhaseWindow: return value(duration(Kind::Phase,level(Kind::Phase),m), StatUnit::Seconds);
        case Perk::PhaseFire: return value(m.phaseFirePercent, StatUnit::Bonus);
        case Perk::SniperCharge: return value(fused(Fusion::RailCannon)
            ? railDamage(level(Kind::Sniper),level(Kind::Plasma),m) : sniperDamage(level(Kind::Sniper),m));
        case Perk::SniperPierce: return value(fused(Fusion::RailCannon) ? railPenetration(m) : 1 + int(m.sniperPierce));
        case Perk::SniperRefund: return value(m.sniperKillRefund ? sniperKillRefundSeconds : 0.f, StatUnit::Seconds);
        case Perk::Overclock: return value(m.overclock, StatUnit::Toggle);
    }
    return {};
}

static void DrawEquipmentUpgrade(const riftGear::PerkCard& card, int x, int y, int w) {
    using namespace riftGear;
    const auto& current = rack.mods;
    auto next = current;
    improve(card,next);
    const char* badge = "GEAR UPGRADE";
    DrawArcadeText(badge, x + w - ArcadeWidth(badge,15), y + 15, 15, gainInk);
    const char* amount = card.amount;
    if (card.item && next.faster != current.faster)
        amount = TextFormat("-%d%%", reduction(*card.item,next)-reduction(*card.item,current));
    const auto slot = card.item ? slotFor(*card.item) : rack.count;
    const auto fusion = slot < rack.count ? rack.slots[slot].fusion : Fusion::None;
    const char* effect = card.effect;
    const char* detail = card.detail;
    if (card.perk == Perk::StickyFlames && fusion == Fusion::SolarEngine) detail = "Your own exhaust is harmless";
    if (card.perk == Perk::WideNozzles && fusion == Fusion::SolarEngine) {
        effect = "Peak trail width";
        detail = "Includes Solar Engine expansion";
        amount = TextFormat("+%.1f m",2*(solarRadius(flameLifetime(next),next)-solarRadius(flameLifetime(current),current)));
    }
    if (card.perk == Perk::SniperPierce && fusion == Fusion::RailCannon)
        detail = "Pierce up to five ships per charge";
    if (fusion == Fusion::CarrierGroup && (card.perk == Perk::MissileCycle || card.perk == Perk::MissilePods)) {
        effect = "Time between missile pairs";
        if (card.perk == Perk::MissilePods) {
            amount = TextFormat("-%.2fs",carrierSalvoDelay(current)-carrierSalvoDelay(next));
            detail = "Both escorts reload more quickly";
        }
    }
    if ((card.perk == Perk::MineCycle && fusion == Fusion::SingularityMine) ||
        (card.perk == Perk::Deployment && fusion == Fusion::Juggernaut)) effect = "Fusion cooldown";
    if (card.perk == Perk::MineBlast && fusion == Fusion::SingularityMine) {
        effect = "Implosion radius";
        detail = "Includes the Singularity Mine bonus";
        amount = TextFormat("+%.0f m",singularityBlast(next)-singularityBlast(current));
    }
    FitText(amount, x, y + 220, 46, w, gainInk);
    FitText(effect, x, y + 275, 22, w, cardInk);
    FitText(slot < rack.count ? name(rack.slots[slot]) : "Shared upgrade", x, y + 310, 17, w, gainInk);
    FitText(detail, x, y + 338, 17, w, quietInk);
    DrawStatChange(EquipmentStat(card,current),EquipmentStat(card,next),x,y,w);
}

static void DrawEquipmentDetails(const DraftCard& card, int x, int y, int w) {
    using namespace riftGear;
    const auto type = kind(card.upgradeId);
    const int before = level(type), after = before + int(card.rarity) + 1;
    const auto slot = slotFor(type);
    const auto fusion = slot < rack.count ? rack.slots[slot].fusion : Fusion::None;
    const char* badge = before ? "GEAR UPGRADE" : rack.count == slotCount - 1 ? "LAST SLOT" : "EQUIPMENT";
    DrawArcadeText(badge, x + w - ArcadeWidth(badge,15), y + 15, 15, gainInk);
    FitText(before ? TextFormat("Lv %d → %d", before, after) : TextFormat("Level %d", after),
            x, y + 220, 43, w, gainInk);
    const char* effect = "";
    const char* detail = "";
    const char* timing = nullptr;
    switch (type) {
        case Kind::Blades:
            effect = "Cut ships and asteroids";
            if (fusion == Fusion::Juggernaut)
                timing = TextFormat("%.3gs → %.3gs after a ram",duration(type,before),duration(type,after));
            detail = before ? TextFormat("%.1f → %.1f melee damage",
                                        GetEffectiveBladeDamage(bladeDamage(before)),
                                        GetEffectiveBladeDamage(bladeDamage(after)))
                            : TextFormat("%.1f melee damage per hit", GetEffectiveBladeDamage(bladeDamage(after)));
            break;
        case Kind::Shield:
            effect = "Block collision damage";
            detail = fusion == Fusion::Juggernaut ? "Shielded impacts release the blades" : "Lasers and blasts still hurt";
            break;
        case Kind::Scrap:
            effect = rack.mods.pickupDrone ? "Collect scrap, repairs and bombs" : "Collect distant scrap";
            detail = fusion == Fusion::SalvageBay ? "Collected scrap repairs your hull" : "Uses your pickup bonuses";
            break;
        case Kind::Repair:
            effect = before ? TextFormat("Restore %d → %d hull HP", repairAmount(before), repairAmount(after))
                            : TextFormat("Restore %d hull HP", repairAmount(after));
            detail = TextFormat("Every %.3gs in flight",cooldown(type));
            timing = fusion == Fusion::None ? "Uses one equipment slot" : "Automatic repair cycle";
            break;
        case Kind::Bomb: {
            const int extra = bombCapacityGain(after-before);
            if (fusion == Fusion::TrojanBeacon) {
                effect = "Stronger beacon explosion";
                const auto mult = [](int n) { return trojanPower(n,runMods.salvagedPayload); };
                detail = TextFormat("%.2f× → %.2f× blast power",mult(GetBombCapacity()),mult(GetBombCapacity()+extra));
                timing = "Detonates when the signal ends";
            } else {
                effect = "Drop bombs behind you";
                timing = "Collect bomb pickups to refill";
                detail = before ? TextFormat("Capacity %d → %d  ·  +%d ammo",GetBombCapacity(),GetBombCapacity()+extra,extra)
                                : TextFormat("Starts loaded  ·  %d/%d bombs",extra,extra);
            }
            break;
        }
        case Kind::Interceptors:
            effect = "Call in two reinforcements";
            detail = fusion == Fusion::CarrierGroup ? "Each escort fires guided missile pairs" : "Enter from above and fly attack runs";
            break;
        case Kind::Plasma:
            if (fusion == Fusion::RailCannon) {
                effect = "Increase beam and rail damage";
                detail = TextFormat("%.0f → %.0f rail damage",railDamage(level(Kind::Sniper),before),railDamage(level(Kind::Sniper),after));
            } else {
                effect = player.ship.hasLasers ? "Replace main guns with a short beam" : "Install a short plasma beam";
                detail = "Pierces fighters · Uses laser upgrades";
            }
            timing = TextFormat("%.0f%% of normal laser damage",100.f * plasmaDamageMultiplier(after));
            break;
        case Kind::Gravity:
            effect = "Pull fighters into a well behind you";
            detail = TextFormat("%.0f m radius · Bosses resist the pull",gravityRange());
            break;
        case Kind::Mines:
            if (fusion == Fusion::SingularityMine) {
                effect = "Stronger implosion";
                detail = TextFormat("%.1f → %.1f blast damage",singularityDamage(before),singularityDamage(after));
                timing = TextFormat("%.0f m blast · %.3gs recharge",singularityBlast(),cooldown(Kind::Gravity));
            } else {
                effect = "Drop 3 mines behind you for 10s";
                detail = TextFormat("%.1f damage each · %.0f m blast",mineDamage(after),mineBlast());
            }
            break;
        case Kind::Flame:
            if (fusion == Fusion::SolarEngine) {
                effect = "Widening fire trail on boost";
                detail = TextFormat("%.1f damage per 0.25s · Safe for you",solarDamage(after));
                timing = TextFormat("%.1fs trail · Up to %.0f m wide",flameLifetime(),2*solarRadius(flameLifetime()));
            } else {
                effect = "Leave a fire trail while boosting";
                detail = TextFormat("%.1f damage per 0.25s · Burns you too",flameDamage(after));
                timing = TextFormat("%.1fs trail · %.0f m wide",flameLifetime(),2*flameRadius());
            }
            break;
        case Kind::Missiles:
            if (fusion == Fusion::CarrierGroup) {
                effect = TextFormat("Escort missiles · %d m radius",missileRange());
                timing = TextFormat("Two per escort every %.2fs",carrierSalvoDelay());
            } else effect = TextFormat("%d homing missiles · %d m radius",missileCount(),missileRange());
            detail = before ? TextFormat("%.1f → %.1f damage each",missileDamage(before),missileDamage(after))
                            : TextFormat("%.1f each · Split evenly across ships",missileDamage(after));
            break;
        case Kind::Overdrive:
            effect = TextFormat("%.3g× boost speed gain",overdriveGain()*.01f);
            detail = TextFormat("+%d%% capacity · %d m rolls and dodges",overdriveCapacity(),overdriveDistance());
            timing = after == 1 ? "Higher levels improve boost regeneration"
                                : TextFormat("+%.1f%% boost regeneration",100.f*overdriveRegen(after));
            break;
        case Kind::Decoy:
            effect = fusion == Fusion::TrojanBeacon ? "Detonate when the signal ends" : "Drop a beacon behind your ship";
            detail = TextFormat("Divert fighters within %.0f m",decoyRange());
            break;
        case Kind::Sniper:
            if (fusion == Fusion::RailCannon) {
                effect = TextFormat("%.1fs charge · Up to %d targets",railChargeSeconds,railPenetration());
                detail = TextFormat("%.0f → %.0f damage",railDamage(before,level(Kind::Plasma)),railDamage(after,level(Kind::Plasma)));
            } else {
                effect = "Instant beam across the arena";
                detail = before ? TextFormat("%d → %d damage",sniperDamage(before),sniperDamage(after))
                                : TextFormat("%d damage · Main guns stay equipped",sniperDamage(after));
            }
            break;
        case Kind::Phase: effect = "Pass through ships and asteroids"; detail = "Guns pause during Phase by default"; break;
        case Kind::Cloak: effect = "Evade lock and laser fire"; detail = "Rams and blasts still hurt"; break;
        case Kind::Siege: effect = "Block frontal lasers"; detail = "Release a shockwave on expiry"; break;
        case Kind::Swarm: effect = "Collect nearby scrap"; detail = "+25% scrap and temporary shields"; break;
        case Kind::Relay: effect = "Chain through 3 ships"; detail = "Strike every 0.6 seconds"; break;
        case Kind::Drive: effect = "+50% fire rate"; detail = "Deal double ram damage"; break;
        case Kind::Siphon: effect = "Drain a nearby ship"; detail = "Repair up to 2 HP every 0.5s"; break;
    }
    FitText(effect, x, y + 275, 22, w, cardInk);
    FitText(detail, x, y + 310, 17, w, quietInk);
    if (!timing) {
        if (instantWeapon(type)) timing = TextFormat("%.3gs recharge",cooldown(type));
        else if (before) timing = TextFormat("%.3gs → %.3gs  ·  %.3gs recharge",duration(type,before),duration(type,after),cooldown(type));
        else timing = TextFormat("%.3gs active  ·  %.3gs recharge",duration(type,after),cooldown(type));
    }
    FitText(timing, x, y + 338, 17, w, quietInk);
    DrawLine(x, y + 374, x + w, y + 374, {66, 85, 98, 255});
    if (academy::lesson == academy::Engineering && type == Kind::Blades) {
        DrawArcadeText("COMBINES WITH", x, y + 391, 15, quietInk);
        FitText(name(Kind::Shield), x, y + 417, 26, w, gainInk);
        return;
    }
    if (fusion != Fusion::None) {
        DrawArcadeText("UPGRADES FUSION", x, y + 391, 15, quietInk);
        FitText(name(fusion), x, y + 417, 26, w, gainInk);
        return;
    }
    if (passive(type)) {
        DrawArcadeText("PASSIVE", x, y + 391, 15, quietInk);
        const char* action = type == Kind::Flame ? "On boost" : type == Kind::Overdrive ? "Always on"
                             : type == Kind::Plasma ? "Auto fire" : "Auto repair";
        FitText(action, x, y + 417, 26, w, cardInk);
        return;
    }
    DrawArcadeText("TAP IN FLIGHT", x, y + 391, 15, quietInk);
    FitText(TextFormat("Button %s  /  Key %s",buttonLabel(type),keyboardLabel(type)), x, y + 417, 26, w, cardInk);
}

void DrawDraftCard(const DraftCard& card, Rectangle r, bool selected) {
    const int x = int(r.x) + 17, y = int(r.y), w = int(r.width) - 34;
    const Color accent = GetUpgradeRarityColor(card.rarity);
    Panel(r, selected);
    DrawArcadeText(GetUpgradeRarityName(card.rarity), x, y + 14, 17, accent);
    const bool equipment = riftGear::isGear(card.upgradeId);
    const auto* perk = riftGear::perkCard(card.upgradeId);
    const auto* build = riftBuild::find(card.upgradeId);
    const bool customIcon = equipment || perk || build;
    const Texture2D art = customIcon ? Texture2D{} : StyledDraftCardTexture(card.upgradeId);
    Vector2 center{r.x + r.width / 2, r.y + 103};
    if (art.id) {
        Rectangle crop{art.width * 0.19f, art.height * 0.19f, art.width * 0.62f, art.height * 0.44f};
        DrawTexturePro(art, crop, {center.x - 62, center.y - 62, 124, 124}, {}, 0, WHITE);
    } else {
        DrawUpgradeIcon(card.upgradeId, center, customIcon ? 94 : 85, accent);
    }
    FitText(card.title, x, y + 176, 29, w, cardInk);
    if (build) {
        const char* badge = build->item ? "GEAR UPGRADE" : "BUILD CARD";
        DrawArcadeText(badge, x + w - ArcadeWidth(badge,15), y + 15, 15, gainInk);
        FitText(build->amount, x, y + 220, 46, w, gainInk);
        FitText(card.description, x, y + 275, 22, w, cardInk);
        FitText(build->detail, x, y + 310, 17, w, gainInk);
        FitText(build->limit, x, y + 338, 17, w, quietInk);
        DrawStatChange({"",0,StatUnit::Toggle},{"",1,StatUnit::Toggle},x,y,w);
        return;
    }
    if (perk) {
        DrawEquipmentUpgrade(*perk, x, y, w);
        return;
    }
    if (equipment) {
        DrawEquipmentDetails(card, x, y, w);
        return;
    }
    if (riftGear::rack.enabled && riftGear::bombUpgrade(card.upgradeId)) {
        const char* badge = "BOMB BAY UPGRADE";
        DrawArcadeText(badge, x + w - ArcadeWidth(badge,14), y + 15, 14, gainInk);
    }
    const auto current = PrimaryStat(card.upgradeId, runMods, false);
    const auto next = PrimaryStat(card.upgradeId, PreviewRunUpgrade(card.upgradeId), true);
    char headline[32]{};
    const char* detail = strpbrk(card.description, ",\n");
    if (detail) { ++detail; while (*detail == ' ') ++detail; }
    if (card.upgradeId == 16) snprintf(headline, sizeof(headline), "+100%%");
    else if (card.upgradeId == 18) snprintf(headline, sizeof(headline), "2x drops");
    else if (card.upgradeId == 31) snprintf(headline, sizeof(headline), "0.75s");
    else sscanf(card.description, "%31s", headline);
    FitText(headline, x, y + 220, 46, w, gainInk);
    FitText(current.name, x, y + 275, 22, w, cardInk);
    if (card.upgradeId == UPGRADE_BOMB_RACK || card.upgradeId == UPGRADE_BOMB_BAY)
        detail = riftGear::fused(riftGear::Fusion::TrojanBeacon) ? "Each slot adds 10% beacon blast power"
               : GetBombCapacity() ? "Also fills the new slots" : "Unlocks bombs and starts loaded";
    if (card.upgradeId == 18) detail = "Scrap and health from tailshot kills";
    if (card.upgradeId == 31) detail = "Fires a random laser";
    if (detail) FitText(detail, x, y + 311, 17, w, quietInk);
    if (const char* warning = GetUpgradeTradeOffWarning(card.upgradeId))
        FitText(warning, x, y + 338, 17, w, focusInk);
    DrawStatChange(current,next,x,y,w);
}

void DrawCardDraft() {
    if (riftGear::captureOpen()) return riftGear::drawCapture();
    if (!draftOpen) return;
    const float progress = Clamp(float((GetTime() - draftOpenedAt) / DRAFT_ENTRANCE_SECONDS), 0.0f, 1.0f);
    const float remaining = 1.0f - progress;
    const float shade = fminf(progress * 2.5f, 1.0f);
    DrawRectangle(0, 0, uiWidth, uiHeight, {6, 15, 23, static_cast<unsigned char>(242 * shade)});

    // A quick slide with a small overshoot before the choices settle.
    const float slideY = -uiHeight * remaining * remaining * (1.0f - 1.45f * progress);
    rlPushMatrix();
    rlTranslatef(0, slideY, 0);
    const bool engineering = academy::lesson == academy::Engineering;
    const char* heading = academy::active()
        ? TextFormat("FLIGHT ACADEMY   /   %s", academy::titles[academy::lesson])
        : TextFormat("%s DRAFT", GetUpgradeRarityName(currentDraftRarity));
    DrawArcadeText(heading, 52, 39, 20, GetUpgradeRarityColor(currentDraftRarity));
    DrawArcadeText(engineering ? "Fit Orbital Blades" : "Choose an upgrade", 50, 72, 45, cardInk);
    if (wingLeaderChallenge)
        DrawArcadeText(TextFormat("Upgrades repair %.0f%% of max hull", 100.f * WING_LEADER_UPGRADE_REPAIR),
                       52, 126, 17, gainInk);
    if (riftGear::rack.enabled) {
        const auto& gear = riftGear::rack;
        const char* slots = TextFormat("Equipment  %d / %d", gear.count, riftGear::slotCount);
        const int x = uiWidth - 52 - ArcadeWidth(slots, 20);
        DrawArcadeText(slots, x, 44, 20, gainInk);
        for (int i = 0; i < gear.count; ++i)
            DrawEquipmentSlotIcon(gear.slots[i], {float(x - 28 - 38*(gear.count-1-i)),54}, 28, gainInk);
    }
    for (int i = 0; i < repairIndex; ++i)
        DrawDraftCard(draftCards[i], GetDraftCardRect(i), i == draftSelection);
    if (academy::active()) {
        const char* tip = engineering
            ? "Orbital Blades can combine with your Impact Shield to form Juggernaut."
            : TextFormat("%d scrap earned this pick. In Rift Fight you can choose a full repair instead.", nextDraftMilestone);
        DrawArcadeText(tip, (uiWidth - ArcadeWidth(tip, 22)) / 2, 671, 22, gainInk);
        const char* controls = ArcadePad() >= 0
            ? (engineering ? PAD_SOUTH_TEXT "   Fit Orbital Blades" : "Left / Right   Browse cards      " PAD_SOUTH_TEXT "   Choose")
            : (engineering ? "Enter   Fit Orbital Blades" : "A / D   Browse cards      Enter   Choose");
        DrawArcadeText(controls, (uiWidth - ArcadeWidth(controls, 17)) / 2, 754, 17, quietInk);
        rlPopMatrix();
        return;
    }
    char total[16], target[16];
    FormatCreditsWithCommas(currentRun.totalScrap, total, sizeof(total));
    const int next = GetNextUpgradeTotal();
    FormatCreditsWithCommas(next, target, sizeof(target));
    const char* scrap = campaign::raiderHuntActive()
        ? TextFormat("Next upgrade in %d scrap", nextDraftMilestone + SCRAP_MILESTONE_STEP)
        : next <= currentRun.totalScrap
        ? TextFormat("%s scrap   ·   Next upgrade ready", total)
        : TextFormat("%s scrap   ·   Next upgrade at %s   (%d more)", total, target, next - currentRun.totalScrap);
    DrawArcadeText(scrap, uiWidth - 52 - ArcadeWidth(scrap, 20), 92, 20, quietInk);
    const auto r = GetDraftCardRect(repairIndex);
    Panel(r, draftSelection == repairIndex);
    DrawUpgradeIcon(0, {r.x + 35, r.y + 34}, 26, gainInk);
    DrawArcadeText("Full repair", int(r.x + 66), int(r.y + 20), 25, cardInk);
    const char* hull = TextFormat("Hull  %.0f → %.0f", player.life, GetEffectiveMaxHealth());
    DrawArcadeText(hull, int(r.x + r.width - 22) - ArcadeWidth(hull, 22), int(r.y + 22), 22, gainInk);
    const char* hint = ArcadePad() >= 0 ? "Left / Right   Browse cards      Down / Up   Repair / Cards      " PAD_SOUTH_TEXT "   Choose"
                                        : "A / D   Browse cards      S / W   Repair / Cards      Enter   Choose";
    DrawArcadeText(hint, (uiWidth - ArcadeWidth(hint, 17)) / 2, 754, 17, quietInk);
    rlPopMatrix();
}
