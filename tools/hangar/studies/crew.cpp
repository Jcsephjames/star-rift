// Standalone art study. The deck and the ships are the game's originals.
#include "../deckScene.hpp"
#include "../../fusion/studio.hpp"
#include "flightCrew.hpp"
#include <cstring>
#include <cstdio>

bool shipUnlocked[MAX_SHIPS]{};

namespace {
using namespace crewArt;
constexpr int width=1600,height=900;
constexpr auto paper=rgb(0xf0f3e7), muted=rgb(0x9cbbca), mint=rgb(0x6fe3d2), navy=rgb(0x08151f);
constexpr flightCrew::Member engineer{nullptr,"Deck engineer",crewArt::draw,Engineer,-32,9,0,rgb(0xffce62)};
constexpr const flightCrew::Member& person(int i) {
    return i==Engineer ? engineer : flightCrew::roster[i];
}
struct Posting { const char *ship; int hull; };
constexpr Posting posts[]={{"Iron Caravan",8},{"Jackdaw Ace",11},{"Rivet Sickle",7},{"Cinder Kestrel",0}};

struct Quote { const char *first,*second; };
#define CAPTAIN_CALL(id,key,pace,first,second) constexpr Quote line##id{first,second};
#include "captainCalls.def"
#undef CAPTAIN_CALL
constexpr Quote quotes[]={lineWard,lineVex,lineRusk};

void blit(Texture2D t,float x,float y,float w,float h) {
    DrawTexturePro(t,{0,0,float(t.width),-float(t.height)},{x,y,w,h},{},0,WHITE);
}
void heading(const char* section,const char* scale) {
    for(int i=0;i<3;i++)DrawLineEx({53.f+i*14,70},{66.f+i*14,40},8,mint);
    DrawArcadeText("STAR RIFT",120,34,36,paper);
    const int slash=120+ArcadeWidth("STAR RIFT",36)+24;
    DrawArcadeText("/",slash,34,36,rgb(0x537382));
    DrawArcadeText(section,slash+40,34,36,mint);
    DrawArcadeText(scale,width-54-ArcadeWidth(scale,19),45,19,muted);
    DrawRectangle(50,104,width-100,2,rgb(0x304957));
}

struct Study {
    hangarPreview::DeckScene deck;
    fusion::Fleet fleet;
    RenderTexture2D engineerFace{},sheet=LoadRenderTexture(width,height);
    int selected=-1;

    bool load() {
        if(!sheet.id || !fleet.load())return false;
        SetTextureFilter(sheet.texture,TEXTURE_FILTER_BILINEAR);
        deck.docks.enabled=true;
        deck.showPilots=false; // This study places the selected subject by hand.
        deck.docks.activity=3;
        flightCrew::load();
        for(const auto& who:flightCrew::roster)if(!who.portrait->id)return false;
        engineerFace=LoadRenderTexture(512,512);
        if(!engineerFace.id)return false;
        flightCrew::render(engineer,engineerFace);
        GenTextureMipmaps(&engineerFace.texture);
        SetTextureFilter(engineerFace.texture,TEXTURE_FILTER_TRILINEAR);
        return true;
    }
    ~Study() {
        flightCrew::unload();
        if(engineerFace.id)UnloadRenderTexture(engineerFace);
        UnloadRenderTexture(sheet);deck.unload();fleet.unload();
    }

    static void faceTile(const flightCrew::Member& who,int x,int y,int size) {
        const auto texture=*who.portrait;
        DrawTextureEx(texture,{float(x),float(y)},0,float(size)/texture.width,WHITE);
    }

    void roster() const {
        ClearBackground(navy);
        heading("RADIO ROSTER","IN-GAME PORTRAITS    /    14 CREW");
        constexpr int order[]={0,1,2,3,4,5,12,6,7,8,9,10,11,13};
        static_assert(std::size(order)==std::size(flightCrew::roster));
        for(int n=0;n<int(std::size(order));++n) {
            const int i=order[n],x=50+n%7*217,y=155+n/7*360;
            const auto& who=flightCrew::roster[i];
            faceTile(who,x,y,198);
            DrawRectangle(x,y+198,198,4,who.accent);
            DrawArcadeText(who.name,x,y+222,27,paper);
            const char* role=i<3?"CAPTAIN":i<6?"ADMIRAL":i<12?"WING LEADER":i==12?"FLIGHT DECK":"COMMAND";
            DrawArcadeText(role,x+1,y+263,17,who.accent);
        }
    }

