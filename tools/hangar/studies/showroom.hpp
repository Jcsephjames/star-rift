#pragma once
#include "gantry.hpp"
#include "observatory.hpp"
#include "../stairTraffic.hpp"
#include "../battleOutside.hpp"
#ifdef HANGAR_DESIGN_PREVIEW
#include "port.hpp"
#endif

namespace hangarPreview::studies {
enum Design { OpenDeck, ServiceGantry, ObservationDeck };
#ifdef HANGAR_DESIGN_PREVIEW
inline constexpr const char* names[]={"Open deck","Service gantry","Observation deck","Sunset port"};
inline constexpr const char* levels[]={"My fleet","Starter","Growing","Full fleet"};
#endif

struct Showroom {
    bool enabled=false;
    int design=OpenDeck,activity=0;
    float slide=0;
    RenderTexture2D personalBest{};
    int printedBest=-1;
    battle::Exterior exterior;

    void setPersonalBest(int score) {
        if(score==printedBest)return;
        if(!personalBest.id)personalBest=LoadRenderTexture(512,300);
        if(!personalBest.id)return;
        printedBest=score;
        // Leave the inner edge behind the launch gate's upright. The glass
        // and its two lines of type are painted into the existing wall face.
        BeginTextureMode(personalBest);
        ClearBackground(bay::steel);
        DrawRectangle(99,17,395,266,bay::shadow);
        DrawRectangle(106,24,381,252,{6,25,33,255});
        DrawRectangle(106,24,381,5,bay::edge);
        for(int y=32;y<274;y+=8)DrawRectangle(107,y,379,2,{10,35,43,255});
        auto line=[](const char* label,int y,int size,Color colour) {
            while(size>14 && ArcadeWidth(label,size)>304)--size;
            DrawArcadeText(label,315-ArcadeWidth(label,size)/2,y-size/2,size,colour);
        };
        line("PERSONAL BEST",84,43,mint);
        DrawRectangle(163,118,304,3,{49,100,107,255});
        line(score>0?number(score).c_str():"—",188,93,frost);
        for(int i=0;i<3;++i)DrawRectangle(163+i*21,250,14,5,i?bay::edge:bay::amber);
        EndTextureMode();
        GenTextureMipmaps(&personalBest.texture);
        SetTextureFilter(personalBest.texture,TEXTURE_FILTER_TRILINEAR);
    }

    void unload() {
        exterior.unload();
        if(personalBest.id)UnloadRenderTexture(personalBest);
        personalBest={};
        printedBest=-1;
    }

    // Five starter hulls are included with the game. Every paid unlock
    // contributes towards the level of activity, regardless of hull price.
    float growth() const {
        if(activity) return (activity-1)*.5f;
        int available=0,owned=0;
        for(int id=0;id<MAX_SHIPS;id++) if(GetShipCreditCost(id)>0) {
            ++available;
            if(IsShipUnlocked(id)) ++owned;
        }
        return float(owned)/std::max(1,available);
    }
    Color colour(Color faction) const {
        if(!enabled||design==0) return faction;
        const Color tints[]={faction,{255,183,86,255},{148,206,255,255},{255,165,117,255}};
        return tints[design];
    }
    // Only the live berth opens the pedestrian route. CosmoX uses the same
    // floor for the carrier transfer, with the hall replaced by the workshop.
    void draw(const Model* models,float time,Color accent,Texture wall,Texture floor,
              float launchLight,float workshopLight,float departure=-1,float stairLight=0,
              bool stairTraffic=false) const {
        const float level=growth();
        switch(design) {
        case OpenDeck:
            if(exterior.active)exterior.draw(models,time);
            else bay::orbit(time);
            bay::floor(time,accent,floor);
            bay::airlock(time,accent,wall,departure>=0?.68f:launchLight,personalBest.texture);
            fleetBay::stairs::draw(time,stairLight);
            if(stairTraffic)fleetBay::stairs::drawTraffic(time);
            if(level>.22f)fleetBay::flightLine(time,departure);
            // Let existing traffic clear the lane, without spawning another fighter.
            if(level>.70f && (departure<0 || (time>=7 && fmodf(time-7,15)>=departure)))
                fleetBay::traffic(models,time);
            break;
        case ServiceGantry: gantry(time,level,accent,wall,floor);break;
        case ObservationDeck: observatory(time,level,accent,wall,floor);break;
#ifdef HANGAR_DESIGN_PREVIEW
        case 3: port::draw(time,level,floor);break;
#endif
        }
        if(design==0||design==3)fleetBay::crewShift(time,level,accent,departure);
        else if(level>.67f)fleetBay::towCart(4.92f*cosf(time*.24f),-4.42f,accent,time);
        fleetBay::serviceRails(accent);
        fleetBay::workshop(accent,workshopLight);
    }

    // Track past a close structural column between berths. The next ship
    // takes over only when the column fills the camera's field of view.
    void divider(Camera3D camera) const {
        if(slide==0) return;
        const float dir=copysignf(1,slide);
        const float x=6.5f*dir,z=camera.position.z-1.15f;
        const float width=std::max(2.70f,1.30f*GetScreenWidth()/GetScreenHeight());
        DrawCube({x,3,z},width,12,.29f,bay::shadow);
        DrawCube({x,3,z+.15f},width*.83f,12,.041f,ink);
        for(float side:{-1.f,1.f}) {
            DrawCube({x+side*width*.47f,3,z+.145f},.036f,12,.04f,bay::edge);
            DrawCube({x+side*width*.43f,3,z+.145f},.016f,12,.04f,bay::lamp);
        }
    }
};
} // namespace hangarPreview::studies
