#pragma once
#include "platform.hpp"
#include "hangarCrew.hpp"
#include "hangarLivery.hpp"
#include "studies/showroom.hpp"
#include "deckPilots.hpp"

namespace hangarPreview {
struct StationLights {
    float launch=0, workshop=0, yard=0, records=0, stairs=0;
};

// The game borrows the Flight Deck models. The comparison tool owns its own
// fleet. Both use the same camera, maintenance animations and ship movement.
struct DeckScene {
    static constexpr float departureDuration=2.35f;
    struct Pose {
        Matrix placement;
        Vector3 centre;
        float compression,clearance,lowering;
    };
    const Model* models=nullptr;
    studies::Showroom docks;
    Livery livery;
    Instruments instruments;
    Texture2D floor=LoadTexture("assets/flight-deck/floor.png");
    Texture2D walls[3]={LoadTexture("assets/flight-deck/depot-wall.png"),
                        LoadTexture("assets/flight-deck/foundry-wall.png"),
                        LoadTexture("assets/flight-deck/outcast-wall.png")};
    int faction=0, hull=0;
    Vector3 pivot{}, half{};
    float scale=1, time=0, orbit=0, tilt=0, zoom=0;
    float departure=-1;
    float terminal=0;
    int flightMode=0;
    fleetBay::Signal signal{};
    bool hot=false, showPilots=true;

    Color accent() const { return docks.colour(faction==0 ? mint : faction==1 ? gold : Color{255,119,148,255}); }

    void resetView() { orbit=tilt=zoom=0; }
    void prepare(int id,const Model* fleetModels) {
        hull=id;
        models=fleetModels;
        const auto side=Ship::GetAllegianceForType(hull);
        faction=side==ShipAllegiance::OUTCASTS ? 2 : side==ShipAllegiance::EMPIRE ? 1 : 0;
        const Model& ship=models[hull];
        auto bounds=GetModelBoundingBox(ship);
        pivot=(bounds.min+bounds.max)*.5f;
        half=(bounds.max-bounds.min)*.5f;
        scale=2.19f/std::max(half.x,half.z);
        if(docks.enabled && half.y*scale>.88f) scale=.88f/half.y;
        half=half*scale;
        livery.setup(ship,hull);
        resetView();
    }

    Camera3D camera() const {
        const float landing=ramp(0,touchdown+1.5f,time);
        const float angle=orbit-.115f*(1-landing)+.019f*sinf(time*.36f);
        const float extra=docks.enabled?.58f:0;
        const float z=9.04f+extra-zoom+.68f*(1-landing);
        const float ratio=std::max(1.f,16.f*GetScreenHeight()/(9*GetScreenWidth()));
        const float fov=2*atanf(tanf(19*DEG2RAD)*ratio)*RAD2DEG;
        const float track=6.50f*docks.slide;
        Camera3D view={{track+z*sinf(angle),3.66f+tilt+.61f*extra-.72f*(1-landing),z*cosf(angle)},
                {docks.enabled?track:.15f,1.14f+.39f*(1-landing)+.40f*extra,0},{0,1,0},fov,CAMERA_PERSPECTIVE};
        view.target.x+=1.68f*terminal;
        if(departure>=0) {
            const float turn=ramp(0,1.25f,departure);
            const float chase=ramp(1.05f,2.6f,departure);
            view.position=Vector3Lerp(view.position,{0,2.85f,7.9f},turn);
            view.position.z-=chase*8.1f;
            view.position.y-=chase*.83f;
            view.target=Vector3Lerp(view.target,{0,1.78f,-.9f},turn);
            view.target.z-=chase*10.f;
            view.target.y+=chase*.34f;
        }
        return view;
    }

    Pose pose(bool victory) const {
        const float service=time-touchdown;
        const float travel=1-ramp(-.6f,3.88f,time);
        const float lowering=1-ramp(1.69f,touchdown,time);
        const float compression=.22f*ramp(0,.42f,service)+.035f*sinf(service*11)*ramp(0,.18f,service)*(1-ramp(.2f,.86f,service));
        const float lintel=docks.enabled?std::max(0.f,2*half.y-1.27f):0.f;
        float clearance=.70f-compression+1.52f*lowering+(.23f-lintel)*travel;
        float z=-7.2f*travel, yaw=215.f-18.f*travel, pitch=0;
        float roll=(victory ? -.13f : -.26f)*travel+
                         (victory ? .014f : .064f)*sinf(time*4)*lowering;
        if(departure>=0) {
            const float lift=ramp(.08f,.86f,departure);
            const float turn=ramp(.28f,1.31f,departure);
            const float burn=std::max(0.f,departure-1.13f);
            // The largest hull must clear the lintel before pitching up.
            const float climb=std::max(0.f,burn-.77f);
            clearance=Lerp(clearance,1.39f,lift)+climb*climb*11.f;
            z=z*(1-lift)-.43f*turn-20.f*burn*burn;
            yaw=Lerp(yaw,360.f,turn);
            roll=roll*(1-lift)-.14f*sinf(PI*turn);
            pitch=.19f*ramp(0,.61f,climb);
        }
        const Vector3 centre={(docks.enabled?0.f:-2.42f)*travel,clearance+half.y,z};
        Matrix placement=MatrixTranslate(-pivot.x,-pivot.y,-pivot.z);
        placement=MatrixMultiply(placement,MatrixScale(scale,scale,scale));
        placement=MatrixMultiply(placement,MatrixRotateZ(roll));
        if(pitch>0)placement=MatrixMultiply(placement,MatrixRotateX(pitch));
        placement=MatrixMultiply(placement,MatrixRotateY(yaw*DEG2RAD));
        placement=MatrixMultiply(placement,MatrixTranslate(centre.x,centre.y,centre.z));
        return {placement,centre,compression,clearance,lowering};
    }

