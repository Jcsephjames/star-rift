// Standalone Open Deck studies. The Arcade profile is only ever read.
#define HANGAR_DESIGN_PREVIEW
#include "../../fusion/studio.hpp"
#include "careerArt.hpp"
#include "salvageFlight.hpp"
#include "../sound.hpp"
#include "saveData.hpp"
#include "audio.hpp"
#include <cstring>
#include <fstream>
#include <vector>

void PlaySfx(SfxId) {}

namespace careerDeck {
constexpr Color night{5,15,26,255}, border{48,74,89,255};
constexpr const char* profilePath="build/arcade-preview/open-deck.txt";
constexpr int milestones[]={-1,0,1,10,20,30};
constexpr int flagModels[]={MAX_SHIPS,MAX_SHIPS+1,12};

int wrap(int x,int n) {return (x+n)%n;}
bool available(int id,int mask) {return id<3 || (mask & (1<<(id-3)));}

Choices readChoices(const char* path) {
    Choices c;
    c.hull=starshipType;
    Choices next;
    std::ifstream in(path);
    if(in>>next.hull>>next.orbit>>next.banner>>next.light>>next.trophy>>next.wing>>next.recovered
       && next.hull>=0 && next.hull<MAX_SHIPS && next.orbit>=0 && next.orbit<3
       && next.banner>=0 && next.banner<3 && next.light>=0 && next.light<(next.recovered==7?6:5)
       && next.trophy>=0 && next.trophy<6 && next.wing>=0 && next.wing<MAX_SHIPS
       && next.recovered>=0 && next.recovered<8 && available(next.trophy,next.recovered)) c=next;
    if(c.hull<0 || c.hull>=MAX_SHIPS || !IsShipUnlocked(c.hull))c.hull=0;
    return c;
}
bool writeChoices(const char* path,const Choices& c) {
    const std::string temp=std::string(path)+".tmp";
    std::ofstream out(temp);
    out<<c.hull<<' '<<c.orbit<<' '<<c.banner<<' '<<c.light<<' '<<c.trophy<<' '<<c.wing<<' '<<c.recovered<<'\n';
    out.close();
    return out && std::rename(temp.c_str(),path)==0;
}

struct Audio {
    Soundtrack music;
    enum Cue { Move, Confirm, Pickup, Hit, Success, Loss };
    Sound sounds[6]{};
    void load() {
        music.load();
        if(!IsAudioDeviceReady())return;
        const char* files[]={"menu_navigate","menu_confirm","scrap_pickup","player_hit","upgrade_select","game_over"};
        for(int i=0;i<6;i++) {
            sounds[i]=LoadSound(TextFormat("assets/audio/%s.wav",files[i]));
            if(IsSoundValid(sounds[i]))SetSoundVolume(sounds[i],masterVolume*sfxVolume*.74f);
        }
    }
    void play(Cue cue) {
        if(IsSoundValid(sounds[cue]))PlaySound(sounds[cue]);
    }
    void unload() {
        for(auto sound:sounds)if(IsSoundValid(sound))UnloadSound(sound);
        music.unload();
    }
};

struct Layout {
    float scale=1;
    Vector2 offset{};
    void update() {
        scale=std::min(GetScreenWidth()/1440.f,GetScreenHeight()/810.f);
        offset={roundf((GetScreenWidth()-1440*scale)*.5f),roundf((GetScreenHeight()-810*scale)*.5f)};
        SetMouseOffset(-int(offset.x),-int(offset.y));
        SetMouseScale(1/scale,1/scale);
    }
    Camera2D camera() const {return {offset,{},0,scale};}
};
constexpr Rectangle modeTabs[]={{28,14,185,50},{218,14,206,50}};
constexpr Rectangle counter{1143,14,267,50};
constexpr Rectangle action{1168,680,244,75};
Rectangle item(int i,bool salvage) {
    return {28.f+i*(salvage?379.f:189.5f),680,salvage?368.f:179.f,75};
}
bool over(Rectangle r) {return CheckCollisionPointRec(GetMousePosition(),r);}
bool tapped(Rectangle r) {return IsMouseButtonPressed(MOUSE_BUTTON_LEFT)&&over(r);}
void bar(Rectangle r,Color fill,Color line) {
    DrawRectangleRec(r,fill);
    DrawRectangleLinesEx(r,1,line);
}
void fitted(const char* label,int x,int y,int width,int size,Color tint) {
    while(ArcadeWidth(label,size)>width && size>11)--size;
    centred(label,x,y-size/2,size,tint);
}

struct Study {
    fusion::Fleet fleet;
    DeckScene deck;
    cosmox::CoatedHull coating;
    DisplayModel models[MAX_SHIPS+2];
    RenderTexture pennant=LoadRenderTexture(320,640);
    Audio audio;
    Layout layout;
    Choices c;
    salvageFlight::Sortie sortie;
    std::vector<int> owned;
    int selection=0, milestone=0, target=0, logIndex=-1;
    bool salvage=false, flying=false, hidden=false, leave=false, preview=false, repair=false;
    bool dragging=false, saveFailed=false, pad=false, focused=true;
    Vector2 press{};
    int hover=-1;
    float mouseIdle=10;
    float clock=17.65f, messageTime=0;
    std::string message;
    Color messageColor=mint;
    int wins() const {return milestone?milestones[milestone]:riftVictories;}
    int count() const {return (c.recovered&1)+((c.recovered>>1)&1)+((c.recovered>>2)&1);}
    Color illumination() const {
        if(c.light<5)return lamps[c.light];
        const float phase=fmodf(clock*.24f,3.f);
        int index=int(phase);
        return ColorLerp(cores[index],cores[(index+1)%3],ramp(0,1,phase-index));
    }
    Color accent() const {return salvage?cores[target]:illumination();}
    int escort(int index) const {
        const int n=int(owned.size());
        if(n<2+index)return -1;
        int offset=c.wing;
        for(int i=0;i<n;i++) {
            const int id=owned[(offset+i)%n];
            if(id!=c.hull && index--==0)return id;
        }
        return -1;
    }
    const char* name() const {
        auto& nick=arcadeCosmox::nickname(c.hull);
        return nick.empty()?fusion::mountsFor(c.hull).name:nick.c_str();
    }
    void rebuild() {
        embroider(pennant,c.banner,wins());
        displayStats(deck.instruments.display,wins(),GetBestRiftRound(),GetBestRiftScore(),illumination());
    }
    void prepare() {
        deck.prepare(c.hull,fleet.models);
        deck.instruments.printName(name());
        if(auto* look=arcadeCosmox::equipped(c.hull)) {
            coating.prepare(c.hull,fleet.models[c.hull]);
            deck.livery.engine(cosmox::engineColor(*look),false,mint);
        }
    }
    bool load(bool second,bool capture) {
        salvage=second;
        preview=capture;
        if(!fleet.load())return false;
        for(int i=0;i<MAX_SHIPS;i++) {
            models[i].fit(fleet.models[i]);
            if(IsShipUnlocked(i))owned.push_back(i);
        }
        if(owned.empty())owned.push_back(0);
        for(int i=0;i<2;i++) {
            auto model=LoadModel(i?"assets/flight-deck/last-light.glb":"assets/flight-deck/furnace.glb");
            if(!IsModelValid(model))return false;
            models[MAX_SHIPS+i].fit(model);
        }
        if(!preview) {
            c=readChoices(profilePath);
            audio.load();
        }
        while(target<2 && available(3+target,c.recovered))target++;
        deck.docks.enabled=true;
        deck.time=clock;
        prepare();
        rebuild();
        return true;
    }
    void unload() {
        if(!preview)audio.unload();
        UnloadRenderTexture(pennant);
        coating.unloadShader();
        deck.unload();
        for(int i=MAX_SHIPS;i<MAX_SHIPS+2;i++) {
            auto m=models[i].model;
            if(!m.meshCount)continue;
            auto atlas=m.materials[0].maps[MATERIAL_MAP_ALBEDO].texture;
            if(atlas.id!=rlGetTextureIdDefault())UnloadTexture(atlas);
            UnloadModel(m);
        }
        fleet.unload();
    }
    void notify(std::string text,Color colour,float seconds=3.f) {
        message=text;messageColor=colour;messageTime=seconds;
    }
    void save() {
        if(preview)return;
        // A second launcher may have earned a relic while this window was open.
        c.recovered|=readChoices(profilePath).recovered;
        saveFailed=!writeChoices(profilePath,c);
    }
    void change(int step) {
        audio.play(Audio::Move);
        const int n=int(owned.size());
        switch(selection) {
        case 0: {
            auto pos=std::find(owned.begin(),owned.end(),c.hull)-owned.begin();
            c.hull=owned[wrap(int(pos)+step,n)];
            prepare();
            break;
        }
        case 1:c.orbit=wrap(c.orbit+step,3);break;
        case 2:c.banner=wrap(c.banner+step,3);
            if(!wins()) {milestone=2;notify("First win preview  /  Faction colours raised",gold);}
            rebuild();break;
        case 3:c.light=wrap(c.light+step,c.recovered==7?6:5);rebuild();break;
        case 4:
            do {c.trophy=wrap(c.trophy+step,6);}while(!available(c.trophy,c.recovered));
            break;
        case 5: {
            const int previous=escort(0);
            for(int i=0;i<n;i++) {
                c.wing=wrap(c.wing+step,n);
                if(owned[c.wing]!=c.hull && escort(0)!=previous)break;
            }
            if(escort(0)>=0 && escort(1)>=0)
                notify(std::string(fusion::mountsFor(escort(0)).name)+"    /    "+fusion::mountsFor(escort(1)).name,accent());
            break;
        }
        }
        save();
    }
    void switchMode() {
        salvage=!salvage;
        deck.resetView();
        deck.time=touchdown+12.35f;
        if(IsSoundValid(audio.music.arrival))StopSound(audio.music.arrival);
        dragging=repair=false;
        hover=-1;
        messageTime=0;
        audio.play(Audio::Move);
    }
    void nextMilestone() {
        milestone=wrap(milestone+1,6);
        rebuild();
        audio.play(Audio::Move);
        if(!milestone)notify("Your Arcade record",mint);
        else if(!wins())notify("Before your first victory",muted);
        else if(wins()==1)notify("First win  /  Faction colours raised",gold);
        else notify(TextFormat("%d wins  /  Gold honours added to both banners",wins()),gold);
    }
    void launch(bool damaged=false) {
        messageTime=0;
        dragging=false;
        if(salvage) {
            hidden=false;
            sortie.start(target,GetRandomValue(1,10000000));
            flying=true;
            audio.play(Audio::Confirm);
        } else {
            deck.time=0;
            deck.resetView();
            repair=damaged;
            audio.music.update(true);
        }
    }
    void logReturn() {
        const int total=GetRunHistoryCount(RunHistoryMode::RIFT);
        for(int i=0;i<total;i++) {
            logIndex=wrap(logIndex+1,total);
            const auto* run=GetRiftRunHistoryEntry(logIndex);
            if(!run || run->wave<1 || run->wingLeaderChallenge || run->shipType<0 ||
               run->shipType>=MAX_SHIPS || !IsShipUnlocked(run->shipType))continue;
            c.hull=run->shipType;
            milestone=0;
            prepare();
            rebuild();
            launch(!run->victory);
            notify(TextFormat("Log %02d    /    %s     ·     Wave %d     ·     %d kills     ·     %s pts",
                logIndex+1,run->victory?"Victory":"Recovery",run->wave,run->kills,number(run->score).c_str()),
                run->victory?mint:gold,touchdown+3.1f);
            return;
        }
        notify("No returns logged yet  /  Try a victory fly-in",gold);
    }
    void finishFlight() {
        flying=false;
        if(sortie.won) {
            const bool complete=c.recovered!=7 && (c.recovered|(1<<target))==7;
            c.recovered|=1<<target;
            c.trophy=3+target;
            if(complete) {c.light=5;rebuild();}
            save();
            audio.play(Audio::Success);
            notify(complete?"Set complete  /  Aurora lighting unlocked on Victory Row":
                std::string(relics[target])+" installed on Victory Row",mint,5);
        } else {
            audio.play(Audio::Loss);
            notify(sortie.hull==0?"Drone lost  /  Try skirting the debris":"Time expired  /  Bring all three cores home",gold,5);
        }
    }
    Camera3D view() const {
        auto camera=deck.camera();
        camera.target.y-=salvage?.06f:.16f;
        if(!salvage)camera.position+=Vector3Normalize(camera.position-camera.target)*1.14f;
        return camera;
    }
    // The 3D view fills the window. Undo the HUD letterboxing before casting a ray.
    int pick() const {
        if(hidden || pad || mouseIdle>2.8f || GetMouseY()<=80 || GetMouseY()>=648)return -1;
        auto ray=GetScreenToWorldRay(GetMousePosition()*layout.scale+layout.offset,view());
        float nearest=100;
        int result=-1;
        auto test=[&](int field,Vector3 centre,Vector3 half) {
            auto hit=GetRayCollisionBox(ray,{centre-half,centre+half});
            if(hit.hit && hit.distance<nearest){nearest=hit.distance;result=field;}
        };
        if(salvage) {
            for(int i=0;i<3;i++)test(i,{(i-1)*3.26f,1.40f,i==1?.4f:0},{1.18f,1.42f,.82f});
        } else {
            test(6,{3.45f,.9f,1.16f},{.81f,.88f,.32f});
            test(4,{-3.52f,1.f,.90f},{.86f,1.05f,.78f});
            for(float side:{-1.f,1.f}) {
                if(wins())test(2,{side*5.32f,2.65f,-4.72f},{.69f,1.28f,.13f});
                test(5,{side*3.48f,.63f,-3.73f},{1.28f,.78f,.92f});
            }
            test(0,deck.pose(!repair).centre,{1.9f,.48f,1.14f});
            test(3,{0,.16f,0},{2.39f,.18f,2.35f});
        }
        return result;
    }
    void update(float dt) {
        const bool active=IsWindowFocused();
        if(active && !focused && !preview && !saveFailed && FileExists(profilePath)) {
            Choices latest=readChoices(profilePath);
            bool changed=latest.hull!=c.hull;
            c=latest;
            if(changed)prepare();
            rebuild();
        }
        focused=active;
        if(!focused) {
            dragging=false;
            audio.music.update(false);
            return;
        }
        clock+=dt;
        deck.time+=dt;
        messageTime-=dt;
        UpdateMenuStick();
        mouseIdle+=dt;
        if(GetGamepadButtonPressed()>0 || menuStickPress!=GAMEPAD_BUTTON_UNKNOWN ||
           fabsf(PadAxis(GAMEPAD_AXIS_RIGHT_X))>.2f || fabsf(PadAxis(GAMEPAD_AXIS_RIGHT_Y))>.2f)pad=true;
        if(GetKeyPressed()!=0 || ArcadePad()<0)pad=false;
        if(Vector2LengthSqr(GetMouseDelta())>0 || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            pad=false;mouseIdle=0;
        }
        audio.music.update(false);
        if(flying) {
            if(BackPressed()) {flying=false;notify("Drone recalled",muted);return;}
            int hull=sortie.hull,cargo=sortie.collected;
            bool shield=sortie.shieldSpent;
            sortie.update(dt);
            if(sortie.finished)finishFlight();
            else if(sortie.hull<hull || sortie.shieldSpent!=shield)audio.play(Audio::Hit);
            else if(sortie.collected>cargo)audio.play(Audio::Pickup);
            return;
        }
        if(BackPressed()) {
            if(hidden)hidden=false;
            else leave=true;
            return;
        }
        if(IsKeyPressed(KEY_H) || PadPressed(GAMEPAD_BUTTON_RIGHT_THUMB))hidden=!hidden;
        if(IsKeyPressed(KEY_R))deck.resetView();
        if(!hidden) {
            if(IsKeyPressed(KEY_TAB)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)||tapped(modeTabs[!salvage])) {
                switchMode();return;
            }
            if(!salvage && (IsKeyPressed(KEY_M)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)||tapped(counter)))nextMilestone();
            if(!salvage && (IsKeyPressed(KEY_L)||PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1))) {logReturn();return;}
            const int horizontal=int(IsKeyPressed(KEY_RIGHT)||IsKeyPressed(KEY_D)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
                               -int(IsKeyPressed(KEY_LEFT)||IsKeyPressed(KEY_A)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
            const int vertical=MenuVerticalStep();
            if(salvage) {
                if(horizontal||vertical){target=wrap(target+(horizontal?horizontal:vertical),3);audio.play(Audio::Move);}
            } else {
                if(horizontal) {selection=wrap(selection+horizontal,6);audio.play(Audio::Move);}
                if(vertical)change(-vertical);
            }
            for(int i=0;i<(salvage?3:6);i++) {
                Rectangle r=item(i,salvage);
                if(!tapped(r))continue;
                if(salvage) {target=i;audio.play(Audio::Move);}
                else {selection=i;change(GetMouseX()<r.x+r.width*.26f?-1:1);}
            }
        }
        if(!salvage&&(IsKeyPressed(KEY_F)||PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1))) {launch(true);return;}
        if(ConfirmPressed()||IsKeyPressed(KEY_SPACE)||(!hidden&&tapped(action))) {launch();return;}
        hover=pick();
        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            dragging=hidden||(GetMouseY()>80&&GetMouseY()<648);
            press=GetMousePosition();
        }
        if(IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            if(dragging && hover>=0 && Vector2Distance(press,GetMousePosition())<5) {
                if(salvage) {target=hover;audio.play(Audio::Move);}
                else if(hover==6)logReturn();
                else {selection=hover;change(1);}
            }
            dragging=false;
        }
        Vector2 delta=dragging&&!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)?GetMouseDelta()/layout.scale:Vector2{};
        auto axis=[](float value){return fabsf(value)>.18f?value:0.f;};
        deck.orbit=Clamp(deck.orbit-delta.x*.0027f+dt*.64f*axis(PadAxis(GAMEPAD_AXIS_RIGHT_X)),-.52f,.52f);
        deck.tilt=Clamp(deck.tilt+delta.y*.007f+dt*2*axis(PadAxis(GAMEPAD_AXIS_RIGHT_Y)),-1.45f,2.4f);
        deck.zoom=Clamp(deck.zoom+.37f*GetMouseWheelMove(),-1.3f,3.4f);
    }
    void driftingWreck() const {
        const auto* record=GetRiftBossRecord("Furnace");
        if(!wins() || (!milestone && (!record || !record->defeated)))return;
        const float x=fmodf(clock*.86f,42)-15;
        Vector3 centre{x,1.12f+.26f*sinf(clock*.4f),-21};
        models[MAX_SHIPS].draw(centre,1.83f,clock*.12f,clock*.25f,{121,141,163,255});
        crew::damage(centre+Vector3{-.90f,.13f,1.19f},clock,1.35f);
        for(int i=1;i<=20;i++) {
            float tail=.3f*i;
            Vector3 p=centre+Vector3{-tail,sinf(32.f*i+.4f*clock)*tail*.18f,cosf(5.f*i)*tail*.45f};
            DrawCube(p,.18f,.09f,.08f,i%5?bay::edge:gold);
        }
    }
    void honours() const {
        if(!wins())return;
        const float drop=repair?1:ramp(-.1f,1.25f,deck.time-touchdown);
        for(float side:{-1.f,1.f}) {
            colours(pennant.texture,clock,side,drop);
            // Each decade adds a pair of gold rosettes along the overhead rail.
            for(int i=0;i<std::min(3,wins()/10);i++) {
                rlPushMatrix();
                rlTranslatef(side*(4.16f-.91f*i),3.39f,-4.66f);
                float s=ramp(0,1,drop);
                rlScalef(s,s,s);
                DrawCube({0,.68f,0},.065f,1.17f,.085f,bay::edge);
                for(int j=0;j<4;j++){
                    DrawCube({},.056f,.71f,.04f,gold);
                    rlRotatef(45,0,0,1);
                }
                DrawCylinderEx({0,0,0},{0,0,.048f},.242f,.242f,12,gold);
                DrawCylinderEx({0,0,.048f},{0,0,.062f},.193f,.193f,12,bay::shadow);
                rlRotatef(45,0,0,1);
                DrawCube({0,0,.074f},.196f,.196f,.026f,gold);
                rlPopMatrix();
            }
        }
    }
    void paintShip(const Camera3D& camera) const {
        auto p=deck.pose(!repair);
        Color light=accent();
        const float elapsed=deck.time-touchdown;
        drawPlatform(deck.time,p.compression,light,deck.instruments.stencil.texture,.68f);
        drawShadow(p.centre,deck.half,p.clearance);
        if(auto look=arcadeCosmox::equipped(c.hull)) {
            coating.draw(fleet.models[c.hull],*look,clock,camera.position,
                MatrixMultiply(MatrixInvert(coating.fitting),p.placement));
        } else {
            deck.livery.draw(p.placement,Vector3{float(light.r),float(light.g),float(light.b)}*((1-p.lowering)*.73f/255.f));
        }
        deck.livery.drawEffects(p.placement,deck.time,elapsed,!repair);
        drawCrew(deck.time,elapsed,p.centre,deck.half,light,!repair,c.hull,p.placement,camera);
        if(!repair)salute(elapsed,light);
    }
    void victoryRow(Camera3D camera) const {
        const Color light=accent();
        if(c.orbit==0) {
            bay::orbit(clock);
            bay::floor(clock,light,deck.floor);
            bay::airlock(clock,light,deck.walls[deck.faction],.8f);
            fleetBay::flightLine(clock);
            driftingWreck();
        } else if(c.orbit==1)studies::port::draw(clock,1,deck.floor);
        else studies::observatory(clock,1,light,deck.walls[deck.faction],deck.floor);
        honours();
        for(int i=0;i<2;i++) {
            int id=escort(i);
            if(id<0)continue;
            const float side=i?1.f:-1.f;
            Vector3 at{side*3.48f,0,-3.73f};
            pedestal(at,light,1.4f,.31f);
            models[id].draw(at+Vector3{0,.86f+.026f*sinf(clock+i),0},1.15f,PI-.58f*side,0,WHITE);
        }
        deck.drawTerminal(.74f);
        Vector3 display{-3.52f,0,.90f};
        pedestal(display,c.trophy<3?gold:cores[c.trophy-3],.89f,.80f);
        display.y=1.53f+.055f*sinf(clock*1.9f);
        if(c.trophy<3)models[flagModels[c.trophy]].draw(display,.77f,clock*.57f,.18f,WHITE);
        else artefact(c.trophy-3,display,1.44f,clock,true);
        paintShip(camera);
    }
    void salvageBay() const {
        studies::gantry(clock,1,gold,deck.walls[1],deck.floor);
        for(int i=0;i<3;i++) {
            bool restored=available(i+3,c.recovered);
            Color light=(i==target||restored)?cores[i]:border;
            float x=(i-1)*3.26f;
            float z=i==1?.4f:0;
            float strength=i==target?1.f:.75f;
            pedestal({x,0,z},light,1.25f,.81f);
            float y=1.94f+.072f*sinf(2*clock+i);
            artefact(i,{x,y,z},2.12f*strength,clock,i==target||restored);
            for(int j=0;j<3;j++) {
                float led=x+(j-1)*.23f;
                DrawCube({led,.46f,z+.955f},.15f,.085f,.07f,restored?mint:bay::shadow);
            }
        }
        for(float side:{-1.f,1.f}) {
            const float stride=clock*.54f+side;
            crew::engineer({side*1.62f,0,-1.25f+1.61f*sinf(stride)},cosf(stride)>0?0:PI,
                16*sinf(stride*6),fabsf(cosf(stride)),side>0?mint:crew::orange,0,{},false);
        }
    }
    std::string value(int index) const {
        switch(index) {
        case 0:return name();
        case 1:return orbits[c.orbit];
        case 2:return wins()?factions[c.banner]:"First win";
        case 3:return lights[c.light];
        case 4:return c.trophy<3?flags[c.trophy]:relics[c.trophy-3];
        default:return escort(0)<0?"Vacant":fusion::mountsFor(escort(0)).name;
        }
    }
    void overlay() const {
        const Color light=accent();
        DrawRectangle(0,0,1440,78,night);
        DrawRectangle(0,77,1440,1,border);
        for(int i=0;i<2;i++) {
            Rectangle r=modeTabs[i];
            bool active=i==salvage;
            if(active||over(r))DrawRectangleRec(r,ColorLerp(night,light,active?.14f:.07f));
            if(active)DrawRectangle(int(r.x),62,int(r.width),3,light);
            centred(i?"Salvage Shift":"Victory Row",int(r.x+r.width/2),25,24,active?light:muted);
        }
        DrawArcadeText(pad?"Y   Switch":"Tab   Switch",448,30,17,muted);
        if(salvage) {
            DrawArcadeText("Collect 3 cores and return to the dock in 45s",664,27,20,frost);
            centred(TextFormat("%d / 3   RESTORED",count()),1276,26,22,mint);
        } else {
            const std::string score=number(GetBestRiftScore());
            DrawArcadeText(TextFormat("BEST   %s      WAVE   %d",score.c_str(),GetBestRiftRound()),702,28,20,frost);
            Color tint=milestone?gold:light;
            bar(counter,ColorLerp(night,tint,over(counter)?.2f:.08f),ColorLerp(border,tint,.48f));
            centred(TextFormat("%s    %s   %d %s",pad?"X":"M",milestone?"Preview":"Career",wins(),wins()==1?"win":"wins"),1276,27,20,tint);
        }
        DrawRectangleGradientV(0,606,1440,60,Fade(night,0),night);
        DrawRectangle(0,666,1440,144,night);
        DrawRectangle(0,665,1440,1,border);
        const char* fields[]={"HULL","BACKDROP","BANNER","LIGHTING","TROPHY","ESCORT LEAD"};
        for(int i=0;i<(salvage?3:6);i++) {
            Rectangle r=item(i,salvage);
            int middle=int(r.x+r.width*.5f);
            bool active=i==(salvage?target:selection);
            Color tone=salvage?cores[i]:light;
            bar(r,ColorLerp(night,tone,active?.14f:over(r)?.09f:.032f),active?tone:border);
            if(salvage) {
                bool recovered=available(i+3,c.recovered);
                centred(salvageFlight::powers[i],middle,691,16,recovered?mint:muted);
                centred(relics[i],middle,714,25,active?tone:frost);
                DrawPolyLinesEx({r.x+33,717},6,13,30,2,tone);
                if(recovered)DrawPoly({r.x+33,717},6,8,30,tone);
            } else {
                centred(fields[i],middle,692,15,active?tone:muted);
                fitted(value(i).c_str(),middle,727,131,21,frost);
                centred("<",int(r.x)+13,717,17,active?tone:muted);
                centred(">",int(r.x+r.width)-13,717,17,active?tone:muted);
            }
        }
        DrawRectangleRec(action,over(action)?ColorLerp(light,WHITE,.24f):light);
        centred(salvage?"Launch drone":"Victory fly-in",1290,691,24,ink);
        centred(pad?"A":"Enter",1290,723,17,ink);
        if(saveFailed)centred("Preview file unavailable  /  Changes last for this session",720,773,18,gold);
        else if(salvage) {
            DrawArcadeText(pad?"Left / right   Target       Right stick   Look       B   Exit":
                "← →   Choose target       Drag   Look around       H   Hide UI       Esc   Exit",28,773,17,muted);
            const char* reward=count()==3?"Aurora lighting unlocked":"Restore all three for Aurora lighting";
            DrawArcadeText(reward,1412-ArcadeWidth(reward,17),773,17,count()==3?mint:gold);
        }
        else centred(pad?"D-pad   Select / Change       X   Milestones       RB   Flight log       LB   Repairs       Right stick   Look       B   Exit":
            "← →   Select      ↑ ↓   Change      M   Milestones      L   Flight log      F   Repairs      Drag / scroll   Camera      R   Reset      H   Hide UI      Esc   Exit",720,773,17,muted);
        if(hover>=0 && !dragging && messageTime<=0) {
            const char* hints[]={"Change hull","","Change banner","Change lighting","Change trophy","Cycle escorts","Replay next logged return"};
            const char* label=salvage?TextFormat("Select %s",relics[hover]):hints[hover];
            const int w=ArcadeWidth(label,17)+30;
            int x=std::clamp(GetMouseX()+16,20,1420-w),y=GetMouseY()-38;
            bar({float(x),float(y),float(w),35},night,light);
            centred(label,x+w/2,y+7,17,frost);
        }
        if(messageTime>0) {
            const int w=ArcadeWidth(message.c_str(),22)+62;
            bar({float(720-w/2),97,float(w),52},night,messageColor);
            centred(message.c_str(),720,110,22,messageColor);
        }
    }
    void draw() const {
        ClearBackground(night);
        if(!flying) {
            auto camera=view();
            BeginMode3D(camera);
            if(salvage)salvageBay();
            else victoryRow(camera);
            EndMode3D();
        }
        BeginMode2D(layout.camera());
        if(flying)sortie.draw(pad);
        else if(!hidden)overlay();
        EndMode2D();
    }
};

