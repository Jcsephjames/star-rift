#include "sectorMap.hpp"
#include "arcadeInput.hpp"
#include "campaignStyle.hpp"
#include "textures.hpp"

namespace campaign {
namespace {
constexpr int chartWidth = 856, listTop = 202, rowHeight = 35;
constexpr Color deep{6,15,26,255}, alert{255,121,109,255};
constexpr const char* sites[regionCount][areasPerRegion] = {
    {"Rift 07","Veilstone Belt","Station Twelve","Aether Mine","Dawn Ferry",
     "Low Banks","Beacon Nine","The Docks","Long Pier","North Shoal"},
    {"Mirror Sound","Prism Watch","Silver Spire","The Lightship","Blue Hollow",
     "Lattice","Star Furnace","Iris Gate","Shiver","Quartz Bay"},
    {"High Noon","Prospect","Windfall","Early Light","Far Post",
     "Quarry Six","Crescent","East Orchard","Greenway","Keystone"},
    {"Coal Pit","Black Buoy","The Kilns","Ashfall","Firebox",
     "Warden","Rust Flats","Smoke Trail","Deep Seam","Coalport"},
    {"Lost Skiff","Night Mist","Thunderhead","Cloud Mill","Skylark",
     "Rain Spire","Downrush","Storm Well","Kite Port","Sunbreak"},
    {"Tollgate","The Gap","Needle Rock","Wayfarer","Thin Ice",
     "Spindle","Drill Point","Crosswind","Gull Pass","West Arch"},
    {"Halo","Sun Well","Daybreak","Sundial","Eclipse",
     "Flare Pit","Summer Ark","Lightfall","Apogee","Core Shaft"},
    {"Cold Storage","Whiteout","Snowdrift","Glacier","Ice Works",
     "Last Hearth","Snowcap","Frost Gate","Winter Mine","Signal Hill"},
    {"Red Lantern","Copper Dust","Blood Moon","Bore Three","Drifter",
     "Iron Tide","Mars Watch","Deep Rust","Cinder Port","Red Valley"},
    {"Slag Belt","Crown Guard","Steel Works","Kingsport","Chimney",
     "Rampart","Blast Pit","High Court","Crucible","Citadel"}
};

const FactionStyle& identity(const Profile& p, Side side) {
    return styleFor(p.factionFor(side));
}
Color colour(const Profile& p, Side side) {
    return side == Side::Neutral ? Color{102,131,149,255} : identity(p,side).accent;
}

// Use the same space for the one update that needs attention on either view.
void fleetUpdate(const Profile& p,int y,bool planning) {
    const auto held=p.holdings();
    const auto warning=planning && held.count(Facility::Comms) ?
                       p.map.attackWarning(p.opponent(),p.secondOpponent()) : TurnResult{};
    if (warning.target.valid())
        right(TextFormat("Possible raid    /    %s    ·    %s",regionNames[warning.target.region],
                         sites[warning.target.region][warning.target.area]),826,y,16,alert);
    else if (p.assaultReady()) right("Final assault ready    /    Open Strategy",826,y,16,amber);
    else if (p.map.phase==Side::Friendly && validTech(p.completedProject))
        right(TextFormat("Research complete    /    %s",techName(p.completedProject,p.faction)),826,y,16,ice);
    else if (held.credits() && held.aether())
        right(TextFormat("+%d CR   ·   +%d Aether per round",held.credits(),held.aether()),826,y,16,muted);
    else if (held.credits()) right(TextFormat("+%d CR per round",held.credits()),826,y,16,muted);
    else if (held.aether()) right(TextFormat("+%d Aether per round",held.aether()),826,y,16,muted);
}

void orders(const Profile& p, Side active, bool resolved=false) {
    const bool won=p.map.won();
    DrawRectangle(0,538,chartWidth,70,{20,33,41,255});
    if (won) centre(p.map.finaleWon() ? "Campaign won    /    Rival mothership destroyed" : "Campaign won    /    All ten regions secured",chartWidth/2,561,22,mint);
    constexpr Side order[] = {Side::Friendly,Side::Outcasts,Side::Enemy};
    for (int i=0; !won && i<3; ++i) {
        const auto& faction=identity(p,order[i]);
        const int x=i*chartWidth/3, w=(i+1)*chartWidth/3-x;
        const bool current=active==order[i];
        if (current) {
            DrawRectangle(x,538,w,70,Fade(faction.accent,.1f));
            DrawRectangle(x,538,w,3,faction.accent);
        }
        if (i) DrawRectangle(x,550,1,46,steel);
        label(TextFormat("0%d",i+1),x+24,559,21,current ? faction.accent : muted);
        label(faction.shortName,x+73,549,18,faction.accent);
        const char* state=i==0 && p.map.defending() ? "DEFENDING" :
                          current && resolved ? "COMPLETE" : current ? (i==0 ? "YOUR TURN" : "ACTIVE TURN") :
                          (i==0 || (i==1 && active==Side::Enemy)) ? "COMPLETE" : "WAITING";
        label(state,x+73,577,14,current ? paper : muted);
    }

    DrawRectangle(0,608,chartWidth,138,ink);
    label("FLIGHT ROSTER",26,624,14,muted);
    fleetUpdate(p,623,active==Side::Friendly && !resolved);
    const auto wings=p.escorts();
    const auto accent=styleFor(p.faction).accent;
    for (int i=0; i<=int(wings.size()); ++i) {
        const int x=26+(i%2)*414, y=652+(i/2)*38;
        const auto* wing=i ? &wings[i-1] : nullptr;
        const auto& craft=wing ? craftFor(p.faction,wing->craft) : p.leadCraft();
        label(shipFor(craft).name.c_str(),x,y,17);
        if (wing) right(pilotFor(p.faction,wing->pilotId).callsign,x+290,y+1,15,muted);
        right(wing ? roleName(wing->role) : wings.empty()?"SOLO":"LEAD",x+385,y+1,15,
              wing && wing->role==Role::Miner ? violet : accent);
    }
}

void regionHeader(const Profile& p, int r) {
    const auto& region=p.map.regions[r];
    const auto owner=region.owner();
    DrawRectangle(chartWidth,75,1440-chartWidth,671,ink);
    DrawRectangle(chartWidth,75,1,671,steel);
    label(regionNames[r],882,92,28);
    const char* status=owner==Side::Neutral ? "" :
        region.held==0 ? TextFormat("HELD BY %s",identity(p,owner).shortName) :
        TextFormat("%s   /   %d %s",identity(p,owner).shortName,region.held,region.held==1?"ROUND":"ROUNDS");
    right(status,1411,103,15,owner==Side::Neutral?muted:colour(p,owner));
    int x=885;
    for (auto side : {Side::Friendly,Side::Enemy,Side::Outcasts}) {
        if (!region.count(side)) continue;
        const auto& style=identity(p,side);
        const char* score=TextFormat("%s  %d",style.shortName,region.count(side));
        label(score,x,137,14,style.accent);
        x+=ArcadeWidth(score,14)+26;
    }
    right(TextFormat("%d areas for control",majority),1411,137,14,muted);
    DrawRectangle(883,166,529,1,steel);
}

void uncharted(const Profile& p,int r) {
    DrawRectangle(chartWidth,75,1440-chartWidth,671,ink);
    DrawRectangle(chartWidth,75,1,671,steel);
    const int tier=p.chartTier(r);
    label("MOTHERSHIP   /   NAVIGATION",888,128,17,ice);
    label("Uncharted region",886,176,36);
    label("This region is beyond your fleet's survey range.",888,247,18);
    label(TextFormat("%d of %d survey routes open",p.chartSize(),regionCount),888,285,18,muted);
    for (int i=0;i<tiersPerBranch;++i) {
        const auto tech=techAt(p.faction,0,i);
        const bool done=p.researched(tech);
        const Color c=done ? mint : i<tier ? ice : muted;
        const int y=368+i*54;
        DrawPoly({900.f,float(y)},4,9,0,c);
        if (!done) DrawPoly({900.f,float(y)},4,5,0,ink);
        if (i!=2) DrawRectangle(899,y+10,2,34,steel);
        label(techName(tech,p.faction),928,y-12,21,c);
        right(done ? "COMPLETE" : i+1==tier ? "REQUIRED" :
              i<tier ? "PREREQUISITE" : "",1404,y-8,14,c);
    }
    DrawRectangleRec(chartResearchButton,styleFor(p.faction).accent);
    centre("Open research",1146,587,22,ink);
}

const char* facilityInfo(const Profile& p, int r, int a) {
    const auto facility=facilityAt(r,a);
    // Count the other sites so a capped bonus isn't presented as a loss.
    const int others=p.holdings().count(facility)-(p.map.regions[r].areas[a]==Side::Friendly);
    const bool raid=p.map.defending();
    switch (facility) {
    case Facility::Rescue: return raid ? "Rescue station    /    At risk    5% local dispatch bonus" :
                                        "Rescue station    /    +5% local squadron success";
    case Facility::Mine: return others>=4 ? "Aether mine    /    Income already at cap" :
        raid ? "Aether mine    /    At risk    35 Aether per round" : "Aether mine    /    +35 Aether per round";
    case Facility::Trading:
        if (raid) return others>=4 ? "Trading station    /    Market prices at risk" :
                                     "Trading station    /    At risk    25 CR/round + better prices";
        return others>=4 ? "Trading station    /    Better market prices · Income capped" :
                            "Trading station    /    +25 CR/round + better market prices";
    case Facility::Outpost: return raid ? "Military outpost    /    At risk    1 local defence" :
                                         "Military outpost    /    +1 local defence";
    case Facility::Comms: return others ? "Comms array    /    Raid warnings already covered" :
        raid ? "Comms array    /    At risk    Raid warnings" : "Comms array    /    Reveals likely raids";
    case Facility::Lab: return others ? "Research station    /    Bonus already covered" :
        raid ? "Research station    /    At risk    1 point per round" : "Research station    /    +1 progress per round";
    case Facility::Yard: return others>=3 ? "Shipyard    /    Discount already at cap" :
        raid ? "Shipyard    /    At risk    10% ship discount" : "Shipyard    /    10% off ship prices";
    default: return "";
    }
}

// Mission browsing only needs a local goal. The turn order and full roster
// remain on the details view, and come forward when another fleet moves.
void regionProgress(const Profile& p,int r) {
    const auto& region=p.map.regions[r];
    const auto accent=styleFor(p.faction).accent;
    const int held=region.count(Side::Friendly);
    DrawRectangle(0,538,chartWidth,208,ink);
    DrawRectangle(0,538,chartWidth,1,steel);
    if (p.charted(r)) {
        label(regionNames[r],28,563,26);
        right(held>=majority ? TextFormat("You control this region   ·   %d/%d areas",held,areasPerRegion) :
              held ? TextFormat("%d held   ·   %d more for control",held,majority-held) :
                     TextFormat("Hold %d areas to take control",majority),826,569,18,held ? accent : muted);
        // A progress meter, not the site's position in the list. Mark the
        // majority boundary even after the player owns more than six sites.
        for (int i=0;i<areasPerRegion;++i) {
            const int x=29+80*i;
            DrawRectangle(x,609,74,11,i<held ? accent : i<majority ? steel : Color{31,48,51,255});
            if (i==majority-1) DrawRectangle(x+76,603,2,23,paper);
        }
    } else {
        label("Survey range",28,562,25);
        right(TextFormat("%d of %d regions",p.chartSize(),regionCount),826,568,18,ice);
        bar(29,609,794,9,float(p.chartSize())/regionCount,ice);
    }
    DrawRectangle(28,651,798,1,steel);
    const auto wings=p.escorts();
    const int count=int(wings.size())+1;
    for (int i=0;i<count;++i) {
        const auto& craft=i ? craftFor(p.faction,wings[i-1].craft) : p.leadCraft();
        DrawCenteredSprite(StyledShipTexture(shipFor(craft).texture,ShipStyle::Modern),
                           {52.f+i*44,697},41,0,WHITE);
    }
    label(wings.empty() ? "Flying solo" : TextFormat("%d ships ready",count),44+44*count,686,18,accent);
    fleetUpdate(p,688,true);
}

void missionTabs(MissionView view,Color accent) {
    const bool pad=ArcadePad()>=0;
    auto tab=[&](Rectangle box,MissionView target,const char* key,const char* text) {
        const bool open=view==target;
        DrawRectangleRec(box,open ? Fade(accent,.19f) : Color{24,42,46,255});
        label(key,int(box.x)+18,int(box.y)+15,17,accent);
        label(open ? "Briefing" : text,int(box.x)+68,int(box.y)+15,17);
    };
    tab(missionListButton,MissionView::List,pad ? PAD_L_TEXT : "Tab","All 10 missions");
    tab(missionDetailsButton,MissionView::Details,pad ? PAD_NORTH_TEXT : "I","Details");
}

void missionList(const Profile& p,int r,int area) {
    const auto& region=p.map.regions[r];
    const auto accent=styleFor(p.faction).accent;
    label("AREA",909,174,14,muted);
    label("MISSION",1096,174,14,muted);
    label("LEVEL",1220,174,14,muted);
    right("PAY",1411,174,14,muted);
    for (int a=0; a<areasPerRegion; ++a) {
        const int y=listTop+a*rowHeight;
        const bool selected=a==area;
        const auto op=p.operation(r,a);
        const auto& job=contractFor(op);
        const Color text=selected ? ink : paper;
        const Color level=selected ? ink : op.difficulty>=4 ? amber : ice;
        if (selected || a%2==0)
            DrawRectangle(870,y,555,rowHeight-1,selected ? accent : Color{19,34,37,255});
        const Color side=colour(p,region.areas[a]);
        DrawCircle(891,y+17,9,deep);
        if (region.areas[a]==Side::Neutral) DrawCircleLines(891,y+17,6,muted);
        else DrawCircle(891,y+17,6,side);
        label(sites[r][a],909,y+8,17,text);
        if (hasRelic(op,op.round)) {
            const Vector2 marker{1308.f,float(y+17)};
            DrawPoly(marker,4,8,0,selected ? ink : amber);
            DrawPoly(marker,4,4,0,selected ? accent : ink);
        }
        if (op.contested) label("!",1070,y+6,20,selected ? ink : alert);
        label(job.type,1096,y+9,16,selected ? ink : muted);
        label(TextFormat("%d",op.difficulty),1221,y+8,17,level);
        for (int j=0; j<maxDifficulty; ++j)
            DrawRectangle(1243+10*j,y+12,7,11,j<op.difficulty ? level : Fade(level,.22f));
        right(TextFormat("%d CR",op.credits),1411,y+8,17,text);
    }
}

// Small objective symbols carry the same shapes and colours as the flight HUD.
void missionIcon(const Operation& op,int x,int y) {
    const Vector2 centrePoint{float(x),float(y)};
    const Color c=op.retrieval ? ice : op.mission==1 ? violet : op.mission==2 ? amber : mint;
    DrawCircleV(centrePoint,38,Fade(c,.09f));
    DrawRing(centrePoint,36,38,0,360,48,Fade(c,.55f));
    if (op.retrieval) {
        DrawRectangleLinesEx({float(x-18),float(y-14),36,28},3,c);
        DrawRectangle(x-2,y-13,4,26,c);
        DrawRectangle(x-17,y-6,34,3,c);
    } else if (op.mission==0) cross(x,y,18,c);
    else if (op.mission==1) {
        for (int i=-1;i<=1;++i) DrawPoly({x+11.f*i,y+7.f*std::abs(i)-4},4,8,0,c);
    } else if (op.mission==mineContract) {
        for (int i=-1;i<=1;++i) DrawRing({x+12.f*i,y+20.f*std::abs(i)-11},6,9,0,360,18,c);
    } else {
        DrawRing(centrePoint,14,17,0,360,24,c);
        cross(x,y,5,c);
        for (int i : {-1,1}) {
            DrawRectangle(x-1,y+17*i-6,3,12,c);
            DrawRectangle(x+17*i-6,y-1,12,3,c);
        }
    }
}

void missionOffer(const Profile& p,const Operation& op,MissionView view) {
    const int r=op.region, a=op.area;
    const auto& region=p.map.regions[r];
    const auto site=region.areas[a];
    const auto& rival=styleFor(op.outcasts ? p.secondOpponent() : p.opponent());
    const auto& job=contractFor(op);
    const Color accent=styleFor(p.faction).accent;
    const bool details=view==MissionView::Details, list=view==MissionView::List;
    const bool start=!p.sorties && p.map.opening(p.home).matches(r,a) && site==Side::Neutral && !op.contested;
    const bool friendly=site==Side::Friendly;
    const bool bonus=hasRelic(op,op.round);
    if (list) {
        missionList(p,r,a);
        DrawRectangle(883,564,529,1,steel);
        label(job.instruction,884,580,16);
    } else {
        missionIcon(op,922,231);
        label(details ? job.name : start ? "SUGGESTED FIRST FLIGHT" : friendly ? "REPLAY" :
              op.contested ? "CONTESTED" : regionNames[r],984,204,16,op.contested ? alert : accent);
        label(TextFormat("Level %d / %d",op.difficulty,maxDifficulty),984,239,18,op.difficulty>=4 ? amber : muted);
        const char* title=op.retrieval ? TextFormat("Recover cargo at %s",sites[r][a]) :
            op.mission==mineContract ? TextFormat("Secure %s",sites[r][a]) :
            TextFormat("%s at %s",job.type,sites[r][a]);
        int size=34;
        while (size>20 && ArcadeWidth(title,size)>528) --size;
        label(title,882,293,size);
        const char* objective=op.retrieval ? "Fly through three cargo pods." : job.instruction;
        label(objective,885,359,ArcadeWidth(objective,19)>526 ? 16 : 19);
        label("Return through the purple rift.",885,392,19,muted);
        DrawRectangle(884,447,527,1,steel);
        label(TextFormat("%d CR",op.credits),883,471,28,accent);
        const bool secures=!friendly && region.count(Side::Friendly)==majority-1;
        right(friendly ? "Already yours" : secures ? "Take control of the region" : "Capture 1 area",
              1411,478,18,friendly ? muted : accent);
        if (op.mission==mineContract) {
            const int aether=mine::reward+p.bonus(ResearchBonus::MineAether);
            const int stone=p.bonus(ResearchBonus::MineStone);
            label(stone ? TextFormat("+%d Aether   +%d Veilstone",aether,stone) :
                  TextFormat("+%d Aether",aether),885,516,17,violet);
        }
    }
    // Keep consequences visible in every view, including while browsing rows.
    int y=list ? 609 : 559;
    if (details || list || p.completed()>0) {
        label(facilityInfo(p,r,a),885,y,15,ice);
        y+=30;
    }
    if (op.contested) {
        label(TextFormat("%s will take this area if you fail or abort.",rival.name),885,y,16,alert);
        y+=29;
    } else if (site!=Side::Neutral && !friendly) {
        const auto& owner=identity(p,site);
        label(op.defenders ? TextFormat("%s defence    ·    +%d %s",owner.shortName,op.defenders,
              op.defenders==1 ? "fighter" : "fighters") : TextFormat("Held by %s",owner.name),
              885,y,17,owner.accent);
        y+=29;
    } else if (friendly && list) {
        label("Already yours    ·    Replay for supplies",885,y,16,muted);
        y+=29;
    }
    if (op.defenders && (friendly || site==Side::Neutral)) {
        label(op.contested ? TextFormat("%d extra %s",op.defenders,op.defenders==1 ? "fighter" : "fighters") :
              TextFormat("%s    +%d %s",rival.shortName,op.defenders,op.defenders==1 ? "fighter" : "fighters"),
              885,y,16,rival.accent);
        y+=29;
    }
    if (bonus) label("Rift relic    ·    Collect it before returning.",885,y,16,amber);
    if (details)
        label(ArcadePad()>=0 ? PAD_WEST_TEXT "   Find contested mission" :
              "F   Find contested mission",885,706,16,muted);
}

void missionResearch(const Profile& p) {
    const auto box=missionResearchButton;
    const auto accent=styleFor(p.faction).accent;
    const int x=int(box.x)+14, y=int(box.y)+6;
    DrawRectangleRec(box,Fade(accent,.11f));
    label(ArcadePad()>=0 ? "RESEARCH" : "T   RESEARCH",x,y,14,accent);
    if (validTech(p.project)) {
        const int left=p.researchRounds(p.project);
        right(TextFormat("%d round%s left",left,left==1 ? "" : "s"),int(box.x+box.width)-14,y,14,muted);
        label(techName(p.project,p.faction),x,y+21,18);
        bar(int(box.x),int(box.y+box.height)-4,int(box.width),4,
            1.f-float(p.researchRemaining)/researchDuration(p.project),accent);
    } else {
        label(p.allResearched() ? "All projects complete" : "Start a free project",x,y+21,18);
    }
}

void topBar(const Profile& profile,int round,const char* title="MISSIONS") {
    DrawRectangle(0,0,1440,75,ink);
    DrawRectangle(0,74,1440,1,steel);
    label(title,25,21,28);
    int x=214;
    for (Side side : {Side::Friendly,Side::Enemy,Side::Outcasts}) {
        const int regions=profile.map.count(side);
        if (!regions) continue;
        if (x==214) {
            label("REGIONS",x,29,16,muted);
            x+=94;
        }
        const auto& faction=identity(profile,side);
        DrawCircle(x,38,6,faction.accent);
        const char* text=TextFormat("%s  %d/%d",faction.shortName,regions,regionCount);
        label(text,x+16,28,17,faction.accent);
        x+=ArcadeWidth(text,17)+32;
    }
    if (profile.map.won()) right("CAMPAIGN WON",1411,27,18,mint);
    else {
        right(TextFormat("Round %d",round),profile.credits ? 1220 : 1411,27,round>=1000000 ? 15 : 18,muted);
        if (profile.credits) right(TextFormat("%d CR",profile.credits),1411,27,18);
    }
}

}

const char* signalName(int region, int area) { return sites[region][area]; }

int areaAt(Vector2 mouse) {
    if (mouse.x<870 || mouse.x>=1425 || mouse.y<listTop || mouse.y>=listTop+rowHeight*areasPerRegion)
        return -1;
    return int(mouse.y-listTop)/rowHeight;
}

void drawSectorMap(const Profile& p,int region,int area,MissionView view) {
    const bool known=p.charted(region);
    const bool details=view==MissionView::Details && known;
    drawTerritoryChart(p,region,area,nullptr,1.f,!details);
    if (details) orders(p,Side::Friendly);
    else regionProgress(p,region);
    if (known) {
        DrawRectangle(chartWidth,75,1440-chartWidth,671,ink);
        DrawRectangle(chartWidth,75,1,671,steel);
        missionTabs(view,styleFor(p.faction).accent);
        missionOffer(p,p.operation(region,area),view);
    } else uncharted(p,region);
    topBar(p,p.map.rounds+1);
    if (showMissionResearch(p)) missionResearch(p);
}

namespace {
void missionBriefing(const Profile& p, const Operation& op) {
    const auto& job=contractFor(op);
    const auto& rival=identity(p,op.outcasts ? Side::Outcasts : Side::Enemy);
    label(job.name,884,566,23);
    right(TextFormat("LEVEL  %d",op.difficulty),1411,572,17,ice);
    label(job.instruction,885,608,16);
    if (hasRelic(op,op.round)) label("RIFT RELIC    /    Collect and extract to recover it.",885,636,16,amber);
    if (op.defenders)
        label(TextFormat("%s    /    +%d %s",rival.shortName,op.defenders,op.defenders==1 ? "FIGHTER" : "FIGHTERS"),
              885,683,16,rival.accent);
    right(TextFormat("%d CR",op.credits),1411,677,22,mint);
}

void flightProgress(const Profile& p, const TurnResult& turn, const FleetMove& move) {
    const auto& actor=identity(p,turn.actor);
    const auto dest=turn.target;
    const auto start=move.origin;
    const bool known=start.valid() && p.charted(start.region);
    const bool guarded=turn.previousSite!=Side::Neutral;
    label("DEPARTURE",885,408,15,muted);
    right("DESTINATION",1411,408,15,muted);
    label(!start.valid() ? "Mothership" : known ? sites[start.region][start.area] : "Beyond range",
          885,437,19,actor.accent);
    right(p.charted(dest.region) ? sites[dest.region][dest.area] : "Beyond range",1411,437,19);
    const auto progress=move.progress();
    bar(906,502,483,3,progress,actor.accent);
    DrawPoly({906,503},4,7,0,actor.accent);
    DrawPoly({1389,503},4,7,0,paper);
    const auto sprite=shipFor(craftFor(p.factionFor(turn.actor),move.leaderCraft)).texture;
    DrawCenteredSprite(StyledShipTexture(sprite,ShipStyle::Modern),{906+483*progress,503},39,90,WHITE);
    DrawRectangle(884,546,527,1,steel);
    if (turn.actor==Side::Friendly) {
        missionBriefing(p,p.operation(dest.region,dest.area));
        return;
    }
    label("ATTACKER",885,583,15,muted);
    label(actor.name,884,613,23,actor.accent);
    right("DEFENDER",1411,583,15,muted);
    if (guarded) {
        const auto& defender=identity(p,turn.previousSite);
        right(defender.name,1411,613,23,defender.accent);
    } else right("Unclaimed",1411,613,23,muted);
    label(turn.previousSite==Side::Friendly ? "Prepare to defend your area." :
          move.fighting() ? "Both fleets have reached the area." :
          guarded ? "The occupying fleet is moving to intercept." :
          "No fleet is stationed here.",885,674,17,muted);
}

void areaChange(const Profile& p, Side before, Side after) {
    label("PREVIOUS CONTROL",885,415,15,muted);
    right("CURRENT CONTROL",1411,415,15,muted);
    label(before==Side::Neutral ? "Unclaimed" : identity(p,before).name,884,451,23,
          before==Side::Neutral ? muted : colour(p,before));
    right(after==Side::Neutral ? "Unclaimed" : identity(p,after).name,1411,451,23,
          after==Side::Neutral ? muted : colour(p,after));
    if (before!=after) {
        DrawLineEx({1125,465},{1166,465},2,paper);
        DrawLineEx({1158,457},{1166,465},2,paper);
        DrawLineEx({1158,473},{1166,465},2,paper);
    }
}
}

void drawFactionTurn(const Profile& p, const TurnResult& turn, const FleetMove& move, int response) {
    const auto target=turn.target;
    const auto& actor=identity(p,turn.actor);
    const bool player=turn.actor==Side::Friendly;
    const bool defence=p.map.defending();
    const auto accent=actor.accent;
    const int r=target.region, a=target.area;
    const bool travelling=move.travelling();
    drawTerritoryChart(p,r,a,travelling || defence ? nullptr : &turn,move.reveal(),true);
    drawFleetMove(p,turn,move);
    orders(p,defence ? p.map.phase : turn.actor,!travelling && !defence);
    topBar(p,turn.round);
    if (!target.valid()) {
        DrawRectangle(chartWidth,75,1440-chartWidth,671,ink);
        label(actor.shortName,887,141,19,accent);
        label("Regrouping",886,182,36);
        label("No areas changed hands this turn.",888,249,18,muted);
        return;
    }
    const auto& region=p.map.regions[r];
    const auto winner=region.areas[a];
    const auto owner=region.owner();
    const bool captured=winner==turn.actor;
    const bool battle=turn.previousSite!=Side::Neutral;
    const bool charted=p.charted(r);
    if (charted) regionHeader(p,r);
    else {
        DrawRectangle(chartWidth,75,1440-chartWidth,671,ink);
        label("Uncharted region",882,92,28);
        label(TextFormat("Requires %s to survey",techName(techAt(p.faction,0,p.chartTier(r)-1),p.faction)),885,137,15,muted);
        DrawRectangle(883,166,529,1,steel);
    }
    const char* category=travelling ? "FLEET MOVEMENT" : defence ? "INCOMING ATTACK" :
                         player ? "MISSION RESULT" : battle ? "BATTLE REPORT" : "EXPANSION";
    label(TextFormat("%s    /    %s",actor.shortName,category),885,201,17,accent);
    if (travelling) {
        label(player ? (defence ? "Reinforcements en route" : "Squadron en route") :
              move.fighting() ? "Battle underway" : turn.previousSite==Side::Friendly ?
              "Raid approaching" : "Fleet en route",883,237,36);
    } else if (defence) label("Choose your response",883,237,34,alert);
    else if (player) {
        const bool changed=turn.previousSite!=winner;
        label(!changed ? "Area unchanged" : !captured ? "Contest lost" :
              owner==Side::Friendly && turn.previousOwner!=owner ? "Region secured" : "Area captured",
              883,237,36,changed ? colour(p,winner) : paper);
    }
    else {
        const auto& victor=identity(p,winner);
        label(battle ? TextFormat("%s %s",victor.name,captured ? "win" : "hold") :
              "Area claimed",883,237,36,victor.accent);
    }
    if (charted) {
        label(sites[r][a],885,303,25);
        for (int i=0;i<areasPerRegion;++i) {
            const int x=886+i*53;
            if (i==a) DrawRectangle(x-3,351,52,21,paper);
            DrawRectangle(x,354,46,15,colour(p,region.areas[i]));
        }
    } else {
        label("Beyond survey range",885,310,19,muted);
        DrawRectangle(884,359,527,1,steel);
    }
    if (travelling) {
        flightProgress(p,turn,move);
        return;
    }
    if (defence) {
        const auto op=p.operation(r,a);
        const auto& job=contractFor(op);
        const int held=region.count(Side::Friendly);
        const int chance=p.squadronChance();
        label(facilityInfo(p,r,a),885,389,16,ice);
        label(TextFormat("If lost    %d → %d areas    /    %s",held,held-1,
              held==majority ? "Regional control lost" : held>majority ? "Majority retained" :
              region.count(turn.actor)==majority-1 ? "Rival takes region" : "No friendly majority"),
              885,417,16,held==majority ? alert : amber);
        label(TextFormat("%s   ·   Lv %d   ·   %d CR%s",job.name,op.difficulty,op.credits,
              hasRelic(op,op.round) ? "   ·   Relic" : ""),885,453,17);
        label(job.instruction,885,480,15,muted);
        for (int i=0;i<3;++i) {
            const auto box=defenceAction(i);
            const bool selected=i==response;
            const auto tint=styleFor(p.faction).accent;
            DrawRectangleRec(box,selected ? tint : Color{25,41,48,255});
            const char* title=i==0 ? "Defend personally" : i==1 ? "Send squadron" : "Cede area";
            label(title,901,int(box.y)+7,19,selected ? ink : paper);
            if (i==1) right(chance ? TextFormat("%d%% chance to hold",chance) : "Unavailable",
                            1392,int(box.y)+9,15,selected ? ink : amber);
            label(i==0 ? "Fly the contract. Extract to keep the site and rewards." :
                  i==1 ? (chance ? "Failure costs the site and one crewed escort." :
                                   "Requires at least one ready escort with a pilot.") :
                         "Give up the site. All ships and pilots stay safe.",
                  901,int(box.y)+34,15,selected ? ink : muted);
        }
        return;
    }
    if (player) {
        areaChange(p,turn.previousSite,winner);
    } else if (turn.previousSite==Side::Friendly) {
        label(response==2 ? "You ceded this site. Your crew is safe." :
              captured ? (response==1 ? "Squadron defeated. One escort was lost." :
                                       "Your defence failed. The attacker took the site.") :
              response==1 ? "Your squadron repelled the attack." : "You repelled the attack.",885,400,17);
        if (response==1 && captured)
            label("Recover the missing pilot through the Barracks.",885,439,16,amber);
    } else if (battle) {
        const auto& other=identity(p,turn.previousSite);
        label(turn.attackPower==turn.defencePower ? "Equal strength. The defender held the area." :
              TextFormat("%s attacked %s.",actor.name,other.name),885,400,18);
        label(TextFormat("%s    /    ATTACK",actor.shortName),885,449,16,accent);
        right(TextFormat("%d",turn.attackPower),1411,444,22,accent);
        label(TextFormat("%s    /    DEFENCE",other.shortName),885,488,16,other.accent);
        right(TextFormat("%d",turn.defencePower),1411,483,22,other.accent);
    } else {
        label(TextFormat("%s took an unclaimed area.",actor.name),885,400,18);
    }
    DrawRectangle(884,546,527,1,steel);
    if (owner==Side::Neutral && turn.previousOwner==owner) {
        if (!charted) return;
        const int remaining=majority-region.count(turn.actor);
        label(player ? TextFormat("Control %s",regionNames[r]) : actor.name,885,578,17,muted);
        label(TextFormat(player ? "Capture %d more %s" : "%d more %s for control",
              remaining,remaining==1 ? "area" : "areas"),884,612,27,accent);
        return;
    }
    label(turn.previousOwner!=owner ? "REGION CONTROL CHANGED" : "REGION CONTROL",885,578,16,muted);
    label(owner==Side::Neutral ? "No majority" : identity(p,owner).name,884,612,27,
          owner==Side::Neutral ? paper : colour(p,owner));
    if (player && charted)
        label(TextFormat("You hold %d of %d areas in %s.",region.count(Side::Friendly),
              areasPerRegion,regionNames[r]),885,668,17,muted);
    else if (charted)
        label(TextFormat("%s now hold %d of %d areas.",identity(p,winner).name,
              region.count(winner),areasPerRegion),885,668,17,muted);
    else label("Individual areas are outside survey range.",885,668,17,muted);
}
}

