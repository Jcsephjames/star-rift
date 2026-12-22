#include "arcadeInput.hpp"
#include "arcadeButtons.hpp"
#include "arcadeCosmox.hpp"
#include "../../tools/cosmox/renderer.hpp"
#include "riftEquipment.hpp"
#include "classicRift.hpp"
#include "wingMission.hpp"
#include "bombModel.hpp"
#include "campaignFaction.hpp"
#include "shipSelection.hpp"
#include "ship.hpp"
#include "asteroids.hpp"
#include "globals.hpp"
#include "unlocks.hpp"
#include "metaProgression.hpp"
#include "audio.hpp"
#include "difficulty.hpp"
#include "flightDeck.hpp"
#include "runHistory.hpp"
#include "uiHelpers.hpp"
#include <algorithm>
#include "raylib.h"
#include <cmath>

namespace {
constexpr Color paper{241, 242, 235, 255}, muted{180, 199, 211, 255},
    mint{132, 235, 212, 255}, gold{247, 190, 105, 255};
constexpr const char* arcadeNames[] = {"Rebellion", "Empire", "Outcasts"};
// One shader per rotating card. Keep the deck's shared GLBs unmodified.
cosmox::CoatedHull previewLooks[std::size(arcadeNames)];
constexpr const char* riftNames[] = {"Relay", "Foundry", "Outcasts"};
bool ShowPassives() { return !asteroidsMode && !wingLeaderChallenge; }
constexpr Color accents[] = {mint, {241, 174, 130, 255}, {255, 117, 151, 255}};
constexpr Rectangle launchButton{1110, 700, 278, 66};
constexpr Rectangle easier{52, 707, 52, 52}, harder{354, 707, 52, 52};
Rectangle Pane(int faction) {
    return {52.f + faction * 452.f, ShowPassives() ? 119.f : 144.f, 432, ShowPassives() ? 560.f : 526.f};
}
Rectangle Details(int faction) {
    const auto pane = Pane(faction);
    return {pane.x + 3, pane.y + 408, pane.width - 6, 149};
}
Rectangle Arrow(int faction, int direction) {
    const auto pane = Pane(faction);
    return {pane.x + (direction < 0 ? 20 : pane.width - 72), pane.y + (ShowPassives() ? 257 : 360), 52, 52};
}
void Tile(Rectangle rect, bool active) {
    DrawRectangleRounded(rect, 0.08f, 8, active ? Color{28, 44, 55, 255} : Color{18, 32, 44, 255});
    DrawRectangleRoundedLinesEx(rect, 0.08f, 8, active ? 3 : 1, active ? gold : Color{82, 103, 118, 255});
}
void CenterText(const char* text, int center, int y, int size, Color color) {
    DrawArcadeText(text, center - ArcadeWidth(text, size) / 2, y, size, color);
}
void DrawPreview(Texture2D texture, int center, int top) {
    if (!texture.id) return;
    const float h = ShowPassives() ? 204.f : float(texture.height);
    DrawTexturePro(texture, {0, (texture.height-h)/2, float(texture.width), -h},
                   {center - texture.width/2.f, float(top), float(texture.width), h}, {}, 0, WHITE);
}

// Use one scale for the entire turn, including end-on views of a long ship.
// Size the silhouette to the shorter Rift Fight viewport without flattening it.
constexpr float previewPitch = 28.f * DEG2RAD;
float PreviewHeight(const Model& model, Vector3 centre) {
    float radius = 0, halfHeight = 0;
    const float rise = std::sin(previewPitch), upright = std::cos(previewPitch);
    for (int i = 0; i < model.meshCount; ++i) {
        const Mesh& mesh = model.meshes[i];
        for (int j = 0; j < mesh.vertexCount; ++j) {
            const float* v = mesh.vertices + j*3;
            const float r = std::hypot(v[0]-centre.x,v[2]-centre.z);
            radius = std::max(radius,r);
            halfHeight = std::max(halfHeight,r*rise + std::fabs(v[1]-centre.y)*upright);
        }
    }
    return 300.f * std::max({radius/172.f, halfHeight/95.f, .0001f});
}

struct Detail {
    const char *title, *first, *second, *third = "";
    bool shipPassive = false;
};
Detail FactionDetail(int faction) {
    switch (faction) {
        case 0: return {"Perfect Execution", "+25 boost per rear hit.",
                        "Dodge recovery is 25% shorter.",
                        "+15% weapon damage after 8 s unhurt."};
        case 1:
            if (classicRiftFight) return {"Heavy Industry", "+20% ram damage.",
                                          "Take 15% less from foes within 150 m."};
            return {"Heavy Industry", "+20% ram damage.",
                        "+15% damage with explosives.",
                        "Take 15% less from foes within 150 m."};
        default:
            if (classicRiftFight) return {"Waste Nothing", "Collect 15% more scrap."};
            return {"Waste Nothing", "+15% scrap. Pickups cut 0.5 s off",
                    "your longest cooldown. Beat wave 5", "and boost to use stolen tech once."};
    }
}

// Only describe equipment and handling present on the selected hull. Other
// ships can gain named passives individually without changing the carousel.
Detail ShipDetail(int id) {
    if (id == campaign::kestrel.id)
        return {"Slipstream", "Boosting halves incoming laser damage.",
                "Tailshot kills add 2 s of cover",
                "after boost, or immediately at cruise.", true};
    if (id == campaign::sootMoth.id)
        return {"Flashpoint", "Hit one ship with both bolts within",
                "150 m to ignite it for 2 s. Deals",
                "6 damage per second. Stacks twice.", true};
    if (id == campaign::shrike.id)
        return {"Playing Dead", "Below 40% hull, scrap leaves a decoy",
                "that lures fighters within 300 m",
                "for 2 s. 8 s cooldown.", true};
    if (campaign::isBomber(id) && !classicRiftFight)
        return {"Bomb Bay", "Launch with two bombs. Drop them",
                "behind you to catch pursuers."};
    if (id == campaign::lifelineId)
        return {"Cross-thrusters", "Slide 135 m sideways while keeping",
                "your nose pointed at the target."};
    if (id == campaign::quickDraft.id)
        return {"Reversal", "Turn 180° instantly to fire back",
                "along your flight path."};
    const Ship& ship = *GetShipForType(id);
    if (!ship.hasLasers)
        return {"Armoured prow", "Take 80% less frontal collision",
                "damage. No standard lasers."};
    const int guns = flight::hull::layout(id).guns();
    return {guns == 1 ? "Single cannon" : guns == 2 ? "Twin cannons" : "Triple cannons",
            TextFormat("%d damage per bolt  ·  %.0f m range",ship.damage,ship.laserRange),
            TextFormat("Fires every %.2f s.",ship.shotCooldown)};
}

void DrawDetail(int faction, int id, bool shipDetails) {
    const Rectangle area = Details(faction);
    const int x = int(area.x) + 21, y = int(area.y);
    const Color tone = accents[faction];
    const bool hot = arcadeButtons::hovered(area);
    const auto item = shipDetails ? ShipDetail(id) : FactionDetail(faction);
    const char* category = !shipDetails ? "FACTION PASSIVE" :
        item.shipPassive ? "SHIP PASSIVE" : "SHIP TRAIT";
    DrawRectangleRounded(area,.17f,6,hot ? Color{27,47,60,255} : Color{12,25,36,255});
    DrawLine(x, y, x + 384, y, Fade(tone,hot ? .9f : .45f));
    DrawArcadeText(category,x,y + 11,14,tone);
    const int right = x + 380;
    for (int i = 0; i < 2; ++i)
        DrawCircle(right - 42 + i*15, y + 19, 4, i == int(shipDetails) ? tone : Color{66,87,102,255});
    const float tip = float(right - 3);
    for (int side : {-1,1})
        DrawLineEx({tip-6,y + 19.f + side*6.f},{tip,y + 19.f},2,hot ? paper : tone);
    DrawArcadeText(item.title,x,y + 34,24,paper);
    const char* lines[]{item.first,item.second,item.third};
    for (int i = 0; i < 3; ++i) DrawArcadeText(lines[i],x,y + 68 + 23*i,17,muted);
}
}

