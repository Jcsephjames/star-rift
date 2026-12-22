#include "hangarSystems.hpp"
#include "equipmentUI.hpp"
#include "campaignStyle.hpp"
#include "flightDeck.hpp"
#include "arcadeInput.hpp"
#include <cmath>
#include <string>

namespace campaign::hangar {
namespace {
struct Callout {
    System system;
    const char* name;
    Rectangle box;
};
// Controller order follows the two columns from top to bottom.
constexpr Callout parts[] = {
    {System::Engine, "Engine",   {146,263,208,66}},
    {System::Reactor,"Reactor",  {146,358,208,66}},
    {System::Bombs,  "Bomb bay", {146,453,208,66}},
    {System::Radar,  "Radar",    {1086,190,208,66}},
    {System::Hull,   "Hull",     {1086,331,208,66}},
    {System::Weapon, "Lasers",   {1086,472,208,66}}
};
constexpr int count=std::size(parts);
static_assert(count==int(System::Count));

// Local attachment points on the campaign meshes. +Z is aft, +Y is up.
struct Mounts {
    Vector3 engine, bombs, radar, hull, lasers;
    float bodyRadius;
};
constexpr Mounts mounts[playableFactionCount][maxCraftCount] = {
    { // Kestrel, Quick Draft, Boiler Lance
        {{1.2f,.92f,1}, {.54f,.38f,-1.22f}, {-.48f,1.4f,1.86f}, {0,.93f,.1f}, {0,.64f,-2.38f}, 46},
        {{.52f,.6f,2.2f}, {.46f,.47f,-.52f}, {-.7f,.94f,2.6f}, {0,1,.06f}, {0,.55f,-3.18f}, 36},
        {{1.35f,.68f,2.35f}, {1.35f,.59f,-1.45f}, {0,1.4f,1.3f}, {0,.95f,-.56f}, {0,.62f,-3.28f}, 41}
    },
    { // Black Draft, Soot Moth, Cinder Hauler
        {{0,.67f,2.8f}, {.77f,.36f,.89f}, {-.64f,1.45f,2.46f}, {0,1,-.53f}, {0,.63f,-3.12f}, 36},
        {{2.03f,1.51f,1.48f}, {2.03f,.87f,-1.94f}, {-1.99f,2.1f,.45f}, {0,1.54f,0}, {0,.94f,-1.55f}, 68},
        {{1.28f,.89f,1.97f}, {1.28f,1.14f,-1.41f}, {-1.28f,1.9f,.5f}, {0,1.24f,-.58f}, {0,.78f,-2.98f}, 42}
    },
    { // Magpie, Shrike, Jackdaw, Rook
        {{1.36f,.8f,2.6f}, {1.87f,.88f,-.1f}, {-1.42f,1.39f,1.68f}, {0,1.44f,.85f}, {1.72f,.8f,-2.26f}, 60},
        {{.52f,.68f,1.93f}, {1.3f,.62f,.5f}, {-.53f,1,1.30f}, {0,1.12f,-.36f}, {0,.62f,-2.69f}, 38},
        {{.72f,.71f,1.84f}, {1.58f,.72f,.5f}, {-1.51f,.89f,.31f}, {0,1.22f,-.08f}, {1.59f,.82f,-1.65f}, 45},
        {{1.36f,.72f,2.58f}, {1.8f,1.1f,-1.53f}, {-1.73f,1.55f,.34f}, {0,1.24f,-.3f}, {0,.81f,-2.82f}, 58}
    }
};

const Mounts& mountsFor(const Profile& p,int berth) {
    return mounts[int(p.faction)][p.berths[berth].craft];
}

const char* value(System system,const CampaignCraft& craft,const ShipUpgrades& u,int training,bool lead) {
    switch (system) {
    case System::Hull:   return TextFormat("%d HP",u.maxHull(craft,training));
    case System::Weapon: return TextFormat("%d DMG",u.power(craft,training));
    case System::Engine: return TextFormat("%.0f m/s",std::round(craft.stats.speed*u.speedScale()*WORLD_TRAVEL_SPEED_SCALE));
    case System::Reactor:return TextFormat("%d power",u.reactorCapacity(craft));
    case System::Bombs:  return TextFormat("%d %s",u.capacity(craft),u.capacity(craft)==1 ? "bomb" : "bombs");
    case System::Radar:  return lead ? TextFormat("%.2f s",u.sweepSeconds()) :
                                       TextFormat("%.0f m",escortRange+u.detectionBonus());
    default: return "";
    }
}

const char* detail(System system,bool lead) {
    switch (system) {
    case System::Hull:   return "Reinforce the frame to absorb more damage.";
    case System::Weapon: return "Increase damage per laser shot.";
    case System::Engine: return "Increase cruise and boost speed.";
    case System::Reactor:return "Add one power for fitted modules.";
    case System::Bombs:  return lead ? "Carry more bombs into each sortie." :
                                      "Carry more bombs to drop on pursuers.";
    case System::Radar:  return lead ? "Shorten the time between radar sweeps." :
                                      "Detect and engage threats farther away.";
    default: return "";
    }
}

void connector(const Callout& part,Vector2 pin,Color accent,bool active,bool complete) {
    const Rectangle box=part.box;
    const float side=box.x<720 ? 1.f : -1.f;
    const Vector2 start{box.x+(side>0 ? box.width : 0),box.y+box.height/2};
    const Vector2 bend{pin.x-side*std::abs(pin.y-start.y),start.y};
    auto line=[&](Color c,float width) {
        DrawLineEx(start,bend,width,c);
        DrawLineEx(bend,pin,width,c);
    };
    line(Fade(ink,.88f),active ? 6 : 4);
    line(active ? paper : accent,active ? 3 : 1.5f);
    const float r=active ? 14 : 11;
    const Rectangle frame{pin.x-r,pin.y-r,2*r,2*r};
    DrawRectangleRec(frame,active ? accent : ink);
    DrawRectangleLinesEx(frame,2,active ? paper : accent);
    const Color mark=active ? ink : accent;
    if (complete) {
        DrawLineEx({pin.x-6,pin.y},{pin.x-1,pin.y+5},3,mark);
        DrawLineEx({pin.x-2,pin.y+5},{pin.x+6,pin.y-5},3,mark);
    } else cross(int(pin.x),int(pin.y),6,mark);
}

void callout(const Callout& part,const Profile& p,const Berth& bay,bool active,bool hover) {
    const auto& style=styleFor(p.faction);
    const Color accent=style.accent;
    const Rectangle box=part.box;
    const int x=int(box.x),y=int(box.y);
    const auto& craft=craftFor(p.faction,bay.craft);
    const int level=bay.upgrades.level(part.system);
    DrawRectangleRec(box,active ? accent : hover ? style.metal : dark);
    if (hover || active) DrawRectangleLinesEx(box,2,active ? paper : accent);
    else DrawRectangle(x+(x<720 ? 204 : 0),y,4,66,accent);
    label(part.name,x+17,y+10,20,active ? ink : paper);
    const int limit=maxUpgradeLevel(p.faction,part.system);
    const int step=limit>standardUpgradeLevels ? 16 : 20;
    for (int i=0;i<limit;++i) {
        const int left=x+18+step*i;
        const Color fill=active ? ink : accent;
        if (i>=standardUpgradeLevels && i>=level)
            DrawRectangleLinesEx({float(left),float(y+43),float(step-4),8},1.5f,fill);
        else DrawRectangle(left,y+44,step-4,6,i<level ? fill :
                           active ? Fade(ink,.28f) : ColorLerp(style.metal,muted,.34f));
    }
    right(value(part.system,craft,bay.upgrades,p.pilotLevel(bay.pilot),bay.pilot==commander),
          x+190,y+35,17,active ? ink : accent);
}

void action(Rectangle box,const char* text,Color fill,Color color) {
    DrawRectangleRec(box,fill);
    centre(text,int(box.x+box.width/2),int(box.y+box.height/2)-10,18,color);
}

// Both refits and removable modules can use all four resources.
void priceRow(const Profile& p,const UpgradePrice& price,int centreX=1105,int y=667) {
    const bool four=price.stone && price.aether;
    auto cost=[&](int offset,const char* unit,int amount,int stock,Color color) {
        const Color shortfall{255,142,127,255};
        centre(TextFormat("%d",amount),centreX+offset,y,19,amount>stock ? shortfall : color);
        centre(unit,centreX+offset,y+21,14,amount>stock ? shortfall : muted);
    };
    cost(four ? -110 : -97,"CR",price.credits,p.credits,paper);
    cost(four ? -60 : -12,"Scrap",price.scrap,p.scrap,amber);
    if (price.aether) cost(four ? 5 : 86,"Aether",price.aether,p.aether,violet);
    if (price.stone) cost(86,"Veilstone",price.stone,p.stone,ice);
}

std::string shortfall(const Profile& p,const UpgradePrice& price,int perLine=4) {
    std::string needed;
    int count=0;
    auto missing=[&](int amount,const char* unit) {
        if (amount<=0) return;
        const char* separator=count==0 ? "Need " : count%perLine==0 ? "\n" : ", ";
        needed+=TextFormat("%s%d %s",separator,amount,unit);
        ++count;
    };
    missing(price.credits-p.credits,"CR");
    missing(price.scrap-p.scrap,"scrap");
    missing(price.aether-p.aether,"Aether");
    missing(price.stone-p.stone,"Veilstone");
    return needed;
}

// The shop sells ready-to-fit gear. Recipes and their unlocks stay in the workshop.
struct Group {
    const char* name;
    const Module* items;
    int count;
};
constexpr Group groups[]={{"Shop",shopItems,std::size(shopItems)},{"Workshop",workshopItems,std::size(workshopItems)}};
constexpr int groupCount=std::size(groups);
constexpr Rectangle listArea{76,117,328,536}, shipPanel{1056,160,288,288}, workshop{1056,460,288,186};
constexpr Rectangle groupBox(int group) {
    const float width=(listArea.width+4)/groupCount;
    return {listArea.x+group*width,166,width-4,40};
}
constexpr Rectangle moduleBox(int row) {
    return {listArea.x,222.f+100*row,listArea.width,90};
}
static_assert(moduleBox(std::size(shopItems)-1).y+moduleBox(std::size(shopItems)-1).height<620);
static_assert(slotBox(equipmentSlotCount-1).y+slotBox(equipmentSlotCount-1).height<storeSlot.y);

void moduleButton(const Berth& bay,Color accent,bool pad) {
    const int x=int(openModules.x),y=int(openModules.y);
    DrawRectangleRec(openModules,dark);
    DrawRectangleLinesEx(openModules,2,accent);
    label("Gear shop",x+17,y+14,21);
    DrawRectangle(x+157,y+12,34,26,accent);
    centre(pad ? "↑" : "M",x+174,y+15,17,ink);
    label(TextFormat("%d / %d slots filled",equipmentSlotCount-bay.loadout.count(Module::None),
                     equipmentSlotCount),x+17,y+47,17,accent);
}

void drawCatalogue(const Profile& p,int berth,const ModuleCatalogue& catalogue) {
    const auto& bay=p.berths[berth];
    const auto& style=styleFor(p.faction);
    const auto& group=groups[catalogue.group];
    const bool pad=ArcadePad()>=0;
    const int left=int(listArea.x), edge=int(listArea.x+listArea.width);
    label("EQUIPMENT",left,126,18,style.accent);
    right(pad ? PAD_ROLL_TEXT "   Tabs" : "Q / E   Tabs",edge,128,15,muted);
    for (int i=0;i<groupCount;++i) {
        const auto box=groupBox(i);
        const bool active=catalogue.group==i;
        DrawRectangleRec(box,active ? style.metal : dark);
        if (active) DrawRectangle(int(box.x),int(box.y+box.height)-3,int(box.width),3,style.accent);
        centre(groups[i].name,int(box.x+box.width/2),int(box.y)+10,17,active ? paper : muted);
    }
    for (int row=0;row<group.count;++row) {
        const auto module=group.items[row];
        const auto& item=moduleDef(module);
        const bool active=row==catalogue.index;
        const auto box=moduleBox(row);
        const int x=left+72, y=int(box.y);
        DrawRectangleRec(box,active ? style.accent : dark);
        const Color title=active ? ink : paper, detail=active ? ink : muted;
        gearIcon(module,left+35,y+45,active ? ink : style.accent);
        const int installed=bay.loadout.count(module);
        label(item.name,x,y+12,20,title);
        const bool locked=p.manufactureAction(module)==FitResult::Locked;
        label(locked ? "Blueprint" : TextFormat("%d CR",item.price.credits),x,y+41,16,
              active ? ink : locked || p.credits<item.price.credits ? amber : style.accent);
        right(TextFormat("%d power",item.draw),edge-15,y+41,15,detail);
        label(TextFormat("%d fitted   ·   %d stored",installed,p.inventory[module]),x,y+64,14,detail);
    }
    if (catalogue.group==0) {
        centre(pad ? "↑ ↓   Item     ← →   Slot" : "↑ ↓   Item     ← →   Slot     1–4   Select",240,625,15,paper);
    } else {
        label("Workshop recipes use materials.",left,444,17,paper);
        label("Owned spares fit for free.",left,471,16,muted);
        label("↑ ↓   Item     ← →   Slot",left,507,16,style.accent);
    }
}

void drawWorkshop(const Profile& p,Module module,bool shop) {
    const auto& def=moduleDef(module);
    const auto& style=styleFor(p.faction);
    const auto result=p.manufactureAction(module);
    const bool locked=result==FitResult::Locked, ready=result==FitResult::Ok;
    DrawRectangleRec(workshop,dark);
    label(shop ? "BUY SPARE" : "MANUFACTURE",1073,475,15,paper);
    right(shop ? "CREDITS ONLY" : locked ? "LOCKED" : def.blueprintId ? "LEARNED" : "STANDARD",
          1327,475,14,locked ? amber : style.accent);
    if (shop) centre(TextFormat("%d CR",def.price.credits),1200,509,29,style.accent);
    else priceRow(p,def.price,1200,510);
    const auto tech=def.blueprintId ? blueprintResearch(p.faction,def.blueprintId) : Tech::Count;
    if (locked) {
        centre(tech==Tech::Count ? "Foreign design" : TextFormat("%s  /  %s",
               researchBranch(p.faction,branchOf(tech)).name,techDef(tech).name),1200,560,14,amber);
    } else if (result==FitResult::Unaffordable) {
        const auto needed=shortfall(p,def.price,2);
        const auto split=needed.find('\n');
        if (split==std::string::npos) centre(needed.c_str(),1200,560,15,amber);
        else {
            centre(needed.substr(0,split).c_str(),1200,551,14,amber);
            centre(needed.c_str()+split+1,1200,569,14,amber);
        }
    } else {
        centre(ready ? "One unit to fleet storage" : "Storage full",1200,560,15,ready ? muted : amber);
    }
    const bool research=locked && tech!=Tech::Count, pad=ArcadePad()>=0;
    const char* button=research ? "View research" : locked ? "Blueprint required" : shop ? "Buy spare" : "Build spare";
    const char* key=pad ? PAD_WEST_TEXT : research ? "T" : "F";
    action(buildSpare,ready || research ? TextFormat("%s   %s",key,button) : button,
           ready || research ? style.accent : style.metal,ready || research ? ink : muted);
}

void moduleInspector(const Profile& p,int berth,const ModuleCatalogue& catalogue,float fittedTime) {
    const Module selected=catalogue.selected();
    const auto& bay=p.berths[berth];
    const auto& craft=craftFor(p.faction,bay.craft);
    const auto& style=styleFor(p.faction);
    const auto& def=moduleDef(selected);
    const int slot=catalogue.slot;
    const auto previous=bay.loadout.slots[slot];
    const bool pad=ArcadePad()>=0, installed=previous==selected, buy=!p.inventory[selected];
    const bool shop=catalogue.group==0, swap=!installed && previous!=Module::None;
    const FitResult result=installed ? FitResult::Ok : p.moduleAction(berth,selected,buy,slot);
    const Color accent=style.accent;
    const int training=p.pilotLevel(bay.pilot);
    const auto now=resolveLoadout(craft,bay.upgrades,bay.loadout,training);
    Loadout preview=bay.loadout;
    preview.slots[slot]=installed ? Module::None : selected;
    const auto next=resolveLoadout(craft,bay.upgrades,preview,training);

    drawCatalogue(p,berth,catalogue);
    drawWorkshop(p,selected,shop);
    label("SHIP SLOTS",1056,126,18,accent);
    right(TextFormat("%d / %d power",bay.loadout.draw(),bay.upgrades.reactorCapacity(craft)),1344,128,15,paper);
    DrawRectangleRec(shipPanel,dark);
    for (int i=0;i<equipmentSlotCount;++i) {
        const auto box=slotBox(i);
        const auto item=bay.loadout.slots[i];
        const int y=int(box.y);
        DrawRectangleRec(box,i==slot ? style.metal : ink);
        if (i==slot) DrawRectangleLinesEx(box,2,accent);
        label(TextFormat("%02d",i+1),1085,y+10,17,i==slot ? accent : muted);
        label(moduleDef(item).name,1127,y+10,17,item==Module::None ? muted : paper);
    }
    const bool occupied=previous!=Module::None;
    action(storeSlot,occupied ? TextFormat("%s   Store slot %d",pad ? PAD_NORTH_TEXT : "X",slot+1) : "Empty slot",
           occupied ? style.metal : ink,occupied ? paper : muted);
    auto stat=[&](int x,const char* name,int current,int after) {
        centre(name,x,391,14,muted);
        centre(TextFormat("%d → %d",current,after),x,414,16,after<0 ? amber : current==after ? paper : accent);
    };
    stat(1111,"Volley",now.volley,next.volley);
    stat(1205,"Shield",now.shield,next.shield);
    stat(1295,"Free power",now.spare,next.spare);

    label(TextFormat("%s    /    SLOT %d",TextToUpper(def.name),slot+1),509,673,16,accent);
    label(moduleDetail(selected),509,701,16);
    if (result==FitResult::Locked) {
        label("Research the design to manufacture new units.",509,735,15,amber);
    } else if (result==FitResult::Unaffordable) {
        label(shortfall(p,def.price).c_str(),509,735,15,amber);
    } else if (result==FitResult::Power) {
        const bool maxed=bay.upgrades.reactor==maxUpgradeLevel(p.faction,System::Reactor);
        label(maxed ? "Store another module to free power." :
              "Upgrade the reactor or store a module.",509,735,16,amber);
    } else if (swap) {
        label(TextFormat("%s will go to storage.",moduleDef(previous).name),509,735,16,muted);
    } else {
        label(installed ? "Store it to move it to another ship." :
              buy ? "Pick any slot. Matching items stack." : "Fit from fleet storage at no cost.",
              509,735,16,muted);
    }
    if (fittedTime>0) label(catalogue.feedback,230,752,15,accent);
    else if (bay.pilot!=commander) label("Fitted gear lost with ship",230,752,15,amber);

    const char* message=installed ? "Store item" : !buy ? (swap ? "Swap spare" : "Fit spare") :
                        shop ? (swap ? "Buy & swap" : "Buy & fit") : (swap ? "Build & swap" : "Build & fit");
    centre(installed ? "Return to fleet storage" : !buy ? "From storage   /   Free" :
           shop ? TextFormat("%d CR   /   Slot %d",def.price.credits,slot+1) : "New unit",1105,678,16,accent);
    if (result==FitResult::Power) message=TextFormat("Need %d more power",-next.spare);
    else if (result==FitResult::Locked) message="Blueprint required";
    else if (result==FitResult::Unaffordable) message=shop ? "Insufficient credits" : "Insufficient supplies";
    else if (result==FitResult::Full) message="Storage full";
    else if (result!=FitResult::Ok) message="Cannot fit module";
    const bool ready=result==FitResult::Ok;
    action(install,ready ? TextFormat("%s   %s",pad ? PAD_SOUTH_TEXT : "Enter",message) : message,
           ready ? accent : style.metal,ready ? ink : paper);
    action(done,pad ? PAD_EAST_TEXT "   Done" : "Backspace   Done",style.metal,paper);
}

void inspector(const Profile& p,const Berth& bay,System selected,float fittedTime) {
    const bool lead=bay.pilot==commander, pad=ArcadePad()>=0;
    const auto& style=styleFor(p.faction);
    const Color accent=style.accent;
    const auto& craft=craftFor(p.faction,bay.craft);
    const int training=p.pilotLevel(bay.pilot);
    const auto& u=bay.upgrades;
    const int level=u.level(selected);
    ShipUpgrades next=u;
    const int limit=maxUpgradeLevel(p.faction,selected);
    const bool maxed=!next.improve(p.faction,selected);
    const auto price=upgradePrice(p.faction,selected,level);
    const char* name="";
    for (const auto& part : parts) if (part.system==selected) name=part.name;
    const bool special=limit>standardUpgradeLevels && level>=standardUpgradeLevels;
    label(TextFormat("%s    /    LEVEL %d OF %d%s%s",TextToUpper(name),level,limit,
                     special ? "    /    " : "",special ? style.shortName : ""),509,673,16,accent);
    label(maxed ? value(selected,craft,u,training,lead) :
          TextFormat("%s  →  %s",value(selected,craft,u,training,lead),value(selected,craft,next,training,lead)),
          507,694,26);
    label(special && selected==System::Engine ? "+3% base speed and +20% boost capacity." :
          detail(selected,lead),509,726,16,muted);
    const auto needed=shortfall(p,price);
    if (needed.empty()) label(pad ? "D-pad   Switch system" : "Arrows   Switch system",509,752,15,accent);
    else label(needed.c_str(),509,752,15,amber);
    if (maxed) {
        centre(TextFormat("All %d levels fitted",limit),1105,678,17,accent);
        action(install,"Fully upgraded",style.metal,paper);
    } else {
        priceRow(p,price);
        const bool ready=needed.empty();
        const char* message=ready ? (pad ? PAD_SOUTH_TEXT "   Fit upgrade" : "Enter   Fit upgrade") : "Insufficient supplies";
        action(install,message,ready ? accent : style.metal,ready ? ink : paper);
    }
    action(done,pad ? PAD_EAST_TEXT "   Done" : "Backspace   Done",style.metal,paper);
    if (fittedTime>0) label(TextFormat("Level %d fitted",level),230,752,15,accent);
    else if (!lead) label("Upgrades lost with ship",230,752,15,amber);
}
}

bool onCatalogue(Vector2 mouse) {
    return CheckCollisionPointRec(mouse,listArea) || CheckCollisionPointRec(mouse,shipPanel) ||
           CheckCollisionPointRec(mouse,workshop);
}

Module ModuleCatalogue::selected() const { return groups[group].items[index]; }

void ModuleCatalogue::open(const Berth& bay,const Inventory& inventory) {
    *this={};
    const int empty=bay.loadout.find(Module::None);
    if (empty<equipmentSlotCount) slot=empty;
    for (int i=0;i<groups[0].count;++i)
        if (inventory[groups[0].items[i]]) { index=i; break; }
}

bool ModuleCatalogue::navigate(int step,bool click,Vector2 mouse) {
    if (navigateEquipmentSlot(slot,click,mouse,slotBox)) return true;
    const int tab=int(IsKeyPressed(KEY_E) || PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) -
                  int(IsKeyPressed(KEY_Q) || PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1));
    int next=(group+tab+groupCount)%groupCount;
    if (click) for (int i=0;i<groupCount;++i)
        if (CheckCollisionPointRec(mouse,groupBox(i))) next=i;
    if (next!=group) {
        group=next;
        index=0;
        return true;
    }
    const int count=groups[group].count;
    if (click) {
        for (int row=0;row<count;++row) if (CheckCollisionPointRec(mouse,moduleBox(row))) {
            index=row;
            return true;
        }
    } else if (!step && CheckCollisionPointRec(mouse,listArea)) {
        const float wheel=GetMouseWheelMove();
        step=int(wheel<0)-int(wheel>0);
    }
    if (!step) return false;
    index=(index+step+count)%count;
    return true;
}

