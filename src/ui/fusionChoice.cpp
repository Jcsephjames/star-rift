#include "fusionChoice.hpp"
#include "academy.hpp"
#include "fusionDiscovery.hpp"
#include "saveData.hpp"
#include "fusion/scene.hpp"
#include "arcadeButtons.hpp"
#include "arcadeText.hpp"
#include "audio.hpp"
#include "cardDraft.hpp"
#include "flightDeck.hpp"
#include "playtestLog.hpp"
#include "runModifiers.hpp"
#include <string_view>

namespace riftGear {
namespace {
// The numbered choreography in the playtest must always match the live pair.
constexpr bool sameRecipes() {
    if (fusionRecipes.size()!=fusion::recipes.size()) return false;
    for (unsigned i=0; i<fusionRecipes.size(); ++i) {
        const auto& r=fusion::recipes[i];
        const auto& f=fusionRecipes[i];
        const std::string_view a=name(f.primary), b=name(f.partner);
        if (std::string_view(r.name)!=f.name ||
            !((a==r.first && b==r.second) || (a==r.second && b==r.first))) return false;
    }
    return true;
}
static_assert(sameRecipes());

constexpr Rectangle accept{56,534,218,66}, decline{290,534,258,66};
constexpr Color ink{7,15,24,255}, paper{245,244,231,255}, muted{158,182,196,255},
                card{19,34,47,255}, rule{48,72,87,255}, teal{114,236,208,255}, amber{255,191,87,255};

void text(const char* value,int x,int y,int size,Color colour,int maxWidth=0) {
    while (maxWidth && size>13 && ArcadeWidth(value,size)>maxWidth) --size;
    DrawArcadeText(value,x,y-size/2,size,colour);
}
void right(const char* value,int x,int y,int size,Color colour) {
    text(value,x-ArcadeWidth(value,size),y,size,colour);
}
void panel(Rectangle box,Color fill,Color stroke) {
    DrawRectangleRounded(box,.14f,5,fill);
    DrawRectangleRoundedLinesEx(box,.14f,5,1.6f,stroke);
}
void action(Rectangle rect,const char* caption,const char* key,bool selected) {
    panel(rect,selected?amber:card,selected?amber:rule);
    text(caption,int(rect.x)+18,567,22,selected?ink:paper);
    right(key,int(rect.x+rect.width)-17,567,16,selected?ink:muted);
}

void ingredient(Kind k,int x) {
    // Card rarity is independent of the accumulated level on an item.
    Color c=muted;
    const char* rarity="EQUIPMENT";
    for (int i=runMods.acquiredCount-1;i>=0;--i) {
        const auto& a=runMods.acquired[i];
        if (a.upgradeId!=id(k)) continue;
        c=GetUpgradeRarityColor(a.rarity);
        rarity=GetUpgradeRarityName(a.rarity);
        break;
    }
    panel({float(x),259,223,99},card,ColorLerp(rule,c,.5f));
    text(rarity,x+16,284,16,c);
    right(TextFormat("LV %d",level(k)),x+207,284,16,muted);
    text(name(k),x+16,326,21,paper,193);
}

void equipmentBar(Fusion f,bool pad) {
    DrawRectangle(56,627,1328,2,rule);
    text("EQUIPMENT",56,655,17,muted);
    right(TextFormat("%d / %d   EQUIPPED",rack.count,slotCount),1384,655,17,paper);
    for (int i=0;i<slotCount;++i) {
        const int x=56+i*335;
        const auto& slot=rack.slots[i];
        const bool paired=i<rack.count && fusionFor(slot.type)==f;
        const Color stroke=paired?fusion::recipes[int(f)].colour:rule;
        panel({float(x),681,323,73},i<rack.count?card:ink,stroke);
        if (i>=rack.count) {
            text("Empty slot",x+22,717,20,muted);
            continue;
        }
        DrawEquipmentSlotIcon(slot,{float(x+37),717},30,paired?stroke:muted);
        text(name(slot),x+71,717,20,paper,178);
        const auto button=slot.button;
        right(button<0?"AUTO":pad?controls[button].padText:controls[button].keyText,
              x+303,717,15,paired?stroke:muted);
    }
}
} // namespace

void updateFusionChoice() {
    const float dt=std::min(GetFrameTime(),.1f);
    choice.clock+=dt;
    if (choice.playing()) {
        choice.reveal+=dt;
        if (choice.reveal>=fusion::Preview::cycle ||
            (choice.reveal>.28f && (ConfirmPressed() || BackPressed() || arcadeButtons::clicked(accept))))
            choice={};
        return;
    }
    if (!academy::active()) {
        const bool previous=choice.keep;
        if (PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT) || IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A))
            choice.keep=false;
        if (PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D))
            choice.keep=true;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (arcadeButtons::hovered(accept)) choice.keep=false;
            if (arcadeButtons::hovered(decline)) choice.keep=true;
        }
        if (previous!=choice.keep) PlaySfx(SfxId::CARD_DRAFT_MOVE);
        if (BackPressed() || arcadeButtons::clicked(decline) || (ConfirmPressed() && choice.keep)) {
            LogPlaytestEvent("fusion_declined",name(choice.recipe));
            choice={};
            PlaySfx(SfxId::MENU_NAVIGATE);
            return;
        }
    }
    if (ConfirmPressed() || arcadeButtons::clicked(accept)) {
        if (!combine(choice.recipe)) { choice={}; return; }
        if (!academy::active()) {
            LogPlaytestEvent("fusion_combined",name(choice.recipe),"",rack.count);
            if (!discovered(choice.recipe)) {
                fusionDiscoveries.set(int(choice.recipe));
                SaveGameData();
            }
        }
        choice.reveal=0;
        PlaySfx(SfxId::UPGRADE_SELECT);
    }
}

