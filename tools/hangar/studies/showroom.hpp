#pragma once
#include "audio.hpp"
#include <string>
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
    RenderTexture2D personalBest{},nowPlaying{};
    int printedBest=-1;
    std::string printedSong;
    MusicPlayback::State printedState=MusicPlayback::Stopped;
    float progress=-1;
    battle::Exterior exterior;

    // The inner edge of each inset sits behind the launch gate's upright.
    static void glass(int x) {
        ClearBackground(bay::steel);
        DrawRectangle(x-7,17,395,266,bay::shadow);
        DrawRectangle(x,24,381,252,{6,25,33,255});
        DrawRectangle(x,24,381,5,bay::edge);
        for(int y=32;y<274;y+=8)DrawRectangle(x+1,y,379,2,{10,35,43,255});
    }
    static void line(const char* label,int x,int y,int size,Color colour) {
        while(size>14 && ArcadeWidth(label,size)>304)--size;
        DrawArcadeText(label,x-ArcadeWidth(label,size)/2,y-size/2,size,colour);
    }

    void setPersonalBest(int score) {
        if(score==printedBest)return;
        if(!personalBest.id)personalBest=LoadRenderTexture(512,300);
        if(!personalBest.id)return;
        printedBest=score;
        BeginTextureMode(personalBest);
        glass(106);
        line("PERSONAL BEST",315,84,43,mint);
        DrawRectangle(163,118,304,3,{49,100,107,255});
        line(score>0?number(score).c_str():"—",315,188,93,frost);
        for(int i=0;i<3;++i)DrawRectangle(163+i*21,250,14,5,i?bay::edge:bay::amber);
        EndTextureMode();
        GenTextureMipmaps(&personalBest.texture);
        SetTextureFilter(personalBest.texture,TEXTURE_FILTER_TRILINEAR);
    }

    void setMusic(const MusicPlayback& song) {
        progress=song.duration>0 ? song.progress() : -1;
        if(nowPlaying.id && printedState==song.state && printedSong==song.title)return;
        if(!nowPlaying.id)nowPlaying=LoadRenderTexture(512,300);
        if(!nowPlaying.id)return;
        printedSong=song.title;
        printedState=song.state;
        BeginTextureMode(nowPlaying);
        glass(25);
        line(song.heading(),197,84,43,song.state==MusicPlayback::Playing ? mint : bay::amber);
        DrawRectangle(45,118,304,3,{49,100,107,255});
        if(ArcadeWidth(song.title,45)<=304) {
            line(printedSong.empty()?"—":song.title,197,174,70,frost);
        } else {
            // Balance two lines for longer mix names, including unbroken ones.
            size_t split=1;
            int bestWidth=10000;
            for(size_t i=1;i<printedSong.size();++i) {
                const int width=std::max(ArcadeWidth(printedSong.substr(0,i).c_str(),48),
                                         ArcadeWidth(song.title+i,48));
                const int cost=width+(printedSong[i]==' ' ? 0 : 85);
                if(cost<bestWidth) {split=i;bestWidth=cost;}
            }
            auto first=printedSong.substr(0,split);
            const char* second=song.title+split+(printedSong[split]==' ');
            int size=48;
            while(size>14 && std::max(ArcadeWidth(first.c_str(),size),ArcadeWidth(second,size))>304)--size;
            line(first.c_str(),197,173-size/2,size,frost);
            line(second,197,175+size/2,size,frost);
        }
        EndTextureMode();
        GenTextureMipmaps(&nowPlaying.texture);
        SetTextureFilter(nowPlaying.texture,TEXTURE_FILTER_TRILINEAR);
    }

    void unload() {
        exterior.unload();
        if(personalBest.id)UnloadRenderTexture(personalBest);
        if(nowPlaying.id)UnloadRenderTexture(nowPlaying);
        personalBest={};
        nowPlaying={};
        printedBest=-1;
        printedSong.clear();
        progress=-1;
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
            bay::airlock(time,accent,wall,departure>=0?.68f:launchLight,personalBest.texture,
                         nowPlaying.texture,progress);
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
