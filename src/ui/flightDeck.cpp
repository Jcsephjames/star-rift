#include "flightDeck.hpp"
#include "fusionDiscovery.hpp"
#include "campaignStyle.hpp"
#include "campaignProfile.hpp"
#include "arcadeInput.hpp"
#include "arcadeButtons.hpp"
#include "arcadeText.hpp"
#include "audio.hpp"
#include "globals.hpp"
#include "metaProgression.hpp"
#include "runHistory.hpp"
#include "ship.hpp"
#include "unlocks.hpp"
#include "rlgl.h"
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace {
constexpr int lastLight = MAX_SHIPS;
constexpr int furnace = MAX_SHIPS + 1;
constexpr float spacing = 11.0f;
constexpr Rectangle deckPanel{24, 22, 350, 70};
constexpr Rectangle backButton{37, 39, 36, 36};
constexpr Rectangle shipPanel{uiWidth / 2.0f - 288, uiHeight - 178.0f, 576, 146};
// Locked hulls keep their purchase action alongside the preview. Viewing
// a discovery is free, even on a hull the player hasn't bought.
constexpr Rectangle requisition{696,583,256,38};
// Keep the Shipyard actions beside the ship record, clear of the model and pad.
constexpr Rectangle yardPanel{uiWidth-296.f,shipPanel.y,272,shipPanel.height};
constexpr Rectangle yardFusions{yardPanel.x+10,yardPanel.y+10,yardPanel.width-20,42};
constexpr Rectangle yardConfirm{yardFusions.x,yardFusions.y+44,yardFusions.width,42};
constexpr Rectangle previousFaction{386,36,42,42}, nextFaction{438,36,42,42};
constexpr Rectangle previousShip{364,679,52,52}, nextShip{1024,679,52,52};
Rectangle fusionEntry(int hull, bool picker) {
    if (picker) return yardFusions;
    auto rect=fusion::DeckState::entry;
    if (!IsShipUnlocked(hull)) rect.x=488;
    return rect;
}
Camera3D bayCamera(float focus, FlightDeck::BayView view, float t) {
    // Hold the inspection camera steady so a component stays under the pointer.
    if (view==FlightDeck::BayView::Hangar || view==FlightDeck::BayView::Equipment) {
        const float x = -spacing*focus;
        // Leave room on both sides for the shop cards and the four slot controls.
        const float fov=view==FlightDeck::BayView::Equipment ? 46.f : 39.f;
        return {{x+6.2f,5.55f,-8.85f}, {x,1.25f,.55f}, {0,1,0}, fov, CAMERA_PERSPECTIVE};
    }
    const float x = -spacing*focus + .19f*sinf(t*.26f);
    const float aim = view==FlightDeck::BayView::Assignment ? 3.90f : 2.65f;
    return {{x+4.9f,4.8f,-10.6f}, {x+aim,1.48f,.55f}, {0,1,0}, 44, CAMERA_PERSPECTIVE};
}
Vector3 bayOrigin(int bay) { return {-spacing*bay,.75f,.70f}; }
struct Berth {
    const char *asset;
    const char *role;
    const char *log;
};
constexpr Berth ships[] = {
    {"cinder-kestrel", "Rescue interceptor", "The orange stripe marks the wing that carries the tow line."},
    {"boiler-lance", "Long-range escort", "Its twin booms once towed freighters out of the crossing."},
    {"soot-moth", "Picket fighter", "Radiator shutters open just wide enough to show the coals."},
    {"cinder-hauler", "Heavy bomber", "The pressure tanks still carry the foundry inspector's seal."},
    {"star-fighter", "Heavy interceptor", "Built around the convoy's last spare rail cannon."},
    {"quick-draft", "Dispatch courier", "Its pilot carried the evacuation order through the blockade."},
    {"black-draft", "Pursuit fighter", "Patrol crews call it the last shadow before the crossing."},
    {"rivet-sickle", "Slasher / boarding interceptor", "The Slasher hooks its blade under an escort's hull and turns."},
    {"iron-caravan", "Convoy gunship", "The oldest freight hauler took the first watch at the crossing."},
    {"shrike", "Light raider", "The ivory wing came from the first wreck its pilot ever stripped."},
    {"magpie", "Salvage tug", "The two grab arms share a single drum of braided tow cable."},
    {"jackdaw", "Interceptor", "The swept blades shield a canopy salvaged from a survey pod."},
    {"rook", "Heavy hauler", "Four engines haul two cargo pods armoured with scrap."},
    {"lifeline", "Rescue cutter", "Cross-thrusters let it cover an evacuation while keeping its nose on the threat."},
    {"last-light", "Evacuation carrier", "When the crossing went dark, the convoy steered for her beacon."},
    {"furnace", "Orbital foundry", "Every gun in the blockade bears a casting mark from this station."}};
static_assert(campaign::shrike.id==9 && campaign::magpie.id==10 &&
              campaign::jackdaw.id==11 && campaign::rook.id==12);
constexpr int decks[][7] = {{0, 1, 4, 5, 8, campaign::lifelineId, lastLight}, {2, 3, 6, 7, furnace},
                            {campaign::shrike.id, campaign::magpie.id, campaign::jackdaw.id, campaign::rook.id}};
constexpr int count[] = {7, 5, 4};
constexpr const char* deckNames[] = {"REBELLION RESCUE DEPOT", "IMPERIAL FOUNDRY", "OUTCASTS  /  BREAKERS' YARD"};
constexpr Color terminal = {11, 21, 21, 255}, paper = {225, 231, 215, 255}, muted = {160, 180, 169, 255};
Color lamp(int faction) {
    if (faction == int(campaign::Faction::Outcasts)) return campaign::styleFor(campaign::Faction::Outcasts).accent;
    return faction ? Color{249, 156, 73, 255} : Color{144, 229, 160, 255};
}

void yardAction(Rectangle row, const char* key, const char* action, Color accent, float press=0) {
    const bool pad = ArcadePad() >= 0;
    const float hot = key && arcadeButtons::hovered(row) ? 1.f : press;
    if (hot>0) DrawRectangleRounded(row,.22f,5,Fade(accent,.18f*hot));
    const int cy=int(row.y+row.height/2), cx=int(row.x)+33;
    if (key) {
        if (pad) DrawCircle(cx,cy,11,accent);
        else DrawRectangleRounded({float(cx-25),float(cy-11),50,22},.28f,4,accent);
        DrawArcadeText(key,cx-ArcadeWidth(key,13)/2,cy-7,13,terminal);
    }
    DrawArcadeText(action,int(row.x)+(pad?56:72),cy-7,14,key?paper:muted);
}

int Tier(int id) {
    if (id >= MAX_SHIPS) return 5;
    const int cost = GetShipCreditCost(id);
    if (cost == 0) return 1;
    if (cost <= 3000) return 2;
    return cost <= 6000 ? 3 : 4;
}
Camera3D arcadeCamera(int faction, float rail) {
    const int nearSlot = int(rail);
    const int farSlot = std::min(nearSlot + 1, count[faction] - 1);
    const float height = .35f * ((1 - (rail - nearSlot)) * Tier(decks[faction][nearSlot]) +
                                 (rail - nearSlot) * Tier(decks[faction][farSlot]));
    const float x = -spacing * rail;
    Camera3D camera = {
        {x + 4.95f, height + 5.7f, -10.1f}, {x - 1.2f, height + .35f, .65f}, {0, 1, 0}, 48, CAMERA_PERSPECTIVE};
    // Raise the inspection angle as the taller spherical foundry comes into view.
    if (decks[faction][farSlot] == furnace) {
        const float approach = nearSlot == farSlot ? 1.0f : rail - nearSlot;
        camera.target.y += 1.15f * approach;
    }
    return camera;
}

// Use the same placement for rendering, picking triangles and projecting upgrade pins.
Matrix shipPlacement(Camera3D camera, Vector3 base, const ShipInspection& pose, int id) {
    const float scale = id >= MAX_SHIPS ? 1.10f : 1.f;
    const float pivot = id == furnace ? 2.05f : .85f;
    Vector3 centre = Vector3Add(base,{0,scale*pivot,0});
    const auto right = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(camera.target,camera.position),camera.up));
    // Bring the tilted model toward the eye along its sightline to clear the pad
    // without moving its centre on screen. The spherical Furnace already clears it.
    const float tilt = id == furnace ? 0 : std::abs(std::sin(pose.pitch));
    centre = Vector3Lerp(centre,camera.position,.27f*tilt);
    const float size = scale*(1-.44f*tilt);
    Matrix m = MatrixTranslate(0,-pivot,0);
    m = MatrixMultiply(m,MatrixRotateY(pose.yaw));
    m = MatrixMultiply(m,MatrixRotate(right,pose.pitch));
    m = MatrixMultiply(m,MatrixScale(size,size,size));
    return MatrixMultiply(m,MatrixTranslate(centre.x,centre.y,centre.z));
}