// Reproducible in-engine stills. No preview preferences are loaded or written.
bool capture(Study& s,const std::string& folder) {
    bool ok=true;
    auto shot=[&](const char* filename) {
        BeginDrawing();
        s.draw();
        rlDrawRenderBatchActive();
        Image frame=LoadImageFromScreen();
        ok=ExportImage(frame,(folder+"/"+filename+".png").c_str()) && ok;
        UnloadImage(frame);
        EndDrawing();
    };
    s.salvage=false;
    shot("victory-row");
    s.c.orbit=1;s.c.banner=1;s.c.light=1;s.milestone=5;
    s.rebuild();
    s.deck.time=touchdown+.89f;
    shot("victory-parade");
    s.c.orbit=2;s.c.banner=2;s.c.light=2;s.repair=true;
    s.rebuild();
    s.deck.time=touchdown+3.75f;
    shot("repair");
    s.switchMode();
    shot("salvage-shift");
    s.launch();
    s.sortie.start(0,0);
    for(int frame=0;!s.sortie.finished && frame<2800;frame++) {
        int next=0;
        while(next<3 && s.sortie.taken[next])next++;
        Vector2 aim=next==3?salvageFlight::dock:s.sortie.cores[next];
        s.sortie.step(1/60.f,Vector2Normalize(aim-s.sortie.position),true);
        if(frame==175)shot("salvage-flight");
    }
    if(!s.sortie.won)return false;
    s.finishFlight();
    s.switchMode();
    s.c.orbit=0;
    shot("restored");
    return ok;
}
} // namespace careerDeck