const wingMission::Posting* ShipSelection::GetWingMission() const {
    return wingMission::eligible(shipSelection,mission) ? mission : nullptr;
}

void ShipSelection::SetInitialShip(int index,RiftDifficulty difficulty,const wingMission::Posting* posting) {
    mission = posting;
    alternate = nullptr;
    if (index < 0 || index >= MAX_SHIPS) {
        index = 0;
    }
    const auto allegiance = Ship::GetAllegianceForType(index);
    activeFaction = allegiance == ShipAllegiance::OUTCASTS ? 2 : allegiance == ShipAllegiance::EMPIRE ? 1 : 0;
    factionShip[activeFaction] = index;
    shipSelection = index;
    shipDetails = false;
    difficultySelection = int(difficulty);
    runDifficulty = difficulty;
}

void ShipSelection::InitShips() {
    // The three ratings shown on the faction cards, in ship registry order.
    static constexpr int ratings[][3] = {
        {6, 6, 8},
        {7, 5, 6},
        {5, 7, 8},
        {8, 4, 6},
        {8, 5, 5},
        {5, 7, 7},
        {6, 8, 9},
        {6, 6, 8},
        {10, 4, 10},
        {4, 8, 7},
        {6, 4, 6},
        {5, 7, 8},
        {7, 4, 6},
        {5, 6, 4},
    };
    static_assert(std::size(ratings) == MAX_SHIPS);
    for (int i = 0; i < MAX_SHIPS; ++i)
        ships[i] = {GetShipForType(i)->name, ratings[i][0], ratings[i][1], ratings[i][2]};
}

