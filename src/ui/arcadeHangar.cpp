#include "arcadeHangar.hpp"
#include "academy.hpp"
#include "arcadeInput.hpp"
#include "audio.hpp"
#include "cosmoXScreen.hpp"
#include "arcadeCosmox.hpp"
#include "metaProgression.hpp"
#include "runHistory.hpp"
#include "flightDeck.hpp"
#include "deckWrecks.hpp"
#include "campaignFaction.hpp"
#include "riftEquipment.hpp"
#include "wingMission.hpp"
#include "uiHelpers.hpp"
#include "../../tools/hangar/deckScene.hpp"
#include "../../tools/hangar/crewHall.hpp"

namespace {
using namespace hangarPreview;
using Action=ArcadeHangar::Action;

enum Station { Launch, Workshop, Yard, Command, Stairs, StationCount };
constexpr const char* labels[]={"Launch Bay","CosmoX","Shipyard","Command Terminal","Crew Hall"};
namespace stairs=fleetBay::stairs;
using Flight=ArcadeHangar::Flight;
constexpr int missionRow=int(Flight::WingLeader);
constexpr const char* modes[]={"Rift Fight","Classic Rift Fight","Asteroids","Wing Leader"};
enum TerminalItem { Academy=missionRow+1, Difficulty, Compare, History, ItemCount };
constexpr int flightCount=std::size(modes);
static_assert(flightCount==Academy);
static_assert(missionRow==fleetBay::wingLeader);
const char* stationName(int station,int assigned) {
    return station==Launch ? TextFormat("Launch Bay   ·   %s",modes[assigned]) : labels[station];
}
constexpr const char* descriptions[]={"Draft gear and destroy the flagship.",
                                     "40s waves. Bosses on waves 10 and 20.",
                                     "Clear 100 rocks, then fly for survival."};
constexpr Color pale{181,207,216,255}, edge{74,101,114,255}, glass{8,20,30,234};

void text(const char* label,float x,float y,int size,Color colour) {
    DrawArcadeText(label,int(roundf(x)),int(roundf(y)),size,colour);
}
void centre(const char* label,Rectangle r,int size,Color colour) {
    while(size>12 && ArcadeWidth(label,size)>r.width-8) --size;
    text(label,r.x+(r.width-ArcadeWidth(label,size))*.5f,r.y+(r.height-size)*.5f-1,size,colour);
}
void plate(Rectangle r,Color fill,Color outline) {
    DrawRectangleRounded(r,.24f,5,fill);
    DrawRectangleRoundedLinesEx(r,.24f,5,1.4f,outline);
}
void icon(int station,Vector2 p,Color c) {
    auto stroke=[&](float x,float y,float u,float v) {
        DrawLineEx({p.x+x,p.y+y},{p.x+u,p.y+v},2,c);
    };
    switch(station) {
    case Launch:
        for(int i:{-4,3}){stroke(-8,i+4,0,i-2);stroke(0,i-2,8,i+4);}
        break;
    case Workshop:
        stroke(-7,5,4,-6); stroke(-4,8,7,-3); stroke(3,-6,7,-2);
        stroke(-8,4,-9,9); stroke(-9,9,-4,8); stroke(-4,1,0,5);
        break;
    case Yard:
        stroke(-10,6,0,-8); stroke(0,-8,10,6); stroke(10,6,0,2);
        stroke(0,2,-10,6); stroke(0,-3,0,8);
        break;
    case Command:
        DrawRing(p,7,9,0,360,32,c);
        stroke(0,0,6,-6);DrawCircleV({p.x-3,p.y+2},1.6f,c);
        break;
    case Stairs:
        for(int i=0;i<3;++i) {
            float x=-9+6*i,y=8-5*i;
            stroke(x,y,x+6,y);stroke(x+6,y+1,x+6,y-5);
        }
        break;
    }
}

void flightIcon(int mode,Vector2 p,Color c) {
    auto line=[&](float x,float y,float u,float v){DrawLineEx(p+Vector2{x,y},p+Vector2{u,v},2.2f,c);};
    if(mode==0) {
        DrawRing(p,14,16,0,360,36,c);
        DrawRing(p,4,6,0,360,20,c);
        for(float s:{-1.f,1.f}){line(0,s*9,0,s*20);line(s*9,0,s*20,0);}
    } else if(mode==int(Flight::Classic)) {
        // Early wireframe fighter, with a twin exhaust.
        for(float side:{-1.f,1.f}) {
            line(0,-17,side*16,13);line(side*16,13,0,6);
            line(side*4,11,side*4,17);
        }
    } else if(mode==int(Flight::Asteroids)) {
        DrawPolyLinesEx(p+Vector2{5,-4},7,13,12,2.2f,c);
        DrawPolyLinesEx(p+Vector2{-12,10},5,6,20,2.2f,c);
        line(-17,1,-10,-6);line(-15,-9,-8,-16);line(3,16,9,10);
    } else {
        for(float s:{-1.f,1.f}) {
            line(0,-15,s*8,0);line(s*8,0,0,-4);
            line(s*5,5,s*19,-5);line(s*4,12,s*16,3);
        }
        line(0,1,0,16);
    }
}

// All station tags follow their world anchor, including during orbit and zoom.
// The physical props are also targets, independent of the label hit areas.
struct Layout {
    float scale,w,h;
    Vector2 mouse;
    Rectangle back,station[StationCount],panel,close,items[ItemCount];
    Layout(const DeckScene& scene,int width,int height) {
        scale=std::min(width/1280.f,height/720.f);
        w=width/scale; h=height/scale;
        mouse=GetMousePosition()/scale;
        back={24,19,45,41};
        panel={w-564,h/2-295,534,610};
        const float x=panel.x+29,y=panel.y;
        close={panel.x+469,y+12,40,38};
        for(int i=0;i<missionRow;i++) items[i]={x,y+95+i*62,476,62};
        items[missionRow]={x,y+315,476,94};
        items[Academy]={x,y+416,476,45};
        items[Difficulty]={x,y+468,476,49};
        items[Compare]={x,y+530,233,49};
        items[History]={x+243,y+530,233,49};
        const auto camera=scene.camera();
        const Vector3 anchors[]={{0,2.39f,-6.8f},{-3.57f,2.41f,.92f},
                                 {0,.121f,2.06f},{3.49f,2.35f,1.13f},stairs::labelAnchor};
        for(int i=0;i<StationCount;i++) {
            const Vector2 p=GetWorldToScreen(anchors[i],camera)/scale;
            const float width=ArcadeWidth(stationName(i,scene.flightMode),18)+59;
            float x=Clamp(p.x,width/2+17,w-width/2-17);
            float y=Clamp(p.y,105,h-38);
            if(i==Workshop)x=std::min(x,w/2-220);
            if(i==Command)x=std::max(x,w/2+220);
            if(i==Stairs) {
                // At low viewing angles, clear both bottom corners of the monitor.
                for(Vector3 corner:{Vector3{2.65f,.64f,1.03f},Vector3{4.18f,.64f,1.48f}})
                    y=std::max(y,GetWorldToScreen(corner,camera).y/scale+25);
                y=std::min(y,h-38);
            }
            if(i==Launch) {
                // Leave the centre of the gate clear during the approach.
                const float landed=ramp(touchdown-.35f,touchdown+.75f,scene.time);
                y=46+landed*(std::min(y,h/2-143)-46);
            }
            // Keep the painted callsign visible under the ship.
            if(i==Yard)y=Clamp(p.y-46,h/2+92,h-38);
            station[i]={x-width/2,y-20,width,40};
        }
    }
    Rectangle lessonRow(int i) const {return {items[0].x,panel.y+102+i*71,476,71};}
    bool over(Rectangle r) const {return CheckCollisionPointRec(mouse,r);}
    bool click(Rectangle r) const {return IsMouseButtonPressed(MOUSE_BUTTON_LEFT)&&over(r);}
    int hit(const DeckScene& scene,int shown,int* pilotSide=nullptr) const {
        if(pilotSide)*pilotSide=0;
        // Only a visible tag extends the clickable area of its prop.
        if(shown>=0 && over(station[shown])) return shown;
        if(mouse.y<71 && (mouse.x<400 || mouse.x>w-210)) return -1;
        const auto ray=GetScreenToWorldRay(GetMousePosition(),scene.camera());
        const BoundingBox volumes[]={
            {{-6.78f,.02f,-7.55f},{6.78f,4.25f,-6.5f}},
            {{-4.61f,0,.35f},{-2.65f,2.05f,1.68f}},
            {{-2.25f,.03f,-1.76f},{2.25f,2.14f,1.94f}},
            {{2.55f,.02f,.50f},{4.51f,1.89f,1.86f}},
            stairs::landing};
        float nearest=1000;
        int found=-1;
        auto pick=[&](int i,BoundingBox volume) {
            const auto result=GetRayCollisionBox(ray,volume);
            if(result.hit && result.distance<nearest) {found=i;nearest=result.distance;}
        };
        for(int i=0;i<StationCount;i++)pick(i,volumes[i]);
        for(int i=0;i<stairs::count;++i) {
            const auto step=stairs::tread(i);
            pick(Stairs,step);
            // Keep the opening under each handrail clear for the console behind it.
            const float top=step.max.y+stairs::railHeight;
            for(float z:{step.min.z,step.max.z})
                pick(Stairs,{{step.min.x,top-stairs::rise-.05f,z-.04f},{step.max.x,top+.05f,z+.04f}});
        }
        // Include the illuminated outer rim without grabbing the floor at its corners.
        if(ray.direction.y<0) {
            const float t=(.10f-ray.position.y)/ray.direction.y;
            const auto p=ray.position+ray.direction*t;
            if(t>0 && t<nearest && p.x*p.x+p.z*p.z<=2.75f*2.75f) {found=Yard;nearest=t;}
        }
        if(pilotSide)for(int side:{-1,1}) {
            const auto feet=pilots::pose(scene.hull,side,scene.time-touchdown).feet;
            const auto hit=GetRayCollisionBox(ray,{feet-Vector3{.18f,0,.16f},feet+Vector3{.18f,.81f,.16f}});
            if(hit.hit && hit.distance<nearest) {
                *pilotSide=side;
                return -1;
            }
        }
        return found;
    }
};

void drawBack(const Layout& ui,Color accent) {
    const auto r=ui.back;
    const bool hot=ui.over(r);
    plate(r,hot?accent:glass,accent);
    const float x=r.x+r.width*.5f,y=r.y+r.height*.5f;
    DrawLineEx({x+3,y-8},{x-4,y},3,hot?ink:accent);
    DrawLineEx({x+3,y+8},{x-4,y},3,hot?ink:accent);
}
} // namespace