bool hitShip(const Model& model, Camera3D camera, Vector2 mouse, Matrix placement) {
    const auto ray = GetScreenToWorldRayEx(mouse,camera,uiWidth,uiHeight);
    const Matrix world = MatrixMultiply(model.transform,placement);
    for (int i=0; i<model.meshCount; ++i)
        if (GetRayCollisionMesh(ray,model.meshes[i],world).hit) return true;
    return false;
}

void drawShip(Model model, Matrix placement, Color tint) {
    model.transform = MatrixMultiply(model.transform,placement);
    DrawModel(model,{},1,tint);
}

void Box(float x, float y, float z, float w, float h, float d, Color c) { DrawCube({x, y, z}, w, h, d, c); }

// Locate each fitting on the actual GLB once at load. +Y is up, -Z is the
// nose. Search inwards on split hulls where the first ray may miss the ship.
Vector3 socketOnHull(const Model& model, BoundingBox bounds, float across, float aft,
                     std::initializer_list<Vector3> occupied={}) {
    const auto span=Vector3Subtract(bounds.max,bounds.min);
    const float edge=occupied.size()>=2 ? (across>.5f ? .94f : .06f) : .5f;
    for (float z : {aft,.35f,.5f,.72f,.65f}) {
        for (float x : {across,.5f,.25f,.75f,.38f,.62f,edge}) {
            const Ray ray{{bounds.min.x+x*span.x,bounds.max.y+1,bounds.min.z+z*span.z},{0,-1,0}};
            if (std::any_of(occupied.begin(),occupied.end(),[&](Vector3 p) {
                // Any slot can carry a wide shield base or a long forward barrel.
                const Vector2 d{ray.position.x-p.x,ray.position.z-p.z};
                return Vector2LengthSqr(d)<.74f*.74f || (std::abs(d.x)<.5f && std::abs(d.y)<1.34f);
            })) continue;
            RayCollision closest{};
            for (int i=0;i<model.meshCount;++i) {
                const auto hit=GetRayCollisionMesh(ray,model.meshes[i],model.transform);
                if (hit.hit && (!closest.hit || hit.distance<closest.distance)) closest=hit;
            }
            if (closest.hit) return closest.point;
        }
    }
    return {bounds.min.x+.5f*span.x,bounds.max.y,bounds.min.z+aft*span.z};
}

constexpr Color repairLight{107,255,194,255}, repairTrim{20,125,104,255}, ivory{248,235,199,255};

void drawRepairDrones(float roof,float t) {
    constexpr int count=campaign::ShipSystems::dronesPerShip;
    constexpr Color graphite{29,44,49,255}, brass{203,144,72,255}, bronze{127,77,42,255};
    for (int i=0;i<count;++i) {
        // Keep the flight path in hull space so the entire formation tilts with inspection.
        const float angle=2*PI*i/count;
        const float bob=sinf(2.4f*t+angle);
        rlPushMatrix();
        rlRotatef(26*t+angle*RAD2DEG,0,1,0);
        rlTranslatef(0,roof+.48f+.12f*bob,2.85f+.1f*sinf(t+angle));
        rlRotatef(-32,0,1,0);
        rlRotatef(6*bob,0,0,1);
        // Faceted shell, recessed optical sensor and medical marking.
        DrawCylinder({0,-.09f,0},.185f,.13f,.12f,8,graphite);
        DrawCylinder({0,.03f,0},.19f,.185f,.025f,8,repairTrim);
        DrawCylinder({0,.055f,0},.144f,.19f,.065f,8,ivory);
        Box(0,-.007f,-.17f,.17f,.095f,.065f,graphite);
        Box(0,-.007f,-.205f,.11f,.05f,.02f,repairLight);
        Box(0,-.005f,.168f,.15f,.04f,.024f,brass);
        Box(0,.128f,0,.20f,.016f,.06f,repairTrim);
        Box(0,.128f,0,.06f,.016f,.20f,repairTrim);
        for (float side : {-1.f,1.f}) {
            const float x=.212f*side;
            DrawCylinder({x,-.085f,0},.084f,.068f,.145f,6,brass);
            DrawCylinder({x,-.073f,0},.078f,.078f,.035f,6,bronze);
            DrawCylinder({x,.06f,0},.05f,.085f,.035f,6,graphite);
            DrawCylinder({x,-.17f-.022f*bob,0},.053f,.015f,.085f+.022f*bob,6,repairLight);
        }
        rlPopMatrix();
    }
}

