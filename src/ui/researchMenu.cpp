#include "researchMenu.hpp"
#include "campaignStyle.hpp"
#include "arcadeInput.hpp"
#include "audio.hpp"
#include <cmath>
#include <string>

namespace campaign {
namespace {
constexpr int split=991, panel=split+32, panelRight=1406;
constexpr Color space{6,15,24,255}, panelInk{12,25,30,255}, dim{95,121,131,255};
constexpr Color colours[]{ice, violet, amber, mint};
static_assert(std::size(colours)==sharedBranches);

bool factionTree(Tech tech) { return branchOf(tech)>=sharedBranches; }
int firstRow(bool faction) { return faction ? sharedBranches : 0; }
int rowCount(bool faction) { return faction ? researchBranches-sharedBranches : sharedBranches; }
Color branchColour(Tech tech, const Profile& p) {
    return factionTree(tech) ? styleFor(p.faction).accent : colours[branchOf(tech)];
}

Tech firstAvailable(const Profile& p,bool faction) {
    if (availableTo(p.project,p.faction) && factionTree(p.project)==faction) return p.project;
    const int first=firstRow(faction);
    for (int row=first;row<first+rowCount(faction);++row)
        for (int tier=0;tier<tiersPerBranch;++tier) {
            const Tech tech=techAt(p.faction,row,tier);
            if (p.canResearch(tech)) return tech;
        }
    return techAt(p.faction,first,0);
}

int price(const Profile& p, Tech tech, bool stone) {
    return rushCost(tech,stone,p.project,p.researchRemaining);
}
int nodeX(Tech tech) { return 331+tierOf(tech)*244; }
int nodeY(Tech tech) {
    return factionTree(tech) ? 262+(branchOf(tech)-sharedBranches)*241 : 198+branchOf(tech)*134;
}
constexpr Rectangle tab(bool faction) { return {faction ? 292.f : 36.f,96,244,41}; }
constexpr Rectangle requirement(int i) { return {panel,387.f+i*32,383,30}; }
constexpr Rectangle start{panel,392,383,56};
constexpr Rectangle payment(int i) { return {float(panel+i*198),502,185,78}; }
constexpr Rectangle buy{panel,613,383,64};
constexpr Rectangle optionRow(int i) { return {36,227.f+i*84,918,74}; }
constexpr Rectangle viewTree{panel,647,383,61};
constexpr Rectangle continueButton{302,605,387,62};

void line(float x,float y,float a,float b,Color c,float w=3) {
    DrawLineEx({x,y},{a,b},w,c);
}
void ring(float x,float y,float r,Color c,float width=2) {
    DrawRing({x,y},r-width,r,0,360,40,c);
}
void diamond(float x,float y,float size,Color col) {
    DrawPoly({x,y},4,size,0,col);
}
void check(float x,float y,Color c) {
    line(x-6,y,x-2,y+4,c);
    line(x-3,y+4,x+6,y-5,c);
}
void lock(float x,float y,Color c) {
    DrawRing({x,y-1},3,5,180,360,12,c);
    DrawRectangle(int(x)-7,int(y)-1,14,9,c);
    DrawRectangle(int(x)-1,int(y)+1,2,4,space);
}

// Each icon is small enough to leave the node outline visible on selection.
void symbol(Tech tech,int x,int y,Color c) {
    auto stroke=[&](int a,int b,int u,int v) { line(x+a,y+b,x+u,y+v,c,3.5f); };
    switch (tech) {
    case Tech::Beacons:
        DrawCircle(x,y-5,4,c);
        for (int side : {0,180}) for (int r : {12,20})
            DrawRing({float(x),float(y-5)},r-3.5f,r,side-43,side+43,14,c);
        stroke(0,-5,0,15); stroke(-9,15,9,15); break;
    case Tech::Drive:
        for (int start : {-17,-4}) {
            stroke(start, -15,start+14,0);
            stroke(start+14,0,start,15);
        }
        stroke(14,-14,14,14); break;
    case Tech::Network:
        for (Vector2 p : {Vector2{-15,11},Vector2{15,11},Vector2{0,-16}}) {
            line(x,y,x+p.x,y+p.y,c);
            DrawCircle(x+int(p.x),y+int(p.y),5,c);
        }
        ring(x,y,19,Fade(c,.55f));
        diamond(x,y,6,c); break;
    case Tech::Refinery:
        stroke(-8,-16,8,-16);
        for (int s : {-1,1}) {
            stroke(s*5,-16,s*5,-4); stroke(s*5,-4,s*16,15);
        }
        stroke(-17,15,17,15); stroke(-10,5,10,5);
        DrawCircle(x-1,y-2,2,c); break;
    case Tech::Sifting:
        stroke(0,-18,14,-4); stroke(14,-4,0,16);
        stroke(0,16,-14,-4); stroke(-14,-4,0,-18);
        stroke(-14,-4,14,-4); stroke(0,-18,0,16); break;
    case Tech::Salvage:
        for (int s : {-1,1}) {
            stroke(s*15,-16,s*15,6); stroke(s*15,6,s*6,16);
            stroke(s*15,-10,s*7,-10);
        }
        stroke(-7,16,7,16); diamond(x,y-3,6,c); break;
    case Tech::Triage: ring(x,y,20,c,2.5f); cross(x,y,12,c); break;
    case Tech::Drills:
        for (int j : {-1,0,1}) {
            const int a=j*14,b=std::abs(j)*11;
            DrawTriangle({float(x+a),float(y+b-15)},{float(x+a-6),float(y+b+4)},
                         {float(x+a+6),float(y+b+4)},c);
        }
        break;
    case Tech::Academy:
        diamond(x,y-11,7,c);
        for (int b : {5,15}) { stroke(-16,b,0,b-7); stroke(0,b-7,16,b); }
        break;
    case Tech::Engineering:
        for (int i=0;i<8;++i) DrawRectanglePro({float(x),float(y),6,8},{3,21},45.f*i,c);
        ring(x,y,16,c,4); ring(x,y,7,c,3); break;
    case Tech::Mining:
        stroke(-15,17,10,-10); stroke(-7,-15,4,-15);
        stroke(4,-15,15,-4); stroke(15,-4,15,6);
        diamond(x-12,y-4,5,c); diamond(x+7,y+12,6,c); break;
    case Tech::Compression:
        for (int side : {-1,1}) {
            stroke(side*20,0,side*10,0); stroke(side*10,0,side*16,-6);
            stroke(side*10,0,side*16,6); stroke(side*5,-14,side*5,14);
        }
        stroke(-5,-14,5,-14); stroke(-5,14,5,14); break;
    case Tech::RescueContracts: case Tech::DeepExtraction: case Tech::WreckBrokers:
        for (int i : {-1,1}) {
            stroke(0,13,i*19,-9); stroke(i*19,-9,i*7,-6);
            stroke(i*7,-6,0,-14);
        }
        diamond(x,y-2,5,c); break;
    case Tech::ShieldNetwork: case Tech::Fortifications: case Tech::RaidingCrews:
        stroke(-16,-11,0,-17); stroke(0,-17,16,-11);
        for (int s : {-1,1}) {
            stroke(s*16,-11,s*13,8); stroke(s*13,8,0,18);
        }
        stroke(0,-9,0,10); stroke(-8,-2,8,-2); break;
    case Tech::Lifeline: case Tech::MassProduction: case Tech::Reconstruction:
        diamond(x,y,8,c);
        for (int j : {-1,1}) {
            stroke(j*20,-13,j*14,7); stroke(j*14,7,0,18);
            stroke(j*20,-13,j*8,-7);
        }
        break;
    case Tech::FireControl:
        ring(x,y,16,c,3); diamond(x,y,5,c);
        for (int side : {-1,1}) {
            stroke(0,side*10,0,side*21); stroke(side*10,0,side*21,0);
        }
        break;
    case Tech::ArcCannon:
        stroke(9,-19,-11,2); stroke(-11,2,9,-2); stroke(9,-2,-8,19);
        for (int a : {0,180}) DrawRing({float(x),float(y)},15,18,a-36,a+30,12,c);
        break;
    case Tech::Cloak:
        for (int side : {-1,1}) {
            stroke(-19,0,-6,side*10); stroke(-6,side*10,6,side*10);
            stroke(6,side*10,19,0);
        }
        ring(x,y,6,c,3); stroke(-16,17,16,-17); break;
    case Tech::ArmouredConvoys:
        for (int j : {-1,1}) {
            int a=10*j,b=4*j;
            stroke(a-7,b-12,a+7,b-12);
            for (int side : {-1,1}) {
                stroke(a+7*side,b-12,a+7*side,b+5); stroke(a+7*side,b+5,a,b+12);
            }
        }
        break;
    case Tech::DirectionalShield:
        for (int r : {13,20}) DrawRing({float(x),float(y+6)},r-3,r,200,340,18,c);
        stroke(-9,15,0,0); stroke(0,0,9,15); stroke(-9,15,9,15); break;
    case Tech::SiegeCannon:
        stroke(-15,8,7,-14); stroke(-8,15,14,-7); stroke(5,-16,16,-5);
        stroke(-15,8,-8,15); stroke(-10,3,-3,10); stroke(12,-12,18,-18);
        stroke(-15,14,-19,18); break;
    case Tech::Scrappers:
        for (int s : {-1,1}) {
            stroke(s*6,-15,s*17,-3); stroke(s*17,-3,s*9,10);
            stroke(s*9,10,s*9,2);
        }
        stroke(-6,-15,6,-15); diamond(x,y+11,7,c); break;
    case Tech::RepairDrones:
        cross(x,y+4,9,c); stroke(-15,-9,15,-9);
        for (int side : {-1,1}) {
            ring(x+15*side,y-9,6,c,3); stroke(side*14,0,side*17,10);
        }
        break;
    case Tech::SalvageShield:
        for (int side : {-1,1}) {
            stroke(side*16,-14,0,-9); stroke(side*16,-14,side*14,5);
            stroke(side*14,5,0,18);
        }
        diamond(x,y+2,7,c); break;
    case Tech::Count: break;
    }
}

// Top-down carrier at the root of the research branches.
void carrier(int x,int y,const FactionStyle& faction,float t) {
    const Color accent=faction.accent, edge{155,185,193,255}, hull{61,92,107,255};
    DrawCircleGradient(x,y,126,Fade(accent,.15f),BLANK);
    for (int i=0;i<4;++i)
        DrawRing({float(x),float(y)},95,96,i*90+6+t*2,i*90+84+t*2,36,Fade(accent,.36f));
    auto rect=[&](int a,int b,int w,int h,Color c){ DrawRectangle(x+a,y+b,w,h,c); };
    rect(-17,-62,34,127,space);
    rect(-11,-73,22,120,edge);
    rect(-15,-61,30,115,hull);
    rect(-13,-45,26,94,faction.metal);
    rect(-4,-79,8,128,edge);
    rect(-2,-75,4,124,faction.trim);
    for (int s : {-1,1}) {
        auto side=[&](int a,int b,int w,int h,Color c){ rect(s<0 ? -a-w : a,b,w,h,c); };
        side(10,-34,30,65,space);
        side(11,-32,27,60,hull);
        side(14,-21,25,9,edge);
        side(12,12,26,8,edge);
        side(23,-46,20,96,space);
        side(26,-43,14,84,hull);
        side(27,-49,12,31,edge);
        side(27,-39,12,8,accent);
        side(28,-13,10,34,space);
        for(int j=0;j<5;++j) side(28,-10+6*j,8,2,j==0 ? accent : faction.trim);
        side(25,23,16,19,faction.trim);
        side(27,45,12,5,ice);
        side(28,50,10,11+int(3*std::sin(t*5)),Fade(ice,.55f));
        side(7,-9,7,35,edge);
        side(6,48,12,12,hull);
        side(7,60,10,5,ice);
        side(8,65,8,14+int(3*std::sin(t*4)),Fade(ice,.55f));
        DrawCircleGradient(x+s*33,y+51,20,Fade(ice,.38f),BLANK);
    }
    rect(-10,-25,20,26,space);
    rect(-8,-24,16,21,faction.trim);
    rect(-7,-22,14,5,accent);
    rect(-6,-10,12,4,hull);
    centre("MOTHERSHIP",x,y+111,15,accent);
}

void path(Tech tech,const Profile& p,float t) {
    const int x=nodeX(tech), y=nodeY(tech);
    const bool live=p.researched(tech) || p.canResearch(tech);
    const Color c=live ? branchColour(tech,p) : dim;
    const float left=tierOf(tech) ? x-244+49 : 228;
    if (tierOf(tech)==0) {
        const int side=y<399 ? -1 : 1;
        const bool outer=branchOf(tech)==0 || branchOf(tech)==sharedBranches-1;
        const int joint=outer ? 205 : 228, offset=outer ? 77 : 41;
        line(181,399+side*offset,joint,399+side*(offset+16),Fade(c,.6f),2);
        line(joint,399+side*(offset+16),joint,y,Fade(c,.6f),2);
        if (outer) line(joint,y,228,y,Fade(c,.6f),2);
        diamond(228,y,4,c);
    }
    const float end=x-49;
    line(left,y,end,y,Fade(c,live?.68f:.32f),2);
    if (live) {
        const int point=int(left+(end-left)*std::fmod(t*.36f+int(tech)*.71f,1.f));
        DrawCircleGradient(point,y,10,Fade(c,.62f),BLANK);
        diamond(point,y,3.5f,paper);
    }
    line(end-9,y-5,end-3,y,c,2);
    line(end-9,y+5,end-3,y,c,2);
}

void node(Tech tech,const Profile& p,bool selected,bool hover,float t) {
    const int x=nodeX(tech),y=nodeY(tech);
    const bool owned=p.researched(tech), locked=!owned && !p.canResearch(tech);
    const Color tint=branchColour(tech,p), c=locked ? dim : tint;
    const Vector2 pos{float(x),float(y)};
    if (selected || hover)
        DrawCircleGradient(x,y,86,Fade(tint,selected?.28f:.14f),BLANK);
    DrawPoly(pos,6,45,30,space);
    DrawPoly(pos,6,43,30,owned ? c : Fade(c,locked?.075f:.17f));
    DrawPolyLinesEx(pos,6,44,30,selected ? 4 : 2,selected ? paper : c);
    symbol(tech,x,y,owned ? space : selected ? paper : c);
    if (p.project==tech) {
        const float progress=1.f-float(p.researchRemaining)/researchDuration(tech);
        DrawRing(pos,47,50,-90,-90+360*progress,48,tint);
        DrawCircle(x+32,y+29,14,tint);
        centre(TextFormat("%d",p.researchRounds(tech)),x+32,y+21,15,ink);
    }
    if (selected || hover) {
        for (int k=0;k<4;++k) {
            float a=90*k+13+t*5;
            DrawRing(pos,51,53,a,a+50,16,selected ? paper : tint);
        }
    }
    if (owned || locked) {
        DrawCircle(x+32,y+29,13,space);
        ring(x+32,y+29,12,c);
        if (owned) check(x+32,y+29,c);
        else lock(x+32,y+29,c);
    }
    const auto& info=techDef(tech);
    centre(info.name,x,y+54,18,selected || hover ? paper : locked ? muted : c);
    if (factionTree(tech)) {
        centre(info.effect,x,y+82,15,locked ? muted : paper);
        // Horizontal lines cover the prior tier. Name dependencies on other branches.
        for (Tech req : info.prerequisites) {
            if (!validTech(req) || branchOf(req)==branchOf(tech) || p.researched(req)) continue;
            centre(TextFormat("Needs %s",techName(req,p.faction)),x,y+108,14,amber);
        }
    }
}

void description(const char* text) {
    const std::string body=text;
    int y=241;
    for (size_t start=0;start<body.size();) {
        size_t end=body.find(' ',start);
        while (end!=std::string::npos) {
            const auto next=body.find(' ',end+1);
            if (ArcadeWidth(body.substr(start,next-start).c_str(),18)>panelRight-panel) break;
            end=next;
        }
        label(body.substr(start,end-start).c_str(),panel,y,18);
        if (end==std::string::npos) break;
        start=end+1;
        y+=24;
    }
}

const char* explanation(const Profile& p, Tech tech) {
    if (tech==Tech::Drills && (p.faction==Faction::Outcasts || p.legacyHangar))
        return "Train hired pilots up to Grade 4. All four berths are already open.";
    return techDef(tech).description;
}

const char* projectBenefit(Tech tech) {
    switch (tech) {
    case Tech::Beacons: return "+2 regions and +1 defence";
    case Tech::Refinery: return "+25% Aether, +1 research/round";
    case Tech::Triage: return "Half-price pilot retrieval";
    case Tech::Engineering: return "Reinforced plating design";
    default: return techDef(tech).effect;
    }
}

void details(const Profile& p,Tech tech,bool useStone,bool picker) {
    const bool owned=p.researched(tech), locked=!owned && !p.canResearch(tech);
    const auto& style=styleFor(p.faction);
    const auto& info=techDef(tech);
    const Module design=info.reward.blueprintId ? moduleForBlueprint(info.reward.blueprintId) : Module::None;
    const Color tint=branchColour(tech,p), accent=style.accent;
    DrawRectangle(split,84,1440-split,662,panelInk);
    DrawRectangle(split,84,1,662,steel);
    DrawRectangle(panel,107,5,19,tint);
    label(TextFormat("%s   /   TIER 0%d",researchBranch(p.faction,branchOf(tech)).name,tierOf(tech)+1),panel+18,108,16,tint);
    label(info.name,panel-2,136,31);
    label(rewardName(info.reward.kind),panel,179,15,muted);
    if (design!=Module::None) right("Hangar blueprint",panelRight,179,15,tint);
    else if (info.reward.blueprintId) right("Design only",panelRight,179,15,tint);
    label(info.effect,panel,201,24,tint);
    description(explanation(p,tech));
    DrawRectangle(panel,345,383,1,steel);
    if (owned) {
        DrawCircle(panel+11,412,11,tint);
        check(panel+11,412,panelInk);
        label("Research complete",panel+36,400,21,tint);
        if (branchOf(tech)==0) {
            label("ROUTES OPENED",panel,455,15,muted);
            int y=484;
            for (int r=0;r<regionCount;++r) if (p.chartTier(r)==tierOf(tech)+1) {
                label(regionNames[r],panel,y,19,paper);
                y+=27;
            }
        } else if (info.reward.blueprintId) {
            label("Blueprint learned",panel,451,19,paper);
            if (design!=Module::None) {
                label(moduleDef(design).name,panel,481,18,tint);
                label("Build in Gear shop > Workshop.",panel,510,17,muted);
            } else label("No equipment added to the Hangar.",panel,481,17,muted);
        } else label("Active across the fleet.",panel,449,18,muted);
        if (tierOf(tech)+1<tiersPerBranch) {
            const Tech next=techAt(p.faction,branchOf(tech),tierOf(tech)+1);
            label("NEXT TECHNOLOGY",panel,589,15,muted);
            label(techName(next,p.faction),panel,622,26);
        } else label("Branch complete",panel,604,21,tint);
        return;
    }
    const bool pad=ArcadePad()>=0;
    const int rounds=p.researchRounds(tech);
    const bool active=p.project==tech;
    if (locked) {
        label("RESEARCH REQUIRED",panel,359,15,muted);
        int i=0;
        for (Tech req : info.prerequisites) {
            if (!validTech(req) || p.researched(req)) continue;
            const auto bounds=requirement(i++);
            DrawRectangleRec(bounds,space);
            label(techName(req,p.faction),panel+10,int(bounds.y)+5,17,amber);
            right(factionTree(req) ? style.shortName : "SHARED",panelRight-34,int(bounds.y)+6,14,muted);
            right("→",panelRight-9,int(bounds.y)+4,18,paper);
        }
    } else if (p.project==Tech::Count) {
        label("FREE RESEARCH",panel,364,15,muted);
        right(TextFormat("%d point%s / round",1+p.researchBonus(),p.researchBonus() ? "s" : ""),
              panelRight,364,15,tint);
        DrawRectangleRec(start,tint);
        centre(TextFormat("%s    Start free  ·  %d round%s",pad ? PAD_SOUTH_TEXT : "Enter",rounds,rounds==1?"":"s"),
               panel+192,409,19,ink);
    } else {
        const int left=p.researchRounds(p.project);
        label("IN RESEARCH",panel,364,15,muted);
        right(TextFormat("%d round%s left",left,left==1?"":"s"),panelRight,364,15,tint);
        label(techName(p.project,p.faction),panel,395,21);
        bar(panel,433,383,7,1.f-float(p.researchRemaining)/researchDuration(p.project),accent);
    }
    if (picker) {
        const Tech next=techAt(p.faction,branchOf(tech),tierOf(tech)+1);
        if (validTech(next)) {
            label("NEXT IN THIS BRANCH",panel,493,15,muted);
            symbol(next,panel+25,558,tint);
            label(techDef(next).name,panel+69,530,22);
            label(techDef(next).effect,panel+69,564,17,tint);
        } else {
            label("FINAL TIER",panel,493,15,muted);
            label("Completes this branch.",panel,528,21,tint);
        }
        DrawRectangleLinesEx(viewTree,2,steel);
        centre(pad ? PAD_L_TEXT "    View full tree" : "T    View full tree",panel+192,666,20,paper);
        return;
    }
    label(active ? "RUSH COST" : "INSTANT UNLOCK",panel,475,15,muted);
    if (!locked) right(pad ? PAD_WEST_TEXT "   Switch resource" : "Tab   Switch resource",panelRight,475,15,tint);
    for (int i=0;i<2;++i) {
        const auto r=payment(i);
        const Color c=i ? ice : violet;
        const bool active=!locked && useStone==bool(i);
        DrawRectangleRec(r,active ? Fade(c,.15f) : space);
        DrawRectangleLinesEx(r,active ? 2 : 1,active ? c : steel);
        const int x=int(r.x)+16;
        label(i ? "VEILSTONE" : "AETHER",x,515,14,locked ? muted : c);
        label(TextFormat("%d",price(p,tech,i)),x,538,25,locked ? muted : paper);
        if (active) diamond(x+143,542,7,c);
    }
    const int missing=price(p,tech,useStone)-(useStone ? p.stone : p.aether);
    const bool ready=!locked && missing<=0;
    DrawRectangleRec(buy,ready ? Fade(accent,.10f) : Color{39,55,60,255});
    if (ready) DrawRectangleLinesEx(buy,2,accent);
    centre(locked ? "Research locked" : ready ? TextFormat("%s    %s  ·  %d %s",pad ? PAD_NORTH_TEXT : "F",
        active ? "Rush" : "Buy",price(p,tech,useStone),useStone ? "Veilstone" : "Aether") :
        TextFormat("Need %d more %s",missing,useStone ? "Veilstone" : "Aether"),
        panel+192,633,20,ready ? accent : locked ? muted : amber);
    if (!locked) centre(active ? "Price falls as research progresses." :
        p.project==Tech::Count ? "Choose one resource to buy immediately." :
        "Buying this keeps your project running.",panel+192,702,15,muted);
}
}

void ResearchMenu::select(const Profile& p,Tech tech) {
    selected=tech;
    useStone=p.aether<price(p,tech,false) && p.stone>=price(p,tech,true);
}

void ResearchMenu::open(const Profile& p,Tech focus) {
    picker=false;
    hover=Tech::Count;
    hoverTab=false;
    const Tech shared=firstAvailable(p,false), faction=firstAvailable(p,true);
    if (!availableTo(focus,p.faction))
        focus=availableTo(p.project,p.faction) ? p.project : p.canResearch(shared) ? shared : faction;
    otherTab=factionTree(focus) ? shared : faction;
    select(p,focus);
}

void ResearchMenu::prompt(const Profile& p) {
    picker=true;
    hover=Tech::Count;
    optionCount=0;
    // A branch can offer at most its first unfinished tier. Check cross-branch
    // requirements too, and never offer a rival faction's technologies.
    for (int row=0;row<researchBranches;++row) {
        const Tech tech=techAt(p.faction,row,p.researchTiers[row]);
        if (p.canResearch(tech)) options[optionCount++]=tech;
    }
    selected=optionCount ? options[0] : p.completedProject;
}

void ResearchMenu::returnToProjects(const Profile& p) {
    // The tree can focus a locked or already learned node. Keep the previously
    // highlighted choice when that node isn't available to start.
    picker=true;
    hover=Tech::Count;
    if (!p.canResearch(selected)) selected=lastChoice;
}

bool ResearchMenu::updatePicker(Profile& p,int vertical,bool click,Vector2 mouse) {
    const auto clicked=[&](Rectangle box) { return click && CheckCollisionPointRec(mouse,box); };
    if (!optionCount) {
        if (!ConfirmPressed() && !clicked(continueButton)) return false;
        p.dismissResearchPrompt();
        PlaySfx(SfxId::MENU_CONFIRM);
        return true;
    }
    if (IsKeyPressed(KEY_T) || PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1) || clicked(viewTree)) {
        lastChoice=selected;
        open(p,selected);
        PlaySfx(SfxId::MENU_NAVIGATE);
        return false;
    }
    hover=Tech::Count;
    Tech target=selected;
    for (int i=0;i<optionCount;++i) {
        if (options[i]==selected && vertical)
            target=options[(i+vertical+optionCount)%optionCount];
        if (CheckCollisionPointRec(mouse,optionRow(i))) {
            hover=options[i];
            if (click) target=hover;
        }
    }
    if (target!=selected) {
        selected=target;
        PlaySfx(SfxId::MENU_NAVIGATE);
    }
    return false;
}

