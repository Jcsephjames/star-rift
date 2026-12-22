#pragma once
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <vector>

namespace salvageFlight {
inline constexpr Color teal{93,247,210,255}, amber{255,193,84,255}, red{255,105,84,255};
inline constexpr Color dark{5,15,28,255}, pale{222,240,243,255}, muted{145,177,193,255};
inline constexpr Vector2 dock{132,427};
inline constexpr const char* systems[]={"Arc Relay","Siege Field","Siphon Array"};
inline constexpr const char* powers[]={"Slow nearby wreckage","Absorb one impact","Pull in nearby cores"};

inline void glow(Vector2 p,float radius,Color colour,float opacity) {
    DrawCircleGradient(int(p.x),int(p.y),radius,Fade(colour,opacity),Fade(colour,0));
}
inline void centre(const char* label,int x,int y,int size,Color colour) {
    DrawArcadeText(label,x-ArcadeWidth(label,size)/2,y,size,colour);
}

struct Wreck {
    Vector2 p,velocity;
    float radius,spin;
};

struct Sortie {
    bool finished=false,won=false,shieldSpent=false;
    int collected=0,target=0;
    int hull=4;
    float time=0,grace=0,heading=0,flash=0;
    static constexpr float duration=45;
    Vector2 position=dock,velocity{},lastCore{};
    std::array<Vector2,3> cores{};
    std::array<bool,3> taken{};
    std::vector<Wreck> debris;

    void start(int equipment,int seed) {
        *this=Sortie{};
        target=std::clamp(equipment,0,2);
        // Every layout leaves a clear approach to the dock and two possible circuits.
        static constexpr Vector2 layouts[][3]={
            {{486,205},{1210,345},{756,640}},
            {{510,611},{1252,538},{878,183}},
            {{560,406},{1170,185},{1212,625}}
        };
        std::mt19937 noise(seed);
        for(int i=0;i<3;i++)
            cores[i]=layouts[target][i]+Vector2{float(noise()%83)-41,float(noise()%59)-29};
        // The denser routes reward use of the shield and the remote pickup.
        constexpr int density[]={13,18,19};
        debris.resize(density[target]);
        for(int i=0;i<int(debris.size());i++) {
            auto& rock=debris[i];
            rock.radius=25.f+float(noise()%16);
            rock.p={302.f+i*1040.f/(density[target]-1),161.f+float(noise()%504)};
            rock.velocity={float(noise()%71)-35,(i%2?-1.f:1.f)*(48.f+noise()%53)};
            rock.spin=(i%2?-1.f:1.f)*(12+noise()%25);
            for(auto core:cores) if(Vector2Distance(rock.p,core)<105)
                rock.p.y+=rock.p.y<428?150:-150;
        }
    }

    void step(float dt,Vector2 steer,bool thrust) {
        if(finished)return;
        time+=dt;
        grace=std::max(0.f,grace-dt);
        flash=std::max(0.f,flash-dt);
        const float speed=(thrust?266.f:176.f)-collected*9;
        velocity=Vector2Lerp(velocity,steer*speed,1-std::exp(-9*dt));
        if(Vector2LengthSqr(velocity)>64) {
            float desired=std::atan2(velocity.y,velocity.x);
            heading+=std::remainder(desired-heading,2*PI)*(1-std::exp(-15*dt));
        }
        position=Vector2Clamp(position+velocity*dt,{66,122},{1408,731});
        // The first core powers the actual device being brought home.
        for(auto& rock:debris) {
            bool slowed=collected && target==0 && Vector2Distance(position,rock.p)<165;
            rock.p+=rock.velocity*(slowed?dt*.25f:dt);
            if(rock.p.x<254 || rock.p.x>1392)rock.velocity.x*=-1;
            if(rock.p.y<135 || rock.p.y>714)rock.velocity.y*=-1;
            rock.p=Vector2Clamp(rock.p,{254,135},{1392,714});
            Vector2 offset=position-rock.p;
            if(grace>0 || Vector2Length(offset)>rock.radius+13)continue;
            if(collected && target==1 && !shieldSpent)shieldSpent=true;
            else --hull;
            grace=1.32f;
            velocity=Vector2Normalize(offset)*264;
            if(hull==0) { finished=true; return; }
        }
        for(int i=0;i<3;i++) {
            if(taken[i])continue;
            if(collected && target==2 && Vector2Distance(cores[i],position)<154)
                cores[i]=Vector2MoveTowards(cores[i],position,dt*365);
            if(Vector2Distance(cores[i],position)>44)continue;
            taken[i]=true;
            collected++;
            flash=.7f;
            lastCore=cores[i];
        }
        won=collected==3 && Vector2Distance(position,dock)<68;
        finished=won || time>=duration;
    }