void drawModule(campaign::Module module) {
    constexpr Color casing{44,58,65,255}, bevel{124,145,151,255}, band{239,157,66,255};
    if (module==campaign::Module::Laser) {
        // The forward barrel needs to clear a cockpit even in an aft slot.
        DrawCylinder({0,-.08f,0},.22f,.29f,.24f,8,casing);
        DrawCylinder({0,.16f,0},.22f,.22f,.045f,8,bevel);
        rlTranslatef(0,.31f,0);
        Box(0,0,0,.36f,.27f,.53f,casing);
        Box(0,.15f,0,.29f,.07f,.47f,bevel);
        for (int i=-1;i<=1;++i) Box(0,.19f,.12f*i,.23f,.03f,.044f,i ? casing : band);
        DrawCylinderEx({0,.06f,-.24f},{0,.06f,-.96f},.128f,.083f,8,casing);
        DrawCylinderEx({0,.06f,-.34f},{0,.06f,-.72f},.134f,.102f,8,bevel);
        DrawCylinderEx({0,.06f,-.77f},{0,.06f,-.86f},.108f,.108f,8,band);
        DrawCylinderEx({0,.06f,-.96f},{0,.06f,-.98f},.061f,.061f,8,{255,97,80,255});
    } else if (module==campaign::Module::Shield) {
        DrawCylinder({0,-.12f,0},.35f,.29f,.19f,8,casing);
        DrawCylinder({0,.07f,0},.3f,.35f,.065f,8,bevel);
        DrawCylinder({0,.135f,0},.26f,.26f,.04f,12,{39,130,189,255});
        DrawCylinder({0,.175f,0},.18f,.23f,.08f,12,campaign::ice);
        DrawCylinder({0,.255f,0},.115f,.115f,.016f,12,WHITE);
    } else if (module==campaign::Module::Drones) {
        // A docking cradle marks the slot while its drones are aloft.
        Box(0,.035f,0,.49f,.21f,.49f,casing);
        Box(0,.16f,0,.39f,.05f,.39f,ivory);
        Box(0,.195f,0,.28f,.02f,.09f,repairTrim);
        Box(0,.195f,0,.09f,.02f,.28f,repairTrim);
        for (float x : {-.15f,-.05f,.05f,.15f}) Box(x,.06f,-.25f,.06f,.04f,.02f,repairLight);
    } else {
        DrawCylinder({0,-.035f,0},.28f,.32f,.21f,8,casing);
        DrawCylinder({0,.09f,0},.25f,.28f,.06f,8,bevel);
        if (module==campaign::Module::Tractor) {
            // A pair of amber induction forks around a bright collector.
            Box(0,.19f,.08f,.5f,.18f,.29f,casing);
            for (float side : {-1.f,1.f}) {
                Box(side*.19f,.25f,-.14f,.105f,.19f,.48f,band);
                Box(side*.19f,.25f,-.36f,.12f,.21f,.11f,bevel);
                Box(side*.16f,.25f,-.425f,.135f,.12f,.04f,campaign::amber);
            }
            DrawSphereEx({0,.255f,-.11f},.113f,6,8,{255,224,124,255});
        } else if (module==campaign::Module::Mining) {
            // The mining head uses a violet lens and a ribbed focusing tube.
            Box(0,.195f,0,.37f,.22f,.4f,casing);
            DrawCylinderEx({0,.28f,.21f},{0,.28f,-.52f},.14f,.14f,8,{126,77,179,255});
            for (float z : {.12f,-.06f,-.24f,-.42f})
                DrawCylinderEx({0,.28f,z},{0,.28f,z-.06f},.164f,.164f,8,bevel);
            DrawCylinderEx({0,.28f,-.52f},{0,.28f,-.59f},.12f,.09f,8,campaign::violet);
            DrawCylinderEx({0,.28f,-.59f},{0,.28f,-.6f},.05f,.05f,8,WHITE);
        } else if (module==campaign::Module::Salvage) {
            // Ribbed crushing rollers between two yellow cheek plates.
            constexpr Color yellow{255,195,54,255}, bronze{160,84,38,255};
            Box(0,.3f,.065f,.52f,.36f,.32f,casing);
            for (float side : {-1.f,1.f}) {
                Box(side*.244f,.31f,-.02f,.072f,.4f,.47f,yellow);
                Box(side*.244f,.517f,.075f,.078f,.025f,.11f,casing);
            }
            for (float y : {.21f,.41f}) {
                DrawCylinderEx({-.292f,y,-.17f},{.292f,y,-.17f},.073f,.073f,8,bronze);
                for (float x : {-.18f,-.07f,.04f,.15f})
                    DrawCylinderEx({x,y,-.17f},{x+.055f,y,-.17f},.093f,.093f,8,bevel);
            }
        }
    }
}

void drawEquipment(Matrix placement,const campaign::Loadout& fit,
                   const std::array<Vector3,campaign::equipmentSlotCount>& mounts,float roof,float t) {
    if (fit.empty()) return;
    rlPushMatrix();
    rlMultMatrixf(MatrixToFloat(placement));
    for (int i=0;i<campaign::equipmentSlotCount;++i) {
        if (fit.slots[i]==campaign::Module::None) continue;
        rlPushMatrix();
        rlTranslatef(mounts[i].x,mounts[i].y,mounts[i].z);
        drawModule(fit.slots[i]);
        rlPopMatrix();
    }
    if (fit.has(campaign::Module::Drones)) drawRepairDrones(roof,t);
    rlPopMatrix();
}

// Vertices start at the upper left as seen from the aisle.
void Panel(Texture2D texture, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color tint) {
    rlSetTexture(texture.id);
    rlBegin(RL_QUADS);
    rlColor4ub(tint.r, tint.g, tint.b, 255);
    rlTexCoord2f(0, 0);
    rlVertex3f(a.x, a.y, a.z);
    rlTexCoord2f(0, 1);
    rlVertex3f(b.x, b.y, b.z);
    rlTexCoord2f(1, 1);
    rlVertex3f(c.x, c.y, c.z);
    rlTexCoord2f(1, 0);
    rlVertex3f(d.x, d.y, d.z);
    rlEnd();
    rlSetTexture(0);
}