void drawFusionChoice(FlightDeck& deck, Camera2D ui) {
    if (!choice.open()) return;
    const int index=int(choice.recipe);
    const auto& r=fusion::recipes[index];
    const auto& f=fusionRecipes[index];
    const bool pad=ArcadePad()>=0;
    const bool playing=choice.playing();
    fusion::Preview preview;
    preview.select(index);
    preview.hull=player.ship.type;
    preview.clock=choice.clock;
    if (playing) {
        preview.play();
        preview.elapsed=choice.reveal;
    }
    BeginMode2D(ui);
    DrawRectangle(0,0,uiWidth,uiHeight,ink);
    fusion::backdrop({982,406},r.colour,preview.clock*.55f,353,145,uiWidth,uiHeight);
    EndMode2D();
    // Borrow the hangar's loaded models. The 3D camera uses native window
    // coordinates, with the same letterbox and scale as the regular draft UI.
    const auto& model=deck.GetPlayableHull(preview.hull);
    if (model.meshCount) {
        const auto camera=fusion::cameraFor(preview,model,{262,-49},GetScreenHeight()/ui.zoom);
        fusion::drawScene(preview,model,deck.GetPlayableHull(5),deck.GetPlayableHull(9),camera);
    }

    BeginMode2D(ui);
    for (int i=0;i<3;++i) DrawLineEx({56+i*13.f,66},{67+i*13.f,38},6,teal);
    text(academy::active() ? "FLIGHT ACADEMY   /   ENGINEERING TRIAL" : "RIFT FIGHT   /   EQUIPMENT",110,52,21,paper);
    right(fusion::mountsFor(preview.hull).name,1384,52,21,muted);
    DrawRectangle(56,88,1328,2,rule);
    DrawRectangle(56,88,74,3,teal);
    text(!playing?"FUSION AVAILABLE":preview.assembly()<1?"COMBINING":"FUSION COMPLETE",56,145,20,teal);
    text(r.name,53,201,58,paper,504);
    const bool firstIsPrimary=std::string_view(r.first)==name(f.primary);
    ingredient(firstIsPrimary?f.primary:f.partner,56);
    ingredient(firstIsPrimary?f.partner:f.primary,325);
    text("+",291,309,26,teal);
    text(r.effect,56,410,22,paper,496);
    const int binding=fusionBinding(choice.recipe);
    const char* command=binding<0?"Auto":pad?controls[binding].padText:controls[binding].keyText;
    text(playing?TextFormat("1 slot freed    /    %s",command):"Combine to free one equipment slot.",56,475,22,teal,500);
    if (playing) {
        action(accept,"Skip",pad?PAD_SOUTH_TEXT:"Enter",false);
        DrawRectangle(290,565,258,3,rule);
        DrawRectangle(290,565,int(258*choice.reveal/fusion::Preview::cycle),3,r.colour);
    } else {
        const bool keep=choice.keep;
        action(accept,"Combine",keep?"":pad?PAD_SOUTH_TEXT:"Enter",!keep);
        if (academy::active()) {
            text("In Rift Fight you can also",302,554,18,muted,246);
            text("keep both items separate.",302,580,18,muted,246);
        } else action(decline,"Keep separate",keep?(pad?PAD_SOUTH_TEXT:"Enter"):(pad?PAD_EAST_TEXT:"Back"),keep);
    }
    equipmentBar(choice.recipe,pad);
    EndMode2D();
}
} // namespace riftGear