ShipSelection::Action ShipSelection::Update() {
    if (BackPressed() || arcadeButtons::clicked(arcadeButtons::back)) return Action::Back;

    const int step = int(IsKeyPressed(KEY_W) || arcadeButtons::clicked(harder))
                   - int(IsKeyPressed(KEY_S) || arcadeButtons::clicked(easier));
    const int oldDifficulty = difficultySelection;
    if (PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP))
        difficultySelection = (difficultySelection + 1) % RIFT_DIFFICULTY_COUNT;
    else difficultySelection = std::clamp(difficultySelection + step, 0, RIFT_DIFFICULTY_COUNT - 1);
    runDifficulty = GetDifficulty();
    if (oldDifficulty != difficultySelection) PlaySfx(SfxId::MENU_NAVIGATE);
    UpdateFactionSelection();
    // Changing allegiance can make the assigned ace friendly. Offer a rival
    // without silently accepting it or changing the assignment on the deck.
    const bool needsMission = mission && !GetWingMission();
    if (needsMission && !alternate)
        alternate = wingMission::draw(shipSelection,mission);
    if (!IsCurrentShipUnlocked() || !(ConfirmPressed() || arcadeButtons::clicked(launchButton)))
        return Action::None;
    if (needsMission) {
        if (alternate) {
            std::swap(mission,alternate);
            PlaySfx(SfxId::MENU_CONFIRM);
        }
        return Action::None;
    }
    return Action::Launch;
}

const ShipStats* ShipSelection::GetShip(int index) const {
    if (index < 0 || index >= MAX_SHIPS) return nullptr;
    return &ships[index];
}

static bool CanLaunchShip(int id) {
    return IsShipUnlocked(id) || (wingLeaderChallenge && id == campaign::quickDraft.id);
}

bool ShipSelection::IsCurrentShipUnlocked() const {
    return CanLaunchShip(shipSelection);
}