void DrawBerth(float x, float level, bool active, int faction, Texture2D wall, Texture2D sign, Texture2D floor,
               float t) {
    const bool outcast = faction == int(campaign::Faction::Outcasts);
    const Color steel = outcast ? Color{52,40,51,255} : faction ? Color{65,51,46,255} : Color{54,70,68,255};
    const Color edge = outcast ? Color{124,75,83,255} : faction ? Color{106,81,65,255} : Color{83,101,95,255};
    const Color accent = lamp(faction);
    Box(x, level - .32f, 1, 10.98f, .62f, 13.5f, steel);
    Panel(floor, {x + 5.49f, level, 7.7f}, {x + 5.49f, level, -5.73f}, {x - 5.49f, level, -5.73f},
          {x - 5.49f, level, 7.7f}, WHITE);
    Panel(wall, {x + 5.5f, 8.0f, 6.8f}, {x + 5.5f, level, 6.8f}, {x - 5.5f, level, 6.8f}, {x - 5.5f, 8.0f, 6.8f},
          WHITE);
    if (sign.id)
        Panel(sign, {x + 3.9f, level + 4.55f, 6.57f}, {x + 3.9f, level + 2.7f, 6.57f}, {x + .82f, level + 2.7f, 6.57f},
              {x + .82f, level + 4.55f, 6.57f}, WHITE);
    // Flanged uprights, inspection gantry, and station-specific pipework.
    Box(x - 5.25f, 4, 6.55f, .25f, 8, .55f, steel);
    Box(x - 5.25f, 4, 6.21f, .49f, 8, .13f, edge);
    Box(x, 7.8f, 1, 11, .38f, .28f, steel);
    Box(x - 5.25f, 7.65f, .4f, .32f, .48f, 13, steel);
    for (int k = 0; k < 2; ++k) {
        float y = level + 1.0f + k * .22f;
        DrawCylinderEx({x - 5.5f, y, 6.25f}, {x + 5.5f, y, 6.25f}, .09f, .09f, 8, edge);
    }
    // The fan is set into the back wall, behind its grille.
    const float fanX = x - 3.7f;
    const float fanY = level + 3.3f;
    DrawCylinderEx({fanX, fanY, 6.59f}, {fanX, fanY, 6.37f}, .83f, .83f, 20, {27, 32, 32, 255});
    rlPushMatrix();
    rlTranslatef(fanX, fanY, 6.31f);
    rlRotatef(fmodf(t * (faction ? 62.0f : 38.0f), 360.0f), 0, 0, 1);
    for (int blade = 0; blade < 4; ++blade) {
        Box(.35f, .07f, 0, .57f, .19f, .06f, edge);
        rlRotatef(90, 0, 0, 1);
    }
    rlPopMatrix();
    for (int bar = -2; bar <= 2; ++bar)
        Box(fanX + bar * .26f, fanY, 6.23f, .035f, 1.25f, .04f, steel);
    if (faction) {
        for (int i = 0; i < 6; ++i) {
            float fx = x - 2.0f + i * .8f;
            Box(fx, level + 2.15f, 6.56f, .53f, 1.3f, .10f, {39, 33, 32, 255});
            Box(fx, level + 2.13f, 6.48f, .07f, 1.1f, .06f, outcast ? accent : Color{180,87,44,255});
        }
    } else {
        Box(x + 3.8f, level + .55f, 4.0f, 1.1f, 1.1f, .86f, edge);
        Box(x + 3.8f, level + .78f, 3.55f, .75f, .22f, .04f, accent);
    }
    for (float side : {-1.f, 1.f}) {
        Box(x + side * 4.25f, level + .02f, .6f, .065f, .035f, 8.1f, edge);
        Box(x + side * 2.85f, level + .025f, -3.5f, 2.85f, .04f, .08f, edge);
    }
    for (int k = 0; k < 5; ++k) {
        float lx = x - 4.45f + k * 2.2f;
        Color light = ColorLerp(steel, accent, (active ? .83f : .29f) + .12f * sinf(t * 2 - k * .8f));
        Box(lx, level + .045f, -4.65f, .36f, .055f, .12f, light);
    }
    Box(x, 6.6f, 3.3f, 2.4f, .16f, .54f, steel);
    Box(x, 6.5f, 3.3f, 2.16f, .065f, .44f, {237, 219, 174, 255});
    for (float side : {-1.f, 1.f})
        Box(x + side * .9f, 7.18f, 3.3f, .035f, 1.2f, .035f, edge);
    // The aisle rails stay level as the berths step up through the tiers.
    for (float z : {-6.1f, -7.25f})
        Box(x, -.28f, z, 11, .13f, .11f, edge);
    Box(x, -.47f, -7.1f, 11, .16f, 3.2f, steel);
}
} // namespace

void ShipInspection::rotateWithPad(float dt) {
    if (PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1)) {
        *this = {};
        return;
    }
    if (captured) return;
    auto axis = [](float value) {
        return std::copysign(std::max(0.f, std::fabs(value) - .2f) / .8f, value);
    };
    const float step = std::min(.1f, dt) * 2.5f;
    yaw = std::remainder(yaw + axis(PadAxis(GAMEPAD_AXIS_RIGHT_X)) * step, 2*PI);
    pitch = std::clamp(pitch + axis(PadAxis(GAMEPAD_AXIS_RIGHT_Y)) * step, -PI/2, PI/2);
}

bool ShipInspection::move(Vector2 mouse, bool held) {
    if (!captured) return false;
    if (Vector2DistanceSqr(press,mouse) >= 25) dragging = true;
    if (dragging) {
        yaw = std::remainder(yaw+(mouse.x-previous.x)*.01f,2*PI);
        pitch = std::clamp(pitch+(mouse.y-previous.y)*.009f,-PI/2,PI/2);
        previous = mouse;
    }
    const bool click = !held && !dragging;
    if (!held) cancel();
    return click;
}

const Model& FlightDeck::GetPlayableHull(int shipType) {
    if (!loaded) Open(shipType);
    return hulls[shipType];
}