bool ResearchMenu::update(Profile& p,int vertical,bool click,Vector2 mouse) {
    // Locked designs show their prerequisite links in the free-project button's space.
    const bool startFree=ConfirmPressed() || IsKeyPressed(KEY_R) || PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1) ||
                         (click && p.canResearch(selected) && CheckCollisionPointRec(mouse,start));
    if (picker && (!optionCount || !startFree)) return updatePicker(p,vertical,click,mouse);
    if (startFree) {
        if (!p.startResearch(selected)) return false;
        PlaySfx(SfxId::MENU_CONFIRM);
        return true;
    }
    const bool faction=factionTree(selected);
    const int first=firstRow(faction), rows=rowCount(faction);
    const bool next=IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
    const bool prev=IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
    const int row=first+(branchOf(selected)-first+vertical+rows)%rows;
    const int col=(tierOf(selected)+int(next)-int(prev)+tiersPerBranch)%tiersPerBranch;
    Tech target=techAt(p.faction,row,col);
    hover=Tech::Count;
    hoverTab=CheckCollisionPointRec(mouse,tab(!faction));
    if (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_E) || PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1) ||
        (click && hoverTab)) {
        target=availableTo(otherTab,p.faction) ? otherTab : firstAvailable(p,!faction);
    } else {
        for (int r=first;r<first+rows;++r) for (int t=0;t<tiersPerBranch;++t) {
            const Tech tech=techAt(p.faction,r,t);
            const Rectangle hit{float(nodeX(tech)-111),float(nodeY(tech)-53),222,faction ? 155.f : 130.f};
            if (CheckCollisionPointRec(mouse,hit)) {
                hover=tech;
                if (click) target=tech;
            }
        }
        if (click && !p.canResearch(selected) && !p.researched(selected)) {
            int i=0;
            for (Tech req : techDef(selected).prerequisites) {
                if (!validTech(req) || p.researched(req)) continue;
                if (CheckCollisionPointRec(mouse,requirement(i++))) target=req;
            }
        }
    }
    if (target!=selected) {
        if (factionTree(target)!=faction) {
            otherTab=selected;
            hover=Tech::Count;
            hoverTab=false;
        }
        select(p,target);
        PlaySfx(SfxId::MENU_NAVIGATE);
        return false;
    }
    if (!p.canResearch(selected)) return false;
    if (IsKeyPressed(KEY_TAB) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT) ||
        (click && CheckCollisionPointRec(mouse,payment(!useStone)))) {
        useStone=!useStone;
        PlaySfx(SfxId::MENU_NAVIGATE);
        return false;
    }
    if ((IsKeyPressed(KEY_F) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP) ||
         (click && CheckCollisionPointRec(mouse,buy))) &&
        p.research(selected,useStone)) {
        PlaySfx(SfxId::UPGRADE_SELECT);
        return true;
    }
    return false;
}