struct ArcadeHangar::State {
    DeckScene scene;
    passage::Jukebox juke;
    std::unique_ptr<passage::CrewHall> hall;
    bool refreshLogs=false, leftHeld=false, rightHeld=false;
    ShipSlide slide;
    Model models[MAX_SHIPS]{}; // Borrowed until FlightDeck::Unload.
    int focus=-1,row=0,pressed=-1,homeHull=0;
    bool academyOpen=false;
    int lesson=0;
    int pilotView=0,hoverPilot=0,pressedPilot=0;
    float focusTime=0;
    bool terminalOpen=false,won=false,pointerActive=false,dragging=false;
    Vector2 start{};
    Flight regularFlight=riftGear::cardsEnabled?Flight::RiftFight:Flight::Classic;
    const wingMission::Posting* mission=nullptr;
    float transmission=0,wheelDelay=0;
    bool browsed=false;

    explicit State(FlightDeck& deck) {
        juke.defeated=[](const char* ship) {
            const auto* record=GetRiftBossRecord(ship);
            return record && record->defeated>0;
        };
        juke.library.load();
        for(int i=0;i<MAX_SHIPS;++i)models[i]=deck.GetPlayableHull(i);
        // Carry forward the last Rift choice from existing profiles.
        scene.flightMode=int(regularFlight);
        scene.docks.enabled=true;
        scene.docks.design=studies::OpenDeck;
        scene.time=touchdown+12.35f;
        SetTextureFilter(scene.instruments.display.texture,TEXTURE_FILTER_BILINEAR);
    }
    void showMission(const wingMission::Posting* posting,bool unread) {
        mission=posting;
        browsed=false;
        scene.signal={};
        if(mission) {
            const auto& pilot=*mission->pilot;
            scene.signal={pilot.callsign,pilot.portrait?*pilot.portrait:Texture2D{},missionRow,unread};
        }
    }
    void select(int id,CosmoXScreen& workshop,bool returned=false) {
        if(returned || !wingMission::eligible(id,mission)) {
            // Acceptance is for one named ace. A new offer leaves quick launch
            // on the player's last regular flight, including Asteroids.
            scene.flightMode=int(regularFlight);
            showMission(wingMission::draw(id,mission),true);
        }
        const float orbit=scene.orbit,tilt=scene.tilt,zoom=scene.zoom;
        const bool keepView=scene.models && scene.hull==id && !slide.direction;
        scene.prepare(id,models);
        if(keepView) {scene.orbit=orbit;scene.tilt=tilt;scene.zoom=zoom;}
        if(IsShipUnlocked(id))homeHull=id;
        if(starshipType!=id) player.SetStarshipType(id);
        workshop.RefreshLook(id,models[id]);
        const auto* look=arcadeCosmox::equipped(id);
        const auto stock=cosmox::factoryPaint(id);
        scene.livery.engine(look?look->colors[4]:stock.colors[4],look && look->victory==1,
                            look?look->victoryColor:stock.victoryColor);
        const char* alias=workshop.HullName();
        scene.instruments.printName(*alias?alias:fusion::mountsFor(id).name);
    }