    void lineup(float angle) const {
        ClearBackground(navy);
        DrawRectangleGradientV(0,105,width,514,rgb(0x102332),rgb(0x345365));
        for(int i=0;i<4;i++) {
            int x=227+i*382;
            DrawCircleGradient(x,401,300,Fade(person(i).accent,.077f),Fade(navy,0));
            for(int y=143;y<=592;y+=38) {
                DrawRectangle(x-172,y,((y-143)%114)?6:14,2,Fade(muted,.32f));
            }
        }
        DrawRectangle(0,614,width,3,rgb(0x4c7584));
        DrawRectangleGradientV(0,617,width,143,rgb(0x243d49),navy);
        for(int i=-3;i<=3;i++)
            DrawLineEx({800.f+i*158,617},{800.f+i*286,760},2,Fade(navy,.36f));
        for(int i=0;i<4;i++) {
            int x=227+i*382;
            DrawRectangle(x-46,614,92,3,person(i).accent);
            for(int k=0;k<10;k++)DrawEllipse(x,710,152-7*k,30-1.6f*k,Fade(navy,.16f));
        }
        const Camera3D camera={{0,1.63f,7},{0,.968f,0},{0,1,0},3.36f,CAMERA_ORTHOGRAPHIC};
        BeginMode3D(camera);
        for(int i=0;i<4;i++) {
            const auto& who=person(i);
            at((i-1.5f)*382*camera.fovy/height,0,0);
            who.draw(angle);
            pop();
        }
        EndMode3D();
        heading("FLIGHT CREW","FULL FIGURE    /    64 PX PORTRAIT");
        for(int i=0;i<4;i++) {
            const auto& who=person(i);
            int x=55+i*382;
            DrawRectangle(x,758,343,2,rgb(0x334c59));
            DrawRectangle(x,758,64,3,who.accent);
            if(i==Engineer)blit(engineerFace.texture,x,790,64,64);
            else faceTile(who,x,790,64);
            DrawArcadeText(who.name,x+82,787,30,paper);
            DrawArcadeText(i==Engineer?"GROUND CREW":"CAPTAIN",x+83,827,17,who.accent);
        }
    }

    void radio() const {
        ClearBackground(navy);
        heading("CAPTAINS","PORTRAIT    /    64 PX RADIO");
        for(int i=0;i<3;i++) {
            const auto& who=person(i);
            const int x=59+i*506;
            faceTile(who,x,146,470);
            DrawRectangle(x,616,470,4,who.accent);
            DrawArcadeText(who.name,x,643,36,paper);
            DrawArcadeText(posts[i].ship,x,691,21,who.accent);
            // Use the game's 64-pixel face and the captain's actual two caption lines.
            const int y=755;
            DrawRectangle(x,y,458,82,rgb(0x102434));
            DrawRectangle(x,y,3,82,who.accent);
            faceTile(who,x+10,y+9,64);
            DrawRectangleLines(x+9,y+8,66,66,who.accent);
            DrawArcadeText(TextFormat("Captain %s  /  ENEMY COMMS",who.name),x+86,y+9,14,who.accent);
            DrawArcadeText(quotes[i].first,x+86,y+30,19,paper);
            DrawArcadeText(quotes[i].second,x+86,y+53,19,paper);
            for(int n=0;n<7;++n) {
                const int h=3+int(10*std::abs(sinf(n*2.3f+i)));
                DrawRectangle(x+418+n*4,y+16-h/2,2,h,who.accent);
            }
        }
    }

