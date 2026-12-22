#include "bridge.hpp"
#include "starRift.hpp"
#include "flightDeck.hpp"
#include "globals.hpp"
#include "campaignStyle.hpp"
#include "campaignCrew.hpp"
#include "arcadeInput.hpp"
#include <rlgl.h>
#include <cmath>
#include <cstdint>

namespace campaign {
namespace {
// Value noise evaluated once at half the UI resolution. Keep the original texels visible through the bridge glass.
float hash(int x,int y) {
    uint32_t k=uint32_t(x)*374761393u+uint32_t(y)*668265263u;
    k=(k^(k>>13))*1274126177u;
    return float((k^(k>>16)) & 65535)/65535.f;
}
float noise(float x,float y) {
    int i=int(floorf(x)), j=int(floorf(y));
    float u=x-i, v=y-j;
    u=u*u*(3-2*u); v=v*v*(3-2*v);
    return (1-v)*((1-u)*hash(i,j)+u*hash(i+1,j)) + v*((1-u)*hash(i,j+1)+u*hash(i+1,j+1));
}
float clouds(float x,float y) {
    return noise(x,y)*.46f+noise(x*2.1f,y*2.1f)*.27f+noise(x*5,y*5)*.16f+
           noise(x*12,y*12)*.08f+noise(x*28,y*28)*.03f;
}
Color mix(Color a,Color b,float f) {return ColorLerp(a,b,std::clamp(f,0.f,1.f));}
Texture2D makeSky() {
    Image im=GenImageColor(720,405,BLACK);
    if (!im.data) return {};
    auto pixels=static_cast<Color*>(im.data);
    for(int y=0;y<405;y++) for(int x=0;x<720;x++) {
        const float n=clouds(.011f*x,.019f*y+6), dust=hash(x,y);
        Color col=mix({3,7,16,255},{33,49,85,255},(n-.21f)*.98f);
        const float gas=clouds(.016f*x,.035f*y+.014f*x+1);
        col=mix(col,{61,53,114,255},std::max(0.f,gas-.48f)*1.5f);
        if (dust>.994f) col=mix(col,{213,236,255,255},.23f+.75f*hash(y,x));
        // Orbital horizon. Compress cloud bands toward the lit edge.
        float dx=x-34.f,dy=y-840.f;
        float depth=719.f-std::sqrt(dx*dx+dy*dy);
        if(depth>=-15) {
            if(depth<0) col=mix(col,{81,180,250,255},std::pow(1+depth/15,3.f));
            else {
                float h=std::sqrt(depth)*.61f;
                float world=clouds(x*.016f,h+2*n);
                float weather=clouds(x*.018f+9,h*1.38f+world*2);
                Color ocean=mix({15,48,87,255},{27,118,155,255},world*2-.3f);
                if(world>.54f) ocean=mix({40,109,120,255},{130,156,135,255},(world-.54f)*4);
                col=mix(ocean,{177,211,218,255},(weather-.49f)*6);
                col=mix(col,{5,17,41,255},depth*.005f+x*.00045f);
                col=mix(col,{90,196,239,255},1-depth/22);
                if(depth<2.4f) col={189,240,250,255};
            }
        }
        pixels[y*720+x]=col;
    }
    Texture2D texture=LoadTextureFromImage(im);
    UnloadImage(im);
    return texture;
}

// Explicit face values give the equipment hard, readable edges even without lights.
void box(float x,float y,float z,float w,float h,float d,Color front) {
    float l=x-w/2,r=x+w/2,b=y-h/2,t=y+h/2,n=z+d/2,f=z-d/2;
    auto face=[](Color c, Vector3 a,Vector3 b,Vector3 d,Vector3 e) {
        rlColor4ub(c.r,c.g,c.b,255);
        for(Vector3 p:{a,b,d,e}) rlVertex3f(p.x,p.y,p.z);
    };
    const Color top=mix(front,{184,209,222,255},.21f);
    const Color side=mix(front,{3,10,17,255},.37f);
    rlBegin(RL_QUADS);
    face(front,{l,b,n},{r,b,n},{r,t,n},{l,t,n});
    face(front,{r,b,f},{l,b,f},{l,t,f},{r,t,f});
    face(top,{l,t,n},{r,t,n},{r,t,f},{l,t,f});
    face(side,{l,b,f},{r,b,f},{r,b,n},{l,b,n});
    face(side,{r,b,n},{r,b,f},{r,t,f},{r,t,n});
    face(side,{l,b,f},{l,b,n},{l,t,n},{l,t,f});
    rlEnd();
}
constexpr Color seam{10,17,24,255}, plate{40,55,66,255}, edge{77,99,108,255}, warm{244,212,148,255};
void girder(float x,float y,float z,float width,float height,float angle,Color accent) {
    rlPushMatrix();
    rlTranslatef(x,y,z);rlRotatef(angle,0,0,1);
    box(0,0,0,width,height,.52f,seam);
    box(0,0,.27f,width*.66f,height,.12f,plate);
    box(width*.32f,0,.34f,.035f,height,.04f,edge);
    for(float end:{-1.f,1.f}) {
        box(0,end*height*.4f,.36f,width*1.27f,.53f,.19f,seam);
        box(0,end*height*.4f,.48f,width*.64f,.07f,.04f,accent);
    }
    rlPopMatrix();
}

void console(float x,float z,float yaw,Color accent,float time,int index) {
    rlPushMatrix();
    rlTranslatef(x,0,z);
    rlRotatef(yaw,0,1,0);
    box(0,.68f,0,2.33f,1.32f,.86f,plate);
    box(0,1.45f,0,2.63f,.29f,1.28f,seam);
    box(0,1.36f,.66f,2.35f,.04f,.06f,accent);
    box(0,.78f,.451f,1.79f,.73f,.06f,seam);
    for(int i=0;i<8;++i) box(-.72f+i*.2f,.76f,.5f,.115f,.54f,.06f,plate);
    rlTranslatef(0,1.7f,-.12f);
    rlRotatef(-27,1,0,0);
    box(0,0,0,2.57f,.86f,.27f,plate);
    box(0,0,.151f,2.45f,.74f,.05f,seam);
    const auto low=mix(seam,accent,.28f);
    for(int i=0;i<3;++i) {
        float x0=-.72f+i*.72f;
        box(x0,.05f,.18f,.66f,.48f,.04f,low);
        box(x0,.05f,.204f,.62f,.44f,.018f,{11,28,35,255});
        if((i+index)%3==0) {
            for(int k=0;k<11;++k) {
                float h=.08f+.22f*std::abs(sinf(time*.7f+k*1.8f));
                box(x0-.24f+k*.048f,h/2-.124f,.223f,.031f,h,.01f,k>7 ? warm : accent);
            }
        } else if ((i+index)%3==1) {
            for(int j=0;j<6;++j)
                box(x0-.228f+.24f*hash(j,6),.196f-j*.053f,.22f,.48f*hash(j,6),.024f,.01f,j==0?warm:accent);
        } else {
            box(x0,.06f,.22f,.5f,.012f,.01f,low);
            box(x0,.06f,.22f,.013f,.32f,.01f,low);
            for(int j=0;j<16;++j) {
                float a=j*PI/8;
                box(x0+.151f*cosf(a),.06f+.151f*sinf(a),.226f,.029f,.029f,.01f,accent);
            }
            box(x0+.07f*sinf(time),.12f,.23f,.061f,.044f,.01f,warm);
        }
        for(int j=0;j<7;++j) box(x0-.246f+j*.081f,-.264f,.19f,.059f,.053f,.03f,
            (int(time*3)+i+j+index)%7==0 ? warm : j<2 ? accent : edge);
    }
    rlPopMatrix();
}

// The two consoles behind the commander both manage the fleet.
constexpr int rearStations[]{missionsStation,fleetStation,fleetStation,researchStation,commanderStation};

void interior(const FactionStyle& style,int selected,float t) {
    const Color accent=style.accent;
    const Color metal=style.metal;
    // Structural frame around three uninterrupted panes; thinner window gaskets inside.
    box(0,-.21f,-2,26,.42f,18,metal);
    box(0,.62f,-6.4f,26,1.46f,.88f,plate);
    box(0,1.32f,-6.1f,26,.16f,.88f,seam);
    box(0,1.43f,-6.01f,26,.035f,.21f,accent);
    box(0,7.91f,-6.5f,26,2.f,1.72f,seam);
    box(0,6.94f,-6.1f,26,.123f,.47f,edge);
    for(int side:{-1,1}) {
        girder(5.87f*side,4.13f,-6.1f,.35f,6.44f,-side*14.f,accent);
        girder(9.38f*side,4.13f,-6.1f,.98f,7.9f,side*28.f,accent);
        box(8.5f*side,6.36f,-5.6f,2.1f,1.6f,1.05f,metal);
        // Recessed, louvred hatches cap both ends of the viewport.
        box(8.5f*side,6.36f,-5.055f,1.82f,1.31f,.04f,seam);
        for (int j=0;j<5;++j) box(8.5f*side,6.81f-.17f*j,-5.016f,1.6f,.112f,.055f,plate);
        for (int j=0;j<4;++j) box((7.9f+j*.195f)*side,5.88f,-5.f,.125f,.049f,.064f,j ? edge : accent);
        for(int k=0;k<4;++k) {
            float x=side*(1.31f+2.66f*k);
            box(x,6.79f,-5.8f,2.62f,.24f,.63f,metal);
            box(x,6.72f,-5.44f,2.22f,.057f,.055f,k==1?warm:edge);
            box(x,.85f,-5.91f,2.47f,.65f,.24f,metal);
            box(x,.85f,-5.769f,2.18f,.38f,.047f,seam);
            box(x,1.08f,-5.69f,.62f,.044f,.12f,warm);
        }
        for(int k=0;k<4;++k) {
            float x=side*(1.5f+2.f*k);
            box(x,.014f,-2.f,.025f,.02f,8.f,edge);
            box(x,.074f,-2.52f,.77f,.052f,.062f,accent);
        }
        for(int k=0;k<5;++k) {
            box(side*2.28f,.08f,.35f+k*.41f,.24f,.039f,.13f,warm);
            box(side*2.5f,.376f,k*.51f,.073f,.76f,.074f,edge);
        }
        // Railing beside the central viewing platform.
        box(side*2.5f,.776f,1.02f,.11f,.13f,2.25f,seam);
        box(side*2.5f,.86f,1.02f,.064f,.04f,2.25f,warm);
        box(side*2.5f,.4f,1.02f,.049f,.047f,2.25f,edge);
    }
    for(int k=0;k<int(std::size(rearStations));k++) {
        const float x=(k-2)*2.66f;
        console(x,-2.45f+std::abs(x)*.38f,-x*6,rearStations[k]==selected ? accent : mix(edge,ice,.46f),t,k);
    }
    // The right foreground console is the Market. Commander stays on the rear bank.
    for(int side:{-1,1}) {
        const bool active=selected==(side<0 ? missionsStation : marketStation);
        console(side*4.34f,2.1f,-side*32,active ? accent : mix(edge,ice,.46f),t,side+2);
    }
}
constexpr int panelY=636;
constexpr Rectangle stationPanel(int i) {
    return i==missionsStation ? Rectangle{34,panelY,364,94} :
                                Rectangle{408.f+(i-1)*252,panelY,242,94};
}
void symbol(int i,int x,int y,Color c) {
    if(i==missionsStation) {
        DrawRing({float(x),float(y)},16,19,0,360,24,c);
        DrawLineEx({float(x-10),float(y+10)},{float(x+13),float(y-13)},3,c);
        DrawRectangle(x+1,y-13,12,3,c);DrawRectangle(x+10,y-13,3,12,c);
    } else if(i==fleetStation) {
        for(int j : {-1,0,1}) {
            float px=x+j*13, py=y+std::abs(j)*12;
            DrawTriangle({px,py-15},{px-7,py+4},{px+7,py+4},c);
        }
    } else if(i==marketStation) {
        for(int s : {-1,1}) {
            const Vector2 tip{float(x+16*s),float(y-7*s)};
            DrawLineEx({float(x-16*s),tip.y},tip,3,c);
            for(int dy : {-8,8}) DrawLineEx(tip,{tip.x-8*s,tip.y+dy},3,c);
        }
    } else if (i==researchStation) {
        for (int s : {-1,1}) {
            DrawLineEx({float(x),float(y-11)},{float(x+13*s),float(y+10)},3,c);
            DrawPoly({float(x+13*s),float(y+10)},6,6,30,c);
        }
        DrawPoly({float(x),float(y-11)},6,7,30,c);
    } else if (i==commanderStation) {
        for(int k=-1;k<=1;++k) {
            float py=y+k*10.f;
            DrawLineEx({float(x-15),py+4},{float(x),py-4},4,c);
            DrawLineEx({float(x),py-4},{float(x+15),py+4},4,c);
        }
    }
}

const char* missionStatus(const Profile& p) {
    if(p.map.won()) return "Campaign won";
    if(p.assaultReady()) return "Final assault ready";
    if(!p.sorties) return "Start with a rescue";
    const int held=p.map.count(Side::Friendly);
    if(held) return TextFormat("%d region%s held",held,held==1 ? "" : "s");
    // A captured site matters long before the player secures a whole region.
    int best=p.home;
    for(int r=0;r<regionCount;++r)
        if(p.map.regions[r].count(Side::Friendly)>p.map.regions[best].count(Side::Friendly)) best=r;
    const int sites=p.map.regions[best].count(Side::Friendly);
    return sites ? TextFormat("%d/%d areas in %s",sites,majority,regionNames[best]) : "Choose a mission";
}
}

void Bridge::loadPilotPortraits() {
    constexpr int size=96;
    for(int i=0;i<playableFactionCount;++i) {
        const auto faction=static_cast<Faction>(i);
        const auto& style=styleFor(faction);
        for(int pilot=0;pilot<pilotCount;++pilot) {
            auto& target=portraits[i][pilot];
            if(target.id) continue;
            target=LoadRenderTexture(size,size);
            if(!target.id) continue;
            SetTextureFilter(target.texture,TEXTURE_FILTER_BILINEAR);

            // The same model is also shown full-size in the barracks.
            const Camera3D camera{{.78f,1.94f,3},{0,1.77f,0},{0,1,0},.95f,CAMERA_ORTHOGRAPHIC};
            BeginTextureMode(target);
            ClearBackground(seam);
            DrawRectangleGradientV(0,0,size,size,mix(seam,style.metal,.7f),mix(seam,style.trim,.74f));
            BeginMode3D(camera);
            crew::draw(faction,false,pilot,0);
            EndMode3D();
            EndTextureMode();
        }
    }
}

Texture2D Bridge::pilotPortrait(Faction faction,int pilot) const {
    const int i=static_cast<int>(faction);
    if(i<0 || i>=playableFactionCount || pilot<0 || pilot>=pilotCount) return {};
    return portraits[i][pilot].texture;
}

void Bridge::unload() {
    if(sky.id) UnloadTexture(sky);
    sky={};
    for(auto& crew:portraits) for(auto& target:crew) {
        if(target.id) UnloadRenderTexture(target);
        target={};
    }
}

void Bridge::drawSky(const StarRift& rift) {
    if(!sky.id) sky=makeSky();
    BeginMode2D({{}, {}, 0.f, uiScale});
    if(sky.id) DrawTextureEx(sky,{0,0},0,2,WHITE);
    rift.drawTear({852,282},float(GetTime()),.67f);
    EndMode2D();
}

void Bridge::draw(FlightDeck& deck,const Profile& p,bool portrait,int selected,const StarRift& rift,int pilot) {
    const auto& style=styleFor(p.faction);
    const float t=float(GetTime());
    drawSky(rift);
    Camera3D camera{{.042f*sinf(t*.31f),2.8f,7},{0,2.8f,-8},{0,1,0},48,CAMERA_PERSPECTIVE};
    const auto wings=p.escorts();
    BeginMode3D(camera);
    for(int i=0;i<int(wings.size());++i) {
        const Model& escort=deck.GetPlayableHull(craftFor(p.faction,wings[i].craft).id);
        if(!escort.meshCount) continue;
        // Stagger the formation across the window to the left of the rift.
        const float lane=i%2 ? 1.f : -float(i/2);
        const Vector3 pos{-5.56f+3.6f*lane+.7f*sinf(t*.21f),6.92f-2.f*lane+.15f*sinf(t*.5f+i),-17.f-3.f*i};
        DrawModelEx(escort,pos,{0,1,0},-55+4*sinf(t*.17f+i),
                    {.74f,.74f,.74f},{193,210,235,255});
    }
    interior(style,selected,t);
    rlPushMatrix();
    if(pilot>=0) {
        rlTranslatef(1.13f,.7f,3.98f);rlRotatef(-32,0,1,0);
        rlScalef(1.36f,1.36f,1.36f);
    } else if(portrait) {
        // Show the entire uniform above the commander's menu footer.
        rlTranslatef(1.47f,1.37f,2.33f);rlRotatef(-38,0,1,0);
        DrawCylinderEx({0,-.5f,0},{0,-.06f,0},.80f,.80f,12,plate);
        DrawCylinderEx({0,-.06f,0},{0,-.04f,0},.81f,.81f,12,style.accent);
        DrawCylinderEx({0,-.04f,0},{0,0,0},.80f,.78f,12,seam);
        rlScalef(1.27f,1.27f,1.27f);
    } else {
        rlTranslatef(-1.37f,.56f,3.27f);rlRotatef(151,0,1,0);
        rlScalef(1.36f,1.36f,1.36f);
    }
    crew::draw(p.faction,p.female,pilot,t);
    rlPopMatrix();
    EndMode3D();
}

int bridgeAt(Vector2 point) {
    for(int i=0;i<stationCount;++i) if(CheckCollisionPointRec(point,stationPanel(i))) return i;
    if(CheckCollisionPointRec(point,{644,150,480,257})) return missionsStation;
    // Projected console banks. Leave the commander's silhouette clear.
    if(CheckCollisionPointRec(point,{1250,515,190,panelY-515})) return marketStation;
    if(point.y>=468 && point.y<590) {
        if(point.x<243) return rearStations[0];
        if(point.x>=525 && point.x<590) return rearStations[1];
        if(point.x>=590 && point.x<850) return rearStations[2];
        if(point.x>=850 && point.x<1197) return rearStations[3];
        if(point.x>=1197) return rearStations[4];
    }
    return -1;
}

void drawBridgeControls(const Profile& p,int station,int /*slot*/) {
    const auto& style=styleFor(p.faction);
    const Color accent=style.accent;
    DrawRectangle(0,0,1440,58,ink);
    DrawRectangle(0,57,1440,1,steel);
    if(style.emblem==Emblem::Claws) drawClaws(48,29,22,accent);
    else if(style.emblem==Emblem::Stacks) {
        for(int i=-1;i<2;i++) DrawRectangle(46+i*9,i?24:15,6,i?12:21,accent);
        DrawRectangle(37,38,24,3,accent);
    } else cross(48,29,13,accent);
    label(TextToUpper(style.name),78,18,21,accent);
    DrawRectangle(284,16,1,26,steel);
    label("BRIDGE",308,20,17,paper);
    label(TextFormat("Round %d",p.map.rounds+1),418,20,17,muted);
    int balanceX=1406;
    auto balance=[&](const char* unit,int amount,Color color) {
        if(!amount) return;
        const int size=amount>=1000000 ? 15 : 18;
        const auto text=TextFormat("%d %s",amount,unit);
        right(text,balanceX,28-size/2,size,color);
        balanceX-=ArcadeWidth(text,size)+38;
    };
    balance("VEILSTONE",p.stone,ice);
    balance("AETHER",p.aether,violet);
    balance("SCRAP",p.scrap,amber);
    balance("CR",p.credits,paper);
    const auto hunt=raiderHuntButton;
    const auto raider=styleFor(Faction::Outcasts).accent;
    const bool hover=CheckCollisionPointRec({GetMouseX()/uiScale,GetMouseY()/uiScale},hunt);
    DrawRectangleRec(hunt,hover ? raider : dark);
    DrawRectangle(hunt.x,hunt.y,4,hunt.height,raider);
    drawClaws(hunt.x+36,hunt.y+42,25,hover ? ink : raider);
    label("ARCADE CONTRACT",hunt.x+67,hunt.y+15,14,hover ? ink : raider);
    label("Raider Hunt",hunt.x+66,hunt.y+39,21,hover ? ink : paper);
    DrawRectangle(hunt.x+219,hunt.y+27,37,30,hover ? ink : steel);
    centre(ArcadePad()>=0 ? PAD_R_TEXT : "H",hunt.x+237,hunt.y+34,16,paper);
    if(station==missionsStation) {
        DrawLineEx({882,305},{958,345},2,violet);
        DrawCircle(882,305,4,violet);
        DrawRectangle(957,328,164,34,ink);
        centre(TextToUpper(regionNames[p.home]),1039,337,15,violet);
    }
    DrawRectangleGradientV(0,536,1440,210,BLANK,ink);
    int ships=0;
    bool uncrewed=false;
    for(const auto& bay:p.berths) if(bay.craft!=vacant) {
        ++ships;
        if(bay.pilot==vacant) uncrewed=true;
    }
    const bool missing=p.missingPilot()!=vacant;
    const char* fleet=missing ? "Pilot missing" : uncrewed ? "Pilot needed" :
                      ships==1 ? "Flying solo" : "Squadron ready";
    const bool allResearched=p.allResearched();
    const char* names[]={"Missions","Fleet","Research","Market","Commander"};
    const char* detail[]={missionStatus(p),fleet,allResearched ? "All complete" :
                          p.sorties ? "Start for free" : "View projects",
                          "Gear & trade","Service record"};
    static_assert(std::size(names)==stationCount && std::size(detail)==stationCount);
    for (int i=0;i<stationCount;i++) {
        const auto panel=stationPanel(i);
        const int x=int(panel.x);
        const bool active=station==i, primary=i==missionsStation;
        const Color fg=active ? ink : paper;
        const bool alert=i==fleetStation && (missing || uncrewed);
        const int textX=x+(primary ? 74 : 63);
        DrawRectangleRec(panel,active ? accent : Color{13,25,31,247});
        DrawRectangle(x,panelY,int(panel.width),3,active ? paper : primary ? accent : steel);
        symbol(i,x+(primary ? 39 : 32),panelY+47,active ? ink : accent);
        if(i==researchStation && validTech(p.project)) {
            const int left=p.researchRounds(p.project);
            label(names[i],textX,panelY+10,21,fg);
            label(techName(p.project,p.faction),textX,panelY+37,16,active ? ink : accent);
            label(TextFormat("%d round%s left",left,left==1 ? "" : "s"),textX,panelY+60,15,active ? ink : muted);
            bar(x,panelY+90,int(panel.width),4,1.f-float(p.researchRemaining)/researchDuration(p.project),
                active ? ink : accent);
            continue;
        }
        label(names[i],textX,panelY+(primary ? 15 : 19),primary ? 26 : 21,fg);
        const bool ready=i==researchStation && p.sorties && !allResearched;
        label(detail[i],textX,panelY+55,16,active ? ink : ready ? accent : alert ? amber : muted);
        if(primary) {
            const float tip=panel.x+panel.width-24;
            for(int dy:{-9,9}) DrawLineEx({tip-9,panel.y+47+dy},{tip,panel.y+47},3,active ? ink : accent);
        }
    }
}
}