void ShipSelection::Draw() const {
    DrawFactionSelection();

    arcadeButtons::drawBack(gold);
    const bool unlocked = IsCurrentShipUnlocked();
    const bool needsMission = mission && !GetWingMission();
    arcadeButtons::draw(easier, "←", gold, 26, difficultySelection > 0);
    arcadeButtons::draw(harder, "→", gold, 26, difficultySelection < RIFT_DIFFICULTY_COUNT - 1);
    const bool pad = ArcadePad() >= 0;
    CenterText(pad ? PAD_NORTH_TEXT "   DIFFICULTY" : "W / S   DIFFICULTY", 229, 706, 15, muted);
    CenterText(GetDifficultyName(GetDifficulty()), 229, 730, 23, paper);
    if (asteroidsMode) {
        const int best = GetAsteroids100Best(GetDifficulty());
        char time[24];
        FormatSprintTime(best, time, sizeof(time));
        CenterText("100-CLEAR SPRINT", 758, 706, 15, muted);
        CenterText(best > 0 ? TextFormat("Best on %s   %s", GetDifficultyName(GetDifficulty()), time)
                            : "Clear 100 as fast as you can", 758, 732, 18, paper);
    } else if (const auto* target = needsMission ? alternate : mission) {
        CenterText(TextFormat("%s   /   %s",needsMission ? "NEW MISSION" : "WING LEADER",target->fleet),758,706,15,gold);
        CenterText(TextFormat("%s   ·   %s",target->pilot->name,target->ship),758,731,20,paper);
    } else if (classicRiftFight) {
        CenterText("CLASSIC RIFT FIGHT",758,706,15,mint);
        CenterText("Pick 1 of 3 upgrades or Full Repair",758,731,19,paper);
    } else {
        CenterText("EQUIPMENT",758,706,15,mint);
        const int available = riftGear::draftItemCount(*GetShipForType(shipSelection));
        CenterText(campaign::isBomber(shipSelection) ? "Bomb Bay Lv 1   ·   Slot 1" :
                   TextFormat("4 slots   ·   %d items",available),758,731,19,paper);
    }
    const char* action = needsMission ? (pad ? PAD_SOUTH_TEXT "   Select mission" : "Enter   Select mission")
                                      : (pad ? PAD_SOUTH_TEXT "   Launch" : "Enter   Launch");
    arcadeButtons::draw(launchButton, unlocked ? action : "Ship locked", gold, needsMission ? 19 : 23, unlocked);
}

void ShipSelection::UpdateFactionSelection() {
    const int previous = shipSelection;
    const bool tab = IsKeyPressed(KEY_TAB);
    const bool reverse = tab && (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT));
    const bool details = ShowPassives();
    const bool leftBumper = PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1);
    const bool rightBumper = PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1);
    const int step = int((tab && !reverse) || (details ? PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT) : rightBumper))
                   - int(reverse || (!details && leftBumper));
    bool toggle = details && (leftBumper || rightBumper || IsKeyPressed(KEY_P));
    activeFaction = (activeFaction + factionCount + step) % factionCount;

    int direction = int(IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
                  - int(IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        const auto mouse = arcadeButtons::pointer();
        for (int faction = 0; faction < factionCount; ++faction) {
            if (!CheckCollisionPointRec(mouse, Pane(faction))) continue;
            if (details && CheckCollisionPointRec(mouse, Details(faction))) {
                toggle = true;
                break;
            }
            activeFaction = faction;
            direction = int(CheckCollisionPointRec(mouse, Arrow(faction, 1)))
                      - int(CheckCollisionPointRec(mouse, Arrow(faction, -1)));
        }
    }

    int& ship = factionShip[activeFaction];
    if (direction) {
        const auto allegiance = Ship::GetAllegianceForType(ship);
        do {
            ship = (ship + MAX_SHIPS + direction) % MAX_SHIPS;
        } while (Ship::GetAllegianceForType(ship) != allegiance);
    }
    shipSelection = ship;
    if (toggle) shipDetails = !shipDetails;
    if (toggle || previous != shipSelection) PlaySfx(SfxId::MENU_NAVIGATE);
}