    void depart() {
        scene.departure=0;
        pressed=focus=-1;
        pointerActive=dragging=false;
        PlaySfx(SfxId::CARRIER_LAUNCH);
    }

    int wheelStep(float wheel) {
        // Trackpads send a stream of fractional deltas for one gesture.
        if(fabsf(wheel)<.02f || (wheelDelay>0 && fabsf(wheel)<1))return 0;
        wheelDelay=.14f;
        return wheel<0?1:-1;
    }
    void browse(int step) {
        if(!step)return;
        scene.signal.preview=(scene.signal.preview+step+flightCount)%flightCount;
        browsed=true;
        PlaySfx(SfxId::MENU_NAVIGATE);
    }
    Action terminalInput(const Layout& ui) {
        const bool mouseDown=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        if(BackPressed() || ui.click(ui.close) || (mouseDown && !ui.over(ui.panel))) {
            if(academyOpen) {
                academyOpen=false;
                pointerActive=false;
            } else {
                terminalOpen=false;
                if(pointerActive || mouseDown)focus=-1;
            }
            return Action::None;
        }
        int& selection=academyOpen?lesson:row;
        const int count=academyOpen?int(academy::count):int(ItemCount);
        const int old=selection;
        const int step=MenuVerticalStep();
        const int scroll=ui.over(ui.panel)?wheelStep(GetMouseWheelMove()):0;
        const int side=int(IsKeyPressed(KEY_RIGHT)||IsKeyPressed(KEY_D)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
                     - int(IsKeyPressed(KEY_LEFT)||IsKeyPressed(KEY_A)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
        if(scroll && !academyOpen) {
            const int from=row<flightCount?row:scene.signal.preview;
            row=scene.signal.preview=(from+scroll+flightCount)%flightCount;
            browsed=true;
        } else if(step || scroll)selection=(selection+(scroll?scroll:step)+count)%count;
        if(!academyOpen && side && row>=Compare)row=row==Compare?History:Compare;
        if(step || side || scroll)pointerActive=false;
        bool click=false;
        if(mouseDown || (!scroll && Vector2LengthSqr(GetMouseDelta())>0)) {
            pointerActive=true;
            for(int i=0;i<count;i++) {
                if(ui.over(academyOpen?ui.lessonRow(i):ui.items[i])) {selection=i;click=mouseDown;break;}
            }
        }
        const bool accept=click || ConfirmPressed();
        if(academyOpen) {
            if(accept) {
                PlaySfx(SfxId::MENU_CONFIRM);
                return Action::Train;
            }
            if(old!=lesson && !pointerActive)PlaySfx(SfxId::MENU_NAVIGATE);
            return Action::None;
        }
        if(accept && row!=Difficulty) {
            PlaySfx(SfxId::MENU_CONFIRM);
            if(row==Academy) {
                academyOpen=true;
                pointerActive=false;
                lesson=0;
                while(lesson<academy::count && academy::completed(lesson))++lesson;
                if(lesson==academy::count)lesson=0;
                return Action::None;
            }
            terminalOpen=false;
            if(row==History)return Action::History;
            if(row==Compare)return Action::CompareShips;
            if(row==missionRow && !mission)return Action::None;
            scene.flightMode=scene.signal.preview=row;
            browsed=false;
            if(row!=missionRow)regularFlight=Flight(row);
            if(row==int(Flight::RiftFight) || row==int(Flight::Classic))
                riftGear::cardsEnabled=row==int(Flight::RiftFight);
            // A second confirm from the pad launches the assigned flight.
            focus=click?-1:Launch;
            pointerActive=false;
            return Action::None;
        }
        if((side || accept) && row==Difficulty) {
            const int direction=click?(ui.mouse.x<ui.items[row].x+344?-1:1):(side?side:1);
            runDifficulty=RiftDifficulty((int(runDifficulty)+RIFT_DIFFICULTY_COUNT+direction)%RIFT_DIFFICULTY_COUNT);
            PlaySfx(SfxId::MENU_NAVIGATE);
        } else if(old!=row && !pointerActive)PlaySfx(SfxId::MENU_NAVIGATE);
        return Action::None;
    }

    void enterHall() {
        if(!hall) {
            hall=std::make_unique<passage::CrewHall>(scene,juke);
            if(!hall->load()) {
                TraceLog(LOG_WARNING,"Could not prepare Crew Hall displays");
                hall.reset();
                return;
            }
        } else if(refreshLogs)hall->box.load();
        refreshLogs=false;
        pressed=-1;
        dragging=false;
        hall->enter();
    }

    // A trigger can report both an axis and a button for one physical pull.
    static bool trigger(int button,int axis,bool& held) {
        const bool pressed=PadPressed(button) || PadAxis(axis)>(held?.15f:.35f);
        const bool edge=pressed&&!held;
        held=pressed;
        return edge;
    }

    Action update(const Layout& ui,CosmoXScreen& workshop,float dt) {
        const bool lt=trigger(GAMEPAD_BUTTON_LEFT_TRIGGER_2,GAMEPAD_AXIS_LEFT_TRIGGER,leftHeld);
        const bool rt=trigger(GAMEPAD_BUTTON_RIGHT_TRIGGER_2,GAMEPAD_AXIS_RIGHT_TRIGGER,rightHeld);
        if(hall && hall->active()) {
            hall->update(dt);
            return Action::None;
        }
        juke.update(dt);
        wheelDelay=std::max(0.f,wheelDelay-dt);
        const float dx=PadAxis(GAMEPAD_AXIS_RIGHT_X),dy=PadAxis(GAMEPAD_AXIS_RIGHT_Y);
        const bool moved=Vector2LengthSqr(GetMouseDelta())>0;
        if(scene.departure>=0) {
            scene.departure+=dt;
            if(scene.departure>=DeckScene::departureDuration || SkipLaunchPressed(scene.departure)) {
                return Action::Launch;
            }
            return Action::None;
        }
        if(terminalOpen) {
            transmission=std::max(0.f,transmission-dt);
            return terminalInput(ui);
        }
        const bool crewKey=IsKeyPressed(KEY_P)||PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1);
        if(pilotView) {
            if(crewKey || BackPressed() || ConfirmPressed() || ui.click(ui.back))pilotView=0;
            else if(IsKeyPressed(KEY_LEFT)||IsKeyPressed(KEY_RIGHT)||
                    PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)||
                    IsMouseButtonPressed(MOUSE_BUTTON_LEFT))pilotView=-pilotView;
            return Action::None;
        }
        if(crewKey && slide.incoming<0) {
            pilotView=pilots::berths[scene.hull].leadSide;
            pressed=focus=-1;
            hoverPilot=pressedPilot=0;
            dragging=pointerActive=false;
            return Action::None;
        }
        if(BackPressed() || ui.click(ui.back))return Action::Back;
        // The heading and shortcut keys still work from anywhere on the deck.
        if(slide.incoming<0 && (PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1) ||
           IsKeyPressed(KEY_H) || ui.click({234,19,153,41}))) {
            enterHall();
            return Action::None;
        }
        const bool left=IsKeyPressed(KEY_LEFT)||lt;
        const bool right=IsKeyPressed(KEY_RIGHT)||rt;
        if(left!=right && focus==Command && slide.incoming<0) {
            browse(right?1:-1);
            pointerActive=false;
        } else if(left!=right) {
            slide.startMove(scene,right?1:-1);
            PlaySfx(SfxId::MENU_NAVIGATE);
        }
        if(slide.incoming>=0) {
            pressed=focus=-1;
            pointerActive=dragging=false;
            slide.move(scene,dt,[&](int id){select(id,workshop);});
            return Action::None;
        }
        if(IsKeyPressed(KEY_Q)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) {
            depart();
            return Action::None;
        }
        if(IsKeyPressed(KEY_C)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP))
            return Action::Workshop;

        if(PadPressed(GAMEPAD_BUTTON_RIGHT_THUMB)||IsKeyPressed(KEY_R))scene.resetView();
        if(fabsf(dx)>.16f)scene.orbit=Clamp(scene.orbit-dx*dt,-.35f,.35f);
        if(fabsf(dy)>.16f)scene.tilt=Clamp(scene.tilt+dy*dt*3,-1.f,1.48f);
        const float wheel=GetMouseWheelMove();
        if(wheel && !dragging && ui.hit(scene,focus)==Command) {
            browse(wheelStep(wheel));
            pointerActive=true;
        } else scene.zoom=Clamp(scene.zoom+wheel*.22f,-1.45f,2.1f);
        const int old=focus;
        const int hit=ui.hit(scene,focus,&hoverPilot);
        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            start=ui.mouse;
            pressed=hit;
            pressedPilot=hoverPilot;
            dragging=true;
        }
        if(dragging && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && Vector2Distance(start,ui.mouse)>5) {
            pressed=focus=-1;
            pressedPilot=0;
            pointerActive=false;
            const auto delta=GetMouseDelta()/ui.scale;
            scene.orbit=Clamp(scene.orbit-delta.x*.005f,-.35f,.35f);
            scene.tilt=Clamp(scene.tilt+delta.y*.009f,-1.f,1.48f);
            return Action::None;
        }
        const bool click=IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&pressed>=0&&pressed==hit;
        if(IsMouseButtonReleased(MOUSE_BUTTON_LEFT)){
            if(dragging && pressedPilot && pressedPilot==hoverPilot)pilotView=pressedPilot;
            pressedPilot=0;
            pressed=-1;
            dragging=false;
            if(pilotView){focus=-1;pointerActive=false;return Action::None;}
        }
        // Keyboard and pad selection survives a stationary mouse. A pointer
        // leaving the 3D target immediately clears its label, including on zoom.
        if(moved || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || click)pointerActive=true;
        if(pointerActive)focus=hit;
        int selected=-1;
        if(IsKeyPressed(KEY_TAB)||IsKeyPressed(KEY_DOWN))selected=(focus+1)%StationCount;
        if(IsKeyPressed(KEY_UP))selected=(focus<0?StationCount-1:(focus+StationCount-1)%StationCount);
        // The stairs are below Command and to the right of the Shipyard.
        if(IsKeyPressed(KEY_W)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_UP))selected=focus==Stairs?Command:Launch;
        if(IsKeyPressed(KEY_A)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT))selected=focus==Stairs?Yard:Workshop;
        if(IsKeyPressed(KEY_S)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN))selected=focus==Command?Stairs:Yard;
        if(IsKeyPressed(KEY_D)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))selected=focus==Yard?Stairs:Command;
        if(selected>=0) {
            pointerActive=false;
            focus=selected;
            if(focus!=old)PlaySfx(SfxId::MENU_NAVIGATE);
        }
        if(ConfirmPressed()||click) {
            if(focus<0)focus=Launch;
            if(focus==Launch) {depart();return Action::None;}
            if(focus==Stairs) {enterHall();return Action::None;}
            PlaySfx(SfxId::MENU_CONFIRM);
            if(focus==Workshop)return Action::Workshop;
            if(focus==Yard)return Action::Shipyard;
            if(focus==Command) {
                terminalOpen=true;
                transmission=scene.signal.unread?2.5f:0;
                scene.signal.unread=false;
                // A passive offer never steals initial focus from the assignment.
                row=browsed?scene.signal.preview:scene.flightMode;
                if(browsed)pointerActive=false;
                browsed=false;
            }
        }
        return Action::None;
    }

    void drawPanel(const Layout& ui) const {
        const auto box=ui.panel;
        const float x=ui.items[0].x,y=box.y,w=ui.items[0].width;
        constexpr Color trim{86,116,129,255}, bezel{40,59,72,255};
        constexpr Color grid{32,65,73,255}, sea{5,24,32,255}, dim{132,177,183,255};
        const auto highlighted=[&](int i){return pointerActive?ui.over(ui.items[i]):row==i;};
        const auto line=[](float a,float b,float c,float d,Color colour,float width=1) {
            DrawLineEx({a,b},{c,d},width,colour);
        };
        const auto right=[](const char* label,float end,float top,int size,Color colour) {
            text(label,end-ArcadeWidth(label,size),top,size,colour);
        };
        // A machined surround and a single recessed display, like the radar on the bench.
        auto housing=[](Rectangle r,float cut,Color colour) {
            const float l=r.x,t=r.y,b=t+r.height,e=l+r.width;
            Vector2 face[]={{l+cut,t},{l,t+cut},{l,b-cut},{l+cut,b},
                            {e-cut,b},{e,b-cut},{e,t+cut},{e-cut,t}};
            DrawTriangleFan(face,8,colour);
        };
        DrawRectangleGradientH(0,0,int(ui.w),int(ui.h),Fade(ink,0),Fade(ink,.53f));
        housing({box.x-3,y+4,box.width+6,box.height+6},22,Fade(BLACK,.6f));
        housing(box,19,trim);
        housing({box.x+2,y+3,box.width-4,box.height-5},18,bezel);
        housing({x-13,y+58,w+26,box.height-76},10,ink);
        DrawRectangleRec({x-9,y+62,w+18,box.height-84},sea);
        for(int i=0;i<19;i++)line(x+4+i*26,y+62,x+4+i*26,y+522,Fade(mint,.038f));
        for(int i=0;i<18;i++)line(x-9,y+66+i*26,x+w+9,y+66+i*26,Fade(mint,.038f));
        for(float a:{box.x+14,box.x+box.width-14})for(float b:{y+31,y+box.height-15}) {
            DrawCircleV({a,b},5,ink);DrawCircleV({a,b},3.6f,trim);
            line(a-2,b+2,a+2,b-2,ink,1.5f);
        }
        for(int i=0;i<12;i++)line(x+w/2-57+i*10,y+594,x+w/2-61+i*10,y+604,ink,5);
        for(int i=0;i<3;i++)DrawRectangleRec({x+5+i*19,y+597,14,4},i==0?mint:trim);
        icon(academyOpen?Launch:Command,{x+16,y+31},mint);
        text(academyOpen?"FLIGHT ACADEMY":"COMMAND TERMINAL",x+40,y+17,24,frost);
        for(int i=0;i<5;i++) {
            float h=5+3*i;
            DrawRectangleRec({x+w-96+i*7,y+39-h,4,h},i<4?mint:trim);
        }
        const Color cross=ui.over(ui.close)?mint:pale;
        DrawRectangleRec(ui.close,ink);
        DrawRectangleLinesEx(ui.close,1,ui.over(ui.close)?mint:trim);
        int cleared=0;
        for(int i=0;i<academy::count;++i)if(academy::completed(i))++cleared;
        const auto progress=[&](){return TextFormat("%d / %d COMPLETE",cleared,int(academy::count));};
        if(academyOpen) {
            for(int s:{-1,1})line(ui.close.x+23,y+31+8*s,ui.close.x+15,y+31,cross,2.3f);
            text("TRAINING MISSIONS",x+8,y+73,15,mint);
            right(progress(),x+w-10,y+73,15,mint);
            for(int i=0;i<academy::count;++i) {
                const auto r=ui.lessonRow(i);
                const bool hot=lesson==i,done=academy::completed(i);
                line(x,r.y,x+w,r.y,grid);
                if(hot) {
                    DrawRectangleRec(r,Fade(mint,.14f));
                    DrawRectangleLinesEx(r,1.5f,mint);
                    DrawRectangleRec({x,r.y,4,r.height},mint);
                    for(int dy:{-6,6})line(x+w-24,r.y+24+dy,x+w-18,r.y+24,mint,2.4f);
                }
                const Vector2 p{x+31,r.y+35};
                if(done) {
                    DrawCircleV(p,15,mint);
                    line(p.x-7,p.y,p.x-2,p.y+5,ink,2.5f);
                    line(p.x-2,p.y+5,p.x+7,p.y-5,ink,2.5f);
                } else {
                    DrawRing(p,14,15.5f,0,360,32,hot?mint:dim);
                    centre(TextFormat("%d",i+1),{p.x-15,p.y-15,30,30},17,hot?mint:frost);
                }
                text(academy::titles[i],x+59,r.y+10,21,hot?mint:frost);
                const char* detail=academy::descriptions[i];
                int size=16;
                while(size>12 && ArcadeWidth(detail,size)>w-69)--size;
                text(detail,x+59,r.y+39,size,pale);
            }
            line(x,y+528,x+w,y+528,grid);
            const bool pad=ArcadePad()>=0;
            text(pad?PAD_EAST_TEXT "   Back":"Esc   Back",x+10,y+546,16,pale);
            right(pad?PAD_SOUTH_TEXT "   Start mission":"Enter   Start mission",x+w-10,y+546,16,mint);
            return;
        }
        for(int s:{-1,1})line(ui.close.x+13,y+31-7*s,ui.close.x+27,y+31+7*s,cross,2.3f);

        text("ASSIGN TO LAUNCH BAY",x+8,y+73,15,mint);
        line(x+223,y+82,x+w-8,y+82,grid,2);
        auto assigned=[&](float top,Color colour) {
            const float end=x+w-13;
            const char* name="ASSIGNED";
            right(name,end,top,14,colour);
            const float check=end-ArcadeWidth(name,14)-15;
            line(check-5,top+8,check-1,top+12,colour,2.5f);
            line(check-1,top+12,check+6,top+4,colour,2.5f);
        };
        for(int i=0;i<missionRow;i++) {
            const auto r=ui.items[i];
            const bool current=i==scene.flightMode,hot=highlighted(i);
            if(current || hot)DrawRectangleRec(r,Fade(mint,hot?.16f:.098f));
            line(x,r.y,x+w,r.y,grid);
            if(current)DrawRectangleRec({x,r.y+2,4,r.height-4},mint);
            if(hot)DrawRectangleLinesEx(r,1.5f,mint);
            flightIcon(i,{x+34,r.y+31},current||hot?mint:dim);
            text(modes[i],x+69,r.y+5,22,current?mint:frost);
            const char* detail=descriptions[i];
            if(i==int(Flight::Asteroids)) {
                const int best=GetAsteroids100Best(runDifficulty);
                if(best>0) {
                    char time[24];
                    FormatSprintTime(best,time,sizeof time);
                    detail=TextFormat("100-clear sprint    /    Best  %s",time);
                }
            }
            text(detail,x+69,r.y+33,16,pale);
            if(current)assigned(r.y+10,mint);
        }
        line(x,y+281,x+w,y+281,grid);
        const float pulse=.5f+.5f*sinf(scene.time*5);
        DrawCircleV({x+14,y+298},7,Fade(gold,.10f+.15f*pulse));
        DrawCircleV({x+14,y+298},3.4f,gold);
        text(transmission>0?"INCOMING MISSION":"LIVE MISSION",x+29,y+289,15,gold);
        if(mission) {
            const auto r=ui.items[missionRow];
            const bool hot=highlighted(missionRow),current=scene.flightMode==missionRow;
            const auto& ace=*mission->pilot;
            const auto face=ace.portrait?*ace.portrait:Texture2D{};
            right(TextFormat("%s   /   30s PATROL",mission->fleet),x+w-10,y+289,15,gold);
            DrawRectangleRec(r,Fade(gold,hot?.18f:current?.13f:.065f));
            DrawRectangleLinesEx(r,hot?2:1,Fade(gold,hot?1.f:current?.78f:.44f));
            if(current)DrawRectangleRec({x,r.y,4,r.height},gold);
            const Rectangle photo{x+12,r.y+9,76,76};
            DrawRectangleRec(photo,ink);
            if(face.id)DrawTexturePro(face,{0,0,float(face.width),float(face.height)},photo,{},0,WHITE);
            else flightIcon(missionRow,{photo.x+photo.width/2,photo.y+photo.height/2},gold);
            for(int i=1;i<photo.height;i+=4)line(photo.x,photo.y+i,photo.x+photo.width,photo.y+i,Fade(ink,.24f));
            if(transmission>1.9f) {
                const float scan=photo.y+photo.height*ramp(0,.6f,2.5f-transmission);
                line(photo.x,scan,photo.x+photo.width,scan,Fade(gold,.8f),2);
            }
            for(int a:{0,1})for(int b:{0,1}) {
                const float u=photo.x+photo.width*a,v=photo.y+photo.height*b;
                line(u,v,u+(a?-11:11),v,gold,2);
                line(u,v,u,v+(b?-11:11),gold,2);
            }
            text(modes[missionRow],x+102,r.y+6,23,gold);
            if(current)assigned(r.y+10,gold);
            const char* target=TextFormat("%s  /  %s",ace.name,mission->ship);
            int size=18;
            while(size>13 && ArcadeWidth(target,size)>w-113)--size;
            text(target,x+102,r.y+35,size,frost);
            text(mission->briefing,x+102,r.y+64,16,pale);
        }
        const auto training=ui.items[Academy];
        const bool active=highlighted(Academy);
        DrawRectangleRec(training,Fade(mint,active?.18f:.07f));
        DrawRectangleLinesEx(training,active?2:1,active?mint:grid);
        icon(Launch,{x+25,training.y+22},mint);
        text("Flight Academy",x+51,training.y+10,20,active?mint:frost);
        right(progress(),x+w-39,training.y+14,14,mint);
        for(int dy:{-6,6})line(x+w-24,training.y+22+dy,x+w-18,training.y+22,mint,2.4f);
        const auto diff=ui.items[Difficulty];
        const bool hot=highlighted(Difficulty);
        DrawRectangleRec(diff,Fade(mint,hot?.13f:.045f));
        if(hot)DrawRectangleLinesEx(diff,1.5f,mint);
        text("DIFFICULTY",x+12,diff.y+15,16,pale);
        centre(GetDifficultyName(runDifficulty),{x+243,diff.y,202,diff.height},20,frost);
        for(int side:{-1,1}) {
            float cx=x+344+side*106,cy=diff.y+24;
            for(int dy:{-6,6})line(cx,cy+dy,cx+side*6,cy,mint,2.4f);
        }
        for(int i:{Compare,History}) {
            const auto r=ui.items[i];
            const bool focus=highlighted(i);
            DrawRectangleRec(r,focus?mint:Color{24,48,59,255});
            DrawRectangleLinesEx(r,1,focus?mint:edge);
            centre(i==Compare?"Compare ships":"Run history",r,18,focus?ink:frost);
        }
    }

    void draw(const Layout& ui,CosmoXScreen& workshop) const {
        const auto paint=[&](Matrix placement,Vector3 camera,Vector3 padLight){
            return workshop.DrawLook(placement,camera,scene.time,padLight);
        };
        if(hall && hall->active()) {
            hall->draw(won,paint);
            return;
        }
        if(pilotView) {
            const auto camera=pilots::closeUp(pilotView,scene.half.y,ui.w/ui.h);
            scene.render(won,paint,{.18f,0,.38f},&camera,pilotView);
            const auto& pilot=flightCrew::member(pilots::berths[scene.hull].on(pilotView));
            BeginMode2D({{},{},0,ui.scale});
            DrawRectangleGradientV(0,0,int(ui.w),103,Fade(ink,.94f),Fade(ink,0));
            drawBack(ui,pilot.accent);
            text(pilot.name,88,24,27,frost);
            const char* hint=ArcadePad()>=0?"←  Switch pilot  →     " PAD_EAST_TEXT "  Back":"←  Switch pilot  →     ESC  Back";
            text(hint,ui.w-30-ArcadeWidth(hint,17),31,17,pale);
            EndMode2D();
            return;
        }
        const bool showStation=focus>=0 && !terminalOpen && slide.incoming<0 && (!dragging||pressed>=0);
        // A small immediate response, then ease up to a steady working light.
        const float light=showStation ? .26f+.56f*ramp(0,.12f,focusTime) : 0;
        const StationLights lights{focus==Launch?light:0,focus==Workshop?light:0,
                                   focus==Yard?light:0,focus==Command?light:0,focus==Stairs?light:0};
        scene.render(won,paint,lights);
        if(scene.departure>=0) {
            DrawRectangle(0,0,GetScreenWidth(),GetScreenHeight(),
                          Fade(ink,ramp(DeckScene::departureDuration-.22f,DeckScene::departureDuration,scene.departure)));
            return;
        }
        BeginMode2D({{},{},0,ui.scale});
        const float w=ui.w;
        const Color accent=scene.accent();
        DrawRectangleGradientV(0,0,int(w),102,Fade(ink,.96f),Fade(ink,0));
        if(!terminalOpen)drawBack(ui,accent);
        for(int i=0;i<3;++i)
            DrawLineEx({91.f+10*i,49},{100.f+10*i,28},5,accent);
        text("ARCADE",135,29,19,frost);
        if(won && scene.time<touchdown+6.f && !terminalOpen)
            text("/   VICTORY",234,29,19,gold);
        else text("/   OPEN DECK",234,29,19,pale);
        const auto credits=number(playerCredits)+" CR";
        text(credits.c_str(),w-31-ArcadeWidth(credits.c_str(),21),29,21,gold);

        if(showStation) {
            const auto r=ui.station[focus];
            const float x=r.x+r.width/2;
            const float y=focus==Yard?r.y:r.y+r.height;
            const float tip=y+(focus==Yard?-13:17);
            DrawLineEx({x,y},{x,tip},1.7f,accent);
            DrawCircleV({x,tip},3.5f,accent);
            plate(r,accent,accent);
            icon(focus,{r.x+22,r.y+20},ink);
            text(stationName(focus,scene.flightMode),r.x+41,r.y+10,18,ink);
        }
        if(hoverPilot && pointerActive && !terminalOpen && !dragging && slide.incoming<0) {
            const auto& pilot=flightCrew::member(pilots::berths[scene.hull].on(hoverPilot));
            const auto p=pilots::pose(scene.hull,hoverPilot,scene.time-touchdown);
            const auto top=GetWorldToScreen(p.feet+Vector3{0,.86f,0},scene.camera())/ui.scale;
            const float width=ArcadeWidth(pilot.name,17)+30;
            const Rectangle r{Clamp(top.x-width*.5f,12,w-width-12),top.y-37,width,33};
            plate(r,glass,pilot.accent);
            centre(pilot.name,r,17,frost);
        }
        if(terminalOpen)drawPanel(ui);
        EndMode2D();
    }
};

