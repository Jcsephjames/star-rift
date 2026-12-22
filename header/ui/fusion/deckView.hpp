#pragma once
#include "deckState.hpp"
#include "shipInspection.hpp"

namespace fusion {
// All preview resources are owned by the Arcade Flight Deck. They never
// modify the shared hulls, the campaign loadout, or an in-progress run.
struct DeckView {
    void update(const DeckState& state, DeckAction action, float dt);
    Camera3D camera(const DeckState& state, Camera3D wide, float x, float height,
                    int from, int to, float blend) const;
    ShipInspection pose(const DeckState& state, const ShipInspection& user, float focus) const;
    void prepare(int hull, const Model& model, const Model& escort);
    void unload();
    void drawPanels(const DeckState& state, int hull, int berth, Color accent) const;
    static void drawEntry(const DeckState& state, Rectangle rect, Color accent);
    static void drawRig(const DeckState& state, int hull, Matrix placement, const Model& escort);
    static void drawLights(const DeckState& state, int hull, Matrix placement, Camera3D camera);
private:
    int cachedHull=-1;
    std::array<RenderTexture2D,7> icons{};
    float railGun=0, aft=0;
};
} // namespace fusion
