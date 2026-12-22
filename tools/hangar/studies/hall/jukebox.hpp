#pragma once
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include "audio.hpp"
#include "mixer.hpp"
#include "recordLibrary.hpp"

namespace passage {
struct Jukebox {
    enum Page { Crate, Desk, Sources, Tone, Editions, Naming };
    enum Focus { Songs, Shelves, Actions, Switch, Play, Position, Tape, Fader, Detail, Done, Control, Save };
    enum Option { Favourite, AddA, AddB, Pin, Arrangement };
    enum ChannelAction { Mute, Solo, Reset };
    records::Library library;
    Mixer audio;
    bool (*defeated)(const char*) = nullptr;
    Page page=Crate;
    Focus focus=Songs;
    int index=0,queue=records::Albums;
    int shelf=records::Albums,row=0,option=0;
    int column=0,band=0,solo=-1,choice=0,action=0;
    int heldDirection=0,inserted=-1;
    float repeat=0,angle=0,position=0,noticeTime=0,insertTime=0;
    bool mixing=false,ownsMusic=false,dirty=false;
    bool adjusting=false,dragging=false,seeking=false;
    Vector2 lastPointer{-1000,-1000},hover{-1,-1};
    const char* notice="";
    std::string mixName;
    const char* nameError="";
    int nameCursor=10;
    bool uppercase=true;

