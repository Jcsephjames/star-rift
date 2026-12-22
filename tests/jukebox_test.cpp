#include "../tools/hangar/studies/hall/jukebox.hpp"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <thread>

namespace {
int key=0, button=-1, stopped=0, typed=0;
float left=0;
bool pressed=false, held=false;
}
void StopMusic() { ++stopped; }
float GetEffectiveMusicVolume() { return .43f; }
bool IsKeyPressed(int k) { return key==k; }
bool IsKeyDown(int k) { return key==k; }
bool IsKeyPressedRepeat(int) { return false; }
int GetCharPressed() { const int c=typed; typed=0; return c; }
bool IsGamepadAvailable(int i) { return i==0; }
bool IsGamepadButtonPressed(int,int b) { return b==button; }
bool IsGamepadButtonDown(int,int b) { return b==button; }
float GetGamepadAxisMovement(int,int a) { return a==GAMEPAD_AXIS_LEFT_X ? left : 0; }
bool IsMouseButtonPressed(int b) { return b==0 && pressed; }
bool IsMouseButtonDown(int b) { return b==0 && held; }
float GetMouseWheelMove() { return 0; }

int main() {
    using namespace passage;
    using namespace passage::records;
    using namespace std::chrono_literals;
    if (!std::filesystem::exists(".jukebox-test") || std::filesystem::exists(Library::path())) return 1;
    SetTraceLogLevel(LOG_WARNING);
    InitAudioDevice();
    assert(IsAudioDeviceReady());
    SetMasterVolume(0);
    constexpr int A=GAMEPAD_BUTTON_RIGHT_FACE_DOWN, Right=GAMEPAD_BUTTON_LEFT_FACE_RIGHT,
                  Down=GAMEPAD_BUTTON_LEFT_FACE_DOWN;
    constexpr std::array<int,4> sources{0,2,3,4};
    constexpr unsigned variants=5;
    int finalLevel=0;
    {
        Jukebox j;
        Vector2 pointer{-1,-1};
        auto frame=[&](int b=-1,int k=0,bool down=false) {
            button=b; key=k;
            pressed=down && !held;
            held=down;
            UpdateMenuStick();
            j.input(pointer,1.f/60);
            j.update(1.f/60);
        };
        auto mouse=[&](Rectangle box,float x=.5f) {
            pointer={box.x+box.width*x,box.y+box.height*.5f};
            frame(-1,0,true);
        };
        auto click=[&](Rectangle box) {mouse(box); frame();};

        assert(j.page==Jukebox::Crate && j.focus==Jukebox::Songs && j.shelf==Albums);
        assert(j.library.shelves[Albums].size()==7 && j.library.shelves[Commanders].size()==6);
        for(int i=0;i<count;++i)for(int cut=0;cut<cutCount(i);++cut) {
            const auto file=source(i,cut);
            assert(j.audio.load(file.c_str(),split(i,cut)));
            assert(j.audio.length()>0);
            if(split(i,cut)) assert(j.audio.load(file.c_str(),true,7));
            j.audio.unload();
        }
        assert(j.prepare() && !j.ownsMusic && j.audio.length()==80);
        assert(j.playback().state==MusicPlayback::Stopped);
        frame();

        // A single click on a different song plays it without leaving the library.
        click(j.trackRow(1));
        assert(j.index==1 && j.row==1 && j.page==Jukebox::Crate && j.focus==Jukebox::Songs);
        assert(j.ownsMusic && j.audio.playing() && stopped==1);
        assert(j.playback().state==MusicPlayback::Playing && std::string(j.playback().title)=="Slipstream");
        click(j.trackRow(1));
        assert(!j.audio.playing() && j.page==Jukebox::Crate);
        assert(j.playback().state==MusicPlayback::Paused);
        frame(Right);
        assert(j.focus==Jukebox::Actions && j.option==Jukebox::Favourite);
        frame(A);
        assert(j.library.contains(Favourites,1));
        frame(Down);
        assert(j.option==Jukebox::AddA);
        frame(A);
        assert(j.library.contains(SideA,1));
        click(j.trackRow(0));
        click(j.optionRect(Jukebox::AddA));
        assert(j.library.contains(SideA,0) && j.index==0 && j.audio.playing());

        click(j.tab(Commanders));
        const int locked=j.list()[0];
        click(j.trackRow(0));
        assert(!j.unlocked(locked) && j.index==0 && j.page==Jukebox::Crate);
        j.defeated=[](const char*){return true;};
        click(j.trackRow(0));
        assert(j.index==locked && j.audio.playing());

        click(j.tab(Albums));
        click(j.trackRow(1));
        click(j.optionRect(Jukebox::Pin));
        assert(j.library.hangar==1 && j.index==1 && j.audio.playing());
        click(j.optionRect(Jukebox::Arrangement));
        assert(j.page==Jukebox::Editions);
        click(j.versionRow(1));
        assert(j.page==Jukebox::Crate && j.cut()==1 && j.columns()==1 && j.audio.playing());
        click(j.trackRow(1));
        j.seek(2);
        frame(-1,KEY_D);
        assert(!j.audio.playing() && std::abs(j.audio.elapsed()-7)<.01f);
        assert(std::abs(j.playback().progress()-7/j.audio.length())<.001f);
        auto bar=j.timeline();
        pointer={bar.x+bar.width*.5f,bar.y+bar.height*.5f};
        frame(); frame(A);
        assert(j.focus==Jukebox::Position && j.adjusting);
        left=1; frame(); frame(); frame();
        assert(std::abs(j.audio.elapsed()-12)<.01f);
        left=0; frame(); left=-1; frame(); left=0; frame(); frame(A);
        assert(!j.adjusting && !j.audio.playing() && std::abs(j.audio.elapsed()-7)<.01f);
        click(j.trackRow(1));

        // A stereo original can seed a mix without overwriting its saved cut.
        click(j.switchButton());
        assert(j.page==Jukebox::Desk && j.mixing && j.columns()==4 && j.audio.playing());
        assert(j.library.hasCustom && j.current().cut==0 && j.library.mixes[1].cut==1);
        assert(j.audio.length()==32);
        j.seek(5);
        for (int i=0;i<4;++i) {
            click(j.slot(i));
            assert(j.page==Jukebox::Sources && j.column==i);
            const bool alt=variants & (1u<<i);
            click(j.sourceCell(sources[i],alt,i));
            assert(j.page==Jukebox::Desk && j.focus==Jukebox::Tape && j.column==i);
            assert(j.library.sources[i]==sources[i] && j.alternate(i)==alt);
            assert(j.audio.playing() && j.audio.elapsed()>=5);
        }
        assert(j.current().variants==variants && !j.dirty);

        // Confirm captures directions for this fader. Confirm again commits it.
        frame(Down);
        assert(j.focus==Jukebox::Fader && j.column==3 && !j.adjusting);
        frame(A);
        assert(j.adjusting);
        frame(-1,KEY_LEFT);
        finalLevel=j.channel(3).value[0];
        assert(finalLevel<100 && j.column==3);
        frame(-1,KEY_RIGHT);
        assert(j.channel(3).value[0]==100);
        left=-1; frame(); left=0; frame();
        frame(A);
        assert(!j.adjusting && !j.dirty && j.channel(3).value[0]==finalLevel);
        mouse(j.level(0),.15f);
        assert(j.dragging && j.channel(0).value[0]<50);
        mouse(j.level(0));
        frame();
        assert(!j.dragging && !j.dirty && j.channel(0).value[0]==50);
        click(j.detail(0));
        assert(j.page==Jukebox::Tone && j.column==0);
        click(j.eq(1));
        assert(j.channel(0).value[1]==-3 && !j.dirty);
        click(j.tapeAction(Jukebox::Mute));
        assert(j.silent(0));
        click(j.tapeAction(Jukebox::Solo));
        assert(!j.silent(0) && j.silent(1));
        click(j.tapeAction(Jukebox::Solo));
        assert(j.silent(0) && !j.silent(1));
        click(j.doneButton());
        assert(j.page==Jukebox::Desk);
        click(j.switchButton());
        assert(j.page==Jukebox::Crate);

        // Starting the queued song again must replace the custom transport.
        click(j.tab(SideA));
        click(j.trackRow(0));
        assert(!j.mixing && j.queue==SideA && j.index==1 && j.columns()==1 && j.audio.playing());
        click(j.trackRow(1));
        assert(j.index==0 && j.audio.length()==80 && j.audio.playing());
        j.seek(j.audio.length()-.08f);
        for(int i=0;i<100 && j.index==0;++i) {std::this_thread::sleep_for(10ms); j.update(.01f);}
        assert(j.index==1 && j.audio.playing()); // Wrap at the end of playlist A.
        j.deactivate();
        assert(!j.ownsMusic && !j.audio.valid());
    }
    {
        Jukebox j;
        j.library.load();
        assert(j.library.hangar==1 && j.library.contains(Favourites,1));
        assert(j.library.next(SideA,0,1)==1 && j.library.next(SideA,1,-1)==0);
        assert(j.library.hasCustom && j.library.sources==sources && j.library.custom.variants==variants);
        assert(j.library.custom.parts[3].value[0]==finalLevel);
        assert(j.library.mixes[1].parts[0].value[0]==100 && !j.library.mixes[1].parts[0].mute);
        j.returnToDeck();
        assert(!j.mixing && j.index==1 && j.cut()==1 && j.audio.playing());
        j.openDesk();
        assert(j.mixing && j.audio.playing() && j.channel(0).value[0]==50);
        assert(j.channel(0).value[1]==-3 && j.silent(0) && !j.silent(1));
        j.deactivate();

        // A pre-mixer profile has no extension. Malformed data must not partially load.
        std::ifstream file(Library::path());
        const std::string saved((std::istreambuf_iterator<char>(file)),{});
        file.close();
        const auto marker=saved.find("CUSTOM1 ");
        assert(marker!=std::string::npos);
        std::ofstream(Library::path()) << saved.substr(0,marker);
        Library legacy;
        legacy.load();
        assert(legacy.hangar==1 && legacy.contains(Favourites,1) && !legacy.hasCustom);
        std::ofstream(Library::path()) << saved.substr(0,marker) << "CUSTOM1 1 0 2 3 5\n"
                                      << saved.substr(saved.find('\n',marker)+1);
        Library clean;
        clean.load();
        assert(clean.hangar==-1 && !clean.hasCustom);
        std::ofstream(Library::path()) << "JUKE1 1\n2 4 4\n";
        clean.load();
        assert(clean.hangar==-1 && clean.shelves[Favourites].empty());
    }
    int first=-1,second=-1;
    {
        // Start fresh in the disposable profile after the malformed-file tests.
        Jukebox j;
        auto frame=[&](int b=-1,int k=0,int ch=0,Vector2 p={-1,-1}) {
            button=b; key=k; typed=ch; pressed=held=p.x>=0;
            UpdateMenuStick();
            j.input(p,1.f/60);
            j.update(1.f/60);
        };
        auto click=[&](Rectangle r) {
            frame(-1,0,0,{r.x+r.width*.5f,r.y+r.height*.5f});
            frame();
        };
        auto type=[&](const std::string& text) {
            for (char c:text) frame(-1,c>='a' && c<='z' ? c-'a'+'A' : c,c);
        };
        j.library.hasCustom=true;
        j.library.sources=sources;
        j.library.custom.variants=variants;
        j.library.custom.parts[0].value={55,-3,4,0};
        j.library.custom.parts[2].mute=true;
        j.openDesk();
        j.play();
        j.seek(8);
        assert(j.audio.playing() && j.audio.length()==32);
        assert(std::string(j.playback().title)=="My mix");

        click(j.saveButton());
        assert(j.page==Jukebox::Naming && j.mixName.empty());
        frame(-1,KEY_ENTER);
        assert(j.page==Jukebox::Naming && j.library.saved.empty());
        frame(A);
        assert(j.mixName=="Q");
        frame(Right); frame(A);
        assert(j.mixName=="QW");
        click(j.nameKey(40)); click(j.nameKey(10));
        assert(j.mixName=="QWq");
        click(j.nameKey(41));
        assert(j.mixName=="QWq ");
        click(j.nameKey(42));
        assert(j.mixName=="QWq");
        frame(-1,KEY_ESCAPE);
        assert(j.page==Jukebox::Desk && j.library.saved.empty());

        // The name editor owns space and D while typing. Neither should
        // pause the track or move the transport by five seconds.
        frame(Down);
        assert(j.focus==Jukebox::Tape);
        frame(GAMEPAD_BUTTON_LEFT_FACE_UP);
        assert(j.focus==Jukebox::Save);
        frame(A);
        assert(j.page==Jukebox::Naming && j.mixName.empty());
        const float before=j.audio.elapsed();
        type("Night Drivx");
        frame(-1,KEY_BACKSPACE);
        type("e");
        assert(j.mixName=="Night Drive");
        frame(-1,KEY_ENTER);
        first=j.index;
        assert(j.page==Jukebox::Crate && j.list()[j.row]==first);
        assert(j.audio.playing() && j.audio.elapsed()>=before && j.audio.elapsed()<before+1);
        assert(j.library.saved.size()==1 && j.library.song(first));
        assert(std::string(j.library.title(first))=="Night Drive");
        assert(std::string(j.playback().title)=="Night Drive");
        j.chooseOption(Jukebox::Favourite);
        j.chooseOption(Jukebox::AddB);
        j.chooseOption(Jukebox::Pin);

        // Editing the working copy must leave the saved track unchanged.
        j.openDesk();
        j.openSources(0);
        j.loadTape(1,false);
        j.change(80);
        j.beginNaming();
        for (const char* duplicate:{"Night Drive","nIGHT dRIVE","JUKEBOX SONG"}) {
            j.mixName=duplicate;
            j.saveMix();
            assert(j.page==Jukebox::Naming && j.library.saved.size()==1);
        }
        click(j.nameKey(43));
        assert(j.page==Jukebox::Desk && j.library.saved.size()==1);
        j.beginNaming();
        type("Side Street");
        click(j.nameKey(44));
        second=j.index;
        assert(j.page==Jukebox::Crate && j.library.saved.size()==2 && second!=first);
        j.chooseOption(Jukebox::AddB);
        const auto* original=j.library.song(first);
        assert(original && original->name=="Night Drive" && original->sources==sources);
        assert(original->mix.variants==variants && original->mix.parts[0].value[0]==55);
        assert(original->mix.parts[0].value[1]==-3 && original->mix.parts[2].mute);
        const auto* revised=j.library.song(second);
        assert(revised && revised->sources[0]==1 && revised->mix.parts[0].value[0]==80);
        assert(revised->mix.variants==(variants & ~1u));
        j.deactivate();
    }
    {
        Jukebox j;
        j.library.load();
        assert(j.library.saved.size()==2 && j.library.hangar==first);
        assert(j.library.contains(Favourites,first) && j.library.next(SideB,first,1)==second);
        assert(std::string(j.library.title(second))=="Side Street");
        j.returnToDeck();
        assert(j.index==first && j.audio.playing() && j.audio.length()==32);
        assert(std::string(j.playback().title)=="Night Drive");
        assert(j.current().variants==variants && j.channel(0).value[0]==55 && j.silent(2));
        j.shelf=SideB;
        j.row=0;
        j.playRow();
        assert(j.queue==SideB && j.index==first && j.audio.playing());
        for (int expected:{second,first}) {
            j.seek(j.audio.length()-.08f);
            for (int i=0;i<100 && j.index!=expected;++i) {
                std::this_thread::sleep_for(10ms);
                j.update(.01f);
            }
            assert(j.index==expected && j.audio.playing());
            assert(std::string(j.playback().title)==(expected==first ? "Night Drive" : "Side Street"));
            assert(j.channel(0).value[0]==(expected==first ? 55 : 80));
        }
        // Keep a built-in song's version picker on that song as a mix starts.
        j.library.toggle(SideB,1);
        j.row=2;
        j.playRow();
        j.chooseOption(Jukebox::Arrangement);
        j.step();
        assert(j.index==first && j.page==Jukebox::Editions && j.list()[j.row]==1);
        j.setCut(1);
        assert(j.index==1 && j.cut()==1);
        j.deactivate();
    }
    {
        Jukebox j;
        j.library.load();
        j.openDesk();
        j.column=2;
        j.action=Jukebox::Solo;
        j.channelAction();
        j.beginNaming();
        j.mixName="  Just Guitar  ";
        // Block the pending file in the disposable profile. Nothing should
        // appear in Songs until the retry actually reaches disk.
        const auto pending=Library::path()+".tmp";
        assert(std::filesystem::create_directory(pending));
        j.saveMix();
        assert(j.page==Jukebox::Naming && j.mixing && j.library.saved.size()==2);
        assert(j.mixName=="  Just Guitar  " && *j.nameError);
        Library unchanged;
        unchanged.load();
        assert(unchanged.saved.size()==2 && unchanged.hangar==first);
        assert(std::filesystem::remove(pending));
        j.saveMix();
        assert(j.page==Jukebox::Crate && !j.audio.playing() && j.library.saved.size()==3);
        Library restored;
        restored.load();
        const auto* solo=restored.song(j.index);
        assert(solo && solo->name=="Just Guitar" && restored.shelves[Albums].front()==j.index);
        for (int i=0;i<4;++i) assert(solo->mix.parts[i].mute==(i!=2));
        assert(restored.custom.parts[2].mute && !restored.custom.parts[0].mute);
        j.deactivate();
    }
    CloseAudioDevice();
    std::cout << "Jukebox library, four-song mix, naming, snapshots, hangar and playlists passed.\n";
}