void ShipSelection::RenderPreviews(FlightDeck& deck) {
    for (int faction = 0; faction < factionCount; ++faction) {
        const int type = factionShip[faction];
        auto& preview = factionPreview[faction];
        if (!preview.id) preview = LoadRenderTexture(400, 300);
        if (!preview.id) continue;
        const auto& model = deck.GetPlayableHull(type);
        BeginTextureMode(preview);
        ClearBackground(BLANK);
        if (model.meshCount > 0) {
            const BoundingBox bounds = GetModelBoundingBox(model);
            const Vector3 center{(bounds.min.x + bounds.max.x) / 2, (bounds.min.y + bounds.max.y) / 2,
                                 (bounds.min.z + bounds.max.z) / 2};
            const float extent = std::max({bounds.max.x - bounds.min.x, bounds.max.y - bounds.min.y,
                                           bounds.max.z - bounds.min.z, 0.01f});
            const float angle = float(GetTime()) * 0.55f + faction;
            Camera3D camera{{center.x + sinf(angle) * extent * 1.8f, center.y + extent * 0.9f,
                             center.z + cosf(angle) * extent * 1.8f}, center, {0, 1, 0}, 34, CAMERA_PERSPECTIVE};
            if (ShowPassives()) {
                if (!previewHeight[type]) previewHeight[type] = PreviewHeight(model,center);
                camera.position = {center.x + sinf(angle)*extent*2, center.y + std::tan(previewPitch)*extent*2,
                                   center.z - cosf(angle)*extent*2};
                camera.projection = CAMERA_ORTHOGRAPHIC;
                camera.fovy = previewHeight[type];
            }
            BeginMode3D(camera);
            const auto* paint = IsShipUnlocked(type) ? arcadeCosmox::equipped(type) : nullptr;
            if (paint) {
                auto& look = previewLooks[faction];
                if (!look.engineCount || look.shipId != type) look.prepare(type, model);
                // These cameras are already framed in the GLB's coordinates.
                look.draw(model, *paint, float(GetTime()), camera.position, MatrixInvert(look.fitting));
            } else DrawModel(model, {}, 1, WHITE);
            EndMode3D();
        }
        EndTextureMode();
    }
}

void ShipSelection::UnloadPreviews() {
    for (auto& look : previewLooks) {
        look.unloadShader();
        look = {};
    }
    for (auto& preview : factionPreview) {
        if (preview.id) UnloadRenderTexture(preview);
        preview = {};
    }
}

