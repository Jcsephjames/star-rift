// The physical monitor and the focused viewer use the same replay clock and map.
namespace passage {
namespace recorderUI {
constexpr Color background{4,14,24,255}, surface{10,30,43,255}, grid{22,56,71,255};
constexpr Color bright{222,246,247,255}, secondary{139,184,197,255}, accent{83,238,220,255};
constexpr Color hostile{255,112,99,255}, eventMark{255,193,86,255};

inline void label(const char* value,int x,int y,int size,Color c,int width=0) {
    if (width) while (size>12 && ArcadeWidth(value,size)>width) --size;
    DrawArcadeText(value,x,y,size,c);
}
inline void right(const char* value,int x,int y,int size,Color c) {
    DrawArcadeText(value,x-ArcadeWidth(value,size),y,size,c);
}
inline void button(const BlackBox::Layout& ui,Rectangle rect,const char* value,bool active=false) {
    const bool hot=ui.over(rect);
    DrawRectangleRec(rect,active?accent:hot?grid:surface);
    DrawRectangleLinesEx(rect,1,active||hot?accent:grid);
    int font=18;
    while (font>13 && ArcadeWidth(value,font)>rect.width-14) --font;
    DrawArcadeText(value,int(rect.x+(rect.width-ArcadeWidth(value,font))/2),int(rect.y+(rect.height-font)/2),
                   font,active?background:hot?accent:bright);
}
// Turquoise marks the current panel. The gold outline always marks the
// action that pressing the confirm button will perform.
inline void focusRing(Rectangle r) {
    if (r.width<=0 || r.height<=0) return;
    DrawRectangleLinesEx(r,3,eventMark);
    DrawRectangleLinesEx({r.x+3,r.y+3,r.width-6,r.height-6},1,background);
}
inline void moveHint(bool pad,bool seek=false) {
    const char* direction=seek?"← →   Seek":pad?"D-pad   Move":"Arrows   Move";
    label(direction,751,663,17,secondary);
    label(pad?PAD_SOUTH_TEXT "   Select":"Enter   Select",941,663,17,bright);
    right(pad?PAD_EAST_TEXT "   Back":"Esc   Back",1249,663,17,secondary);
}
inline const char* clockText(float t) {
    return TextFormat("%02d:%02d",int(t)/60,int(t)%60);
}
inline void reading(int y,const char* title,const char* val,Color c=bright) {
    label(title,784,y,18,secondary);
    right(val,1232,y,19,c);
}
inline void triangle(Vector2 centre,float heading,float size,Color color) {
    auto point=[&](float x,float y) {
        return Vector2Add(centre,Vector2Rotate({x*size,y*size},heading*DEG2RAD));
    };
    DrawTriangle(point(0,-1),point(-.78f,.8f),point(0,.45f),color);
    DrawTriangle(point(0,-1),point(0,.45f),point(.78f,.8f),color);
}
} // namespace recorderUI

inline void BlackBox::drawMap(Rectangle bounds,bool heat,const Vector2* mouse) const {
    using namespace recorderUI;
    DrawRectangleRec(bounds,{6,28,42,255});
    const float cx=bounds.x+bounds.width*.5f,cy=bounds.y+bounds.height*.5f;
    if (heat) {
        const auto& cells=record.analysis.heat;
        const float peak=*std::max_element(cells.begin(),cells.end());
        const float w=bounds.width/FlightAnalysis::columns,h=bounds.height/FlightAnalysis::rows;
        for (int row=0;row<FlightAnalysis::rows;++row) {
            for (int col=0;col<FlightAnalysis::columns;++col) {
                const float seconds=cells[row*FlightAnalysis::columns+col];
                if (seconds<=0 || peak<=0) continue;
                float amount=std::sqrt(seconds/peak);
                Color color=amount<.65f?ColorLerp({6,28,42,255},accent,amount/.65f):
                                        ColorLerp(accent,eventMark,(amount-.65f)/.35f);
                DrawRectangleRec({bounds.x+w*col,bounds.y+h*row,w-1,h-1},color);
            }
        }
    } else {
        for (int i=1;i<16;++i) DrawRectangle(int(bounds.x+bounds.width*i/16),bounds.y,1,bounds.height,grid);
        for (int i=1;i<9;++i) DrawRectangle(bounds.x,int(bounds.y+bounds.height*i/9),bounds.width,1,grid);
        for (int i=1;i<=3;++i) DrawCircleLines(int(cx),int(cy),i*bounds.height*.15f,grid);
    }
    DrawRectangleLinesEx(bounds,1,grid);
    for (int sx:{-1,1}) for (int sy:{-1,1}) {
        const Vector2 p{cx+sx*bounds.width*.5f,cy+sy*bounds.height*.5f};
        DrawLineEx(p,{p.x-sx*16,p.y},2,accent);
        DrawLineEx(p,{p.x,p.y-sy*16},2,accent);
    }
    if (heat || record.path.empty()) return;
    const auto plot=[&](Vector2 pos) {
        return Vector2{bounds.x+bounds.width*std::clamp(pos.x,0.f,1.f),
                       bounds.y+bounds.height*std::clamp(pos.y,0.f,1.f)};
    };
    const auto after=record.after(cursor);
    const auto& a=record.at(cursor);
    const auto& b=after==record.path.end()?a:*after;
    const float f=b.time>a.time?(cursor-a.time)/(b.time-a.time):0;
    const auto wrap=[&](float u,float v) {
        float n=u+std::remainder(v-u,1.f)*f;
        return n-std::floor(n);
    };
    Vector2 pos=plot({wrap(a.pos.x,b.pos.x),wrap(a.pos.y,b.pos.y)});
    float heading=a.heading+std::remainder(b.heading-a.heading,360.f)*f;
    for (auto it=record.after(cursor-10);it!=after;++it) {
        const float age=cursor-it->time;
        const auto p=plot(it->pos),q=it+1==after?pos:plot((it+1)->pos);
        if (fabsf(p.x-q.x)<bounds.width/2 && fabsf(p.y-q.y)<bounds.height/2) {
            DrawLineEx(p,q,9,Fade(accent,.12f*(1-age/10)));
            DrawLineEx(p,q,3,Fade(accent,1-age/10));
        }
        const bool hit=it->cue==FlightRecording::Hit;
        if (hit || (it->cue==FlightRecording::Kill && std::isfinite(it->target.x+it->target.y))) {
            const Color c=hit?hostile:eventMark;
            const auto mark=hit?p:plot(it->target);
            DrawCircleV(mark,3,c);
            DrawRing(mark,6,8,0,360,20,c);
            if (age<1) DrawRing(mark,9+age*11,11+age*11,0,360,24,Fade(c,1-age));
        } else if (it->cue==FlightRecording::Shot && age<.28f) {
            const auto dir=Vector2Rotate({0,-1},it->heading*DEG2RAD);
            const auto shot=Vector2Add(p,Vector2Scale(dir,17+age*185));
            const auto tip=Vector2Add(shot,Vector2Scale(dir,12));
            if (CheckCollisionPointRec(shot,bounds) && CheckCollisionPointRec(tip,bounds)) DrawLineEx(shot,tip,3,eventMark);
        }
    }
    const auto& fatal=record.analysis.death;
    const bool investigating=tab==Impact && fatal.valid && std::abs(fatal.time-cursor)<=8;
    flightFrames::Actor inspected{};
    float nearest=18*18;
    record.frames.visit(cursor,[&](const flightFrames::Actor& actor) {
        if (!actor.id) return;
        if (actor.pos.x<0 || actor.pos.y<0 || actor.pos.x>1 || actor.pos.y>1) return;
        const auto enemy=plot(actor.pos);
        if (mouse) {
            const float distance=Vector2DistanceSqr(*mouse,enemy);
            if (distance<nearest) {
                nearest=distance;
                inspected=actor;
            }
        }
        if (investigating && actor.id==record.attacker) DrawRing(enemy,15,17,0,360,36,hostile);
        triangle(enemy,actor.heading,10,hostile);
        DrawRectangleV({enemy.x-9,enemy.y+13},{18,2},grid);
        DrawRectangleV({enemy.x-9,enemy.y+13},{18*actor.hull,2},hostile);
    });
    DrawCircleGradient(int(pos.x),int(pos.y),26,Fade(accent,.42f),Fade(accent,0));
    triangle(pos,heading,16,bright);
    triangle(pos,heading,10,accent);
    if (investigating && cursor>=fatal.time) {
        DrawRing(pos,19,22,0,360,48,hostile);
        if (record.impact.valid) {
            // Show the recorded contact and inbound velocity. A velocity
            // vector does not tell us which way the attacker was facing.
            const auto hit=plot(record.impact.position);
            const auto v=record.impact.velocity;
            const Vector2 tail{std::clamp(hit.x-.18f*v.x*bounds.width,bounds.x,bounds.x+bounds.width),
                               std::clamp(hit.y-.18f*v.y*bounds.height,bounds.y,bounds.y+bounds.height)};
            DrawLineEx(tail,hit,3,hostile);
            DrawCircleV(hit,6,hostile);
            DrawRing(hit,9,11,0,360,28,hostile);
        }
    }
    if (inspected.id) {
        const auto p=plot(inspected.pos);
        DrawRing(p,16,18,0,360,32,bright);
        const int x=int(std::clamp(p.x-113,bounds.x+4,bounds.x+bounds.width-230));
        const int y=int(p.y<bounds.y+90?p.y+24:p.y-86);
        DrawRectangle(x,y,226,61,background);
        DrawRectangleLinesEx({float(x),float(y),226,61},1,hostile);
        label(record.frames.name(inspected.id),x+10,y+8,17,bright,150);
        right(TextFormat("#%u",inspected.id),x+215,y+8,15,secondary);
        const int degrees=(int(std::round(inspected.heading))%360+360)%360;
        label(TextFormat("Facing %03d°",degrees),x+10,y+34,16,accent);
        right(TextFormat("%.0f%% HP",inspected.hull*100),x+215,y+34,16,bright);
    }
}

inline void BlackBox::drawPanel(const Layout& ui) const {
    using namespace recorderUI;
    const auto& a=record.analysis;
    const bool death=record.outcome=="death";
    constexpr const char* titles[]={"Highlights","Impact","Report","Gear","Power"};
    for (int i=0;i<TabCount;++i) {
        if (i==Impact && !death) continue;
        button(ui,ui.tab(i,death),titles[i],tab==i);
    }
    DrawRectangle(768,146,482,390,surface);
    if (tab==Power) {
        drawPowerList(ui);
    } else if (tab==Highlights) {
        const int count=int(a.highlights.size());
        for (int i=first;i<std::min(first+shown,count);++i) {
            const auto& h=a.highlights[i];
            const auto r=ui.highlight(i-first);
            const int y=int(r.y);
            const bool hot=(onHighlight() && i==highlighted) || ui.over(r);
            if (hot) DrawRectangleRec(r,grid);
            label(clockText(h.moment),786,y+21,19,h.fatal?hostile:accent);
            label(h.title.c_str(),873,y+8,20,bright,327);
            label(h.detail.c_str(),873,y+34,17,secondary,337);
            if (hot)
                DrawTriangle({1220,r.y+22},{1220,r.y+40},{1234,r.y+31},accent);
        }
        if (count>shown) {
            DrawRectangle(1246,146+390*first/count,4,390*shown/count,accent);
            right(TextFormat("%d–%d of %d",first+1,std::min(first+shown,count),count),1248,550,16,secondary);
        }
    } else if (tab==Impact) {
        const auto& d=a.death;
        if (ui.over(ui.replay)) DrawRectangleRec(ui.replay,grid);
        label("Final moments",784,496,18,bright);
        right("Replay at 0.25×   →",1232,496,17,accent);
        if (!d.valid) {
            label("Final hit details unavailable",784,170,20,secondary);
            return;
        }
        const char* title=d.kind=="ship_collision" || d.kind=="asteroid_collision"?"FATAL IMPACT":
                          d.kind=="enemy_laser"?"FATAL LASER HIT":"FINAL HIT";
        label(title,786,165,16,hostile);
        right(TextFormat("%.2f s",d.time),1232,165,16,secondary);
        label(d.source.c_str(),784,192,32,bright,440);
        DrawRectangle(784,240,448,1,grid);
        if (d.closing>=0) reading(258,"Closing speed",TextFormat("%.2f m/s",d.closing));
        else reading(258,"Wave",TextFormat("%d",record.path.back().wave));
        reading(296,"Incoming damage",TextFormat("%.2f",d.raw));
        reading(334,"Shield absorbed",TextFormat("%.2f",d.shield));
        reading(372,"Damage after defences",TextFormat("%.2f",d.resolved),hostile);
        reading(410,"Hull before hit",TextFormat("%.2f HP",d.before));
        reading(448,"Boost active",d.boosting?"Yes":"No",d.boosting?accent:bright);
        DrawRectangle(784,483,448,1,grid);
    } else if (tab==Report) {
        const float duration=record.duration();
        reading(162,"Boosting",TextFormat("%.1fs   ·   %.1f%%",a.boostSeconds,a.boostSeconds*100/duration));
        reading(199,"At full hull",TextFormat("%.1fs   ·   %.1f%%",a.fullHullSeconds,a.fullHullSeconds*100/duration));
        reading(236,"Hull restored",a.healingPotential>0?TextFormat("%.1f / %.1f HP",a.healing,a.healingPotential):"0 HP");
        reading(273,"Primary accuracy",a.shots?TextFormat("%d / %d   ·   %.1f%%",a.hits,a.shots,100.f*a.hits/a.shots):"Unavailable");
        DrawRectangle(784,314,448,1,grid);
        label("HULL LOSS",784,329,16,secondary);
        right(TextFormat("%.1f HP",a.damageTaken),1232,327,19,hostile);
        for (int i=scroll;i<std::min(scroll+5,int(a.damage.size()));++i) {
            const int y=364+32*(i-scroll);
            const auto& d=a.damage[i];
            label(d.name.c_str(),784,y,17,bright,172);
            DrawRectangle(964,y+6,167,7,grid);
            DrawRectangle(964,y+6,std::max(1,int(167*d.amount/a.damageTaken)),7,hostile);
            right(TextFormat("%.1f",d.amount),1232,y,17,bright);
        }
    } else {
        const bool totals=a.equipmentSummary;
        label(totals?"EQUIPMENT TOTALS":"DIRECTLY TAGGED EVENTS",784,166,16,accent);
        if (a.equipment.empty()) {
            label("No equipment activity recorded",784,215,19,secondary);
            return;
        }
        label("System",784,206,15,secondary);
        right("Uses",989,206,15,secondary);
        right("Kills",1041,206,15,secondary);
        if (totals) right("K/use",1105,206,15,secondary);
        right("Heal",totals?1164:1122,206,15,secondary);
        right(totals?"Scrap":"Damage",1233,206,15,secondary);
        for (int i=scroll;i<std::min(scroll+7,int(a.equipment.size()));++i) {
            const int y=241+39*(i-scroll);
            const auto& gear=a.equipment[i];
            DrawRectangle(784,y-9,450,1,grid);
            label(gear.name.c_str(),784,y,17,bright,158);
            right(TextFormat("%d",gear.uses),989,y,17,secondary);
            right(TextFormat("%d",gear.kills),1041,y,17,eventMark);
            if (totals) right(gear.uses?TextFormat("%.1f",float(gear.kills)/gear.uses):"–",1105,y,16,secondary);
            right(TextFormat("%.0f",gear.healing),totals?1164:1122,y,17,accent);
            right(totals?TextFormat("%d",gear.scrap):TextFormat("%.0f",gear.damage),1233,y,17,bright);
        }
    }
    if (overflow()>0) {
        button(ui,ui.page(-1),"↑");
        button(ui,ui.page(1),"↓");
        const auto range=TextFormat("%d / %d",scroll+1,overflow()+1);
        label(range,1173-ArcadeWidth(range,15)/2,550,15,secondary);
    }
}

inline void BlackBox::drawPlayback(const Layout& ui) const {
    using namespace recorderUI;
    const bool pad=ArcadePad()>=0;
    const auto& sample=record.at(cursor);
    const auto x=[&](float time) {
        const float f=end>start?std::clamp((time-start)/(end-start),0.f,1.f):0;
        return int(ui.timeline.x+ui.timeline.width*f);
    };
    label(TextFormat("HULL   %d%%",int(std::round(sample.health*100))),32,550,18,sample.health>.3f?accent:hostile);
    if (sample.wave) label(TextFormat("WAVE   %d",sample.wave),205,550,18,secondary);
    label(TextFormat("SCORE   %d",sample.score),358,550,18,bright);
    if (tab==Impact && record.analysis.death.valid) {
        const float remaining=record.analysis.death.time-cursor;
        right(remaining>0?TextFormat("%.2f s to final hit",remaining):"Fatal hit",1248,550,16,hostile);
    }
    if (clip) label(TextFormat("CLIP   %s – %s",clockText(start),clockText(end)),768,550,16,eventMark);
    DrawRectangle(32,603,1024,6,grid);
    DrawRectangle(32,603,x(cursor)-32,6,accent);
    for (auto it=std::lower_bound(record.hits.begin(),record.hits.end(),start);it!=record.hits.end() && *it<=end;++it)
        DrawRectangle(x(*it),598,2,16,hostile);
    for (const auto& h:record.analysis.highlights) if (h.moment>=start && h.moment<=end) {
        const float px=x(h.moment);
        DrawTriangle({px-5,589},{px,596},{px+5,589},eventMark);
    }
    DrawRectangle(x(cursor)-2,592,5,29,bright);
    right(TextFormat("%s / %s",clockText(cursor),clockText(record.duration())),1248,593,23,bright);
    const char* action=playing?"Pause":cursor>=end?"Replay":"Play";
    button(ui,ui.pause,action);
    button(ui,ui.skip(-1),"–5 s");
    button(ui,ui.skip(1),"+5 s");
    button(ui,ui.slower,speed==1?"Speed 1×":"Speed 0.25×",speed<1);
    button(ui,ui.whole,"Full flight");
    moveHint(pad,onTimeline());
}

inline void BlackBox::drawScreen(const Layout& ui) const {
    using namespace recorderUI;
    const bool pad=ArcadePad()>=0;
    ClearBackground(background);
    BeginMode2D({ui.origin,{},0,ui.scale});
    button(ui,ui.back,"←");
    label("BLACK BOX",101,26,29,bright);
    if (!direct) {
        button(ui,ui.career,"Career");
        button(ui,ui.home,"Open Deck");
    }
    DrawRectangle(32,80,1218,1,grid);
    if (record.path.empty()) {
        label("No playable recordings yet",32,157,28,bright);
#ifdef STAR_RIFT_VITA
        label("Enable playtest logs in ux0:data/StarRift/ before flying.",32,209,21,secondary);
#else
        label("Finish an Arcade flight to record it here.",32,209,21,secondary);
#endif
        moveHint(pad);
        focusRing(focusRect(ui));
        EndMode2D();
        return;
    }
    label(record.ship.c_str(),324,18,22,accent,370);
    label(TextFormat("%s   ·   %s   ·   %.10s  %.8s UTC",record.mode.c_str(),record.difficulty.c_str(),
                     record.started.c_str(),record.started.size()>11?record.started.c_str()+11:""),324,46,15,secondary,370);
    if (!direct) {
        button(ui,ui.prev,"←");
        button(ui,ui.next,"→");
        const auto count=TextFormat("%02d / %02d",selected+1,int(files.size()));
        label(count,810-ArcadeWidth(count,17)/2,33,17,bright,105);
    }
    button(ui,ui.save,"Export");
    const bool heat=tab==Report;
    const bool chart=tab==Power && !watchingPower && windows();
    if (chart) drawPowerChart();
    else if (heat) {
        label("TIME IN AREA",32,104,18,accent);
        label("0s",488,105,16,secondary);
        for (int i=0;i<28;++i) {
            const float f=i/27.f;
            const Color c=f<.65f?ColorLerp({6,28,42,255},accent,f/.65f):ColorLerp(accent,eventMark,(f-.65f)/.35f);
            DrawRectangle(522+i*5,108,5,11,c);
        }
        const auto& cells=record.analysis.heat;
        right(TextFormat("%.1fs",*std::max_element(cells.begin(),cells.end())),744,104,16,bright);
    } else {
        label("FLIGHT PATH",32,104,18,accent);
        if (!record.frames.empty() && record.mode!="Asteroids") {
            triangle({322,113},35,9,hostile);
            label("Enemy",338,104,16,secondary);
        }
        DrawCircle(446,113,4,eventMark);
        label("Target down",459,104,16,secondary);
        DrawCircle(607,113,4,hostile);
        label("Hull hit",620,104,16,secondary);
    }
    if (!chart) drawMap({32,136,712,400},heat,&ui.mouse);
    drawPanel(ui);
    drawPlayback(ui);
    focusRing(focusRect(ui));
    if (messageTime>0) {
        DrawRectangle(31,84,1219,52,grid);
        label(message.c_str(),46,99,18,bright,1187);
    }
    EndMode2D();
}

// A simpler live view is legible from across the Crew Hall.
inline void BlackBox::draw() const {
    using namespace recorderUI;
    ClearBackground(background);
    label("FLIGHT TELEMETRY",34,18,34,accent);
    if (record.path.empty()) {
        label("No recordings yet",246,242,39,bright);
        return;
    }
    right(record.mode.c_str(),928,23,26,bright);
    drawMap({34,78,658,370},false);
    const auto& sample=record.at(cursor);
    label(record.ship.c_str(),720,96,28,bright,219);
    label("HULL",720,181,21,secondary);
    label(TextFormat("%d%%",int(std::round(sample.health*100))),720,208,46,accent);
    label("SCORE",720,313,21,secondary);
    label(TextFormat("%d",sample.score),720,343,40,bright,215);
    DrawRectangle(34,487,658,7,grid);
    DrawRectangle(34,487,int(658*cursor/record.duration()),7,accent);
    right(TextFormat("%s / %s",clockText(cursor),clockText(record.duration())),934,474,27,bright);
}
} // namespace passage