const Model& FlightDeck::GetCombatHull(int shipType) {
    // The display berths are in fleet order, unlike the combat sprite IDs.
    if (!loaded) Open(0);
    if (shipType == flight::art::furnaceId) return hulls[furnace];
    if (shipType == flight::art::lastLightId) return hulls[lastLight];
    return hulls[shipType];
}

void FlightDeck::DrawEquippedHull(int shipType, const campaign::Loadout& fit, Matrix placement, float time) const {
    drawShip(hulls[shipType],placement,WHITE);
    const auto& slots=sockets[shipType];
    drawEquipment(placement,fit,slots.mounts,slots.roof,time);
}

void FlightDeck::Open(int shipType) {
    mode = Mode::FlightDeck;
    pickedShip = -1;
    if (!loaded) {
        static_assert(sizeof(hulls)/sizeof(hulls[0]) == std::size(ships));
        for (int i = 0; i < int(std::size(hulls)); ++i) {
            hulls[i] = LoadModel(TextFormat("assets/flight-deck/%s.glb", ships[i].asset));
            const auto& layout=flight::hull::layout(i);
            if (!layout.sprite.count || !hulls[i].meshCount) continue;
            const auto bounds=GetModelBoundingBox(hulls[i]);
            const auto nozzle=layout.expansion.mount;
            const float x=nozzle.x/layout.sprite.width;
            const float z=std::clamp(nozzle.y/layout.sprite.height,.12f,.49f);
            sockets[i].roof=bounds.max.y;
            auto& mounts=sockets[i].mounts;
            mounts[0]=socketOnHull(hulls[i],bounds,x,z);
            mounts[1]=socketOnHull(hulls[i],bounds,.5f,.62f,{mounts[0]});
            // On hulls with tall outboard tanks, keep the fitting above the tank wall.
            auto sideMount=[&](float side,std::initializer_list<Vector3> occupied) {
                const auto inner=socketOnHull(hulls[i],bounds,.5f+side*.22f,.54f,occupied);
                const auto outer=socketOnHull(hulls[i],bounds,.5f+side*.40f,.54f,occupied);
                return outer.y>inner.y+.5f ? outer : inner;
            };
            mounts[2]=sideMount(1,{mounts[0],mounts[1]});
            mounts[3]=sideMount(-1,{mounts[0],mounts[1],mounts[2]});
        }
        walls[0] = LoadTexture("assets/flight-deck/depot-wall.png");
        walls[1] = LoadTexture("assets/flight-deck/foundry-wall.png");
        walls[2] = LoadTexture("assets/flight-deck/outcast-wall.png");
        floor = LoadTexture("assets/flight-deck/floor.png");
        for (int i = 0; i < 6; ++i)
            signs[i] = LoadTexture(TextFormat("assets/flight-deck/berth-%d.png", i + 1));
        loaded = true;
    }
    const auto side = Ship::GetAllegianceForType(shipType);
    faction = side == ShipAllegiance::OUTCASTS ? 2 : side == ShipAllegiance::EMPIRE ? 1 : 0;
    inspection = {};
    for (int i = 0; i < count[faction]; ++i)
        if (decks[faction][i] == shipType) berth[faction] = i;
    viewer = {};
    pan = 1;
    rail = berth[faction];
    noticeTime = 0;
    deckFade = .28f;
}

void FlightDeck::OpenPicker(int shipType) {
    Open(shipType);
    mode = Mode::Preview;
}

void FlightDeck::OpenShipyard(int shipType) {
    Open(shipType);
    mode = Mode::Shipyard;
}

void FlightDeck::changePreviewShip(int step) {
    const int oldDeck=faction;
    int next=berth[faction]+step;
    // Follow the physical order of the berths, skipping the two display-only
    // flagships. Keep the choice highlighted across faction boundaries.
    while (true) {
        if (next<0 || next>=count[faction]) {
            const int n=int(std::size(decks));
            faction=(faction+n+step)%n;
            next=step>0 ? 0 : count[faction]-1;
        }
        if (decks[faction][next]<MAX_SHIPS) break;
        next+=step;
    }
    berth[faction]=next;
    if (oldDeck!=faction) {
        rail=float(next);
        deckFade=.28f;
        pan=1;
    } else {
        previousRail=rail;
        // A second quick press should steer the ongoing move immediately.
        pan=0;
    }
}

void FlightDeck::RenderPreviews() {
    if (!viewer.open) return;
    const int id=decks[faction][berth[faction]];
    viewerArt.prepare(id,hulls[id],hulls[5]);
}

