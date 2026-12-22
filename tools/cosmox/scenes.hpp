#pragma once

#include "renderer.hpp"
#include "../../header/ui/flybyScene.hpp"

namespace cosmox {
inline void drawScene(Renderer& model, Font font, const Ship& ship, const Design& design,
                      const Stats& stats, bool victory, float elapsed) {
    flyby::sky(victory, elapsed);
    const flyby::View view(model.halfSize, victory, elapsed);
    flyby::propulsion(view, model, engineColor(design.paint), design.paint.colors[5], victory, elapsed);
    BeginMode3D(view.camera);
    model.draw(design.paint, elapsed, view.camera.position, view.placement);
    EndMode3D();
    const char* title = design.name.empty() ? ship.name : design.name.c_str();
    const std::string hull = design.name.empty() ? ship.faction : std::string(ship.name) + "   /   " + ship.faction;
    const char* record = TextFormat("%d %s    /    %d %s    /    %d %s",
        stats.sorties, stats.sorties == 1 ? "sortie" : "sorties",
        stats.kills, stats.kills == 1 ? "kill" : "kills",
        stats.wins, stats.wins == 1 ? "victory" : "victories");
    flyby::caption(font, title, hull.c_str(), record, victory);
}

inline void unloadScenes() { lowOrbit::unload(); }
} // namespace cosmox