    ~Jukebox() { flush(); }
    void notify(const char* message) { notice=message; noticeTime=1.8f; }
    void flush() {
        if (!dirty) return;
        dirty=!library.save();
        if (dirty) notify("Could not save settings");
    }
    int cut() const { return library.song(index)?0:library.mixes[index].cut; }
    bool split() const { return mixing || library.song(index) || records::split(index,cut()); }
    int columns() const { return split()?4:1; }
    const records::Mix& current() const {
        if (mixing) return library.custom;
        if (const auto* song=library.song(index)) return song->mix;
        return library.mixes[index];
    }
    bool alternate(int i) const { return current().variants & (1u<<i); }
    bool unlocked(int id) const {
        if (id<0 || id>=records::count) return library.song(id)!=nullptr;
        const char* boss=records::catalogue[id].boss;
        return !boss || (defeated && defeated(boss));
    }
    static int shelfFor(int id) {
        return id>=0 && id<records::count && records::catalogue[id].boss ? records::Commanders : records::Albums;
    }
    const records::Channel& channel(int i) const {
        return split()?current().parts[i]:current().master;
    }
    records::Channel& selected() { return library.custom.parts[column]; }
    bool silent(int i) const { return solo>=0 ? solo!=i : channel(i).mute; }
    const char* playingTitle() const { return mixing ? "My mix" : library.title(index); }
    MusicPlayback playback() const {
        if (!ownsMusic || !audio.valid()) return {};
        bool audible=true;
        if (mixing || library.song(index)) {
            audible=false;
            for (int i=0;i<4;++i) if (!silent(i) && channel(i).value[0]>0) audible=true;
        }
        const auto state=!audio.playing() ? MusicPlayback::Paused :
                         !audible || GetEffectiveMusicVolume()<=0 ? MusicPlayback::Muted : MusicPlayback::Playing;
        return {playingTitle(),state,audio.elapsed(),audio.length()};
    }
    void apply() {
        for (int i=0;i<columns();++i) {
            const auto& v=channel(i).value;
            audio.set(i,silent(i)?0.f:v[0]*.01f,v[1],v[2],v[3]);
        }
    }
    bool prepare() {
        if (audio.valid()) return true;
        bool ready=false;
        const auto* saved=library.song(index);
        if (IsAudioDeviceReady()) {
            if (mixing || saved) {
                const auto& tracks=mixing?library.sources:saved->sources;
                std::array<std::string,4> paths;
                for (int i=0;i<4;++i) paths[i]=records::mixSource(tracks[i]);
                ready=audio.loadMix(paths,current().variants);
            } else ready=audio.load(records::source(index,cut()).c_str(),split());
        }
        if (!ready) {
            notify("Audio unavailable");
            ownsMusic=false;
            return false;
        }
        // Library playback always uses the full arrangement. Old per-song
        // faders and mutes only seed the user's first four-track mix.
        if (mixing || saved) apply();
        audio.update(GetEffectiveMusicVolume());
        if (position>0) audio.seek(position);
        return true;
    }
    void play() {
        if (!prepare()) return;
        if (!ownsMusic) StopMusic();
        ownsMusic=true;
        audio.play();
    }
    void toggle() {
        if (audio.playing()) audio.pause();
        else play();
    }
    void finishEdit() {
        adjusting=dragging=seeking=false;
        heldDirection=0;
        repeat=0;
        flush();
    }
    void stopSource() {
        finishEdit();
        audio.unload();
        insertTime=position=angle=0;
        solo=-1;
    }
    void select(int id,bool start) {
        if (!unlocked(id)) return;
        stopSource();
        mixing=false;
        index=id;
        if (start) play();
        else prepare();
    }
    void step() {
        int next=index;
        for (size_t i=0;i<library.shelves[queue].size();++i) {
            next=library.next(queue,next,1);
            if (unlocked(next)) {
                if (next!=index) {
                    // The arrangement picker must keep its original song even
                    // if the playlist advances to a saved mix in the meantime.
                    const bool follow=page==Crate && focus==Songs && shelf==queue &&
                                      !list().empty() && list()[row]==index;
                    select(next,true);
                    if (follow) row=int(std::find(list().begin(),list().end(),index)-list().begin());
                }
                return;
            }
        }
    }
    void openDesk() {
        finishEdit();
        if (!mixing) {
            const bool playing=audio.playing();
            stopSource();
            if (!library.hasCustom) {
                const int source=records::remixable(index) ? index : 0;
                library.sources.fill(source);
                library.custom=library.mixes[source];
                library.custom.cut=0;
                library.hasCustom=true;
                dirty=true;
            }
            mixing=true;
            if (playing) play();
            else prepare();
        }
        page=Desk;
        focus=Tape;
        column=band=0;
    }
    void openSources(int i) {
        page=Sources;
        focus=Tape;
        column=i;
        choice=int(std::find(std::begin(records::mixSongs),std::end(records::mixSongs),
                             library.sources[i])-std::begin(records::mixSongs));
        action=alternate(i);
    }
    void loadTape(int id,bool alt) {
        if (column==3) alt=false;
        if (!prepare() || !audio.swapSource(column,records::mixSource(id).c_str(),alt)) {
            notify("Could not load that tape");
            return;
        }
        library.sources[column]=id;
        unsigned& flags=library.custom.variants;
        flags=(flags & ~(1u<<column)) | (unsigned(alt)<<column);
        selected().mute=false;
        solo=-1;
        apply();
        inserted=column;
        insertTime=.26f;
        dirty=true;
        finishEdit();
        page=Desk;
        focus=Tape;
        play();
    }
    void returnToDeck() {
        const int pin=library.hangar;
        if (pin<0 || !unlocked(pin) || ownsMusic) return;
        queue=shelfFor(pin);
        if (!mixing && pin==index) play();
        else select(pin,true);
        openCrate();
    }
    void deactivate() {
        leaveStation();
        if (audio.valid()) position=audio.elapsed();
        audio.unload();
        ownsMusic=false;
    }
    void update(float dt) {
        noticeTime=std::max(0.f,noticeTime-dt);
        insertTime=std::max(0.f,insertTime-dt);
        if (!audio.valid()) return;
        audio.update(GetEffectiveMusicVolume());
        if (audio.playing()) {
            angle=std::fmod(angle+dt*146,360.f);
            if (audio.takeLoop() && !mixing && queue>=records::Favourites) step();
        }
    }
    void openCrate() {
        finishEdit();
        page=Crate;
        hover={-1,-1};
        shelf=queue;
        auto pos=std::find(list().begin(),list().end(),index);
        row=pos==list().end()?0:int(pos-list().begin());
        focus=list().empty()?Shelves:Songs;
        option=Favourite;
    }
    void leaveStation() {
        if (solo>=0) {solo=-1;apply();}
        openCrate();
        lastPointer={-1000,-1000};
    }
    bool back() {
        if (page==Naming) { page=Desk;focus=Save;mixName.clear();return true; }
        if (adjusting || dragging || seeking) {finishEdit();return true;}
        if (page==Crate) {
            if (focus==Actions) {focus=Songs;return true;}
            return false;
        }
        finishEdit();
        if (page==Desk) openCrate();
        else if (page==Editions) {page=Crate;focus=Actions;}
        else {focus=page==Tone?Detail:Tape;page=Desk;band=0;}
        return true;
    }
    const std::vector<int>& list() const {return library.shelves[shelf];}
    int firstRow() const {return std::clamp(row-3,0,std::max(0,int(list().size())-7));}
    int options() const {
        const int id=list()[row];
        return !library.song(id) && records::cutCount(id)>1 ? Arrangement+1 : Arrangement;
    }
    void playRow() {
        const int id=list()[row];
        if (!unlocked(id)) {notify("Defeat this commander first");return;}
        const bool same=!mixing && index==id;
        const bool sameQueue=queue==shelf;
        queue=shelf;
        if (!same) select(id,true);
        else if (sameQueue) toggle();
        else play();
    }
    void chooseOption(int item) {
        const int id=list()[row];
        if (!unlocked(id)) return;
        if (item==Arrangement) {
            if (library.song(id)) return;
            choice=library.mixes[id].cut;
            page=Editions;
            focus=Songs;
            return;
        }
        if (item==Pin) {
            library.hangar=library.hangar==id ? -1 : id;
            if (library.hangar>=0) {
                queue=shelfFor(id);
                if (mixing || id!=index) select(id,true);
                else play();
            }
        } else {
            const int target=records::Favourites+item;
            library.toggle(target,id);
            if (target==queue && !library.contains(target,index))
                queue=shelfFor(index);
            if (target==shelf) {
                row=std::min(row,std::max(0,int(list().size())-1));
                focus=list().empty()?Shelves:Songs;
            }
        }
        dirty=true;
        flush();
    }
    void setCut(int version) {
        const int id=list()[row];
        library.mixes[id].cut=version;
        dirty=true;
        queue=shelf;
        select(id,true);
        page=Crate;
        focus=Songs;
    }