bool FlightDeck::Update() {
    using fusion::DeckAction;
    const bool picker = mode != Mode::FlightDeck;
    const Rectangle confirm = picker ? yardConfirm : requisition;
    const float dt=GetFrameTime();
    const auto mouse=arcadeButtons::pointer();
    const bool back=arcadeButtons::clicked(backButton);
    const int hull=decks[faction][berth[faction]];
    const bool viewing=viewer.busy();
    const auto action=viewer.update(dt,hull<MAX_SHIPS,unsigned(riftGear::fusionDiscoveries.to_ulong()),
                                    mouse,back,fusionEntry(hull,picker));
    if (viewing || viewer.busy()) {
        if (action!=DeckAction::None) {
            inspection={};
            noticeTime=0;
            PlaySfx(action==DeckAction::Open || action==DeckAction::Replay ?
                    SfxId::MENU_CONFIRM : SfxId::MENU_NAVIGATE);
        }
        if (action==DeckAction::PreviousShip || action==DeckAction::NextShip)
            changePreviewShip(action==DeckAction::NextShip ? 1 : -1);
        if (action==DeckAction::Open && rail!=berth[faction]) {
            previousRail=rail;
            pan=0;
        }
        if (pan<1) {
            pan=std::min(1.f,pan+dt/1.33f);
            rail=Lerp(previousRail,float(berth[faction]),pan*pan*(3-2*pan));
        }
        viewerArt.update(viewer,action,dt);
        if (viewer.open && viewer.inside>.95f && action==DeckAction::None) {
            if (IsKeyPressed(KEY_R)) inspection={};
            inspection.rotateWithPad(dt);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && mouse.x>deckPanel.x+deckPanel.width &&
                mouse.y<619) inspection.begin(mouse);
            inspection.move(mouse,IsMouseButtonDown(MOUSE_BUTTON_LEFT));
        }
        deckFade=std::max(0.f,deckFade-dt);
        return false; // B closes this layer only, including the final frame of the return.
    }
    if (BackPressed() || back) return true;
    const auto pickerClick = [&](Rectangle rect) { return picker && arcadeButtons::clicked(rect); };
    const bool up = IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_UP) || pickerClick(previousFaction);
    const bool down = IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN) || pickerClick(nextFaction);
    const bool switchDeck = up != down;
    const bool left = IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT) || pickerClick(previousShip);
    const bool right = IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || pickerClick(nextShip);
    if (switchDeck) {
        const int deckCount = int(std::size(decks));
        faction = (faction + deckCount + (down ? 1 : -1)) % deckCount;
        rail = berth[faction];
        deckFade = .28f;
    } else if (left != right) {
        berth[faction] = (berth[faction] + count[faction] + (right ? 1 : -1)) % count[faction];
    }
    const int id = decks[faction][berth[faction]];
    const bool moved = switchDeck || left != right;
    if (moved) {
        inspection = {};
        noticeTime = 0;
        PlaySfx(SfxId::MENU_NAVIGATE);
    } else if (id < MAX_SHIPS &&
               (ConfirmPressed() || IsKeyPressed(KEY_SPACE) || arcadeButtons::clicked(confirm))) {
        if (picker && IsShipUnlocked(id)) {
            pickedShip = id;
            PlaySfx(SfxId::MENU_CONFIRM);
            return true;
        }
        if (mode != Mode::Preview && !IsShipUnlocked(id) && noticeTime <= 0) {
            purchased = TryPurchaseShip(id);
            noticeTime = 2.25f;
            if (purchased) PlaySfx(SfxId::MENU_CONFIRM);
        }
    }
    if (IsKeyPressed(KEY_R)) inspection = {};
    inspection.rotateWithPad(dt);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !CheckCollisionPointRec(mouse, deckPanel) &&
        !CheckCollisionPointRec(mouse, shipPanel) &&
        !(picker && (moved || CheckCollisionPointRec(mouse, yardPanel))) &&
        std::abs(rail-berth[faction])<.04f) {
        auto base = bayOrigin(berth[faction]);
        base.y += .35f*Tier(id);
        const auto camera = arcadeCamera(faction,rail);
        if (hitShip(hulls[id],camera,mouse,shipPlacement(camera,base,inspection,id))) inspection.begin(mouse);
    }
    inspection.move(mouse,IsMouseButtonDown(MOUSE_BUTTON_LEFT));
    rail += (berth[faction] - rail) * (1 - expf(-5.7f * dt));
    deckFade = fmaxf(0, deckFade - dt);
    noticeTime = fmaxf(0, noticeTime - dt);
    return false;
}