    void drawTerminal(float light=0) const {
        rlPushMatrix();
        rlTranslatef(.51f,.125f,.10f);
        rlScalef(.89f,.86f,.90f);
        // The radar sits in a fitted workbench, with a recessed key strip.
        rlPushMatrix();
        rlTranslatef(consoleCentre.x,0,consoleCentre.z);
        rlRotatef(-17,0,1,0);
        DrawCube({0,.12f,0},1.75f,.22f,.94f,bay::shadow);
        DrawCube({0,.29f,0},1.61f,.29f,.83f,bay::steel);
        DrawCube({0,.451f,0},1.98f,.115f,1.01f,bay::edge);
        DrawCube({0,.515f,.32f},1.68f,.028f,.33f,ink);
        for(float s:{-1.f,1.f}) {
            DrawCube({s*.69f,.24f,.425f},.085f,.34f,.06f,bay::edge);
            DrawCube({s*.85f,.6f,-.24f},.096f,.35f,.39f,bay::steel);
            for(int i=0;i<4;i++)
                DrawCube({s*(.30f+.075f*i),.29f,.422f},.046f,.109f,.035f,i==0?accent():ink);
        }
        for(int i=-6;i<=6;i++)DrawCube({i*.114f,.536f,.391f},.089f,.016f,.055f,i<3?bay::edge:accent());
        // A small receiver light on the bench announces a dispatch without a HUD popup.
        const float pulse=signal.callsign && signal.unread?.55f+.45f*sinf(time*4):0;
        DrawCube({-.72f,.55f,.31f},.17f,.047f,.08f,ColorLerp(bay::edge,gold,pulse));
        rlPopMatrix();
        drawConsole(instruments.display.texture,accent(),light);
        rlPopMatrix();
    }

    template<class Paint>
    void render(bool victory,Paint paint,StationLights lights={},const Camera3D* visitor=nullptr,
                int portraitSide=0) const {
        const auto [placement,centre,compression,clearance,lowering]=pose(victory);
        const float service=time-touchdown;
        if(docks.enabled) fleetBay::radar(instruments.display,time,flightMode,signal);
        ClearBackground(ink);
        const auto cameraView=visitor?*visitor:camera();
        BeginMode3D(cameraView);
        // Keep the foreground clear when the camera is down in the stair aisle.
        if(docks.enabled) docks.draw(models,time,accent(),walls[faction],floor,lights.launch,
                                    lights.workshop,departure,lights.stairs,showPilots && !portraitSide);
        else drawBay(time,accent(),models[0],models[5],walls[faction],floor);
        drawPlatform(time,compression,accent(),instruments.stencil.texture,lights.yard);
        drawShadow(centre,half,clearance);
        if(docks.enabled) drawTerminal(lights.records);
        else drawConsole(instruments.display.texture,accent(),hot);
        // Light reflected off the pad falls away while a hull is still in flight.
        const Color tint=accent();
        const Vector3 padLight=Vector3{float(tint.r),float(tint.g),float(tint.b)}
                              *(lights.yard*(1-lowering)/255.f);
        if(!paint(placement,cameraView.position,padLight)) livery.draw(placement,padLight);
        livery.drawEffects(placement,time,service,victory,ramp(.65f,1.36f,departure));
        drawCrew(time,service,centre,half,accent(),victory,hull,placement,cameraView,
                 ramp(0,.62f,departure),departure);
        if(showPilots && docks.enabled && docks.design==studies::OpenDeck)
            pilots::draw(hull,service,0,portraitSide);
        docks.divider(cameraView);
        EndMode3D();
    }

    void unload() {
        docks.unload();
        livery.unload();
        instruments.unload();
        UnloadTexture(floor);
        for (auto wall : walls) UnloadTexture(wall);
    }
};


struct ShipSlide {
    int incoming=-1, direction=0, queued=0;
    float progress=0;

    void startMove(DeckScene& scene,int sign) {
        if(incoming>=0) { queued=sign; return; }
        for(int i=1;i<MAX_SHIPS;++i) {
            const int next=(scene.hull+i*sign+MAX_SHIPS)%MAX_SHIPS;
            if(!IsShipUnlocked(next))continue;
            scene.resetView();
            if(scene.time<touchdown+3)scene.time=touchdown+12.35f;
            incoming=next;
            direction=sign;
            progress=0;
            break;
        }
    }
    template<class Select>
    void move(DeckScene& s,float dt,Select select) {
        progress=std::min(1.f,progress+dt/.68f);
        const float travel=ramp(0,1,progress);
        if(travel>=.5f&&s.hull!=incoming) {
            const float time=s.time;
            select(incoming);
            s.time=time;
        }
        s.docks.slide=direction*2*(travel<.5f?travel:travel-1);
        if(progress>=1) {
            incoming=-1;
            if(queued){int sign=queued;queued=0;startMove(s,sign);}
        }
    }
};
} // namespace hangarPreview