void ResearchMenu::drawPicker(const Profile& p) const {
    const auto& style=styleFor(p.faction);
    const bool completed=validTech(p.completedProject);
    if (completed) {
        const auto& result=techDef(p.completedProject);
        DrawCircle(54,124,14,style.accent);
        check(54,124,space);
        label(result.reward.kind==RewardKind::Blueprint ? "BLUEPRINT LEARNED" : "RESEARCH COMPLETE",
              84,114,18,style.accent);
        label(result.name,354,107,28);
        if (std::string_view(result.name)!=result.effect)
            right(result.effect,954,113,18,style.accent);
        label(explanation(p,p.completedProject),38,149,17,muted);
    }
    if (!optionCount) {
        carrier(split/2,339,style,float(GetTime()));
        centre("All research complete",split/2,499,34,style.accent);
        centre("Each rift relic you bring home now earns 500 Aether.",split/2,551,19);
        DrawRectangleRec(continueButton,style.accent);
        centre(ArcadePad()>=0 ? PAD_SOUTH_TEXT "    Continue" : "Enter    Continue",split/2,623,21,ink);
    } else if (completed) {
        label("Choose your next project",36,181,28);
    } else {
        label("FREE RESEARCH",38,110,17,style.accent);
        label("Choose your first project",35,137,35);
        label("Your mothership researches one project at a time, even if you lose a mission.",38,188,18,muted);
    }
    for (int i=0;i<optionCount;++i) {
        const Tech tech=options[i];
        const auto& info=techDef(tech);
        const Color tint=branchColour(tech,p);
        const Rectangle box=optionRow(i);
        const int y=int(box.y);
        const bool active=tech==selected;
        DrawRectangleRec(box,active ? Fade(tint,.16f) : panelInk);
        DrawRectangleLinesEx(box,active ? 2 : 1,active || tech==hover ? tint : steel);
        if (active) DrawRectangle(int(box.x),y,6,int(box.height),tint);
        symbol(tech,89,y+37,tint);
        label(factionTree(tech) ? style.shortName : researchBranch(p.faction,branchOf(tech)).name,138,y+10,14,tint);
        label(info.name,137,y+32,23);
        label(projectBenefit(tech),475,y+26,18,active ? paper : muted);
        const int rounds=p.researchRounds(tech);
        right(TextFormat("%d round%s",rounds,rounds==1 ? "" : "s"),928,y+25,19,tint);
    }
    details(p,selected,false,true);
}

