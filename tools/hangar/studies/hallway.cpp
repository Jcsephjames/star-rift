// Standalone entry point for the same corridor and stations used in Arcade.
#include "flightCrew.hpp"
#include "../crewHall.hpp"
#include "../../fusion/studio.hpp"
#include <cstring>

bool shipUnlocked[MAX_SHIPS]{};
Sound enter{},selectSound{};
void PlaySfx(SfxId id) {
    const auto s=id==SfxId::MENU_CONFIRM?enter:selectSound;
    if(IsSoundValid(s))PlaySound(s);
}
void StopMusic() {}
float GetEffectiveMusicVolume() {return .43f;}

namespace passage {
struct Preview {
    DeckScene deck;
    fusion::Fleet fleet;
    Jukebox juke;
    CrewHall hall{deck,juke};
    bool load() {
        flightCrew::load();
        if(!fleet.load() || !hall.load())return false;
        deck.docks.enabled=true;
        deck.docks.activity=3;
        deck.prepare(0,fleet.models);
        deck.time=touchdown+12.35f;
        deck.signal={"HARKER",wingHarkerPortrait};
        deck.instruments.printName("Cinder Kestrel");
        SetTextureFilter(deck.instruments.display.texture,TEXTURE_FILTER_BILINEAR);
        if(IsAudioDeviceReady()) {
            enter=LoadSound("assets/audio/menu_confirm.wav");
            selectSound=LoadSound("assets/audio/menu_navigate.wav");
            if(IsSoundValid(enter))SetSoundVolume(enter,.24f);
            if(IsSoundValid(selectSound))SetSoundVolume(selectSound,.23f);
        }
        return true;
    }
    ~Preview() {
        deck.unload();fleet.unload();flightCrew::unload();
        if(IsSoundValid(enter))UnloadSound(enter);
        if(IsSoundValid(selectSound))UnloadSound(selectSound);
    }
    bool update(float dt) {
        deck.time+=dt;
        if(hall.active())hall.update(dt);
        else {
            const Buttons ui;
            if(BackPressed()||ui.hit(ui.back))return false;
            SetMouseCursor(ui.over(ui.fly)||ui.over(ui.back)?MOUSE_CURSOR_POINTING_HAND:MOUSE_CURSOR_DEFAULT);
            if(PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1)||IsKeyPressed(KEY_TAB)||IsKeyPressed(KEY_H)||
               ConfirmPressed()||IsKeyPressed(KEY_SPACE)||ui.hit(ui.fly))hall.enter();
            juke.update(dt);
        }
        deck.docks.setMusic(juke.playback());
        return true;
    }
    void draw() const {
        auto paint=[](Matrix,Vector3,Vector3){return false;};
        if(hall.active())hall.draw(true,paint);
        else {
            deck.render(true,paint);
            const Buttons ui;
            BeginMode2D({{},{},0,ui.scale});
            DrawRectangleGradientV(0,0,int(ui.w),101,Fade(ink,.94f),Fade(ink,0));
            ui.button(ui.back,"×",mint);
            for(int i=0;i<3;++i)DrawLineEx({91.f+10*i,49},{100.f+10*i,28},5,mint);
            DrawArcadeText("ARCADE",135,29,19,frost);
            DrawArcadeText("/   OPEN DECK",234,29,19,muted);
            ui.button(ui.fly,ArcadePad()>=0?"Crew Hall    RB  →":"Crew Hall    TAB  →",mint);
            EndMode2D();
        }
    }
};
}

int main(int argc,char** argv) {
    using namespace passage;
    const bool capture=argc==3 && !strcmp(argv[1],"--capture");
    SetConfigFlags(FLAG_MSAA_4X_HINT|(capture?FLAG_WINDOW_HIDDEN:FLAG_WINDOW_RESIZABLE));
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1440,810,"Rift Wars  /  Crew Hall");
    if(!IsWindowReady())return 1;
    SetExitKey(KEY_NULL);SetTargetFPS(capture?0:60);SetWindowMinSize(800,450);
    LoadArcadeFont();InitAudioDevice();
    if(capture)SetMasterVolume(0);
    bool ok=false;
    {
        Preview app;
        ok=app.load();
        if(ok && !capture)app.juke.library.load();
        if(ok && capture) {
            const char* names[]={"open-deck","crew-hall","jukebox","boss-museum","black-box"};
            auto shot=[&](const char* name) {
                BeginDrawing();app.draw();rlDrawRenderBatchActive();
                Image frame=LoadImageFromScreen();
                ok=ExportImage(frame,TextFormat("%s/%s.png",argv[2],name)) && ok;
                UnloadImage(frame);EndDrawing();
            };
            for(int i=Deck;i<Stops;i++){
                app.deck.time+=1.5f;
                if(i!=Deck) {app.hall.go(i);app.hall.advance(2.f);}
                if(i==Lounge) {
                    app.juke.seek(20);
                    app.juke.play();
                    WaitTime(.15);
                    app.juke.update(.15f);
                }
                shot(names[i-Deck]);
                if(i==Lounge) {
                    shot("jukebox-library");
                    app.juke.library.hasCustom=true;
                    app.juke.library.sources={1,2,3,0};
                    app.juke.library.custom.parts[0].value[0]=85;
                    app.juke.library.custom.parts[2].value[0]=70;
                    app.juke.openDesk();
                    WaitTime(.15);
                    app.juke.update(.15f);
                    shot("jukebox-mixer");
                    app.juke.openSources(1);
                    shot("jukebox-tapes");
                    app.juke.back();
                    app.juke.beginNaming();
                    app.juke.mixName="Night Drive";
                    app.juke.nameCursor=mixKeys::Submit;
                    shot("jukebox-name");
                    // The capture must never write a song to the pilot's profile.
                    const int song=app.juke.library.addSong(app.juke.mixName);
                    app.juke.select(song,true);
                    app.juke.openCrate();
                    WaitTime(.15);
                    app.juke.update(.15f);
                    shot("jukebox-saved");
                    app.juke.deactivate();
                }
            }
        } else if(ok)while(!WindowShouldClose()) {
            UpdateMenuStick();
            if(!app.update(std::min(GetFrameTime(),.05f)))break;
            BeginDrawing();app.draw();EndDrawing();
        }
    }
    CloseAudioDevice();UnloadArcadeFont();CloseWindow();
    return ok?0:1;
}