int main(int argc,char** argv) {
    bool salvage=false;
    const char* folder=nullptr;
    for(int i=1;i<argc;i++) {
        if(!strcmp(argv[i],"--salvage"))salvage=true;
        else if(!strcmp(argv[i],"--capture") && i+1<argc)folder=argv[++i];
        else if(!strcmp(argv[i],"--build-only"))return 0;
        else return 2;
    }
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_MSAA_4X_HINT | (folder?FLAG_WINDOW_HIDDEN:FLAG_WINDOW_RESIZABLE));
    InitWindow(1440,810,"Star Rift  /  Open Deck  -  Victory Row & Salvage Shift");
    if(!IsWindowReady())return 1;
    SetExitKey(KEY_NULL);
    SetWindowMinSize(880,500);
    SetTargetFPS(60);
    LoadArcadeFont();
    LoadGameData();
    careerDeck::Study s;
    bool ok=s.load(salvage,folder);
    if(ok && folder) {
        s.layout.update();
        ok=careerDeck::capture(s,folder);
    } else if(ok) {
        while(!s.leave && !WindowShouldClose()) {
            s.layout.update();
            s.update(std::min(GetFrameTime(),.05f));
            BeginDrawing();
            s.draw();
            EndDrawing();
        }
    }
    s.unload();
    UnloadArcadeFont();
    CloseWindow();
    return ok?0:1;
}