void ResearchMenu::draw(const Profile& p) const {
    DrawRectangle(0,84,split,662,space);
    const float t=float(GetTime());
    for (int x=33;x<split;x+=48)
        for (int y=110;y<683;y+=48) DrawRectangle(x,y,2,2,{27,47,60,255});
    for (int i=0;i<280;++i) {
        const int x=(713*i+19*i*i+65)%split, y=89+(173*i+31*i*i)%594;
        DrawRectangle(x,y,1+i%2,1+i%2,Fade(ice,.08f+.06f*(i%6)));
    }
    if (picker) {
        drawPicker(p);
        return;
    }
    const auto& style=styleFor(p.faction);
    const bool faction=factionTree(selected);
    int done=0;
    for (bool unique : {false,true}) {
        const int first=firstRow(unique),rows=rowCount(unique);
        int learned=0;
        for (int r=first;r<first+rows;++r)
            for (int tier=0;tier<tiersPerBranch;++tier)
                learned+=p.researched(techAt(p.faction,r,tier));
        done+=learned;
        const auto bounds=tab(unique);
        const bool current=unique==faction;
        const Color tint=unique ? style.accent : ice;
        const Color colour=current || hoverTab ? tint : muted;
        DrawRectangleRec(bounds,current ? Fade(tint,.16f) : panelInk);
        DrawRectangleLinesEx(bounds,1,current || hoverTab ? tint : steel);
        if (current) DrawRectangle(int(bounds.x),int(bounds.y+bounds.height)-3,int(bounds.width),3,tint);
        label(unique ? style.shortName : "SHARED",int(bounds.x)+16,107,17,colour);
        right(TextFormat("%d / %d",learned,rows*tiersPerBranch),int(bounds.x+bounds.width)-16,107,17,colour);
    }
    if (validTech(p.project)) {
        const int left=p.researchRounds(p.project);
        right(TextFormat("%s   /   %d round%s left",techName(p.project,p.faction),left,left==1?"":"s"),
              split-36,108,16,style.accent);
    } else right(TextFormat("%d / %d SURVEY ROUTES",p.chartSize(),regionCount),split-36,108,16,ice);
    const int first=firstRow(faction),rows=rowCount(faction);
    for (int row=first;row<first+rows;++row) {
        if (faction) {
            const int y=nodeY(techAt(p.faction,row,0))-96;
            const char* name=researchBranch(p.faction,row).name;
            label(name,230,y,15,style.accent);
            const int x=246+ArcadeWidth(name,15);
            DrawRectangle(x,y+8,954-x,1,steel);
        }
        for (int tier=0;tier<tiersPerBranch;++tier) {
            const Tech tech=techAt(p.faction,row,tier);
            path(tech,p,t);
            node(tech,p,tech==selected,tech==hover,t);
        }
    }
    carrier(130,399,style,t);
    DrawRectangle(36,687,918,1,steel);
    diamond(53,716,12,amber);
    diamond(53,716,7,space);
    diamond(53,716,3,paper);
    label("RIFT RELICS",79,706,17,amber);
    const int wait=roundsToRelic(p.map.rounds);
    label(wait ? TextFormat("Next signals in round %d",p.map.rounds+wait+1) :
          "Signals active this round    /    One gold diamond per region",236,694,16,amber);
    label(done==techsPerCampaign ? "Extract with a relic to earn 500 extra Aether." :
          validTech(p.project) ? "Extract with a relic to finish your current project." :
          "Extract with a relic to unlock a random available technology.",236,718,16,paper);
    details(p,selected,useStone,false);
}
}
