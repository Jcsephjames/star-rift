#pragma once
#ifndef SHIP_SELECTION_HPP
#define SHIP_SELECTION_HPP

#include "raylib.h"
#include "difficulty.hpp"
#include <string>

const int MAX_SHIPS = 14;

struct ShipStats {
    std::string name;
    int shotPower;      // 1 - 10 for each stat
    int speed;
    int boostMultiplier;
};

class FlightDeck;
namespace wingMission { struct Posting; }

class ShipSelection {
private:
    static constexpr int factionCount = 3;
    RenderTexture2D factionPreview[factionCount]{};
    float previewHeight[MAX_SHIPS]{};
    int factionShip[factionCount]{0, 2, 9};
    int activeFaction = 0;
    bool shipDetails = false;
    void UpdateFactionSelection();
    void DrawFactionSelection() const;
    ShipStats ships[MAX_SHIPS]{};
    int shipSelection = 0;
    int difficultySelection = 0;
    const wingMission::Posting* mission = nullptr;
    const wingMission::Posting* alternate = nullptr;

public:
    enum class Action { None, Back, Launch };
    void InitShips();
    void SetInitialShip(int index,RiftDifficulty difficulty=RiftDifficulty::RIFT,
                        const wingMission::Posting* posting=nullptr);
    const wingMission::Posting* GetWingMission() const;
    Action Update();
    void Draw() const;
    void RenderPreviews(FlightDeck& deck);
    void UnloadPreviews();

    int GetSelectedShip() const { return shipSelection; }
    bool ShowingShipDetails() const { return shipDetails; }
    RiftDifficulty GetDifficulty() const { return static_cast<RiftDifficulty>(difficultySelection); }
    const ShipStats* GetShip(int index) const;
    bool IsCurrentShipUnlocked() const;
};

#endif // SHIP_SELECTION_HPP
