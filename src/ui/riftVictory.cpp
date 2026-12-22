#include "classicRift.hpp"
#include "riftVictory.hpp"
#include "arcadeCosmox.hpp"
#include "arcadeFlyby.hpp"
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include "enemies.hpp"
#include "flightHud.hpp"
#include "globals.hpp"
#include "metaProgression.hpp"
#include "pauseMenu.hpp"
#include "riftEquipment.hpp"
#include "runModifiers.hpp"
#include "runSummary.hpp"
#include <algorithm>
#include <cmath>

namespace riftVictory {
Rectangle choiceBounds(int index, int) {
    return {574.f + 358.f*index, 648, 344, 78};
}

bool advancePressed(Sequence& scene) {
    if (scene.transition >= 0) return false;
    if (scene.elapsed < reportAt) return ConfirmPressed() || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    // A double tap to skip the blast must not also commit the pilot to a new wave.
    if (scene.elapsed < reportAt + .38f) return false;
    return UpdateRunActions(scene.selected, ChoiceCount, choiceBounds);
}

namespace {
constexpr int mid = uiWidth / 2;
constexpr Color ivory{255,247,224,255}, gold{255,199,108,255}, mint{126,239,207,255},
                grey{167,191,197,255}, line{68,98,106,255}, ink{7,19,27,255};

float smooth(float x) {
    x = std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}

void centre(const char* text, int x, int y, int size, Color tint, float spacing = 1) {
    const float width = MeasureTextEx(ArcadeFont(),text,size,spacing).x;
    DrawTextEx(ArcadeFont(),text,{std::round(x-width*.5f),float(y)},size,spacing,tint);
}

void right(const char* text, int edge, int top, int size, Color tint) {
    DrawArcadeText(text,edge-ArcadeWidth(text,size),top,size,tint);
}

// Centre the first reveal on the blast, then make room for the returning ship.
void insignia(float elapsed) {
    float reveal = smooth((elapsed-1.8f)/.48f);
    if (!reveal) return;
    const float rise = smooth((elapsed-reportAt+.48f)/.66f);
    const int x = mid - int(202*rise);
    const int y = 345 - int(251*rise);
    const int size = 86 - int(12*rise);
    const int gap = 14 - int(4*rise);
    const int span = int(MeasureTextEx(ArcadeFont(),"VICTORY",size,gap).x*.5f) + 26;
    waveSky::halo({float(x),float(y+size/2)},860,236,Fade(gold,.16f*reveal));
    for (int side : {-1,1}) {
        for (int i=0; i<3; ++i) {
            const float reach = (117-27*i)*smooth((elapsed-1.91f-.07f*i)/.5f);
            const float root = x + side*span, top = y + size*.5f-17+i*15;
            DrawLineEx({root,top},{root+side*reach,top-7},9-i*2,Fade(gold,reveal*(1-.19f*i)));
        }
    }
    centre("VICTORY",x,y+3,size,Fade(BLACK,.8f*reveal),gap);
    centre("VICTORY",x,y,size,Fade(ivory,reveal),gap);
    centre(TextFormat("%s   /   WAVE %d CLEAR",classicRiftFight?"CLASSIC RIFT FIGHT":"RIFT FIGHT",RIFT_FINALE_WAVE),
           x,y-32,17,Fade(gold,reveal),3);
}

void records(float t) {
    const auto best = NewRiftRecords();
    const int x = 204, edge = 560;
    char score[24], credits[24], scrap[24];
    FormatCreditsWithCommas(currentRun.score,score,sizeof(score));
    FormatCreditsWithCommas(lastRunCredits.total(),credits,sizeof(credits));
    FormatCreditsWithCommas(currentRun.totalScrap,scrap,sizeof(scrap));
    DrawArcadeText("COMBAT SCORE",x,247,16,grey);
    int size = 62;
    while (size > 30 && ArcadeWidth(score,size) > edge-x) --size;
    DrawArcadeText(score,x,271, size, ivory);
    if (best.score || best.time) {
        const char* message = best.score && best.time ? "PERSONAL BEST  ·  SCORE + TIME" :
                              best.score ? "NEW PERSONAL BEST  ·  SCORE" : "NEW PERSONAL BEST  ·  TIME";
        const float show = smooth((t-.35f)/.25f);
        DrawRectangle(x,351,edge-x,34,Fade(gold,show));
        centre(message,(x+edge)/2,360,16,Fade(ink,show));
    } else {
        DrawArcadeText(TextFormat("Peak multiplier   ×%d",currentRun.combat.peak),x,351,20,mint);
    }
    const int seconds = int(currentRun.time);
    auto stat = [&](int y, const char* label, const char* value, Color tint = ivory) {
        DrawArcadeText(label,x,y,20,grey);
        right(value,edge,y-1,22,tint);
    };
    stat(415,"Ships destroyed",TextFormat("%d",currentRun.kills));
    stat(455,"Flight time",TextFormat("%d:%02d",seconds/60,seconds%60));
    stat(495,"Scrap collected",scrap);
    DrawRectangle(x,542,edge-x,1,line);
    stat(562,"Credits banked",TextFormat("+%s CR",credits),gold);
}

// Classic drafts have no fitted rack. Use their highest scoring feats instead.
void highlights() {
    using Score = arcade::CombatScore;
    auto totals = currentRun.combat.totals;
    DrawArcadeText("COMBAT HIGHLIGHTS",643,247,16,grey);
    right("COUNT",1055,247,15,grey);
    right("POINTS",1235,247,15,grey);
    for (int i=0;i<4;++i) {
        auto top = std::max_element(totals.begin(),totals.end(),[](auto a,auto b){ return a.points < b.points; });
        if (!top->count) break;
        const int y = 283+i*80;
        DrawRectangle(643,y,592,1,line);
        DrawArcadeText(Score::rules[top-totals.begin()].label,643,y+28,20,ivory);
        right(TextFormat("%d",top->count),1055,y+27,22,ivory);
        char points[24];
        FormatCreditsWithCommas(top->points,points,sizeof(points));
        right(points,1235,y+27,22,mint);
        *top = {};
    }
}

void choices(int selection) {
    const auto& nickname = arcadeCosmox::nickname(player.starshipType);
    const char* title = nickname.empty() ? player.ship.name.c_str() : nickname.c_str();
    int size = 22;
    while (size > 12 && ArcadeWidth(title,size) > 388) --size;
    DrawArcadeText(title,164,651+(22-size)/2,size,ivory);
    const float hull = std::clamp(player.life / std::max(1.f, player.maxHealth),0.f,1.f);
    const Color tint = hull < .35f ? Color{255,138,96,255} : hull < .7f ? gold : mint;
    DrawArcadeText(TextFormat("Hull  %.0f / %.0f",std::max(1.f,player.life),player.maxHealth),164,689,18,tint);
    for (int i=0; i<16; ++i)
        DrawRectangle(346+13*i,694,10,10,i < hull*16 ? tint : line);

    for (int i=0; i<ChoiceCount; ++i) {
        const bool selected = selection == i;
        const auto bounds = choiceBounds(i,ChoiceCount);
        const int x = int(bounds.x)+20, y = int(bounds.y);
        const Color accent = i == Survival ? mint : gold;
        DrawRectangleRec(bounds,selected ? accent : Color{12,30,40,248});
        if (!selected) DrawRectangleLinesEx(bounds,2,line);
        DrawArcadeText(i == Survival ? "Continue to Survival" : "Return to hangar",
                       x,y+14,22,selected ? ink : ivory);
        DrawArcadeText(i == Survival ? TextFormat("Wave %d  ·  Enemy damage ×2",RIFT_FINALE_WAVE+1)
                                     : "Finish with a victory",
                       x,y+45,16,selected ? ink : grey);
        if (selected) right("→",int(bounds.x+bounds.width)-19,y+23,27,ink);
    }
    right(ArcadePad() >= 0 ? "←  →    Choose        " PAD_SOUTH_TEXT "    Confirm"
                           : "←  →    Choose        Enter    Confirm",1276,746,16,grey);
}

void report(float t, int selection) {
    const float appear = smooth(t/.38f);
    if (appear == 0) return;
    const float arrival = smooth(t/.82f);
    const Vector2 berth{Lerp(920,1060,arrival),Lerp(-100,105,arrival)};
    arcadeFlyby::drawShip(berth,Lerp(108,172,arrival),t,true);
    BeginMode2D({{0,(1-appear)*32*uiScale},{},0,uiScale});
    DrawRectangle(164,208,1112,420,{7,19,27,239});
    DrawRectangle(164,208,1112,2,gold);
    DrawRectangle(601,245,1,345,line);
    records(t);
    const riftGear::PerformanceRows equipment;
    if (equipment.count) DrawEquipmentBreakdown(equipment,643,247,592,EquipmentLayout::Victory);
    else highlights();
    DrawRectangle(164,626,1112,2,line);
    choices(selection);
    DrawRectangle(164,208,1112,562,Fade(ink,1-appear));
    EndMode2D();
}

void recovery(float t, float before) {
    const float zoomOut = smooth((t-2.15f)/.85f);
    const float alpha = 1-smooth((t-2.55f)/.45f);
    const float fill = smooth(t/1.55f);
    const auto camera = flight::arcadeView(player.position).camera();
    // Track the real pilot back to their position on the playfield, including
    // a ship near a wrap seam or the edge of the handheld follow camera.
    const Vector2 start{screenWidth*.5f,screenHeight*.5f};
    const auto finish = GetWorldToScreen2D(player.position,camera);
    const auto at = Vector2Lerp(start,finish,zoomOut);
    const float zoom = Lerp(2.65f,camera.zoom,zoomOut);
    waveSky::halo(at,810,810,Fade(mint,.15f*(1-zoomOut)));
    BeginMode2D({at,player.position,0,zoom});
    player.Draw(gameWidth,gameHeight);
    EndMode2D();
    BeginMode2D({{}, {}, 0, uiScale});
    const Vector2 p = Vector2Scale(at,1/uiScale);
    const float radius = 124 - 75*zoomOut;
    for (int i=0;i<36;++i) {
        const float a = 10.f*i-90;
        DrawRing(p,radius-4,radius,a,a+7,3,Fade(i<36*fill ? mint : line,1-zoomOut));
    }
    centre(TextFormat("SURVIVAL   /   WAVE %d",RIFT_FINALE_WAVE+1),mid,102,22,Fade(gold,alpha),3);
    centre(TextFormat("%d",std::max(1,3-int(t))),mid,140,88,Fade(ivory,alpha));
    centre("Enemy damage ×2",mid,233,20,Fade(grey,alpha));
    const float hp = Lerp(before,player.life,fill);
    centre(TextFormat("HULL   %.0f / %.0f",hp,player.maxHealth),mid,578,23,Fade(mint,alpha),2);
    const bool boost = !IsBoostDisabled();
    const char* status = fill < 1 && before < player.life ? "Repairing hull" :
                         boost ? "Boost recharged" : "Systems ready";
    centre(status,mid,620,20,Fade(ivory,alpha));
    EndMode2D();
}
} // namespace

void draw(const Sequence& scene, float hullBeforeRepair) {
    if (scene.transition >= 0 && scene.selected == Survival) {
        recovery(scene.transition,hullBeforeRepair);
        return;
    }
    const float elapsed = scene.elapsed;
    flagshipCinematic::draw(GetRiftRival(),elapsed);
    BeginMode2D({{}, {}, 0, uiScale});
    if (elapsed >= reportAt) {
        DrawRectangle(0,0,uiWidth,uiHeight,{3,12,21,115});
        waveSky::halo({mid,370},1460,940,{30,120,127,57});
    } else {
        const auto target = GetRiftBossName(RIFT_FINALE_WAVE);
        const char* state = elapsed < flagshipCinematic::burstAt ? "Reactor critical" : "Flagship destroyed";
        const float opacity = smooth(elapsed/.25f)*smooth((reportAt-elapsed)/.36f);
        centre(TextFormat("%s    /    %s",target,state),mid,744,25,Fade(ivory,opacity));
        right(ArcadePad() >= 0 ? PAD_SOUTH_TEXT "   Skip" : "Enter   Skip",1390,750,17,Fade(grey,opacity));
    }
    // Carry the chosen celebration from the flagship reveal into the ship's
    // berth, behind the returning hull and clear of the stats and prompts.
    if (elapsed>1.8f) {
        const float reveal=smooth((elapsed-1.8f)/.38f);
        const float move=smooth((elapsed-reportAt+.48f)/1.30f);
        const Vector2 centre{Lerp(float(mid),1060,move),Lerp(383,105,move)};
        arcadeFlyby::drawCelebration(centre,reveal*Lerp(1.05f,.39f,move),elapsed-1.8f);
    }
    insignia(elapsed);
    EndMode2D();
    if (elapsed >= reportAt) report(elapsed-reportAt,scene.selected);
    if (scene.transition >= 0)
        DrawRectangle(0,0,screenWidth,screenHeight,Fade(ink,smooth(scene.transition/returnDuration)));
}
}