ArcadeHangar::ArcadeHangar()=default;
ArcadeHangar::~ArcadeHangar() { Unload(); }
void ArcadeHangar::Open(int hull,bool landing,bool won) {
    launchPending=false;
    pendingLesson=-1;
    pending=IsShipUnlocked(hull)?hull:SelectedShip();
    arrival=landing;
    victory=won;
}
void ArcadeHangar::OpenAcademy(int hull,int lesson) {
    Open(hull);
    pendingLesson=std::clamp(lesson,0,int(academy::count)-1);
}
const wingMission::Posting* ArcadeHangar::WingMission() const {
    return state?state->mission:nullptr;
}
void ArcadeHangar::LaunchFromSelection(int hull,const wingMission::Posting* mission) {
    Open(hull);
    if(SelectedFlight()==Flight::WingLeader) {
        // Only use the target confirmed in Compare or previously accepted at Command.
        const auto* accepted=mission?mission:state->mission;
        if(!wingMission::eligible(hull,accepted))return;
        if(hull==campaign::quickDraft.id)pending=hull; // Keep the owned berth for the loaner.
        if(pending!=hull)return;
        state->showMission(accepted,false);
    }
    launchPending=true;
}
int ArcadeHangar::SelectedShip() const { return state?state->homeHull:0; }
int ArcadeHangar::SelectedLesson() const { return state?state->lesson:0; }
ArcadeHangar::Flight ArcadeHangar::SelectedFlight() const {
    return state?Flight(state->scene.flightMode):Flight::RiftFight;
}
ArcadeHangar::Flight ArcadeHangar::PreviewFlight() const {
    return state && state->mission?Flight(state->scene.signal.preview):SelectedFlight();
}
bool ArcadeHangar::InCrewHall() const {
    return state && state->hall && state->hall->active();
}
bool ArcadeHangar::UsingJukebox() const {
    return state && state->juke.ownsMusic;
}