    void update(float dt) {
        Vector2 steer{PadAxis(GAMEPAD_AXIS_LEFT_X),PadAxis(GAMEPAD_AXIS_LEFT_Y)};
        if(Vector2Length(steer)<.2f)steer={};
        steer.x+=int(IsKeyDown(KEY_D)||IsKeyDown(KEY_RIGHT)||PadDown(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
                -int(IsKeyDown(KEY_A)||IsKeyDown(KEY_LEFT)||PadDown(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
        steer.y+=int(IsKeyDown(KEY_S)||IsKeyDown(KEY_DOWN)||PadDown(GAMEPAD_BUTTON_LEFT_FACE_DOWN))
                -int(IsKeyDown(KEY_W)||IsKeyDown(KEY_UP)||PadDown(GAMEPAD_BUTTON_LEFT_FACE_UP));
        if(IsMouseButtonDown(MOUSE_BUTTON_LEFT))steer=(GetMousePosition()-position)/48.f;
        if(Vector2LengthSqr(steer)>1)steer=Vector2Normalize(steer);
        step(std::min(dt,.05f),steer,IsKeyDown(KEY_SPACE)||PadDown(GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    }

    void orbit() const {
        DrawRectangleGradientV(0,0,1440,810,{4,9,22,255},{11,30,48,255});
        glow({1228,188},670,{29,90,125,255},.22f);
        for(int i=1;i<398;i++) {
            float x=std::fmod(i*791.7f+time*(1+i%4),1440.f);
            float y=std::fmod(i*i*.391f+i*157.33f,810.f);
            DrawCircleV({x,y},i%19==0?1.65f:.92f,Fade(pale,.38f+.22f*sinf(i+time)));
        }
        // A broken crescent of light marks the horizon under the debris field.
        Vector2 planet{1570,1520};
        for(int i=8;i>0;--i)
            DrawRing(planet,1220+(i-1)*6,1220+i*6,182,278,96,Fade({75,169,236,255},.45f/i));
        DrawRing(planet,1215,1220,182,278,96,{87,164,196,255});
        DrawRing(planet,0,1215,182,278,96,{10,27,43,255});
        for(int i=0;i<13;i++)
            DrawRing(planet,1208-i*7,1215-i*7,182,278,96,Fade({43,112,157,255},.8f*expf(-.24f*i)));
        for(int i=0;i<35;i++) {
            float radius=1196-(i*79%386);
            float angle=189+(i*47%79)+time*.16f;
            DrawRing(planet,radius-3-i%6,radius,angle,angle+3+i%16,20,Fade(muted,.055f));
        }
        // Dock assembly, facing into the field from the left.
        Color lamp=collected==3?teal:muted;
        DrawRectangle(0,275,62,302,{34,54,69,255});
        for(int y=288;y<571;y+=25)DrawRectangle(0,y,52,11,dark);
        for(int side:{-1,1}) {
            int y=427+side*102;
            DrawRectangle(0,y-18,171,36,{56,83,98,255});
            DrawRectangle(0,y-17,158,5,{93,124,132,255});
            DrawRectangle(85,y-12,86,16,dark);
            for(int i=0;i<5;i++)DrawRectangle(90+i*16,y-9,6,10,lamp);
            glow({170,float(y)},38,lamp,.4f);
        }
        DrawRing(dock,65,67,0,360,64,Fade(lamp,.55f));
        for(int i=0;i<4;i++) {
            float a=i*90+time*35;
            DrawRing(dock,70,75,a,a+48,18,lamp);
        }
        centre(collected==3?"DOCK HERE":"HANGAR",130,553,17,lamp);
        if(collected==3) {
            glow(dock,92,teal,.26f);
            Vector2 track=dock-position;
            float span=Vector2Length(track);
            for(float d=46+fmodf(time*97,28);d<span-81;d+=28)
                DrawCircleV(position+track*(d/span),2.5f,Fade(teal,.72f));
        }
    }

    void wreck(const Wreck& rock,int id) const {
        float scale=rock.radius/32;
        float angle=time*rock.spin+id*43;
        Vector2 end=rock.p-Vector2Normalize(rock.velocity)*(rock.radius+26);
        DrawLineEx(rock.p,end,3,Fade(red,.27f));
        rlPushMatrix();
        rlTranslatef(rock.p.x,rock.p.y,0);
        rlRotatef(angle,0,0,1);
        rlScalef(scale,scale,1);
        DrawPoly({0,0},7,33,5,{20,26,37,255});
        DrawPolyLinesEx({0,0},7,33,5,2,Fade(red,.68f));
        Color armour=id%2?Color{116,87,78,255}:Color{88,97,112,255};
        DrawRectangle(-24,-19,21,36,armour);
        DrawRectangle(-23,-19,19,4,{175,154,133,255});
        DrawRectangle(-12,1,30,21,ColorBrightness(armour,-.22f));
        DrawRectangle(3,-26,13,25,armour);
        DrawRectangle(16,-11,11,27,ColorBrightness(armour,.14f));
        for(int i=0;i<3;i++)DrawRectangle(-20,-9+6*i,12,3,dark);
        DrawCircle(7,8,11,dark);
        DrawRing({7,8},5,8,0,360,14,red);
        DrawCircle(7,8,3,amber);
        glow({7,8},22,red,.55f);
        rlPopMatrix();
    }

    void cargo(Vector2 p) const {
        glow(p,62,amber,.28f);
        for(int i=0;i<3;i++) {
            float start=time*68+i*120;
            DrawRing(p,35,38,start,start+63,16,amber);
        }
        DrawPoly(p,6,23,30,amber);
        DrawPoly(p,6,19,30,dark);
        DrawPoly(p,6,13,time*55,{255,149,28,255});
        DrawPoly(p,6,8,time*55,{255,241,184,255});
    }

    void drone() const {
        Vector2 forward{cosf(heading),sinf(heading)},right{-forward.y,forward.x};
        float flame=Vector2Length(velocity)*.13f;
        if(collected && target==0) {
            for(auto& rock:debris)if(Vector2Distance(position,rock.p)<165) {
                Vector2 middle=(position+rock.p)*.5f+Vector2{7,11}*sinf(53*time);
                DrawLineEx(position,middle,2,teal);
                DrawLineEx(middle,rock.p,2,teal);
                DrawRing(rock.p,rock.radius+5,rock.radius+7,0,360,28,teal);
            }
        }
        if(collected && target==1 && !shieldSpent)
            DrawPolyLinesEx(position,6,40,time*32,3,amber);
        if(collected && collected<3 && target==2) {
            constexpr Color purple{203,142,255,255};
            for(int i=0;i<6;i++) {
                float a=time*68+i*60;
                DrawRing(position,152,154,a,a+31,16,Fade(purple,.62f));
            }
            for(int i=0;i<3;i++)if(!taken[i] && Vector2Distance(position,cores[i])<154)
                DrawLineEx(cores[i],position,3,purple);
        }
        if(grace>0)DrawRing(position,30,33,0,360,36,Fade(red,.6f+.35f*sinf(23*time)));
        glow(position,49,teal,.27f);
        for(float side:{-1.f,1.f}) {
            Vector2 pod=position+right*side*13;
            auto tip=pod-forward*(15+flame+2*sinf(time*47));
            DrawLineEx(pod,tip,7,teal);
            DrawLineEx(pod,tip,3,WHITE);
            DrawLineEx(pod-forward*11,pod+forward*8,10,muted);
            DrawLineEx(pod-forward*9,pod+forward*5,5,dark);
            DrawLineEx(pod+forward*6,pod+forward*15,6,teal);
            glow(tip,16,teal,.47f);
        }
        DrawPoly(position,6,15,heading*RAD2DEG,pale);
        DrawCircleV(position,10,dark);
        DrawCircleV(position+forward*4,6,teal);
        for(int i=0;i<collected;i++) {
            Vector2 cell=position-forward*20+right*(i-(collected-1)*.5f)*9;
            DrawPoly(cell,6,4,30,amber);
        }
    }

    void draw(bool pad=false) const {
        orbit();
        for(int i=0;i<3;i++)if(!taken[i])cargo(cores[i]);
        for(int i=0;i<int(debris.size());i++)wreck(debris[i],i);
        if(flash>0) {
            float size=42+(.7f-flash)*80;
            DrawRing(lastCore,size-3,size,0,360,56,Fade(amber,flash));
            centre("+1 CORE",int(lastCore.x),int(lastCore.y-35-size*.33f),17,Fade(amber,flash*2));
        }
        drone();
        DrawRectangle(0,0,1440,88,dark);
        DrawRectangle(0,87,1440,1,Fade(muted,.3f));
        DrawArcadeText("SALVAGE  /  EVA",32,14,16,teal);
        DrawArcadeText(systems[target],32,37,30,pale);
        centre(collected<3?"Collect three gold cores":"Return to the hangar",708,18,24,collected<3?amber:teal);
        const char* info=!collected?"Avoid the wreckage  /  First core activates your device":
                         shieldSpent?"Shield spent  /  Avoid further hits":
                         target==2 && collected==3?"Cargo secured":powers[target];
        centre(info,708,50,17,collected?teal:muted);
        for(int i=0;i<3;i++) {
            Vector2 p{1024.f+32*i,44};
            DrawPolyLinesEx(p,6,13,30,2,amber);
            if(i<collected)DrawPoly(p,6,8,30,amber);
        }
        DrawArcadeText("HULL",1151,19,16,muted);
        for(int i=0;i<4;i++)DrawRectangle(1152+i*23,47,18,13,i<hull?(hull>1?teal:red):Color{38,63,76,255});
        float remaining=std::max(0.f,duration-time);
        centre(TextFormat("0:%02d",int(ceilf(remaining))),1350,24,36,remaining<10?red:pale);
        DrawRectangle(0,759,1440,51,dark);
        DrawRectangle(0,757,int(1440*remaining/duration),2,remaining<10?red:teal);
        DrawArcadeText(pad?"Left stick   Steer       A   Boost":"WASD / arrows or hold mouse   Steer       Space   Boost",32,774,18,pale);
        DrawArcadeText(pad?"B   Abort":"Esc   Abort",1290,774,18,muted);
    }
};
} // namespace salvageFlight
