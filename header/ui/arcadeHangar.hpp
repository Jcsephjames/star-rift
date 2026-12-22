#pragma once
#include <memory>

class FlightDeck;
class CosmoXScreen;
namespace wingMission { struct Posting; }

class ArcadeHangar {
public:
    enum class Action { None, Back, Shipyard, Workshop, History, CompareShips, Launch, Train };
    enum class Flight { RiftFight, Classic, Asteroids, WingLeader };

    ArcadeHangar();
    ~ArcadeHangar();
    // Defer texture work until the native frame, outside any gameplay canvas.
    void Open(int hull, bool landing=false, bool won=false);
    void OpenAcademy(int hull, int lesson);
    void LaunchFromSelection(int hull, const wingMission::Posting* mission=nullptr);
    Action Frame(FlightDeck& deck, CosmoXScreen& workshop, int width, int height);
    int SelectedShip() const;
    int SelectedLesson() const;
    Flight SelectedFlight() const;
    Flight PreviewFlight() const;
    bool InCrewHall() const;
    bool UsingJukebox() const;
    const wingMission::Posting* WingMission() const;
    void Unload();

private:
    struct State;
    std::unique_ptr<State> state;
    int pending=-1, pendingLesson=-1;
    bool arrival=false, victory=false, launchPending=false;
};