void FlightDeck::Draw() const {
    const bool picker = mode != Mode::FlightDeck;
    const int slot = berth[faction], id = decks[faction][slot], tier = Tier(id);
    const Color accent = lamp(faction);
    const float t = float(GetTime());
    Camera3D camera=arcadeCamera(faction,rail);
    const int left=int(rail), right=std::min(left+1,count[faction]-1);
    const float blend=rail-left;
    const bool inspecting=viewer.busy();
    if (inspecting) {
        const int a=decks[faction][left], b=decks[faction][right];
        const float height=.35f*Lerp(float(Tier(a)),float(Tier(b)),blend);
        camera=viewerArt.camera(viewer,camera,-spacing*rail,height,a,b,blend);
    }
    ClearBackground(faction ? Color{26, 21, 20, 255} : Color{18, 29, 30, 255});
    const double nearPlane=rlGetCullDistanceNear(), farPlane=rlGetCullDistanceFar();
    if (inspecting) rlSetClipPlanes(2.8,100); // Look past the overhead track.
    BeginMode3D(camera);
    Matrix fitted[2]{};
    int lit[2]{}, visible=0;
    // End bulkheads close the aisle beyond the first and final inspection bays.
    for (float end : {spacing * .5f, -spacing * (count[faction] - .5f)}) {
        const Color bulkhead = faction ? Color{52, 44, 39, 255} : Color{44, 60, 59, 255};
        Box(end, 3.6f, 4.7f, .16f, 8.4f, 4.6f, bulkhead);
        for (int panel = 0; panel < 6; ++panel)
            Box(end, 3.6f, 2.6f + panel * .80f, .24f, 8.4f, .10f, {33, 41, 40, 255});
        Box(end, 3.1f, 4.7f, .28f, .09f, 4.3f, lamp(faction));
    }
    for (int i = 0; i < count[faction]; ++i) {
        const int shipId = decks[faction][i];
        const float bx = -i * spacing, y = .35f * Tier(shipId);
        const Texture2D sign = i < int(std::size(signs)) ? signs[i] : Texture2D{};
        DrawBerth(bx, y, i == slot, faction, walls[faction], sign, floor, t);
        const float scale = shipId >= MAX_SHIPS ? 1.10f : 1;
        const float focus=std::max(0.f,1.f-std::abs(rail-i));
        const float mark=viewer.inside*focus;
        if (mark>0 && shipId<MAX_SHIPS) {
            const float r=2.70f+mark*.07f;
            DrawCylinder({bx,y+.028f,.75f},r,r,.05f,64,ColorLerp({32,37,36,255},accent,mark*.78f));
        }
        DrawCylinder({bx, y + .035f, .75f}, 2.70f * scale, 2.70f * scale, .055f, 40, {32, 37, 36, 255});
        const float skidOffset = shipId == lastLight ? 2.65f : .73f;
        for (float foot : {-1.f, 1.f}) {
            Box(bx + foot * skidOffset, y + .12f, .78f, .45f, .24f, 1.68f, {65, 70, 65, 255});
            Box(bx + foot * skidOffset, y + .42f, .78f, .22f, .62f, 1.12f, {94, 99, 86, 255});
        }
        ShipInspection pose=i==slot ? inspection : ShipInspection{};
        if (inspecting) pose=viewerArt.pose(viewer,pose,focus);
        const auto placement=shipPlacement(camera,{bx,y+.75f,.7f},pose,shipId);
        const Color tint=inspecting ? ColorLerp({170,184,176,255},WHITE,focus) :
                                      i==slot ? WHITE : Color{190,195,186,255};
        drawShip(hulls[shipId],placement,tint);
        if (inspecting && viewer.known() && !viewer.compare && viewer.fit>0 &&
            focus>.008f && shipId<MAX_SHIPS) {
            fusion::DeckView::drawRig(viewer,shipId,placement,hulls[5]);
            // A fractional rail coordinate can expose at most two adjacent berths.
            lit[visible]=shipId;
            fitted[visible++]=placement;
        }
    }
    EndMode3D();
    if (inspecting) rlSetClipPlanes(nearPlane,farPlane);
    BeginMode2D({{}, {}, 0.0f, uiScale});
    for (int i=0;i<visible;++i) fusion::DeckView::drawLights(viewer,lit[i],fitted[i],camera);
    if (deckFade > 0) DrawRectangle(0, 0, uiWidth, uiHeight, Fade(BLACK, deckFade / .28f));
    auto drawPanel=[&](Rectangle panel) {
        DrawRectangleRounded(panel,.12f,8,Fade(terminal,.94f));
        DrawRectangleRoundedLines(panel,.12f,8,Fade(accent,.55f));
    };
    Rectangle heading = deckPanel;
    if (mode == Mode::Shipyard && !inspecting) heading.width = 560;
    drawPanel(heading);
    arcadeButtons::draw(backButton, "←", accent, 19);
    DrawArcadeText(picker ? "SHIPYARD" : "FLIGHT DECK", 86, picker ? 39 : 36, picker ? 20 : 25, paper);
    DrawArcadeText(deckNames[faction], 87, 67, 12, accent);
    if (picker && !inspecting) {
        arcadeButtons::draw(previousFaction, "↑", accent, 21);
        arcadeButtons::draw(nextFaction, "↓", accent, 21);
        arcadeButtons::draw(previousShip, "←", accent, 24);
        arcadeButtons::draw(nextShip, "→", accent, 24);
    }
    if (mode == Mode::Shipyard && !inspecting) {
        DrawArcadeText("Faction",493,49,15,paper);
        char credits[24];
        FormatCreditsWithCommas(playerCredits,credits,sizeof credits);
        const char* balance = TextFormat("%s CR",credits);
        const int w = ArcadeWidth(balance,21);
        drawPanel({float(uiWidth-60-w),34,float(w+36),46});
        DrawArcadeText(balance,uiWidth-42-w,46,21,accent);
    }
    if (inspecting) viewerArt.drawPanels(viewer,id,slot,accent);
    if (viewer.inside>=.54f) {
        EndMode2D();
        return;
    }
    const float p=viewer.inside/.54f;
    rlPushMatrix();
    rlTranslatef(0,260*p*p*(3-2*p),0);
    drawPanel(shipPanel);
    if (!picker && id<MAX_SHIPS) fusion::DeckView::drawEntry(viewer,fusionEntry(id,picker),accent);
    const bool flagship = id >= MAX_SHIPS;
    const Ship& model = flagship ? (id == lastLight ? LastLightShip : DeathStarShip) : *GetShipForType(id);
    constexpr const char* tiers[] = {"I / STARTER", "II / SPECIALIST", "III / ELITE",
                                     "IV / COMMAND", "V / FLAGSHIP"};
    const auto centered = [](const char* text, int y, int size, Color color) {
        DrawArcadeText(text, (uiWidth - ArcadeWidth(text, size)) / 2, y, size, color);
    };
    const int top = int(shipPanel.y);
    centered(TextFormat("TIER %s", tiers[tier - 1]), top + 13, 13, accent);
    centered(model.name.c_str(), top + 33, 28, paper);
    centered(ships[id].role, top + 67, 15, muted);
    centered(ships[id].log, top + 90, 13, paper);

    const int bestRound = GetBestRiftRound();
    const char* roundText = bestRound > 0 ? TextFormat("%d", bestRound) : "—";
    if (flagship) {
        centered(TextFormat("Best Rift Wars round  ·  %s", roundText), top + 115, 13, muted);
    } else {
        const int seconds = int(shipPlayTime[id]);
        centered(TextFormat("Time flown  ·  %dh %02dm %02ds       Best Rift Wars round  ·  %s",
                            seconds / 3600, seconds / 60 % 60, seconds % 60, roundText),
                 top + 115, 13, muted);
    }
    if (picker) {
        const bool pad=ArcadePad()>=0;
        if (!flagship) {
            drawPanel(yardPanel);
            yardAction(yardFusions,pad?PAD_WEST_TEXT:"X","View fusions",accent,viewer.activate);
            const char* confirm=pad?PAD_SOUTH_TEXT:"Enter";
            if (IsShipUnlocked(id)) {
                yardAction(yardConfirm,confirm,"Bring to pad",accent);
            } else {
                char cost[24];
                FormatCreditsWithCommas(GetShipCreditCost(id),cost,sizeof cost);
                const bool locked=mode==Mode::Preview;
                yardAction(yardConfirm,locked?nullptr:confirm,TextFormat("%s  ·  %s CR",locked?"Locked":"Buy",cost),accent);
            }
            DrawRectangle(int(yardPanel.x)+17,top+103,int(yardPanel.width)-34,1,Fade(accent,.3f));
        }
        const char* hint=pad?"Right stick  Rotate   /   " PAD_L_TEXT "  Reset":"Drag  Rotate   /   R  Reset";
        if (noticeTime>0) hint=purchased?"Ship purchased":"Insufficient credits";
        DrawArcadeText(hint,int(yardPanel.x+(yardPanel.width-ArcadeWidth(hint,13))/2),top+118,13,
                       noticeTime>0?accent:muted);
    } else if (noticeTime > 0) {
        const char* notice=purchased ? "Requisition complete" : "Insufficient credits";
        const int cx=purchased ? uiWidth/2 : int(requisition.x+requisition.width/2);
        DrawArcadeText(notice,cx-ArcadeWidth(notice,15)/2,purchased ? 553 : 594,15,accent);
    } else if (!flagship && !IsShipUnlocked(id)) {
        arcadeButtons::draw(requisition, TextFormat("Requisition  ·  %d CR", GetShipCreditCost(id)), accent, 15);
    }
    rlPopMatrix();
    EndMode2D();
}

void FlightDeck::Unload() {
    viewerArt.unload();
    if (!loaded) return;
    for (Model &model : hulls) {
        // Each GLB embeds its own paint texture. Raylib unloads mesh and material arrays separately.
        for (int i = 0; i < model.materialCount; ++i) {
            Texture2D paint = model.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture;
            if (paint.id && paint.id != rlGetTextureIdDefault()) UnloadTexture(paint);
        }
        UnloadModel(model);
        model = {};
    }
    for (Texture2D wall : walls)
        UnloadTexture(wall);
    for (Texture2D sign : signs)
        UnloadTexture(sign);
    UnloadTexture(floor);
    loaded = false;
}

