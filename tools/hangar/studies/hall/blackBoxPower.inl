// Power uses the same active-time clock as the flight path and playback bar.
namespace passage {
namespace recorderUI {
template<class T>
inline auto throughTime(const std::vector<T>& list,float time) {
    return std::upper_bound(list.begin(),list.end(),time,[](float t,const auto& item){return t<item.time;});
}
}
inline void BlackBox::drawPowerList(const Layout& ui) const {
    using namespace recorderUI;
    const auto& b=record.build;
    if (!windows()) {
        label("No timed combat data",792,168,20,secondary);
        return;
    }
    for (int i=0;i<2;++i) {
        const auto rect=ui.marker(i);
        const int x=int(rect.x)+15;
        const int at=markerAt(i);
        const bool active=marker==i;
        DrawRectangleRec(rect,active?grid:background);
        DrawRectangleLinesEx(rect,1,active?accent:grid);
        label(i?"DPS SURGE":"BREAKOUT",x,155,15,at<0?secondary:active?accent:bright);
        if (at>=0) {
            const auto& w=i?b.windows[at]:b.breakoutMinute;
            label(TextFormat("%s   ·   %s",clockText(w.start),w.label.c_str()),x,179,17,bright,206);
        } else {
            const bool rift=record.mode=="Rift Fight" || record.mode=="Classic Rift";
            const bool enough=i?record.duration()>=60:b.breakoutEligible;
            label(!i && !rift?"Rift only":enough?"None detected":"Too little data",x,179,16,secondary);
        }
    }
    for (int i=powerFirst;i<std::min(windows(),powerFirst+powerRows);++i) {
        const auto& w=b.windows[i];
        const auto rect=ui.window(i-powerFirst);
        const int y=int(rect.y);
        const bool selected=i==powerIndex || (marker==0 && i==powerIndex+1);
        DrawRectangleRec(rect,selected?grid:surface);
        if (selected) DrawRectangle(768,y,4,61,accent);
        label(clockText(w.start),784,y+9,18,bright);
        label(w.label.c_str(),863,y+9,17,bright,91);
        if (w.boss) label("BOSS",958,y+11,14,hostile);
        if (w.reliable) {
            right(TextFormat("%.1f DPS",w.dps),1110,y+9,17,accent);
            right(TextFormat("%.0f /min",w.kpm),1232,y+9,17,eventMark);
        } else {
            right(TextFormat("%.0f dmg   ·   %d kills",w.damage,w.kills),1232,y+9,16,secondary);
        }
        const auto last=throughTime(b.picks,w.end);
        const auto begin=w.start?throughTime(b.picks,w.start):b.picks.begin();
        if (begin!=last) {
            const int extra=int(last-begin)-1;
            label(extra?TextFormat("%s   +%d",begin->name.c_str(),extra):begin->name.c_str(),784,y+35,15,bright,286);
        } else label(b.asteroids?"Rock damage":w.reliable?"No new upgrades":"Short interval",784,y+35,15,secondary);
        right(TextFormat("%.1f HP lost",w.hullLost),1232,y+35,15,secondary);
    }
    if (windows()>powerRows) {
        DrawRectangle(1246,219,4,317,background);
        DrawRectangle(1246,219+317*powerFirst/windows(),4,std::max(4,317*powerRows/windows()),accent);
    }
    const bool row=focus==PowerRow;
    const char* select=ArcadePad()>=0?PAD_SOUTH_TEXT:"Enter";
    if (row || focus==PowerMarker)
        right(TextFormat("%s%s   %s",row && windows()>powerRows?"← →  Page    ":"",select,
                         watchingPower?"Chart":"Watch"),1248,550,16,bright);
}

inline void BlackBox::drawPowerChart() const {
    using namespace recorderUI;
    const auto& b=record.build;
    const auto& w=marker==0?b.breakoutMinute:b.windows[powerIndex];
    const auto& base=marker==0?b.opening:b.baseline;
    label("BUILD PROGRESSION",32,104,18,bright);
    DrawRectangle(330,107,11,12,accent);
    label(b.asteroids?"Rock DPS":"Ship DPS",351,104,16,accent);
    DrawLineEx({476,113},{498,113},2,eventMark);
    DrawCircle(487,113,3,eventMark);
    label("Kills / min",507,104,16,eventMark);
    if (!b.asteroids) {
        DrawRectangle(652,107,11,12,hostile);
        label("Boss",673,104,16,secondary);
    }
    DrawRectangle(32,136,712,400,surface);
    const char* title=marker==0?"First breakout":marker==1?"DPS surge":"Interval";
    label(TextFormat("%s    %s – %s",title,clockText(w.start),clockText(w.end)),51,153,22,bright,421);
    if (marker==0) {
        right(TextFormat("%.0f → %.0f kills/min",base.kpm,w.kpm),723,153,22,eventMark);
        label(TextFormat("Vs opening pace   ·   %.2f → %.2f HP lost per kill   ·   60s without bosses",
                         base.hullLost/base.kills,w.hullLost/w.kills),51,190,17,secondary,674);
    } else if (marker==1) {
        right(TextFormat("%.1f → %.1f DPS",base.dps,w.dps),723,153,22,accent);
        label(TextFormat("Vs previous 30s   ·   %.0f → %.0f kills/min   ·   %s",
                         base.kpm,w.kpm,w.boss?"Includes a boss":"Sustained in both halves"),51,190,17,secondary,674);
    } else {
        right(w.reliable?TextFormat("%.1f DPS   ·   %.0f /min",w.dps,w.kpm):"Under 15s",723,153,20,accent);
        label(TextFormat("%s   ·   %.0f damage   ·   %d kills   ·   %.1f HP lost%s",
                         w.label.c_str(),w.damage,w.kills,w.hullLost,w.boss?"   ·   Boss":""),
              51,190,17,secondary,674);
    }

    // Two explicit scales keep the sustained kill rate visible even during
    // large bursts of boss damage. Leave a gap for unmeasured intervals.
    constexpr auto plot=Layout::graph;
    const auto x=[&](float t){return plot.x+plot.width*t/record.duration();};
    const float floor=plot.y+plot.height;
    float dmgMax=1,killMax=1;
    for (const auto& t:b.windows) {
        dmgMax=std::max(dmgMax,std::ceil(t.dps));
        killMax=std::max(killMax,std::ceil(t.kpm));
    }
    for (int i=0;i<3;++i) {
        const float f=i*.5f;
        const int y=int(floor-plot.height*f);
        DrawRectangle(int(plot.x),y,int(plot.width),1,grid);
        if (i!=1) {
            right(TextFormat("%.0f",dmgMax*f),74,y-8,14,accent);
            label(TextFormat("%.0f",killMax*f),701,y-8,14,eventMark);
        }
    }
    DrawRectangleRec({x(w.start),plot.y-4,x(w.end)-x(w.start),plot.height+8},Fade(accent,.12f));
    Vector2 previous{};
    float previousEnd=-1;
    for (const auto& t:b.windows) {
        const float left=x(t.start),width=std::max(1.f,x(t.end)-left-2);
        const bool active=t.start>=w.start && t.end<=w.end;
        if (t.boss) DrawRectangleRec({left,plot.y-7,width,3},hostile);
        if (!t.reliable) continue;
        const float height=t.dps*plot.height/dmgMax;
        const Color fill=active?accent:Color{35,121,138,255};
        DrawRectangleRec({left,floor-height,width,height},fill);
    }
    for (const auto& t:b.windows) {
        if (!t.reliable) continue;
        const Vector2 point{x((t.start+t.end)/2),floor-t.kpm*plot.height/killMax};
        if (previousEnd==t.start) DrawLineEx(previous,point,2,eventMark);
        DrawCircleV(point,2.8f,eventMark);
        previous=point;
        previousEnd=t.end;
    }
    if (record.duration()<15) label("Rates appear after 15s of flight",205,281,18,secondary);
    for (int i=0;i<=4;++i) {
        const float t=record.duration()*i/4;
        const auto stamp=clockText(t);
        label(stamp,int(x(t))-ArcadeWidth(stamp,14)/2,364,14,secondary);
    }
    DrawRectangle(51,392,674,1,grid);
    label(marker>=0?"NEARBY UPGRADES":"UPGRADES IN INTERVAL",51,405,15,accent);
    const auto& picks=marker==0?b.breakoutRecent:marker==1?b.recent:b.picks;
    const auto begin=marker>=0 || !w.start?picks.begin():throughTime(picks,w.start);
    const auto last=marker>=0?picks.end():throughTime(picks,w.end);
    const int changes=int(last-begin);
    const bool dense=changes>5;
    const int split=dense?552:407;
    const int rows=dense?(changes+1)/2:changes;
    const int stride=rows<=3?29:rows==4?24:20;
    for (int i=0;i<std::min(10,changes);++i) {
        const auto& p=begin[i];
        const int height=std::min(rows,5);
        const int y=431+(i%height)*stride, x=51+(i/height)*250;
        label(clockText(p.time),x,y,dense?14:16,secondary);
        label(p.name.c_str(),x+(dense?53:71),y,dense?15:17,p.fusion?eventMark:bright,dense?187:270);
    }
    if (!changes) label(b.asteroids?"No draft in Asteroids":"No upgrade recorded",51,437,17,secondary);
    if (changes>10) right(TextFormat("+%d in export",changes-10),split-18,405,15,secondary);
    DrawRectangle(split,405,1,112,grid);
    label(dense?"ENTRY HULL":"WAVE ENTRY HULL",split+22,405,15,accent);
    const auto firstEntry=w.start?throughTime(b.entries,w.start):b.entries.begin();
    const int entries=int(throughTime(b.entries,w.end)-firstEntry);
    for (int i=0;i<std::min(5,entries);++i) {
        const auto& entry=firstEntry[i];
        const int y=431+i*(entries<=3?29:20);
        label(TextFormat("W%d",entry.wave),split+22,y,16,bright);
        if (!dense) {
            DrawRectangle(493,y+5,150,7,grid);
            if (entry.hull>=0) DrawRectangle(493,y+5,int(1.5f*entry.hull),7,entry.hull>=99.999f?accent:hostile);
        }
        right(entry.hull>=0?TextFormat("%.0f%%",entry.hull):"–",723,y,16,bright);
    }
    if (!entries) label(b.entries.empty()?"No wave data":dense?"No new wave":"No wave started here",split+22,437,17,secondary,701-split);
    if (entries>5) right(TextFormat("+%d more",entries-5),723,405,15,secondary);
}
} // namespace passage