namespace campaign {
void drawStrategy(const Profile& p) {
    const auto accent=styleFor(p.faction).accent;
    const auto held=p.holdings();
    const bool ready=p.assaultReady(), won=p.map.won();
    const int regions=p.map.count(Side::Friendly);
    const Side target=p.map.finaleWon() ? p.map.destroyed : p.leadingRival();
    const int base=p.map.mothership(target);
    drawTerritoryChart(p,won ? p.home : base,-1);
    topBar(p,p.map.rounds+1,"STRATEGY");
    DrawRectangle(0,538,856,208,ink);
    DrawRectangle(0,538,856,2,steel);
    label("FIXED MOTHERSHIPS",27,560,16,muted);
    label("HOLDINGS    /    EACH ROUND",422,560,16,muted);
    int y=600;
    for (Side side : {Side::Friendly,Side::Outcasts,Side::Enemy}) {
        const auto& fleet=identity(p,side);
        DrawCircle(34,y+10,5,fleet.accent);
        label(fleet.shortName,52,y,17,fleet.accent);
        label(side==p.map.destroyed ? "Destroyed" : regionNames[p.map.mothership(side)],189,y,17,
              side==p.map.destroyed ? muted : paper);
        y+=37;
    }
    label(TextFormat("+%d CR     +%d Aether",held.credits(),held.aether()),422,595,21,accent);
    label(TextFormat("Shipyards   %d%% off   ·   Research   +%d",
          held.shipDiscount(),p.researchBonus()),422,633,16);
    label(TextFormat("%d survey routes    ·    %d berths",p.chartSize(),p.berthLimit()),422,667,15,muted);
    const int remaining=p.researchRounds(p.project);
    label(validTech(p.project) ?
          TextFormat("%s    /    %d round%s left",techName(p.project,p.faction),remaining,remaining==1?"":"s") :
          p.allResearched() ?
          "Research complete. Relics yield 500 Aether." :
          "Start a free project in Research.",422,695,15,ice);

    DrawRectangle(856,75,584,671,ink);
    DrawRectangle(856,75,1,671,steel);
    label("FACTION RELATIONS",884,103,17,muted);
    auto pairing=[](Faction a,Faction b,int y) {
        const bool war=relation(a,b)==Relation::AtWar;
        const auto& first=styleFor(a);
        const auto& second=styleFor(b);
        DrawCircle(891,y+10,5,first.accent);
        label(first.shortName,908,y,17,first.accent);
        label("/",1042,y,17,muted);
        DrawCircle(1080,y+10,5,second.accent);
        label(second.shortName,1097,y,17,second.accent);
        right(war ? "AT WAR" : "HOSTILE",1411,y,16,war ? alert : amber);
    };
    pairing(Faction::Relay,Faction::Foundry,143);
    pairing(Faction::Outcasts,Faction::Relay,178);
    pairing(Faction::Outcasts,Faction::Foundry,213);
    label("Outcasts raid both fleets for salvage and supplies.",885,254,16,muted);
    DrawRectangle(884,295,527,1,steel);

    label("LAST STAND",883,319,27);
    right(TextFormat("THREAT  %d",mothershipThreat),1411,325,19,alert);
    if (won) {
        label(p.map.finaleWon() ? TextFormat("%s mothership destroyed",identity(p,target).shortName) :
              "All ten regions secured",885,382,21,accent);
        label("Rival fleets have stopped expanding.",885,430,17);
        label("You can still fly contracts and develop your fleet.",885,467,16,muted);
        return;
    }
    const auto& rival=identity(p,target);
    label(TextFormat("%s    /    %s",rival.shortName,regionNames[base]),885,369,19,rival.accent);
    const int guard=p.finalOperation().defenders;
    right(TextFormat("LEADING RIVAL   /   GUARD %d",guard),1411,373,14,muted);
    label(TextFormat("Hold %d regions, or hold %d and meet your faction goal.",
          assaultRegions,assaultMinRegions),885,411,16);
    const int goal=p.factionGoal(), progress=p.factionProgress();
    const int required=progress>=goal ? assaultMinRegions : assaultRegions;
    label("Regions held",885,456,17);
    right(TextFormat("%d / %d",regions,required),1411,456,17);
    bar(885,486,526,5,float(regions)/required,accent);
    label(p.faction==Faction::Relay ? "Rescue stations held" :
          p.faction==Faction::Foundry ? "Aether mines held" : "Wrecks recovered",885,508,17);
    right(TextFormat("%d / %d",progress,goal),1411,508,17);
    bar(885,538,526,5,float(progress)/goal,accent);
    label(ready ? lastStand.instruction : "Take six sites to hold a region. Hold all ten regions to win.",
          885,571,15,muted);
    label(guard>2 ? "Capture rival sites at this base to weaken its guards." :
                    "Guard strength is at its minimum.",885,599,15,muted);

    DrawRectangleRec(assaultButton,ready ? accent : Color{25,41,48,255});
    const int top=int(assaultButton.y);
    label(ready ? "Assault mothership" : "Assault locked",907,top+12,21,ready ? ink : paper);
    right(TextFormat("%d CR",lastStand.credits),1388,top+15,17,ready ? ink : amber);
    label(ready ? "Dodge red zones. The exposed core fires in pairs." :
          p.chartSize()<assaultMinRegions ? "Research Survey beacons to reach more regions." :
          "Complete either objective to launch Last Stand.",908,top+48,16,ready ? ink : muted);
}
}