void ShipSelection::DrawFactionSelection() const {
    DrawRectangle(0, 0, uiWidth, uiHeight, {9, 20, 30, 255});
    DrawArcadeText(asteroidsMode ? "ASTEROIDS" : wingLeaderChallenge ? "WING LEADER" :
                   classicRiftFight ? "CLASSIC RIFT FIGHT" : "RIFT FIGHT",
                   91, 34, 19, gold);
    DrawArcadeText("Choose your ship", 90, 64, 48, paper);
    const bool details = ShowPassives(), pad = ArcadePad() >= 0;
    const auto* factions = asteroidsMode ? arcadeNames : riftNames;
    if (details)
        CenterText(pad ? PAD_WEST_TEXT "   Change faction       " PAD_ROLL_TEXT "   Switch passives"
                       : "Tab   Change faction       P   Switch passives", 867, 78, 18, muted);
    else
        CenterText(pad ? PAD_ROLL_TEXT "   Change faction" : "Tab   Change faction", 852, 82, 19, muted);
    DrawCreditsBadge(uiWidth - 200, 53, 18);
    for (int faction = 0; faction < factionCount; ++faction) {
        const auto pane = Pane(faction);
        const auto& ship = ships[factionShip[faction]];
        const int x = int(pane.x), y = int(pane.y), center = x + int(pane.width) / 2;
        const bool unlocked = CanLaunchShip(factionShip[faction]);
        Tile(pane, activeFaction == faction);
        if (faction != activeFaction && arcadeButtons::hovered(pane))
            DrawRectangleRoundedLinesEx(pane, 0.08f, 8, 2, muted);
        DrawArcadeText(TextFormat("The %s", factions[faction]), x + 24, y + 21, 32, accents[faction]);
        if (!classicRiftFight && campaign::isBomber(factionShip[faction]))
            DrawArcadeText("BOMBER", x + int(pane.width) - 24 - ArcadeWidth("BOMBER", 15), y + 31, 15, gold);
        DrawPreview(factionPreview[faction].texture, center, y + (details ? 50 : 60));
        for (int direction : {-1, 1}) {
            const auto arrow = Arrow(faction, direction);
            arcadeButtons::draw(arrow, direction < 0 ? "←" : "→", paper, 29);
        }
        const int row = int(Arrow(faction,1).y);
        const auto& name = arcadeCosmox::nickname(factionShip[faction]);
        if (unlocked && !name.empty()) {
            int size = 24;
            while (size > 16 && ArcadeWidth(name.c_str(), size) > 276) --size;
            std::string label = name;
            if (ArcadeWidth(label.c_str(), size) > 276) {
                while (!label.empty() && ArcadeWidth(label.c_str(), size) > 276 - ArcadeWidth("...", size))
                    label.pop_back();
                label += "...";
            }
            CenterText(label.c_str(), center, row + 2, size, paper);
            CenterText(ship.name.c_str(), center, row + 30, 16, accents[faction]);
        } else CenterText(ship.name.c_str(), center, row + 13, 27, paper);
        if (!unlocked)
            CenterText(GetUnlockRequirementText(factionShip[faction]), center, row + 53, 16, gold);
        else if (factionShip[faction] == campaign::lifelineId)
            CenterText(ArcadePad() >= 0 ? "Right stick sideways / Z X · Slide" : "Z / X · Slide",
                       center, row + 53, 16, muted);
        else if (factionShip[faction] == campaign::quickDraft.id)
            CenterText(ArcadePad() >= 0 ? (!classicRiftFight && !asteroidsMode
                       ? "D-pad ↑ · Reverse" : PAD_NORTH_TEXT " · Reverse") : "Ctrl · Reverse",
                       center, row + 53, 16, muted);
        else if (wingLeaderChallenge && factionShip[faction] == campaign::kestrel.id)
            CenterText("Boost or tailshot kill · 50% laser resist", center, row + 53, 16, muted);
        else if (wingLeaderChallenge && factionShip[faction] == campaign::sootMoth.id)
            CenterText("Twin hits within 150 m · 2 s burn", center, row + 53, 16, muted);
        else if (wingLeaderChallenge && factionShip[faction] == campaign::shrike.id)
            CenterText("Below 40% hull · Scrap lures fighters", center, row + 53, 16, muted);
        DrawLine(x + 24, row + 87, x + int(pane.width) - 24, row + 87, {82, 103, 118, 255});
        const char* labels[] = {"SHOT POWER", "SPEED", "BOOST"};
        const int values[] = {ship.shotPower, ship.speed, ship.boostMultiplier};
        for (int i = 0; i < 3; ++i) {
            const int statX = x + (2 * i + 1) * int(pane.width) / 6;
            CenterText(labels[i], statX, row + 100, 15, muted);
            CenterText(TextFormat("%d", values[i]), statX, row + 122, 27, accents[faction]);
        }
        if (details) DrawDetail(faction, factionShip[faction], shipDetails);
    }
    if (asteroidsMode)
        CenterText(TextFormat("Bombers launch with %d bombs", bomb::standardCapacity), 758, 780, 16, muted);
    else if (mission && !GetWingMission())
        CenterText("Your previous target belongs to this faction", 758, 780, 16, muted);
    else if (wingLeaderChallenge)
        CenterText("Survive the patrol for 30 seconds, then destroy the ace", 758, 780, 16, muted);
    else
        CenterText(TextFormat("Main rival  ·  %s or %s", factions[(activeFaction + 1) % factionCount],
                              factions[(activeFaction + 2) % factionCount]), 758, 780, 16, muted);
}
