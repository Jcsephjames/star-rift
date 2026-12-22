#include "campaignProfile.hpp"
#include <random>

namespace campaign {
namespace {
// Clockwise around the chart, excluding the two interior regions.
constexpr int rim[] = {0, 1, 4, 7, 9, 8, 5, 2};
int rescueArea(int region) { return (contractCount - region % contractCount) % contractCount; }

// Resolve equal strategic choices by distance from the fleet, so a side
// with no holdings starts at its mothership instead of always in region 0.
std::array<int,regionCount> nearestFirst(int origin) {
    std::array<int,regionCount> order{};
    for (int i=0; i<regionCount; ++i) order[i]=i;
    const auto distance = [origin](int r) {
        const int x=regionCentres[r].x-regionCentres[origin].x;
        const int y=regionCentres[r].y-regionCentres[origin].y;
        return x*x+y*y;
    };
    std::sort(order.begin(),order.end(),[&](int a, int b) {
        const int da=distance(a), db=distance(b);
        return da==db ? a<b : da<db;
    });
    return order;
}

// Use the board coordinates and round so inspecting a briefing or reloading
// a save never rerolls a contest or an opposing fleet's attack.
unsigned roll(int round, int r, int a, unsigned salt) {
    unsigned x=(unsigned(round)*regionCount+r)*areasPerRegion+a+salt;
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    return x ^ (x >> 16);
}
}

// Slot previews are deterministic. Confirming a campaign supplies a fresh seed.
WarMap::WarMap() { start(0); }

void WarMap::startLegacy(Faction secondRival) {
    // Saves predating the territory map originally inherited these bases.
    start(0);
    const int friendly=mothership(Side::Friendly), enemy=mothership(Side::Enemy);
    const int second=mothership(Side::Outcasts);
    auto& home = regions[friendly].areas;
    home.fill(Side::Friendly);
    // The first rescue and harvest are unclaimed so either sortie gains ground.
    const int rescue = rescueArea(friendly);
    home[rescue] = home[(rescue + 1) % contractCount] = Side::Neutral;
    std::fill_n(regions[enemy].areas.begin(), 8, Side::Enemy);
    const int sites = secondRival == Faction::Outcasts ? majority : 8;
    std::fill_n(regions[second].areas.begin(), sites, Side::Outcasts);
}

void WarMap::start(unsigned seed, Faction) {
    std::mt19937 rng(seed);
    // Three home regions on the rim leave gaps of three, three and two.
    const int first = std::uniform_int_distribution<int>(0, std::size(rim) - 1)(rng);
    int homes[] = {rim[first], rim[(first + 3) % std::size(rim)], rim[(first + 6) % std::size(rim)]};
    std::shuffle(std::begin(homes), std::end(homes), rng);
    *this = WarMap(homes[0], homes[1], homes[2]);
}

int WarMap::mothership(Side side) const {
    return side>=Side::Friendly && side<=Side::Outcasts ? motherships[int(side)-1] : -1;
}

void WarMap::setMothership(Side side, int region) {
    if (side>=Side::Friendly && side<=Side::Outcasts) motherships[int(side)-1]=region;
}

void WarMap::restoreMotherships(int home) {
    // Older maps have area holdings but no mothership positions. Preserve
    // the saved navigation origin and put each other fleet at its largest base.
    bool taken[regionCount]{};
    for (Side side : {Side::Friendly,Side::Enemy,Side::Outcasts}) {
        int best=mothership(side);
        if (side==Side::Friendly && home>=0 && home<regionCount) best=home;
        else {
            for (int r : nearestFirst(best)) {
                const int sites=regions[r].count(side), previous=regions[best].count(side);
                if (sites>previous || (sites==previous && taken[best] && !taken[r])) best=r;
            }
        }
        setMothership(side,best);
        taken[best]=true;
    }
}

Target WarMap::opening(int home) const {
    if (defending()) return pending;
    if (home<0 || home>=regionCount) home=mothership(Side::Friendly);
    return {home, rescueArea(home)};
}

int WarMap::count(Side side) const {
    return int(std::count_if(regions.begin(), regions.end(),
                             [side](const Region& r) { return r.owner() == side; }));
}

bool WarMap::valid(int actions) const {
    if (rounds<0 || rounds>actions) return false;
    if (destroyed!=Side::Neutral && destroyed!=Side::Enemy && destroyed!=Side::Outcasts) return false;
    for (int region : motherships)
        if (region<0 || region>=regionCount) return false;
    if (phase==Side::Friendly) {
        if (!lastAction.matches(-1,-1) || !pending.matches(-1,-1)) return false;
    } else {
        // A campaign-13 save can be mid-round after moving its old mobile base.
        const bool legacyMove=lastAction.matches(mothership(Side::Friendly),-1);
        if ((phase!=Side::Enemy && phase!=Side::Outcasts) || rounds==actions ||
            (!lastAction.valid() && !legacyMove) || won()) return false;
        if (!pending.matches(-1,-1) &&
            (!pending.valid() || regions[pending.region].areas[pending.area]!=Side::Friendly))
            return false;
    }
    for (const auto& region : regions) {
        for (Side side : region.areas)
            if (side < Side::Neutral || side > Side::Outcasts) return false;
        if (region.held < 0 || region.held > rounds + (phase!=Side::Friendly) ||
            (region.owner() == Side::Neutral && region.held)) return false;
    }
    return true;
}

Target WarMap::rivalMove(Faction rival, Side side, Faction otherRival) const {
    if (rival==Faction::Outcasts) return outcastMove();
    if (won()) return {};
    const int round = rounds + 1;
    // Each fleet chooses independently, even if the other just attacked.
    const bool raid = round % 4 == 0;
    const bool scout = round % (rival == Faction::Foundry ? 5 : 3) == 0;
    const auto order = nearestFirst(mothership(side));
    // Relay and Foundry break ties in favour of their war with each other.
    // For an Outcast commander the war is between the two computer fleets.
    const Side otherSide=side==Side::Enemy ? Side::Outcasts : Side::Enemy;
    const Side warTarget=relation(rival,otherRival)==Relation::AtWar ? otherSide : Side::Friendly;
    // Each fleet diverts one raid in three if the raiders have a regional base.
    // Stagger them so the Outcasts never face two scheduled raids in one round.
    const Side raiders=warTarget==Side::Friendly ? otherSide : Side::Friendly;
    const bool huntRaiders=round%12==(rival==Faction::Relay ? 8 : 0) && count(raiders)>0;
    // The main fleet reinforces its strongest foothold. On scouting turns
    // it may open a second front. Raids prioritise breaking nearby resistance.
    auto choose = [&](bool occupied, bool lookAhead) {
        Target best, second;
        int firstScore=-1, secondScore=-1;
        for (int i : order) {
            const auto& region=regions[i];
            const int foothold=region.count(side);
            for (int a=areasPerRegion-1; a>=0; --a) {
                const auto site=region.areas[a];
                if (site==side || occupied!=(site!=Side::Neutral)) continue;
                if (site==Side::Friendly && (!raid || lastAction.matches(i,a))) continue;
                const int score=2*foothold+(site==warTarget)
                              + (huntRaiders && site==raiders ? 2*areasPerRegion : 0);
                if (score>firstScore) {
                    if (best.region!=i) { second=best; secondScore=firstScore; }
                    best={i,a};
                    firstScore=score;
                } else if (i!=best.region && score>secondScore) {
                    second={i,a};
                    secondScore=score;
                }
            }
        }
        return lookAhead && second.valid() && firstScore>0 ? second : best;
    };
    const auto occupied=choose(true,false);
    if (raid && occupied.valid()) return occupied;
    const auto open=choose(false,scout);
    // The Foundry will fight for the last hostile outpost in a stronghold
    // before opening another front, except when a scout is due.
    if (!open.valid() || (occupied.valid() && rival==Faction::Foundry && !scout &&
        regions[occupied.region].count(side)>regions[open.region].count(side)))
        return occupied;
    return open;
}

Target WarMap::outcastMove() const {
    if (won()) return {};
    const int round = rounds+1;
    const bool raid = round%3==0;
    const Side victim = round%6==0 ? Side::Friendly : Side::Enemy;
    Target best;
    int priority = -1;
    for (int r : nearestFirst(mothership(Side::Outcasts))) {
        const auto& region=regions[r];
        const int foothold=region.count(Side::Outcasts);
        if (foothold>=majority) continue;
        const bool openMajority=foothold+region.count(Side::Neutral)>=majority;
        const bool contested=region.count(Side::Friendly) && region.count(Side::Enemy);
        for (int a=areasPerRegion-1; a>=0; --a) {
            const Side site=region.areas[a];
            if (site==Side::Outcasts || (site==Side::Friendly && lastAction.matches(r,a))) continue;
            if (site==Side::Friendly && (!raid || (site!=victim && foothold!=majority-1))) continue;
            // Pick through a Relay/Foundry front before opening a quiet one.
            // A trading post, mine or yard offers loot even on an undefended site.
            const auto facility=facilityAt(r,a);
            const bool profitable=facility==Facility::Trading || facility==Facility::Mine ||
                                  facility==Facility::Yard;
            const int score=(foothold==majority-1 ? 48 : 0) + (raid && site==victim ? 24 : 0)
                          + (site==Side::Neutral ? 12 + (openMajority ? majority : 0) : 0)
                          + 2*foothold + 5*contested + 2*profitable;
            if (score>priority) { best={r,a}; priority=score; }
        }
    }
    return best;
}

Operation WarMap::operation(int r, int a, Faction secondRival) const {
    // A defence takes place on the attacking faction's turn. There is no
    // other launchable destination until that battle has been resolved.
    const bool defence=defending();
    if (defence) { r=pending.region; a=pending.area; }
    const Region& region=regions[r];
    const Side site=region.areas[a];
    const int mission=(a+r)%contractCount;
    const auto& job=contracts[mission];
    const int second=region.count(Side::Outcasts), first=region.count(Side::Enemy);
    const unsigned encounter=roll(rounds,r,a,17);
    // The two introductory jobs stay accessible on every starting coast.
    // An actual enemy foothold always takes precedence over this protection.
    const bool introductory=r==mothership(Side::Friendly) && a<contractCount &&
                            mission<=1 && !first && !second;
    const bool contested=!won() && site==Side::Neutral && !introductory && (second || first ||
                         mission==mineContract || (region.owner()==Side::Neutral && encounter%4==0));
    // Occupiers always defend their own ground. On open ground one local
    // fleet may challenge the player, independently of its next strategic move.
    const bool secondary=defence ? phase==Side::Outcasts :
        site==Side::Outcasts || (site!=Side::Enemy && (second>first ||
        (contested && second==first && (encounter & 4))));
    const Side opposition=secondary ? Side::Outcasts : Side::Enemy;
    int defenders=region.strength(opposition);
    if (defence) defenders=std::max(defenders,5-region.strength(Side::Friendly));
    else if (contested) defenders=std::min(4,defenders+1);
    if (region.owner()==opposition && region.held>=fortifyCycles) ++defenders;
    // Home rescue contracts stay accessible in every starting region.
    const bool localRescue = mission==0 && region.owner()==Side::Friendly;
    const int hazard=(a>=4 ? 1 : 0)+(r>=5 && !localRescue && !introductory ? 1 : 0);
    const int level=std::min(maxDifficulty,job.difficulty+hazard+(defenders+1)/2);
    const int pay=job.credits+125*(level-job.difficulty)+50*defenders;
    // Outcasts split their force across lighter ships. Keep the opening
    // mine wave and its reinforcements within the fighter limit.
    if (secondary && secondRival==Faction::Outcasts)
        defenders=std::min(mission==mineContract ? 5 : 6, defenders+2);
    return {r,a,mission,level,pay,defenders,defence,secondary,contested,rounds};
}

TurnResult WarMap::report(Target target) const {
    TurnResult result;
    result.actor=phase;
    result.target=target;
    result.round=rounds+1;
    if (target.valid()) {
        const auto& region=regions[target.region];
        result.previousSite=region.areas[target.area];
        result.previousOwner=region.owner();
    }
    return result;
}

void WarMap::occupy(Target target, Side side) {
    auto& region=regions[target.region];
    const Side before=region.owner();
    region.areas[target.area]=side;
    if (region.owner()!=before) region.held=0;
}

void WarMap::ageRegions() {
    // Only one age tick per round. A subsequent change of majority starts
    // the new owner's clock at zero, including captures during a defence.
    for (auto& region : regions)
        if (region.owner()!=Side::Neutral) ++region.held;
}

void WarMap::nextPhase() {
    pending={};
    if (phase==Side::Friendly && !won()) phase=Side::Outcasts;
    else if (phase==Side::Outcasts) phase=Side::Enemy;
    else {
        phase=Side::Friendly;
        lastAction={};
        ++rounds;
    }
}

TurnResult WarMap::resolve(const Operation& op, bool success) {
    const Target target{op.region,op.area};
    if (!target.valid() || op.round!=rounds || op.defence!=defending()) return {};
    if (op.finale && (phase!=Side::Friendly || defending() || won() ||
        op.difficulty!=mothershipThreat || count(Side::Friendly)<assaultMinRegions ||
        op.region!=mothership(op.outcasts ? Side::Outcasts : Side::Enemy))) return {};
    if (phase!=Side::Friendly && (!pending.matches(op.region,op.area) ||
        op.outcasts!=(phase==Side::Outcasts))) return {};
    auto result=report(target);
    if (phase==Side::Friendly) {
        lastAction=target;
        ageRegions();
        if (op.finale) {
            // The finale is a campaign objective, not a contest for the launch site.
            if (success) destroyed=op.outcasts ? Side::Outcasts : Side::Enemy;
            result.victory=success;
        } else {
            if (success) occupy(target,Side::Friendly);
            else if (op.contested && !won()) occupy(target,op.outcasts ? Side::Outcasts : Side::Enemy);
            result.victory=result.previousOwner!=Side::Friendly && conquered() && !finaleWon();
        }
    } else if (!success) {
        occupy(target,phase);
    }
    nextPhase();
    return result;
}

TurnResult WarMap::attackWarning(Faction rival, Faction secondRival) const {
    if (won()) return {};
    // A forecast from the player's turn assumes the board stays as it is.
    // Use the real deterministic turn logic, including any intervening battle.
    WarMap forecast=*this;
    if (forecast.phase==Side::Friendly) {
        forecast.ageRegions();
        forecast.nextPhase();
    }
    while (forecast.phase!=Side::Friendly) {
        const auto move=forecast.advanceAI(rival,secondRival);
        if (forecast.defending()) return move;
    }
    return {};
}

TurnResult WarMap::previewAI(Faction rival, Faction secondRival) const {
    if (phase==Side::Friendly) return {};
    if (defending()) return report(pending);
    return report(phase==Side::Outcasts ? rivalMove(secondRival,phase,rival) :
                                         rivalMove(rival,phase,secondRival));
}

TurnResult WarMap::advanceAI(Faction rival, Faction secondRival) {
    auto result=previewAI(rival,secondRival);
    if (phase==Side::Friendly || defending()) return result;
    const auto target=result.target;
    if (result.previousSite==Side::Friendly) {
        pending=target;
        return result; // Pause here. Only the player's defence can finish this turn.
    }
    if (target.valid()) {
        if (result.previousSite==Side::Neutral) occupy(target,phase);
        else {
            const auto& region=regions[target.region];
            const auto dice=roll(rounds,target.region,target.area,phase==Side::Outcasts ? 31 : 67);
            result.attackPower=2+region.strength(phase)+int(dice%6);
            result.defencePower=region.strength(result.previousSite)+int((dice/6)%6)
                +(region.owner()==result.previousSite && region.held>=fortifyCycles);
            if (result.attackPower>result.defencePower) occupy(target,phase);
        }
    }
    nextPhase();
    return result;
}
}
