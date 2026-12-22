#include "capturedTech.hpp"
#include "arcadeButtons.hpp"
#include "arcadeInput.hpp"
#include "audio.hpp"
#include "cardDraft.hpp"
#include "enemies.hpp"
#include <algorithm>
#include <string>

namespace riftGear {
namespace {
constexpr Color paper{241,242,235,255}, muted{180,199,211,255}, mint{132,235,212,255};
constexpr Color focus{247,190,105,255}, line{75,96,112,255};
constexpr double entrance = .30;
constexpr Rectangle backButton{52,731,145,49};

bool offering() { return capture.page == CapturePage::Offer; }
bool replacing() { return capture.page == CapturePage::Replace; }
bool salvaging() { return capture.page == CapturePage::Salvage; }
int cardCount() {
    return offering() ? 1 + int(rack.count > 0) + int(phaseOffered())
                      : replacing() ? rack.count : capture.rewardCount;
}

Rectangle choiceRect(int i) {
    const int width = offering() ? (cardCount() == 3 ? 439 : 658) : 322;
    const int gap = offering() ? 20 : 16;
    const int left = (uiWidth - (width + gap)*cardCount() + gap)/2;
    const float x = float(left + (width + gap)*i);
    if (salvaging()) return {x,178,float(width),475};
    return {x,466,float(width),226};
}

void fit(const char* text, int x, int y, int size, int width, Color color) {
    while (size > 12 && ArcadeWidth(text,size) > width) --size;
    DrawArcadeText(text,x,y,size,color);
}

void centered(const char* text, int center, int y, int size, Color color) {
    DrawArcadeText(text,center - ArcadeWidth(text,size)/2,y,size,color);
}

void description(const char* text) {
    // Keep the portrait column clear, even for longer two-part effects.
    std::string first(text);
    while (ArcadeWidth(first.c_str(),22) > 770) {
        auto at = first.rfind(' ');
        if (at == std::string::npos) break;
        first.resize(at);
    }
    DrawArcadeText(first.c_str(),293,259,22,paper);
    if (text[first.size()]) fit(text + first.size() + 1,293,288,22,770,paper);
}

const char* keyPair(int index) {
    return index < 0 ? "Automatic" : TextFormat("Button %s  /  Key %s",controls[index].padText,controls[index].keyText);
}

void drawReward() {
    const auto& pilot = *capture.leader;
    const Color gold = GetUpgradeRarityColor(UpgradeRarity::LEGENDARY);
    const char* tier = capture.wave == RIFT_ADMIRAL_WAVE ? "ADMIRAL" : "CAPTAIN";
    DrawArcadeText(TextFormat("WAVE %d   /   %s DEFEATED",capture.wave,tier),52,38,20,gold);
    DrawArcadeText("Captured technology",50,71,45,paper);
    const char* count = TextFormat("Equipment  %d / %d",rack.count,slotCount);
    int x = uiWidth - 52 - ArcadeWidth(count,20);
    DrawArcadeText(count,x,84,20,mint);
    for (int i = 0; i < rack.count; ++i)
        DrawEquipmentSlotIcon(rack.slots[i],{float(x - 30 - 43*(rack.count-1-i)),94},32,mint);

    const Rectangle hero{52,146,uiWidth-104,236};
    DrawRectangleRounded(hero,.07f,8,{18,32,44,255});
    DrawRectangleRoundedLinesEx(hero,.07f,8,1,line);
    const Vector2 center{173,264};
    DrawUpgradeIcon(id(capture.item),center,128,gold);
    const char* faction = capture.item == Kind::Cloak || capture.item == Kind::Relay ? "REBELLION" :
                          capture.item == Kind::Siege || capture.item == Kind::Drive ? "EMPIRE" : "OUTCASTS";
    DrawArcadeText(capture.item == Kind::Phase ? "LEGENDARY MODULE" :
                    TextFormat("LEGENDARY   /   %s",faction),293,172,17,gold);
    DrawArcadeText(name(capture.item),291,200,41,paper);
    description(captureDescription(capture.item));
    int low = captureRank(), high = low;
    if (offering() && rack.count == slotCount) {
        const auto levels = std::minmax_element(rack.slots.begin(),rack.slots.end(),
            [](const Slot& a, const Slot& b) { return a.rank < b.rank; });
        low = levels.first->rank;
        high = levels.second->rank;
    }
    const char* timing = low == high
        ? TextFormat("Level %d    ·    %.3gs active    ·    %.3gs cooldown",low,
                     duration(capture.item,low),cooldown(capture.item))
        : TextFormat("%.3g–%.3gs active by slot level    ·    %.3gs cooldown",
                     duration(capture.item,low),duration(capture.item,high),cooldown(capture.item));
    DrawArcadeText(timing,293,333,20,mint);
    DrawLine(1088,169,1088,359,line);
    DrawRectangle(1168,165,140,140,{9,21,34,255});
    const auto& face = *pilot.portrait;
    if (face.id) DrawTextureEx(face,{1168,165},0,140.f/face.width,WHITE);
    else centered(pilot.callsign,1238,223,22,pilot.accent);
    DrawRectangleLinesEx({1167,164,142,142},2,pilot.accent);
    centered(pilot.name,1238,325,21,pilot.accent);
}

void drawOffer(int i, int x, int y, int width) {
    const bool full = rack.count == slotCount;
    if (phaseOffered() && i == cardCount()-1) {
        DrawArcadeText(full ? "REPLACE" : "INSTALL",x,y+23,18,focus);
        fit("Phase",x-1,y+57,33,width,paper);
        fit("Pass through ships and asteroids.",x,y+105,21,width,muted);
        fit("Weapons pause. Clear obstacles before expiry.",x,y+130,18,width,muted);
        DrawLine(x,y+157,x+width,y+157,line);
        const char* timing = full
            ? TextFormat("Duration scales with slot level  ·  %.3gs recharge",cooldown(Kind::Phase))
            : TextFormat("%.3gs active  ·  %.3gs recharge",duration(Kind::Phase,captureRank()),cooldown(Kind::Phase));
        fit(timing,x,y+177,21,width,mint);
        return;
    }
    const bool two = capture.upgrades == 2;
    const char* action = i ? "SALVAGE" : full ? "REPLACE" : "INSTALL";
    DrawArcadeText(action,x,y+23,18,i ? mint : focus);
    const char* title = i ? (two ? "Choose two free upgrades" : "Choose one free upgrade")
                          : full ? "Replace a piece of equipment" : TextFormat("Install %s",name(capture.item));
    fit(title,x-1,y+57,33,width,paper);
    const char* detail = i ? TextFormat("Dismantle %s and keep your current gear.",name(capture.item))
                           : full ? "Choose which item to give up on the next screen."
                                  : TextFormat("Add it to slot %d. Your other gear stays in place.",rack.count+1);
    fit(detail,x,y+112,21,width,muted);
    DrawLine(x,y+157,x+width,y+157,line);
    const char* result = i ? (two ? "Draw fresh equipment cards for each pick." : "Pick from a random hand of equipment upgrades.")
                           : full ? "Keep the slot level and its assigned button."
                                  : TextFormat("Level %d    ·    %s",captureRank(),keyPair(captureBinding(rack.count)));
    fit(result,x,y+177,21,width,mint);
}

void drawSlot(int i, int x, int y, int width) {
    const auto& s = rack.slots[i];
    const auto type = s.type;
    const char* button = keyPair(binding(type));
    DrawArcadeText(TextFormat("SLOT %d",i+1),x,y+20,16,muted);
    DrawArcadeText(button,x+width-ArcadeWidth(button,16),y+20,16,muted);
    DrawEquipmentSlotIcon(s,{float(x+24),float(y+84)},46,paper);
    fit(name(s),x+60,y+70,25,width-60,paper);
    DrawLine(x,y+121,x+width,y+121,line);
    fit(TextFormat("→ %s",name(capture.item)),x,y+139,25,width,focus);
    fit(TextFormat("Lv %d   ·   %s",s.rank,keyPair(captureBinding(i))),x,y+180,19,width,mint);
}

void drawSalvage() {
    const auto& pilot = *capture.leader;
    const auto& face = *pilot.portrait;
    if (face.id) DrawTextureEx(face,{52,41},0,96.f/face.width,WHITE);
    else centered(pilot.callsign,100,81,16,pilot.accent);
    DrawRectangleLinesEx({51,40,98,98},2,pilot.accent);
    DrawArcadeText(TextFormat("WAVE %d   /   SALVAGE",capture.wave),175,45,20,pilot.accent);
    DrawArcadeText("Choose a free equipment upgrade",173,82,42,paper);
    const int total = capture.wave == RIFT_ADMIRAL_WAVE ? 2 : 1;
    const char* pick = TextFormat("Pick %d of %d",total-capture.upgrades+1,total);
    DrawArcadeText(pick,uiWidth-52-ArcadeWidth(pick,28),49,28,mint);
    const char* source = TextFormat("%s salvaged",name(capture.item));
    DrawArcadeText(source,uiWidth-52-ArcadeWidth(source,19),100,19,muted);
    for (int i=0; i<cardCount(); ++i)
        DrawDraftCard(capture.rewards[i],choiceRect(i),i==capture.selection);
    const char* note = capture.upgrades == 2 ? "Your next pick will come from a fresh hand."
                                             : "You keep your scrap and your progress toward the next draft.";
    centered(note,uiWidth/2,692,20,mint);
}
} // namespace

void updateCapture() {
    if (!captureOpen() || GetTime() - capture.openedAt < entrance) return;
    if (replacing() && (BackPressed() || arcadeButtons::clicked(backButton))) {
        backCapture();
        return;
    }
    const int count = cardCount();
    if (count == 0) return;
    const int old = capture.selection;
    const bool left = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
    const bool right = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
    const int step = left || right ? int(right)-int(left) : MenuVerticalStep();
    capture.selection = (old + step + count) % count;
    const bool pointing = arcadeButtons::pointing();
    for (int i=0; i<count; ++i) {
        if (pointing && arcadeButtons::hovered(choiceRect(i))) capture.selection = i;
        if (IsKeyPressed(KEY_ONE+i) || arcadeButtons::clicked(choiceRect(i))) {
            chooseCapture(i);
            return;
        }
    }
    if (capture.selection != old) PlaySfx(SfxId::LEGENDARY_DRAFT_MOVE);
    if (ConfirmPressed()) chooseCapture(capture.selection);
}

void drawCapture() {
    if (!captureOpen()) return;
    const float progress = std::clamp(float((GetTime()-capture.openedAt)/entrance),0.f,1.f);
    DrawRectangle(0,0,uiWidth,uiHeight,Fade({6,15,23,255},.85f+.10f*progress));
    if (salvaging()) {
        drawSalvage();
    } else {
        drawReward();
        const char* heading = replacing() ? "Choose an item to replace"
                                         : rack.count ? "Choose your reward" : "Equip your reward";
        DrawArcadeText(heading,52,411,29,paper);
        const char* note = replacing() ? "Item-specific upgrades are lost"
            : rack.count ? "Your scrap stays untouched" : "No equipment to upgrade yet";
        DrawArcadeText(note,uiWidth-52-ArcadeWidth(note,19),418,19,replacing() ? focus : muted);
        for (int i=0; i<cardCount(); ++i) {
            const auto rect = choiceRect(i);
            const bool selected = capture.selection == i;
            DrawRectangleRounded(rect,.07f,8,selected ? Color{28,44,55,255} : Color{18,32,44,255});
            DrawRectangleRoundedLinesEx(rect,.07f,8,selected ? 3 : 1,selected ? focus : line);
            if (offering()) drawOffer(i,int(rect.x)+28,int(rect.y),int(rect.width)-56);
            else drawSlot(i,int(rect.x)+19,int(rect.y),int(rect.width)-38);
        }
    }
    const bool pad = ArcadePad() >= 0;
    if (replacing()) arcadeButtons::draw(backButton,"←  Back",muted);
    const char* hint = pad ? "Left / Right   Browse      " PAD_SOUTH_TEXT "   Choose"
                           : "A / D   Browse      Enter   Choose";
    if (cardCount() == 1) hint = pad ? PAD_SOUTH_TEXT "   Choose" : "Enter   Choose";
    if (replacing()) hint = TextFormat("%s      %s   Back",hint,pad ? PAD_EAST_TEXT : "Backspace");
    centered(hint,uiWidth/2,746,18,muted);
}
} // namespace riftGear