ArcadeHangar::Action ArcadeHangar::Frame(FlightDeck& deck,CosmoXScreen& workshop,int width,int height) {
    if(!state)state=std::make_unique<State>(deck);
    auto& s=*state;
    if(pending>=0) {
        s.juke.returnToDeck();
        s.slide={};
        s.scene.docks.slide=0;
        s.scene.departure=-1;
        s.scene.terminal=0;
        s.pilotView=s.hoverPilot=s.pressedPilot=0;
        s.dragging=s.terminalOpen=s.academyOpen=s.pointerActive=false;
        s.pressed=s.focus=-1;
        // An excursion to the workshop and back continues the same berth clock.
        const bool changed=s.scene.hull!=pending;
        if(arrival)s.scene.resetView();
        s.select(pending,workshop,arrival);
        if(pendingLesson>=0) {
            s.focus=Command;
            s.row=Academy;
            s.lesson=pendingLesson;
            s.academyOpen=s.terminalOpen=true;
            pendingLesson=-1;
        }
        s.scene.docks.setPersonalBest(GetBestRiftScore());
        auto& exterior=s.scene.docks.exterior;
        exterior.load();
        const auto wrecks=deckWrecks::selection();
        for(int i=0;i<int(wrecks.size());++i) {
            const int id=wrecks[i];
            exterior.debris.set(i,id,id<0?nullptr:&deck.GetCombatHull(id));
        }
        if(arrival) {
            s.scene.time=0;
            s.won=victory;
            s.refreshLogs=true;
        } else if(changed || launchPending)s.scene.time=std::max(s.scene.time,touchdown+12.35f);
        pending=-1;
    }
    const float dt=std::min(.1f,GetFrameTime());
    s.scene.time+=dt;
    const Layout ui(s.scene,width,height);
    const int previous=s.focus;
    Action action=Action::None;
    if(launchPending) {s.depart();launchPending=false;}
    else action=s.update(ui,workshop,dt);
    s.scene.docks.setMusic(s.juke.ownsMusic ? s.juke.playback() : GetBackgroundMusic());
    if(action!=Action::None)s.juke.deactivate();
    s.scene.terminal=Lerp(s.scene.terminal,s.terminalOpen?1.f:0.f,1-expf(-14*dt));
    if(action==Action::Workshop)workshop.SetDeck(s.scene,s.won);
    s.focusTime=(s.focus==previous?s.focusTime:0)+dt;
    s.draw(ui,workshop);
    return action;
}
void ArcadeHangar::Unload() {
    if(state && IsWindowReady())state->scene.unload();
    state.reset();
}
