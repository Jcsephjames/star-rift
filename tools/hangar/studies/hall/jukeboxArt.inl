#pragma once
namespace passage::boothArt {
constexpr Color ink{16,16,26,255}, inset{31,31,46,255}, bevel{62,60,78,255};
constexpr Color cream{255,240,211,255}, muted{188,182,184,255}, brass{255,184,85,255};
constexpr Color tone[]={{92,229,209,255},brass,{255,104,97,255},{190,165,255,255}};
constexpr const char* label[]={"RELAY","FOUNDRY","OUTCASTS","DRUMS"};
constexpr const char* voice[]={"Melody","Bass","Guitar","Kit","Brass","Slap bass","Keys"};
inline const char* instrument(const Jukebox& j,int i) { return i==3?"Drums":voice[i+(j.alternate(i)?4:0)]; }
constexpr const char* bands[]={"Volume","Low","Mid","High"};

inline void centre(const char* s,Rectangle r,int size,Color c) {
    while(size>10 && ArcadeWidth(s,size)>r.width-8)--size;
    DrawArcadeText(s,int(r.x+(r.width-ArcadeWidth(s,size))/2),int(r.y+(r.height-size)/2),size,c);
}
inline void title(const char* s,int x,int y,int width,Color c) {
    int size=26;
    while(size>10 && ArcadeWidth(s,size)>width)--size;
    DrawArcadeText(s,x,y-size/2,size,c);
}
inline void lamp(Rectangle r,const char* s,Color c,bool on) {
    DrawRectangleRec(r,on?c:inset);
    DrawRectangle(int(r.x),int(r.y+r.height-3),int(r.width),3,c);
    centre(s,r,24,on?ink:cream);
}
#include "cassette.inl"
inline void meter(float x,float y,float width,float energy,Color c) {
    const float step=width/22;
    for(int i=0;i<22;++i)
        DrawRectangle(int(x+i*step),int(y),int(step-2),8,i<energy*22?(i>18?cream:c):bevel);
}
inline void pulse(const Mixer& audio,Vector2 origin,int bars,float width,float height) {
    // Low and high envelopes are measured after EQ. The middle follows the kit.
    const float low=audio.bass(), high=audio.treble(), kit=audio.meter(3);
    for(int i=0;i<bars;++i) {
        const float f=float(i)/(bars-1);
        const float ridge=1-std::abs(f*2-1);
        const float energy=(1-f)*low+f*high+.38f*ridge*kit;
        const float shape=.62f+.23f*std::sin(i*.85f)+.15f*std::cos(i*2.3f);
        const float h=3+height*std::min(1.f,energy*shape);
        DrawRectangle(int(origin.x+i*width/bars),int(origin.y-h/2),int(width/bars)-3,int(h),
                      f<.4f?tone[1]:f<.7f?tone[2]:tone[0]);
    }
}

inline void libraryPage(const Jukebox& j);
inline void namingPage(const Jukebox& j);

inline void outline(Rectangle box,Color c,float amount=3) {
    DrawRectangleRoundedLinesEx(box,.14f,6,amount,c);
}

inline void tape(const Jukebox& j,int deck,bool alt,Rectangle r,bool loaded) {
    const int type=alt?(deck+1)%3:deck;
    cassette(r,tone[type],label[type],voice[deck+(alt?4:0)],
             loaded?j.angle+deck*37:0,loaded?j.audio.meter(deck):0,loaded);
}
inline void editionsPage(const Jukebox& j) {
    DrawArcadeText("Choose an arrangement",28,12,39,cream);
    DrawArcadeText(records::catalogue[j.list()[j.row]].title,31,61,23,brass);
    const int n=records::cutCount(j.list()[j.row]);
    lamp(j.doneButton(),"Done",brass,j.focus==Jukebox::Done);
    for(int i=0;i<n;++i) {
        const auto r=j.versionRow(i);
        const bool focus=j.focus!=Jukebox::Done && j.choice==i;
        const Color c=i<2?brass:tone[i-2];
        DrawRectangleRec(r,focus?c:inset);
        DrawRectangle(int(r.x),int(r.y),7,int(r.height),c);
        DrawArcadeText(records::cuts[i],int(r.x+26),int(r.y+20),27,focus?ink:cream);
        const char* detail=i==j.library.mixes[j.list()[j.row]].cut?"Loaded":i==0?"Four channels":i==1?records::catalogue[j.list()[j.row]].subtitle:"Faction mix";
        DrawArcadeText(detail,int(r.x+r.width-24-ArcadeWidth(detail,20)),int(r.y+25),20,focus?ink:muted);
    }
}

inline void playbackIcon(Vector2 p,bool playing,Color c,float size) {
    if(playing) {
        for(float sign:{-1.f,1.f})DrawRectangleRec({p.x+(sign*7-4)*size,p.y-13*size,8*size,26*size},c);
    } else DrawTriangle({p.x-9*size,p.y-15*size},{p.x-9*size,p.y+15*size},{p.x+15*size,p.y},c);
}

inline void transport(const Jukebox& j) {
    DrawRectangle(0,449,960,91,{34,33,47,255});
    const bool hot=j.focus==Jukebox::Play;
    DrawCircle(53,491,30,hot?brass:cream);
    if(hot)DrawRing({53,491},34,37,0,360,56,brass);
    playbackIcon({53,491},j.audio.playing(),ink,1);
    title(j.playingTitle(),104,475,282,cream);
    const auto status=j.audio.playing()?"Playing":j.ownsMusic?"Paused":"Ready";
    DrawArcadeText(TextFormat("%s   ·   %s",status,j.mixing?"120 BPM":records::titles[j.queue]),106,498,18,muted);
    const auto r=j.timeline();
    const float time=j.audio.elapsed(),length=j.audio.length();
    const float fraction=length>0 ? std::clamp(time/length,0.f,1.f) : 0;
    const bool chosen=j.focus==Jukebox::Position;
    const bool edit=chosen && (j.adjusting || j.seeking);
    if(chosen)outline(r,edit?tone[0]:brass);
    const int y=edit?503:491;
    DrawRectangle(int(r.x),y,int(r.width),5,bevel);
    DrawRectangle(int(r.x),y,int(r.width*fraction),5,brass);
    DrawCircle(int(r.x+r.width*fraction),y+2,chosen?10:7,edit?tone[0]:cream);
    if(edit)centre("←   5s   →",{r.x,462,r.width,34},20,cream);
    auto clock=[](int t){return TextFormat("%d:%02d",t/60,t%60);};
    centre(clock(int(time)),{853,461,92,34},22,cream);
    centre(clock(int(length+.5f)),{853,493,92,30},18,muted);
}
inline void slider(const Jukebox& j,Rectangle r,int i,int b,Color c) {
    const bool focus=j.focus==Jukebox::Fader && j.column==i && j.band==b;
    const bool edit=focus && (j.adjusting || j.dragging);
    const int v=j.channel(i).value[b];
    const Color text=edit?ink:cream;
    DrawRectangleRounded(r,.14f,5,edit?c:inset);
    if(focus && !edit)outline(r,c);
    const auto value=b?(v?TextFormat("%+d dB",v):"0 dB"):TextFormat("%d%%",v);
    centre(value,{r.x,r.y+3,r.width,38},24,text);
    if(edit) {
        centre("←",{r.x+8,r.y+3,35,38},21,ink);
        centre("→",{r.x+r.width-43,r.y+3,35,38},21,ink);
    }
    const float x=r.x+16,y=r.y+r.height-22,width=r.width-32;
    const float pos=x+width*(v-j.minValue(b))/(j.maxValue(b)-j.minValue(b));
    DrawRectangle(int(x),int(y),int(width),5,edit?Fade(ink,.31f):bevel);
    const float zero=b?x+width*2/3:x;
    if(pos!=zero)DrawLineEx({zero,y+2},{pos,y+2},5,edit?ink:c);
    DrawRectangle(int(pos)-5,int(y)-8,10,20,text);
}

inline void deskPage(const Jukebox& j) {
    DrawArcadeText("Four-track mixer",23,16,37,cream);
    pulse(j.audio,{409,42},17,157,43);
    lamp(j.saveButton(),"Save mix",tone[0],j.focus==Jukebox::Save);
    lamp(j.switchButton(),"Songs",brass,j.focus==Jukebox::Switch);
    for(int i=0;i<4;++i) {
        const auto r=j.slot(i);
        const Color c=tone[i];
        const bool focus=j.focus==Jukebox::Tape && j.column==i;
        const float drop=i==j.inserted?j.insertTime/.26f:0;
        DrawRectangleRounded(r,.08f,5,focus?ColorLerp(inset,c,.12f):inset);
        if(focus)outline(r,c);
        const auto name=j.silent(i)?"Muted":j.solo==i?"Solo":instrument(j,i);
        centre(name,{r.x,r.y+1,r.width,37},23,j.silent(i)?tone[2]:c);
        tape(j,i,j.alternate(i),{r.x+10,r.y+39-17*drop*drop,r.width-20,122},!j.silent(i));
        meter(r.x+16,r.y+162,r.width-32,j.audio.meter(i),c);
        auto song=records::catalogue[j.library.sources[i]].title;
        centre(TextFormat("%s  ↓",song),{r.x+2,r.y+174,r.width-4,41},21,cream);
        slider(j,j.level(i),i,0,c);
        const auto detail=j.detail(i);
        const bool active=j.focus==Jukebox::Detail && j.column==i;
        DrawRectangleRounded(detail,.18f,4,active?c:inset);
        centre("EQ & mute",detail,21,active?ink:muted);
    }
    transport(j);
}
inline void sourcePage(const Jukebox& j) {
    const int deck=j.column;
    const Color color=tone[deck];
    DrawArcadeText("Choose a song",25,9,38,cream);
    DrawArcadeText(deck==3?"Drums":TextFormat("%s or %s",voice[deck],voice[deck+4]),29,56,23,color);
    for(int i=0;i<int(std::size(records::mixSongs));++i) {
        const int id=records::mixSongs[i];
        const bool focus=j.choice==i && j.focus!=Jukebox::Done;
        const auto r=j.sourceCell(i,0,deck);
        const auto name=records::catalogue[id].title;
        DrawRectangleRec({18,r.y,313,r.height},inset);
        DrawArcadeText(name,35,int(r.y)+21,25,focus?color:cream);
        for(int side=0;side<(deck==3?1:2);++side) {
            const auto cell=j.sourceCell(i,side,deck);
            const bool loaded=j.library.sources[deck]==id && j.alternate(deck)==bool(side);
            const bool active=focus && j.action==side;
            const char* part=deck==3?"Drums":voice[deck+4*side];
            DrawRectangleRounded(cell,.12f,4,active?color:inset);
            centre(part,{cell.x,cell.y,cell.width,loaded?45.f:cell.height},24,active?ink:cream);
            if(loaded)centre("Loaded",{cell.x,cell.y+40,cell.width,25},17,active?ink:color);
        }
    }
}
inline void tonePage(const Jukebox& j) {
    const auto deck=j.column;
    const auto c=tone[deck];
    DrawArcadeText(TextFormat("%s sound",instrument(j,deck)),28,16,38,cream);
    lamp(j.doneButton(),"Done",brass,j.focus==Jukebox::Done);
    tape(j,deck,j.alternate(deck),{24,109,314,191},!j.silent(deck));
    meter(44,313,274,j.audio.meter(deck),c);
    centre(records::catalogue[j.library.sources[deck]].title,{14,333,339,50},27,cream);
    for(int b=1;b<=3;++b) {
        const auto r=j.eq(b);
        centre(bands[b],{351,r.y,98,r.height},23,muted);
        slider(j,r,deck,b,c);
    }
    const char* actions[]={j.channel(deck).mute?"Unmute":"Mute",j.solo==deck?"End solo":"Solo","Reset channel"};
    for(int i=0;i<3;++i)lamp(j.tapeAction(i),actions[i],c,j.focus==Jukebox::Control && j.action==i);
}
} // namespace passage::boothArt

namespace passage {
inline void Jukebox::draw() const {
    ClearBackground(boothArt::ink);
    switch(page) {
    case Crate: boothArt::libraryPage(*this); break;
    case Desk: boothArt::deskPage(*this); break;
    case Sources: boothArt::sourcePage(*this); break;
    case Editions: boothArt::editionsPage(*this); break;
    case Tone: boothArt::tonePage(*this); break;
    case Naming: boothArt::namingPage(*this); break;
    }
    if(noticeTime>0) {
        const Rectangle r{208,451,544,61};
        DrawRectangleRec(r,boothArt::brass);
        boothArt::centre(notice,r,25,boothArt::ink);
    }
}
} // namespace passage