    void onDeck(int i,float angle,float clock) {
        const auto& who=person(i);
        if(selected!=i) {
            deck.prepare(posts[i].hull,fleet.models);
            deck.instruments.printName(posts[i].ship);
            selected=i;
        }
        const bool right=i==Vex;
        deck.time=hangarPreview::touchdown+(right?12.18f:10.88f)+clock;
        // Leave more space for the Iron Caravan's outer cargo pods.
        Camera3D camera={{-2.34f,.445f,6.8f},{-.856f,.555f,0},{0,1,0},29.2f,CAMERA_PERSPECTIVE};
        if(i==Ward)camera={{-2.35f,.53f,8.21f},{-.88f,.587f,0},{0,1,0},30.8f,CAMERA_PERSPECTIVE};
        if(right)camera={{1.89f,.47f,7.23f},{.635f,.49f,0},{0,1,0},30.9f,CAMERA_PERSPECTIVE};
        const float depth=right?2.22f:i==Ward?2.29f:2.36f, fraction=right?.823f:.19f;
        const Vector3 front=Vector3Normalize(camera.target-camera.position);
        const Vector3 side=Vector3Normalize(Vector3CrossProduct(front,camera.up));
        auto feet=camera.position+front*depth+side*((fraction-.5f)*2*depth*tanf(camera.fovy*DEG2RAD/2)*16/9);
        feet.y=.006f;
        const float turn=atan2f(camera.position.x-feet.x,camera.position.z-feet.z)*RAD2DEG;
        deck.render(false,[&](Matrix,Vector3,Vector3){
            at(feet.x,feet.y,feet.z,0,0,turn+(right?-22:25)+angle);
            rlScalef(.36f,.36f,.36f);
            for(int j=0;j<9;j++){
                float r=.66f-j*.034f;
                DrawCylinder({0,.002f+j*.001f,.019f},r,r,.001f,24,Fade(BLACK,.086f));
            }
            crewArt::draw(i,(right?7.f:-9.f)+3*sinf(clock*1.25f),who.lean);
            pop();return false;
        },{.18f,0,.38f,0},&camera);
    }
    void plate(int page,float angle) const {
        BeginTextureMode(sheet);
        if(page==0)lineup(angle);else if(page==1)radio();else roster();
        EndTextureMode();
    }
    bool capture(const char* output) {
        const char* names[]={"flight-crew","radio","roster","ward-on-deck","vex-on-deck"};
        for(int page=0;page<int(std::size(names));++page) {
            BeginDrawing();
            Image frame{};
            if(page<3) {
                plate(page,0);
                frame=LoadImageFromTexture(sheet.texture);
                ImageFlipVertical(&frame);
            } else {
                onDeck(page-3,0,0);
                rlDrawRenderBatchActive();
                frame=LoadImageFromScreen();
            }
            EndDrawing();
            bool saved=frame.data && ExportImage(frame,TextFormat("%s/%s.png",output,names[page]));
            UnloadImage(frame);
            if(!saved)return false;
        }
        return true;
    }

    void browse() {
        int page=0,person=0;
        float angle=0,clock=0;
        while(!WindowShouldClose()) {
            if(IsKeyPressed(KEY_TAB)||IsKeyPressed(KEY_SPACE)) {
                page=(page+1)%4;angle=clock=0;
            }
            const int step=IsKeyPressed(KEY_RIGHT)-IsKeyPressed(KEY_LEFT);
            if(step) {person=(person+step+4)%4;page=3;angle=clock=0;}
            if(IsKeyPressed(KEY_R))angle=clock=0;
            if(IsMouseButtonDown(MOUSE_LEFT_BUTTON))angle+=GetMouseDelta().x*.45f;
            if(page==3)clock+=std::min(.05f,GetFrameTime());
            BeginDrawing();
            if(page==3)onDeck(person,angle,clock);
            else {
                plate(page,angle);
                ClearBackground(navy);
                blit(sheet.texture,0,0,GetScreenWidth(),GetScreenHeight());
            }
            const char* help=page==1?"TAB  Radio roster     /     ESC  Close":
                 page==2?"TAB  View hangar     /     ESC  Close":
                 page==0?"DRAG  Rotate     /     TAB  View portraits     /     ESC  Close":
                         "LEFT / RIGHT  Crew     /     DRAG  Rotate     /     TAB  Lineup     /     ESC  Close";
            BeginMode2D({{},{},0,GetScreenWidth()/float(width)});
            DrawRectangle(0,height-34,width,34,Fade(navy,.88f));
            DrawArcadeText(help,(width-ArcadeWidth(help,18))/2,height-27,18,muted);
            EndMode2D();
            EndDrawing();
        }
    }
};
} // namespace

int main(int argc,char** argv) {
    const bool capture=argc==3 && !std::strcmp(argv[1],"--capture");
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_MSAA_4X_HINT|(capture?FLAG_WINDOW_HIDDEN:0));
    InitWindow(capture?960:1280,capture?540:720,"Star Rift  /  Flight crew");
    if(!IsWindowReady())return 1;
    LoadArcadeFont();
    SetTargetFPS(capture?0:60);
    bool ok;
    {
        Study demo;
        ok=demo.load();
        if(ok && capture)ok=demo.capture(argv[2]);
        else if(ok)demo.browse();
    }
    UnloadArcadeFont();CloseWindow();
    return ok?0:1;
}