Vector2 mountPoint(const Profile& p,int berth,float focus,System system,const ShipInspection& pose) {
    const auto& m=mountsFor(p,berth);
    // Keep the reactor just aft of the hull marker on every model.
    const Vector3 reactor{.60f,m.hull.y-.24f,m.hull.z*.7f+m.engine.z*.3f};
    const Vector3 local=system==System::Engine ? m.engine : system==System::Bombs ? m.bombs :
                        system==System::Reactor ? reactor :
                        system==System::Radar ? m.radar : system==System::Hull ? m.hull : m.lasers;
    return FlightDeck::CampaignShipPoint(focus,berth,local,pose);
}

bool onCallout(Vector2 mouse) {
    for (const auto& part : parts)
        if (CheckCollisionPointRec(mouse,part.box)) return true;
    return false;
}

System systemAt(const Profile& p,int berth,float focus,Vector2 mouse,const ShipInspection& pose) {
    if (std::abs(focus-berth)>.04f || p.berths[berth].craft==vacant) return System::Count;
    if (mouse.y<84 || mouse.y>=dockTop) return System::Count;
    // Rotating a hull can bring two pins together in projection.
    float best=22*22;
    System nearest=System::Count;
    for (const auto& part : parts) {
        if (CheckCollisionPointRec(mouse,part.box)) return part.system;
        const auto pin=mountPoint(p,berth,focus,part.system,pose);
        const float dx=pin.x-mouse.x, dy=pin.y-mouse.y;
        if (dx*dx+dy*dy<best) {
            best=dx*dx+dy*dy;
            nearest=part.system;
        }
    }
    if (nearest!=System::Count) return nearest;
    // The body also accepts clicks along its length, between the small system pins.
    const auto& m=mountsFor(p,berth);
    const auto nose=mountPoint(p,berth,focus,System::Weapon,pose);
    const auto tail=FlightDeck::CampaignShipPoint(focus,berth,{0,.72f,m.engine.z},pose);
    if (CheckCollisionPointLine(mouse,nose,tail,int(m.bodyRadius))) return System::Hull;
    return System::Count;
}

