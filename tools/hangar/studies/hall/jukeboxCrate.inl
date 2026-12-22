#pragma once
namespace passage {
inline bool Jukebox::crateInput(Vector2 p,int dx,int dy,bool accept,bool click,bool moved,float wheel) {
    if (dx || dy || accept) hover={-1,-1};
    else if (moved || click || wheel) hover=p;
    auto changeShelf=[&](int next) {
        if (next!=shelf) row=0;
        shelf=next;
        focus=Shelves;
        option=Favourite;
    };
    bool pointer=false;
    auto hit=[&](Rectangle r) {
        if (!CheckCollisionPointRec(p,r)) return false;
        pointer=true;
        return click;
    };
    if (hit(switchButton())) {openDesk();return true;}
    for (int i=0;i<records::Shelves;++i) if (hit(tab(i))) {changeShelf(i);return true;}
    const int size=int(list().size());
    for (int i=firstRow(),n=0;i<size && n<7;++i,++n) if (hit(trackRow(n))) {
        row=i;
        focus=Songs;
        playRow();
        return true;
    }
    if (size && unlocked(list()[row])) {
        for (int i=0;i<options();++i) if (hit(optionRect(i))) {
            option=i;
            focus=Actions;
            chooseOption(i);
            return true;
        }
    }
    if (wheel && size) {
        focus=Songs;
        row=std::clamp(row+(wheel>0?-1:1),0,size-1);
    } else if (focus==Switch) {
        if (dx) changeShelf(dx>0?0:records::Shelves-1);
        else if (dy<0) focus=Play;
        else if (dy>0) focus=size?Songs:Shelves;
        else if (accept) openDesk();
    } else if (focus==Shelves) {
        if (dx) {
            const int next=shelf+dx;
            if (next<0 || next>=records::Shelves) focus=Switch;
            else changeShelf(next);
        } else if (dy<0) focus=Play;
        else if (size && (dy>0 || accept)) focus=Songs;
    } else if (size && focus==Actions) {
        if (dx<0) focus=Songs;
        else if (dx>0) focus=Switch;
        else if (dy<0 && option==0) focus=Switch;
        else if (dy>0 && option==options()-1) focus=Play;
        else if (dy) option+=dy;
        else if (accept) chooseOption(option);
    } else if (size && focus==Songs) {
        if (dy<0 && !row) focus=Shelves;
        else if (dy>0 && row==size-1) focus=Play;
        else if (dy) row+=dy;
        else if (dx>0 && unlocked(list()[row])) {focus=Actions;option=Favourite;}
        else if (dx<0) focus=Shelves;
        else if (accept) playRow();
    }
    return pointer;
}
} // namespace passage

namespace passage::boothArt {
inline void libraryPage(const Jukebox& j) {
    auto hover=[&](Rectangle box) {
        if (CheckCollisionPointRec(j.hover,box)) DrawRectangleLinesEx(box,3,cream);
    };
    const int count=int(j.list().size());
    for (int i=0;i<records::Shelves;++i) {
        const auto r=j.tab(i);
        const bool active=i==j.shelf;
        const bool focus=active && j.focus==Jukebox::Shelves;
        if(focus)DrawRectangleRounded(r,.24f,5,brass);
        centre(records::titles[i],r,22,focus?ink:active?brass:muted);
        if(active && !focus)DrawRectangle(int(r.x+10),62,int(r.width-20),4,brass);
        hover(r);
    }
    lamp(j.switchButton(),"Mixer",tone[0],j.focus==Jukebox::Switch);
    hover(j.switchButton());
    transport(j);
    if(!count) {
        centre(TextFormat("%s is empty",records::titles[j.shelf]),{30,179,900,62},37,cream);
        centre(j.shelf==records::Favourites ? "Choose a song and select Add favourite.":
               TextFormat("Choose a song and select Add to %s.",records::titles[j.shelf]),
               {30,250,900,47},23,muted);
        return;
    }
    const int first=j.firstRow();
    for(int i=first,n=0;i<count && n<7;++i,++n) {
        auto r=j.trackRow(n);
        const int id=j.list()[i];
        const bool selected=i==j.row;
        const bool focus=selected && j.focus==Jukebox::Songs;
        const bool locked=!j.unlocked(id);
        const bool live=!j.mixing && j.index==id && j.audio.playing();
        const Color text=focus?ink:selected?brass:locked?muted:cream;
        DrawRectangleRec(r,focus?brass:inset);
        if(selected && !focus) DrawRectangle(int(r.x),int(r.y),5,int(r.height),brass);
        const float y=r.y+24;
        if(live) {
            for(int k=0;k<4;++k) {
                int h=7+int(22*j.audio.meter(k%j.columns()));
                DrawRectangle(36+8*k,int(y+13-h),5,h,focus?ink:tone[0]);
            }
        } else DrawArcadeText(TextFormat("%02d",i+1),37,int(y)-11,20,focus?ink:muted);
        title(j.library.title(id),90,int(y)-2,335,text);
        if(locked) DrawArcadeText("Locked",427,int(y)-11,20,text);
        else {
            if(j.library.contains(records::Favourites,id)) {
                Vector2 star[12]={{450,y}};
                for(int k=0;k<=10;++k) {
                    const float a=k*36*DEG2RAD, radius=k%2?6.f:13.f;
                    star[k+1]={450-radius*std::sin(a),y-radius*std::cos(a)};
                }
                DrawTriangleFan(star,12,focus?ink:brass);
            }
            playbackIcon({513,y},live,focus?ink:live?tone[0]:muted,.69f);
        }
        hover(r);
    }
    if(count>7) {
        DrawRectangle(555,83,4,354,bevel);
        DrawRectangle(555,83+354*first/count,4,354*7/count,brass);
    }
    const int id=j.list()[j.row];
    const bool saved=j.library.song(id)!=nullptr;
    centre(j.library.title(id),{573,81,363,39},29,cream);
    centre(saved?"Saved mix   ·   120 BPM":records::catalogue[id].subtitle,{573,121,363,30},20,muted);
    if(!j.unlocked(id)) {
        centre("Defeat",{573,191,363,38},25,muted);
        centre(records::catalogue[id].boss,{573,235,363,49},32,brass);
        centre("to unlock this track.",{573,296,363,38},23,muted);
        return;
    }
    const char* actions[]={
        j.library.contains(records::Favourites,id)?"Remove favourite":"Add favourite",
        j.library.contains(records::SideA,id)?"Remove from Playlist A":"Add to Playlist A",
        j.library.contains(records::SideB,id)?"Remove from Playlist B":"Add to Playlist B",
        j.library.hangar==id?"Clear hangar music":"Set as hangar music",
        saved?nullptr:TextFormat("Version   ·   %s   ↓",records::cuts[j.library.mixes[id].cut])
    };
    for(int i=0;i<j.options();++i) {
        auto box=j.optionRect(i);
        const bool focus=j.focus==Jukebox::Actions && j.option==i;
        DrawRectangleRounded(box,.18f,4,focus?tone[0]:inset);
        centre(actions[i],box,21,focus?ink:cream);
        hover(box);
    }
}
} // namespace passage::boothArt
