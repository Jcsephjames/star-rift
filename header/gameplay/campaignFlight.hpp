#pragma once
#include "campaignFaction.hpp"
#include "operation.hpp"
#include "equipment.hpp"
#include "riftCombat.hpp"
#include "contact.hpp"
#include "aetherMine.hpp"
#include "laser.hpp"
#include "bombModel.hpp"
#include "orbitRadar.hpp"
#include "riftShape.hpp"
#include <algorithm>
#include <optional>
#include <random>
#include <vector>

namespace campaign {
constexpr float worldWidth = 3800, worldHeight = 2600;
constexpr float patrolRadius = 540;
constexpr float currentRadius = 125, rescueRadius = 110, blastRadius = 155;
constexpr float crossingSeconds = .68f;
inline constexpr int aetherGoal = 900, pullsPerTear = 6;
inline constexpr int minAetherYield = 75, maxAetherYield = 100;
inline constexpr int salvageLimit = 3, wreckCredits = 50;
inline constexpr int wreckScrap = 2*rift::scrapDrop(EnemyTier::GRUNT);
inline constexpr int cargoGoal = 3;
inline constexpr float cargoRadius = 80;

struct Mothership {
    struct Node {
        Vector2 pos;
        float radius;
        int maxHp, hp = maxHp;
        float flash = 0;
    };
    static constexpr int pylons = 3;
    static constexpr int pulseDamage = 55;
    static constexpr float warningSeconds = 1.7f;
    Node nodes[pylons+1] = {
        {{1740,1300},58,440}, {{2710,750},58,440}, {{2710,1850},58,440},
        {{2400,1300},86,1170}
    };
    const Node& core() const { return nodes[pylons]; }
    // The exposed core marks the pilot's position as well as the predicted path.
    std::optional<Vector2> pulse, echo;
    float timer = 0;
};
using Input = flight::Controls;
enum class Order { Regroup, Attack, Defend, Follow, Mine, Auto };
struct Ship {
    Vector2 pos{}, dir{0,-1}; // unit vector
    int hp = 0, maxHp = 0;
    float charge = 0, hit = 0;
    Vector2 velocity{}, recoil{}; // Propulsion stays separate from contact impulses.
    FleetContacts contacts{};
    ShipSystems systems{};
    float zombieHitCooldown = 0;
    float impactCooldown = 0;
};
struct LeaderMotion {
    Vector2 pos, dir, velocity;
    bool boosting;
    std::optional<Vector2> turnCentre;
};
struct Escort {
    Ship ship{};
    // Keep the original berth even after a loss. Only crewed ships leave a pod.
    int berth = -1, craft = 1, pilotId = -1, training = 0;
    bool pod = false, rescued = false;
    Input input{};
    float boost = 1;
    bool returning = false;
    Role role = Role::Escort;
    int tear = -1; // Assigned Veil Tear, including while travelling to it.
    float channel = 0;
    flight::Roll roll{};
    bool stalled = false;
    float stallTime = 0;
    bomb::Rack rack{};
    ShipUpgrades upgrades{};
    rift::ReactionDelay<LeaderMotion> leader{};
    Loadout loadout{};
    void leaveTear() { tear = -1; channel = 0; }
};
struct Enemy {
    Vector2 pos{};
    bool volatileType = false;
    int hp = 0;
    float fuse = 0; // normalized 0..1 while charging
    orbit::Echo echo{};
    bool fighter = false;
    EnemyTier tier = EnemyTier::GRUNT;
    int model = 1, maxHp = 0;
    rift::Pilot pilot{};
    bool touching[4]{}; // Commander and up to three escorts in stable sortie order.
    int objective = -1; // Extractor to capture, or -1 to pursue the squadron.
    bomb::Bay bombs{};
    FleetContacts contacts{};
    Vector2 creatureFacing{0,-1};
    bool skullHusk = false;
    float zombieHitCooldown = 0;
    bool magpieHull() const { return model==0; } // Only Outcast tugs can salvage.
    const CampaignCraft& rig(Faction rival) const {
        if (rival==Faction::Outcasts) return tier==EnemyTier::RARE ? salvager : raider;
        return craftFor(rival,model);
    }
};
struct Portal {
    Vector2 pos;
    float remaining = rift::spawnWarning;
};
struct Supply {
    Vector2 pos, velocity;
    int repair; // Zero denotes a bomb refill.
    float remaining;
};
struct ScrapDrop {
    Vector2 pos;
    int amount = rift::scrapDrop(EnemyTier::GRUNT);
    float remaining = rift::scrapLifetime;
};
struct Current { Vector2 pos; int left = pullsPerTear; };
enum class Effect { Fire, EnemyFire, Hit, Destroy, ShipDestroyed, Blast, BombBlast, Collect, Harvest, Rescue, Damage, Complete, Rift, Salvage, Relic, Cargo, PylonDown, CoreDown, Tailshot, Repair, Rearm, Wave, Scrap, BombPlaced, DroneRepair };
enum class DamageSource { Other, Ram, FriendlyRam, SquadronBomb, EnemyBomb, EnemyLaser, MothershipPulse, CreatureBlast, CreatureContact };
struct Event {
    Effect type;
    Vector2 pos;
    int amount = 0, berth = -1;
    Vector2 incoming{};
    rift::Kill kill = rift::Kill::None;
    DamageSource source = DamageSource::Other;
    int absorbed = 0; // Shield damage. Damage events report only hull loss in amount.
    bool tractored = false; // The pickup starts at pos and travels to the collecting berth.
    int hullLost = 0; // Actual hull removed, capped by the hull remaining before the hit.
};
struct Flight {
    // Contract indices are stable across campaign saves.
    void start(int mission, unsigned seed, ShipUpgrades upgrades,
               Faction selected, int leadCraft, std::vector<Escort> escorts,
               Operation assignment = {}, Loadout loadout = {});
    void update(float dt, Input input);
    Vector2 waypoint() const;
    bool mineMission() const { return mission == mineContract; }
    bool mineLost() const { return mineMission() && mine.rivalScore >= mine::shipments; }
    Faction opponent() const {
        return operation.outcasts ? secondaryRival(faction) : primaryRival(faction);
    }
    int salvageCredits() const { return faction==Faction::Outcasts ? salvaged*salvageRate : 0; }
    int nearestExtractor() const;
    void issue(Order next);
    Order effectiveOrder(const Escort& escort) const;
    Faction factionId() const { return faction; }
    const CampaignCraft& leadCraft() const { return craftFor(faction,leadIndex); }
    float boostCapacity() const { return leadUpgrades.boostCapacity(leadCraft()); }
    int liveWings() const;
    bool approaching() const { return stage == Stage::Approach || stage == Stage::Entering; }
    bool crossing() const { return stage == Stage::Entering || (stage == Stage::Returning && transit < 1); }
    bool riftTarget() const { return approaching() || complete(); }
    bool canReturn() const { return stage == Stage::Sector && !failed; }
    bool leftEarly() const { return stage == Stage::Returning && failed; }
    bool complete() const { return progress >= goal; }
    bool inPulseZone() const { return inPulseZone(player); }
    bool hasTears() const {
        return std::any_of(currents.begin(),currents.end(),[](const Current& c){ return c.left>0; });
    }
    const Current* harvesting() const {
        return active >= 0 && currents[active].left ? &currents[active] : nullptr;
    }
    const Current* harvesting(const Escort& escort) const;