System adjacent(System current,int step) {
    for (int i=0;i<count;++i)
        if (parts[i].system==current) return parts[(i+count+step)%count].system;
    return System::Hull;
}

void drawSystems(const Profile& p,int berth,float focus,System selection,System hover,float fittedTime,
                 const ShipInspection& pose,const ModuleCatalogue* catalogue) {
    const auto& bay=p.berths[berth];
    const bool lead=bay.pilot==commander, pad=ArcadePad()>=0;
    const auto& style=styleFor(p.faction);
    const Color accent=style.accent;
    const bool inspecting=selection!=System::Count;
    DrawRectangleGradientV(0,84,1440,142,Fade(ink,.68f),BLANK);
    DrawRectangleGradientH(0,84,455,726,Fade(ink,.47f),BLANK);
    DrawRectangleGradientH(985,84,455,726,BLANK,Fade(ink,.47f));
    if (!catalogue && !pose.dragging && std::abs(berth-focus)<=.04f) {
        for (const auto& part : parts) {
            const bool lit=part.system==selection || part.system==hover;
            connector(part,mountPoint(p,berth,focus,part.system,pose),accent,lit,
                      bay.upgrades.level(part.system)==maxUpgradeLevel(p.faction,part.system));
            callout(part,p,bay,part.system==selection,part.system==hover);
        }
    }
    DrawRectangleGradientV(0,600,1440,210,BLANK,Fade(ink,.93f));
    DrawRectangle(183,dockTop,1074,dockBottom-dockTop,Fade(ink,.96f));
    DrawRectangle(183,dockTop,1074,3,accent);
    DrawRectangle(485,673,1,98,style.metal);
    DrawRectangle(954,673,1,98,style.metal);
    label(TextFormat("BERTH %02d    /    %s",berth+1,lead ? "LEAD" : roleName(bay.role)),230,673,16,accent);
    label(shipFor(craftFor(p.faction,bay.craft)).name.c_str(),229,695,24);
    const char* pilot=lead ? "Commander" : bay.pilot<0 ? "Uncrewed" :
                      p.pilots[bay.pilot].recovering ? "Pilot in recovery" : pilotFor(p.faction,bay.pilot).name;
    label(pilot,230,726,17,muted);
    if (catalogue) {
        moduleInspector(p,berth,*catalogue,fittedTime);
        return;
    }
    if (inspecting) {
        inspector(p,bay,selection,fittedTime);
        return;
    }
    const auto& craft=craftFor(p.faction,bay.craft);
    moduleButton(bay,accent,pad);
    int fitted=0,total=0;
    for (const auto& part : parts) {
        fitted+=bay.upgrades.level(part.system);
        total+=maxUpgradeLevel(p.faction,part.system);
    }
    centre(TextFormat("%s hull    /    %d of %d upgrades",craft.hullClassName(),fitted,total),720,671,20);
    centre(pad ? "Left / Right   Browse berths" : "Click a marker to inspect a system.",720,699,16,muted);
    action(openUpgrades,lead ? (pad ? PAD_SOUTH_TEXT "   Upgrades" : "Enter   Upgrades") :
                              (pad ? PAD_WEST_TEXT "   Upgrades" : "U   Upgrades"),accent,ink);
    if (!lead) action(takeLead,pad ? PAD_R_TEXT "   Take command" : "L   Take command",style.metal,paper);
    if (!lead) action(changeRole,pad ? PAD_SOUTH_TEXT "   Change role" : "Enter   Change role",style.metal,paper);
    centre(pad ? PAD_EAST_TEXT "   Fleet" : "Backspace   Fleet",1105,lead ? 731 : 755,16,muted);
}
}
