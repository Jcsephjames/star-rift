#include "arcadeFlyby.hpp"
#include "arcadeCosmox.hpp"
#include "arcadeText.hpp"
#include "flightDeck.hpp"
#include "flybyScene.hpp"
#include "globals.hpp"
#include "metaProgression.hpp"
#include "../../tools/cosmox/effects.hpp"

namespace arcadeFlyby {
namespace {
static_assert(MAX_SHIPS == std::size(flyby::sockets));
// FlightDeck owns the GLB for the entire run, including retries and the report.
const Model* selected = nullptr;
cosmox::CoatedHull hull;
}

void select(FlightDeck& deck, int ship) {
    selected = &deck.GetPlayableHull(ship);
    if (!selected->meshCount) {
        selected = nullptr;
        return;
    }
    const auto* look=arcadeCosmox::equipped(ship);
    if (look) hull.prepare(ship,*selected);
    else hull.fit(ship,*selected);
    // The Crimson Blades mount to these same sockets on melee-only ships.
    if (!player.ship.hasLasers && !(look && look->reward==2)) hull.muzzleCount = 0;
}

void unload() {
    selected=nullptr;
    hull.unloadShader();
}

void drawCelebration(Vector2 centre,float scale,float elapsed) {
    const auto* look=arcadeCosmox::equipped(player.starshipType);
    if (!look || scale<=0 || look->victory==cosmox::victoryCount-1) return;
    rlPushMatrix();
    rlTranslatef(centre.x,centre.y,0);
    rlScalef(scale,scale,1);
    rlTranslatef(-495,-375,0);
    cosmox::fx::celebration(*look,elapsed);
    rlPopMatrix();
}

void drawShip(Vector2 centre, float height, float elapsed, bool victory) {
    if (!selected || hull.shipId != player.starshipType) return;
    const flyby::View view(hull.halfSize,victory,elapsed,centre,height,uiHeight);
    if (const auto* look=arcadeCosmox::equipped(hull.shipId)) {
        // Keep the launch volley while letting the workshop's 3D jets and
        // trails sit behind the painted hull in the same depth buffer.
        if (!victory && player.ship.hasLasers) {
            BeginMode2D({{}, {}, 0, uiScale});
            flyby::propulsion(view,hull,look->colors[4],look->colors[5],false,elapsed,false);
            EndMode2D();
        }
        BeginMode3D(view.camera);
        hull.draw(*selected,*look,elapsed,view.camera.position,view.placement);
        cosmox::fx::drawWake(hull,*look,elapsed,view.camera,view.placement,victory);
        EndMode3D();
        return;
    }
    const auto faction = player.ship.allegiance;
    const Color engine = faction==ShipAllegiance::REBELLION ? Color{105,244,253,255} : Color{255,152,44,255};
    const Color beam = faction == ShipAllegiance::EMPIRE ? Color{255,101,64,255} :
                       faction == ShipAllegiance::OUTCASTS ? Color{213,255,251,255} : Color{255,179,71,255};
    BeginMode2D({{}, {}, 0, uiScale});
    flyby::propulsion(view,hull,engine,beam,victory,elapsed);
    EndMode2D();

    Model model = *selected;
    model.transform = MatrixMultiply(model.transform,MatrixMultiply(hull.fitting,view.placement));
    BeginMode3D(view.camera);
    DrawModel(model,{},1,WHITE);
    hull.drawFittings(view.placement,elapsed,engine,beam,beam);
    EndMode3D();
}

void drawLaunch(float elapsed) {
    flyby::sky(false,elapsed,uiScale);
    drawShip({925,324},570,elapsed,false);
    BeginMode2D({{}, {}, 0, uiScale});
    const int id = player.starshipType, seconds = int(shipPlayTime[id]);
    const auto faction = player.ship.allegiance;
    const char* fleet = faction == ShipAllegiance::EMPIRE ? "Foundry" :
                        faction == ShipAllegiance::OUTCASTS ? "Outcasts" : "Relay";
    // Only flight time and kills are lifetime per-hull counters in Arcade.
    const int wins = asteroidsMode ? asteroidsVictories : riftVictories;
    const char* record = TextFormat("%dh %02dm flown    /    %d %s    /    %d %s %s",
        seconds/3600, seconds/60%60, shipKills[id], shipKills[id]==1 ? "kill" : "kills",
        wins, asteroidsMode ? "Asteroids" : "Rift Fight", wins==1 ? "victory" : "victories");
    const auto& nickname=arcadeCosmox::nickname(id);
    const char* title=nickname.empty()?player.ship.name.c_str():nickname.c_str();
    const char* subtitle=nickname.empty()?fleet:TextFormat("%s   /   %s",player.ship.name.c_str(),fleet);
    flyby::caption(ArcadeFont(),title,subtitle,record,false,
                   std::clamp((elapsed-.28f)/.24f,0.f,1.f));
    const float fade = std::clamp(std::min(elapsed/.15f,(duration-elapsed)/.35f),0.f,1.f);
    DrawRectangle(0,0,uiWidth,uiHeight,Fade(flyby::ink,1-fade));
    EndMode2D();
}
} // namespace arcadeFlyby