    Operation operation{};
    int mission = 0, progress = 0, goal = 0, kills = 0, aether = 0, stone = 0;
    Ship player;
    std::vector<Escort> wings;
    mine::State mine;
    Mothership mothership;
    std::vector<Vector2> cargo;
    Order order = Order::Auto;
    int defendedSite = -1;
    Vector2 defence{};
    flight::Roll roll;
    orbit::Radar radar;
    bomb::Rack rack;
    bomb::Field hostileBombs;
    float heading = 0;
    bool boosting = false, stalled = false;
    bool extracted = false, failed = false;
    float elapsed = 0, boost = 1, channel = 0; // channel 0..1 for active interaction
    float transit = 0; // 0..1 while passing through the rift
    Vector2 rift{1490,1300}, beacon{}; // beacon = rescue site
    std::vector<Enemy> enemies;
    std::vector<Supply> supplies;
    std::vector<Portal> portals;
    int wave = 0; // Ordinary sectors. Control and Last Stand run their own encounters.
    std::vector<Laser> bolts;
    std::vector<Current> currents;
    std::vector<Vector2> stones;
    std::optional<Vector2> relicPosition;
    bool relic = false; // Carried until extraction. Only settlement banks it.
    std::vector<Vector2> wrecks;
    int salvaged = 0, salvageRate = wreckCredits;
    std::vector<ScrapDrop> scrapDrops;
    int scrap = 0; // Loose parts and Magpie salvage carried until extraction.
    std::vector<Event> events; // this update only
private:
    enum class Stage { Approach, Entering, Arriving, Sector, Returning };
    Stage stage = Stage::Approach;
    unsigned rng = 1;
    std::minstd_rand harvestRng{1}, creatureArtRng{1};
    ShipUpgrades leadUpgrades{};
    Faction faction = Faction::Relay;
    int leadIndex = 0;
    float spawn = 0, stallTime = 0;
    int active = -1, objectiveRushes = 0, pulls = 0;
    float random();
    void enterSector();
    void populateSector();
    void checkRift();
    void flySquadron(float dt, Input input);
    void step(float dt, Input input);
    void updateEncounters(float dt);
    void openPortal();
    void updateSupplies(float dt);
    void spawnFighter(Vector2 pos, Vector2 approach, EnemyTier tier, int objective = -1, int slot = 0);
    float spawnInterval(float seconds) const;
    void launchWave();
    bool hasMagpie(std::optional<Vector2> wreck = std::nullopt) const;
    void leaveWreck(Vector2 pos);
    void recoverWrecks();
    void flyFighter(Enemy& enemy, const Ship& target, float dt);
    void checkFighterContacts(Enemy& enemy);
    void checkSquadronContacts();
    void updateMine(float dt);
    void updateMothership(float dt);
    bool inPulseZone(const Ship& ship) const;
    void hitNode(Mothership::Node& node, int amount, const Laser* bolt = nullptr);
    const Mothership::Node& nearestNode(Vector2 from) const;
    void formUp();
    int formationSlot(int index) const;
    const Enemy* wingTarget(const Escort& escort, Order duty, Vector2 leaderPos) const;
    int selectTear(const Escort& escort) const;
    Vector2 wingAim(const Escort& escort, const Enemy& enemy) const;
    void flyWing(Escort& escort, int slot, float dt, const LeaderMotion& leader);
    void fire(Ship& ship, const CampaignCraft& craft, int power);
    void damage(Ship& ship, int amount, DamageSource source = DamageSource::Other, const Laser* bolt = nullptr);
    void hitEnemy(Enemy& enemy, int amount, rift::Kill cause, const Laser* bolt = nullptr, Vector2 impact = {});
    void updateBombs(float dt);
    void harvest(int site, float& pull, float dt, const Escort* escort = nullptr);
    void interact(float dt);
};
}