    // The glass uses fixed 960x540 coordinates, independent of camera scale.
    static Rectangle tab(int i) {return {18.f+151*i,16,147,52};}
    static Rectangle switchButton() {return {792,16,150,52};}
    static Rectangle saveButton() {return {594,16,182,52};}
    static Rectangle nameKey(int key) {
        if (key>=40) return {34.f+(key-40)*180,446,172,64};
        return {34.f+key%10*90,168.f+key/10*66,82,57};
    }
    static Rectangle trackRow(int i) {return {18,83.f+i*51,532,48};}
    static Rectangle optionRect(int i) {return {574,162.f+i*56,365,51};}
    static Rectangle playButton() {return {15,453,76,76};}
    static Rectangle timeline() {return {403,463,438,57};}
    static Rectangle versionRow(int i) {return {111,108.f+i*82,738,72};}
    static Rectangle doneButton() {return {764,18,172,62};}
    static Rectangle sourceCell(int i,int side,int column) {
        return {340.f+side*303,105.f+i*83,column==3?594.f:291.f,72};
    }
    static Rectangle slot(int i) {return {15.f+234*i,82,225,218};}
    static Rectangle detail(int i) {return {15.f+234*i,389,225,49};}
    static Rectangle level(int i) {return {15.f+234*i,308,225,74};}
    static Rectangle eq(int b) {return {452,99.f+(b-1)*99,480,87};}
    static Rectangle tapeAction(int i) {return {37.f+300*i,419,282,87};}
    static int minValue(int band) { return band?-12:0; }
    static int maxValue(int band) { return band?6:100; }
    void change(int next) {
        int& value=selected().value[band];
        next=std::clamp(next,minValue(band),maxValue(band));
        if (next==value) return;
        value=next;
        dirty=true;
        apply();
    }
    void channelAction() {
        if (action==Solo) solo=solo==column?-1:column;
        else {
            solo=-1;
            if (action==Mute) selected().mute=!selected().mute;
            else selected()={};
            dirty=true;
            flush();
        }
        apply();
    }
    void seek(float to) {
        if (prepare()) audio.seek(std::clamp(to,0.f,std::max(0.f,audio.length()-.01f)));
    }
    bool input(Vector2 p,float dt);
    void beginNaming();
    void saveMix();
    bool nameInput(Vector2 p,int dx,int dy,bool click,bool moved);
    bool crateInput(Vector2 p,int dx,int dy,bool accept,bool click,bool moved,float wheel);
    void draw() const;
};
} // namespace passage
#include "jukeboxInput.inl"
#include "jukeboxArt.inl"
#include "jukeboxCrate.inl"
#include "jukeboxName.inl"