Vector2 FlightDeck::CampaignShipPoint(float focus, int berth, Vector3 local, const ShipInspection& pose) {
    const auto camera = bayCamera(focus,BayView::Hangar,0);
    const Matrix placement = shipPlacement(camera,bayOrigin(berth),pose,0);
    return GetWorldToScreenEx(Vector3Transform(local,placement),camera,uiWidth,uiHeight);
}

bool FlightDeck::HitCampaignShip(float focus, int berth, int ship, Vector2 mouse, const ShipInspection& pose,
                                 BayView view) const {
    const auto camera = bayCamera(focus,view,0);
    return loaded && hitShip(hulls[ship],camera,mouse,shipPlacement(camera,bayOrigin(berth),pose,ship));
}

int FlightDeck::CampaignBerthAt(float focus, const campaign::Profile& profile, Vector2 point) {
    const auto camera=bayCamera(focus,BayView::Hangar,float(GetTime()));
    const Ray ray=GetScreenToWorldRayEx(point,camera,uiWidth,uiHeight);
    int selected=campaign::vacant;
    float closest=INFINITY;
    for (int bay=0;bay<campaign::berthCount;++bay) {
        const float x=-spacing*bay;
        // Pick the sign or the launch pad, including the hull above an occupied pad.
        const float height=profile.berths[bay].craft==campaign::vacant ? .1f : 2.65f;
        for (const auto& box : {BoundingBox{{x+.82f,2.7f,6.55f},{x+3.9f,4.55f,6.6f}},
                                BoundingBox{{x-3,0,-2.25f},{x+3,height,3.75f}}}) {
            const auto hit=GetRayCollisionBox(ray,box);
            if (hit.hit && hit.distance<closest) {
                closest=hit.distance;
                selected=bay;
            }
        }
    }
    return selected;
}

// Campaign bays share the Arcade model cache without changing the selected Arcade berth.
void FlightDeck::DrawCampaignBay(float focus, const campaign::Profile& profile, BayView view,
                                 const ShipInspection& pose) {
    if (!loaded) Open(0);
    const auto& style = campaign::styleFor(profile.faction);
    const int deck = style.deck;
    const Color accent = style.accent;
    const float t = float(GetTime());
    ClearBackground(deck ? Color{26,20,19,255} : Color{13,25,26,255});
    const auto camera = bayCamera(focus,view,t);
    BeginMode3D(camera);
    for (int bay=-1; bay<=campaign::berthCount; ++bay) {
        const float bx = -spacing*bay;
        if (bay<0 || bay>=campaign::berthCount) {
            // Close the ends of the aisle without showing extra numbered berths.
            DrawBerth(bx, 0, false, deck, walls[deck], {}, floor, t);
            Box(bx,2.6f,5.5f,8.6f,5.2f,1.f,{27,33,37,255});
            for (int i=0;i<13;++i)
                Box(bx,.19f+.365f*i,4.95f,7.95f,.31f,.2f,style.metal);
            for (float side : {-1.f,1.f})
                Box(bx+side*3.35f,4.94f,4.95f,.86f,.12f,.18f,accent);
            continue;
        }
        const int craft = profile.berths[bay].craft;
        const bool occupied = craft>=0;
        DrawBerth(bx, 0, occupied, deck, walls[deck], signs[bay], floor, t);
        const float selection=std::max(0.f,1.f-std::abs(focus-bay));
        const Color rim=ColorLerp(style.metal,accent,(occupied?.35f:.1f)+.6f*selection);
        if (deck) {
            // Recessed octagonal launch plate with a lit rim on occupied pads.
            DrawCylinder({bx,.035f,.75f}, 2.98f,2.98f,.055f,8,rim);
            DrawCylinder({bx,.065f,.75f}, 2.90f,2.90f,.055f,8,{49,40,37,255});
        } else {
            DrawCylinder({bx,.035f,.75f}, 2.83f,2.83f,.055f,40,rim);
            DrawCylinder({bx,.065f,.75f}, 2.75f,2.75f,.055f,40,{32,37,36,255});
        }
        if (occupied) {
            for (float side : {-1.f,1.f}) {
                Box(bx+side*.73f,.12f,.78f,.45f,.24f,1.68f,{65,70,65,255});
                Box(bx+side*.73f,.42f,.78f,.22f,.62f,1.12f,{94,99,86,255});
            }
            const int id = campaign::craftFor(profile.faction,craft).id;
            const bool active = (view==BayView::Hangar || view==BayView::Equipment) && std::abs(focus-bay)<.5f;
            const auto placement=shipPlacement(camera,bayOrigin(bay),active ? pose : ShipInspection{},id);
            DrawEquippedHull(id,profile.berths[bay].loadout,placement,t);
        }
        if (style.emblem == campaign::Emblem::Claws) {
            rlPushMatrix();
            rlTranslatef(bx-1.45f,3.72f,6.46f);
            rlRotatef(-23,0,0,1);
            for (int i=-1;i<=1;++i) Box(i*.45f,0,0,.24f,1.22f,.1f,accent);
            rlPopMatrix();
        } else if (style.emblem == campaign::Emblem::Stacks) {
            // Three furnace stacks above a shared base.
            Box(bx-1.45f,3.10f,6.51f,1.55f,.24f,.08f,accent);
            for (int i=-1;i<=1;++i) {
                const float h=i==0 ? 1.20f : .86f;
                Box(bx-1.45f+i*.56f,3.21f+h*.5f,6.51f,.32f,h,.08f,accent);
            }
        } else {
            Box(bx-1.45f,3.65f,6.51f,1.55f,.47f,.08f,accent);
            Box(bx-1.45f,3.65f,6.50f,.47f,1.55f,.08f,accent);
        }
        for (int j=0;j<14;++j)
            Box(bx-4.55f+.7f*j,.025f,-4.15f,.34f,.04f,.16f,{201,151,72,255});
        for (int j=0;j<3;++j) {
            float cx=bx+4.05f+.55f*(j%2), cy=.32f+.65f*(j/2);
            Box(cx,cy,1.7f,.54f,.62f,.7f,deck ? Color{88,66,55,255} : Color{60,83,76,255});
            Box(cx,cy,1.34f,.39f,.14f,.03f,{215,188,121,255});
        }
    }
    EndMode3D();
}
