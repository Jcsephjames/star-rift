#pragma once
#include "raylib.h"
#include "equipment.hpp"
#include "shipSelection.hpp"
#include "shipInspection.hpp"
#include "fusion/deckView.hpp"

namespace campaign { struct Profile; }

class FlightDeck {
  public:
    const Model& GetPlayableHull(int shipType);
    const Model& GetCombatHull(int shipType);
    void DrawEquippedHull(int shipType, const campaign::Loadout& fit, Matrix placement, float time) const;
    void Open(int shipType);
    void OpenPicker(int shipType); // Browse without spending credits or changing the active ship.
    void OpenShipyard(int shipType); // Buying a hull and bringing it to the pad are separate actions.
    int PickedShip() const { return pickedShip; }
    bool Update(); // True when leaving the deck. Back leaves PickedShip() at -1.
    void RenderPreviews();
    void Draw() const;

    enum class BayView { Setup, Hangar, Assignment, Equipment };
    static int CampaignBerthAt(float focus, const campaign::Profile& profile, Vector2 point);
    static Vector2 CampaignShipPoint(float focus, int berth, Vector3 local, const ShipInspection& pose = {});
    bool HitCampaignShip(float focus, int berth, int ship, Vector2 mouse, const ShipInspection& pose,
                         BayView view) const;
    void DrawCampaignBay(float focus, const campaign::Profile& profile, BayView view = BayView::Setup,
                         const ShipInspection& pose = {});
    void Unload();

  private:
    Model hulls[MAX_SHIPS + 2]{}; // Playable ships followed by the two flagship models.
    struct Sockets {
        std::array<Vector3,campaign::equipmentSlotCount> mounts;
        float roof;
    };
    Sockets sockets[MAX_SHIPS + 2]{};
    Texture2D walls[3]{};
    Texture2D floor{};
    Texture2D signs[6]{};
    bool loaded = false;
    enum class Mode { FlightDeck, Preview, Shipyard };
    Mode mode = Mode::FlightDeck;
    int pickedShip = -1;
    int faction = 0;
    int berth[3]{};
    ShipInspection inspection;
    fusion::DeckState viewer;
    fusion::DeckView viewerArt;
    float rail = 0;
    float previousRail = 0, pan = 1;
    void changePreviewShip(int step);
    float deckFade = 0;
    float noticeTime = 0;
    bool purchased = false;
};
