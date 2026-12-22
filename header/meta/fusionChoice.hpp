#pragma once
#include "riftEquipment.hpp"

class FlightDeck;

namespace riftGear {
// The whole choice (including its reveal) runs under the draft's combat pause.
// Count time in update frames, so opening the pause menu freezes the reveal too.
struct FusionChoice {
    Fusion recipe = Fusion::None;
    bool keep = false;
    float clock = 0;
    float reveal = -1;
    bool open() const { return validFusion(recipe); }
    bool playing() const { return reveal >= 0; }
};
inline FusionChoice choice;
void updateFusionChoice();
void drawFusionChoice(FlightDeck& deck, Camera2D ui);
} // namespace riftGear
