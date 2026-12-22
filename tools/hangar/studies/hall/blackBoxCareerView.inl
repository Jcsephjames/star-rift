namespace passage {
namespace recorderUI {
inline void stat(int x,const char* title,const char* value,const char* note,Color color) {
    if (x>32) DrawRectangle(x-22,89,1,73,grid);
    label(title,x,87,15,secondary);
    label(value,x,108,30,color,203);
    label(note,x,144,15,secondary,208);
}
inline const char* percentage(float rate,int denominator) {
    return denominator?TextFormat("%.1f%%",rate):"–";
}
inline void metric(int y,const char* name,const char* value,Color color=bright) {
    label(name,852,y,17,secondary,236);
    right(value,1229,y,18,color);
}
inline void buildLabel(std::string text,int y) {
    if (ArcadeWidth(text.c_str(),13)>310) {
        while (!text.empty() && ArcadeWidth(text.c_str(),13)>288) text.pop_back();
        text+="...";
    }
    label(text.c_str(),49,y,16,bright,310);
}
inline void formComparison(const CareerReport& report,int index) {
    const auto& recent=report.recent;
    const auto& all=report.lifetime;
    label("FORM",852,264,16,accent);
    right(TextFormat("LAST %d",recent.decided),1110,264,16,accent);
    right("CAREER",1229,264,16,secondary);
    DrawRectangle(852,292,377,1,grid);
    const auto compare=[&](int y,const char* name,auto format) {
        label(name,852,y,17,secondary);
        right(format(recent),1110,y,18,bright);
        right(format(all),1229,y,18,secondary);
    };
    compare(300,"Wins",[](const CareerRow& r){return TextFormat("%d / %d",r.wins,r.decided);});
    compare(326,"Win rate",[](const CareerRow& r){return percentage(r.winRate(),r.decided);});
    compare(352,"Avg. Rift wave",[](const CareerRow& r){return r.waveFlights?TextFormat("%.1f",r.meanWave()):"–";});
    compare(378,"Kills / min",[](const CareerRow& r){return r.seconds>0?TextFormat("%.1f",60*r.kills/r.seconds):"–";});
    compare(404,"HP lost / min",[](const CareerRow& r){return r.seconds>0?TextFormat("%.1f",60*r.damage/r.seconds):"–";});
    compare(430,"Breakouts",[](const CareerRow& r){return r.breakoutEligible?TextFormat("%d / %d",r.breakouts,r.breakoutEligible):"–";});
    compare(456,"Avg. breakout",[](const CareerRow& r){return r.breakouts?TextFormat("W%.1f",r.meanBreakoutWave()):"–";});
    for (int i=0;i<int(report.form.size());++i) {
        const int x=852+i*38;
        const bool win=report.form[i].wins;
        const auto color=win?accent:hostile;
        DrawRectangle(x,486,33,31,i==index?color:grid);
        const char* letter=win?"W":"L";
        label(letter,x+16-ArcadeWidth(letter,17)/2,493,17,i==index?background:color);
    }
}
inline void breakoutMetric(const CareerRow& r,int y) {
    const char* result=r.breakouts?TextFormat("%d / %d   ·   W%.1f avg",r.breakouts,r.breakoutEligible,r.meanBreakoutWave()):
        r.breakoutEligible?TextFormat("0 / %d",r.breakoutEligible):"–";
    metric(y,"Breakouts",result,accent);
}
} // namespace recorderUI

inline void CareerScreen::drawTotals() const {
    using namespace recorderUI;
    const auto& t=report.total;
    stat(32,"FLIGHTS",TextFormat("%d",t.flights),TextFormat("%d left early",t.quit),bright);
    stat(269,"WIN RATE",percentage(t.winRate(),t.decided),TextFormat("%d wins in %d results",t.wins,t.decided),accent);
    stat(529,"DEATHS",TextFormat("%d",t.deaths),TextFormat("%d after victory",t.survivalDeaths),hostile);
    stat(758,"BEST RIFT WAVE",t.waveFlights?TextFormat("%d",t.bestWave):"–",
         t.waveFlights?TextFormat("Average wave %.1f",t.meanWave()):"No Rift results",bright);
    const int seconds=int(t.seconds);
    stat(1019,"TIME FLOWN",TextFormat("%dh %02dm",seconds/3600,seconds/60%60),
         TextFormat("%d kills",t.kills),bright);
}

inline void CareerScreen::drawList(const Layout&) const {
    using namespace recorderUI;
    const auto& list=rows();
    const bool waves=section==Waves;
    const char* headers[]={"SHIP","FINAL BUILD","EQUIPMENT PAIR","GEAR OR CARD","CAUSE","SOURCE","SHIP","RIFT WAVE"};
    label(headers[section],49,249,15,secondary);
    if (section==Recent) {
        label("MODE",245,249,15,secondary);
        label("START  ·  UTC",389,249,15,secondary);
        right("WAVE",568,249,15,secondary);
        right("BREAKOUT",695,249,15,secondary);
        right("RESULT",791,249,15,secondary);
    } else {
        if (waves) right("ENTRY HULL",299,249,15,secondary);
        right(waves?"DEATHS / RESULTS":fatal()?"DEATHS":"WINS / RESULTS",491,249,15,secondary);
        right(waves?"RISK":fatal()?"SHARE":"WIN RATE",677,249,15,secondary);
        right(waves?"HP LOST":fatal()?(order==2?"FULL HP":"BOOST"):"BEST WAVE",791,249,15,secondary);
    }
    if (list.empty()) {
        DrawRectangle(32,278,777,315,surface);
        label(report.total.flights?"No matching events":"No matching flights",59,364,25,bright);
        const char* hint="Try another filter or choose Reset.";
        if (archive.ships.empty()) hint="Complete an Arcade flight to begin your career record.";
        else if (waves) hint="Only Rift Fight and Classic Rift have comparable waves.";
        else if (section==Recent) hint="Finish a flight with a win or a loss to see your recent form.";
        else if (section==Builds) hint="Play Rift Fight with equipment to record your final build.";
        else if (section==Pairs) hint="Fly with two recorded equipment choices in one build.";
        else if (section==Picks) hint="Choose gear or a build card in Rift Fight to compare it here.";
        else if (fatal() && report.total.flights) hint="No fatal hits were recorded for these flights.";
        label(hint,59,411,18,secondary,717);
        return;
    }
    for (int i=first();i<std::min(count(),first()+visible());++i) {
        const auto& r=list[i];
        const auto rect=row(i-first());
        const int y=int(rect.y);
        const bool selected=i==index;
        DrawRectangleRec(rect,selected?grid:surface);
        if (selected) DrawRectangle(32,y,4,int(rect.height),accent);
        if (section==Recent) {
            label(r.name.c_str(),49,y+7,16,bright,186);
            label(r.detail.c_str(),245,y+7,16,secondary,136);
            const auto stamp=r.date.size()==10 && !r.timeUtc.empty()?
                TextFormat("%.2s/%.2s %s",r.date.c_str()+8,r.date.c_str()+5,r.timeUtc.c_str()):
                r.date.empty()?"–":r.date.c_str();
            label(stamp,389,y+7,16,secondary,120);
            right(r.waveFlights?TextFormat("%d",r.bestWave):"–",568,y+7,16,bright);
            right(r.breakoutWave?TextFormat("W%d",r.breakoutWave):r.breakoutEligible?"None":"–",
                  695,y+7,16,r.breakoutWave?eventMark:secondary);
            right(r.wins?"WIN":"LOSS",791,y+7,16,r.wins?accent:hostile);
            continue;
        }
        if (waves) right(percentage(r.meanEntryHull(),r.entrySamples),299,y+15,18,accent);
        const bool detail=section==Sources || section==Picks;
        const bool limited=!fatal() && r.decided<(waves?5:3);
        const Color color=limited?eventMark:waves||fatal()?hostile:accent;
        if (section==Builds) {
            const auto split=r.name.find(" + ");
            const auto next=split==std::string::npos?split:r.name.find(" + ",split+3);
            buildLabel(r.name.substr(0,next),y+(next==std::string::npos?15:5));
            if (next!=std::string::npos) buildLabel(r.name.substr(next+3),y+27);
        } else label(waves?TextFormat("Wave %d",r.wave):r.name.c_str(),49,y+(detail?5:15),18,bright,309);
        if (detail) label(r.detail.c_str(),49,y+28,14,secondary,309);
        const auto n=waves?r.deaths:r.wins;
        right(fatal()?TextFormat("%d",r.deaths):TextFormat("%d / %d",n,r.decided),491,y+15,18,bright);
        const float rate=waves?r.risk():fatal()?100.f*r.deaths/std::max(1,report.total.deaths):r.winRate();
        const int denominator=fatal()?report.total.deaths:r.decided;
        DrawRectangle(515,y+22,79,7,background);
        if (rate>0) DrawRectangle(515,y+22,std::max(1,int(.79f*rate)),7,color);
        right(percentage(rate,denominator),677,y+15,17,color);
        const char* value=waves?TextFormat("%.1f",r.damagePerFlight()):
            fatal()?TextFormat("%d",order==2?r.fullHullDeaths:r.boostDeaths):
            r.waveFlights?TextFormat("%d",r.bestWave):"–";
        right(value,791,y+15,18,bright);
    }
}

inline void CareerScreen::drawDetail(const Layout& ui) const {
    using namespace recorderUI;
    const auto* p=current();
    DrawRectangle(830,246,420,349,surface);
    DrawRectangle(830,246,420,3,accent);
    if (!p) {
        label("RECORDING COVERAGE",852,269,16,accent);
        metric(324,"Flights",TextFormat("%d",report.total.flights));
        metric(362,"Older logs",TextFormat("%d",report.total.legacy));
        metric(400,"Left early",TextFormat("%d",report.total.quit));
        return;
    }
    const auto& r=*p;
    if (section==Recent) {
        formComparison(report,index);
        if (playable()) button(ui,watch,r.breakoutWave?
            TextFormat("Review breakout   ·   %s   →",clockText(r.breakoutSeconds)):"Watch this flight   →");
        else label("Statistics only   ·   No replay",852,550,17,secondary);
        return;
    }
    const bool small=!fatal() && r.decided<(section==Waves?5:3);
    const char* type=section==Ships?"SHIP":section==Builds?"EQUIPPED SYSTEMS":section==Pairs?"BUILD PAIR":section==Picks?r.detail.c_str():
                     section==Sources?r.detail.c_str():section==Causes?"FATAL HIT":"WAVE BREAKDOWN";
    label(type,852,264,16,accent,209);
    if (small) right("Small sample",1229,264,15,eventMark);
    if (section!=Builds) {
        label(section==Waves?TextFormat("Wave %d",r.wave):r.name.c_str(),852,293,25,bright,376);
        DrawRectangle(852,330,377,1,grid);
    }
    if (section==Builds) {
        size_t from=0;
        for (int i=0;i<4;++i) {
            const auto pos=r.name.find(" + ",from);
            label(r.name.substr(from,pos-from).c_str(),852,297+i*27,19,bright,376);
            if (pos==std::string::npos) break;
            from=pos+3;
        }
        DrawRectangle(852,408,377,1,grid);
        metric(416,"Victories / losses",TextFormat("%d / %d",r.wins,r.decided-r.wins),accent);
        metric(445,"Average Rift wave",r.waveFlights?TextFormat("%.1f",r.meanWave()):"–");
        metric(474,"Best score",r.scoreFlights?TextFormat("%d",r.bestScore):"–");
        breakoutMetric(r,503);
    } else if (section==Waves) {
        metric(337,"Entered damaged",r.entrySamples?TextFormat("%d / %d",r.hurtEntries,r.entrySamples):"–",accent);
        const auto deaths=[](int died,int n) { return n?TextFormat("%d / %d   ·   %.0f%%",died,n,100.f*died/n):"–"; };
        metric(364,"Deaths if damaged",deaths(r.hurtDeaths,r.hurtDecided),hostile);
        metric(391,"Deaths if full",deaths(r.fullDeaths,r.fullDecided));
        metric(418,"Hull lost per visit",TextFormat("%.1f HP",r.damagePerFlight()));
        // Plot chronological risk even while the table is sorted by severity.
        int last=1;
        for (const auto& point:report.spikes) last=std::max(last,point.wave);
        const float width=376.f/last;
        DrawRectangle(852,499,377,1,grid);
        for (const auto& point:report.spikes) {
            const float height=std::max(2.f,point.risk()*.49f);
            const float x=852+(point.wave-1)*width;
            const bool here=point.wave==r.wave;
            const auto color=here?accent:point.decided<5?Color{77,101,114,255}:hostile;
            DrawRectangleRec({x,499-height,std::max(1.f,width-1),height},color);
            if (here) DrawRectangleRec({x,448,std::max(1.f,width-1),51},Fade(accent,.23f));
        }
        label("1",852,506,14,secondary);
        label("Fatality rate by wave",942,506,14,secondary);
        right(TextFormat("%d",last),1229,506,14,secondary);
    } else if (fatal()) {
        metric(346,"Fatal hits",TextFormat("%d",r.deaths),hostile);
        metric(382,"While boosting",TextFormat("%d",r.boostDeaths));
        metric(418,"From full hull",TextFormat("%d",r.fullHullDeaths));
        metric(454,"After winning",TextFormat("%d",r.survivalDeaths));
        metric(490,"Hull lost on final hit",TextFormat("%.1f HP avg",r.damagePerFlight()));
    } else {
        metric(340,"Victories / losses",TextFormat("%d / %d",r.wins,r.decided-r.wins),accent);
        metric(372,"Average Rift wave",r.waveFlights?TextFormat("%.1f",r.meanWave()):"–");
        metric(404,"Kills per minute",r.seconds>0?TextFormat("%.1f",r.kills*60.f/r.seconds):"–");
        metric(436,"Primary accuracy",r.shots?TextFormat("%.1f%%",100.f*r.hits/r.shots):"–");
        metric(468,"Recorded flights",TextFormat("%d",r.flights));
        breakoutMetric(r,500);
    }
    if (playable())
        button(ui,watch,fatal()?"Watch final moments   →":section==Waves?"Watch this wave   →":"Watch best flight   →");
    else label("Statistics only   ·   No replay",852,550,17,secondary);
}

inline void CareerScreen::draw(const Layout& ui) const {
    using namespace recorderUI;
    ClearBackground(background);
    BeginMode2D({ui.origin,{},0,ui.scale});
    button(ui,header(Back),"←");
    label("CAREER",101,26,29,bright);
    if (scanning()) {
        focusRing(header(Back));
        label("Reading flight logs",340,285,28,bright);
        right(TextFormat("%d / %d",int(scanned),int(paths.size())),940,289,20,secondary);
        DrawRectangle(340,345,600,8,grid);
        DrawRectangle(340,345,int(600*scanned/paths.size()),8,accent);
        EndMode2D();
        return;
    }
    const auto filterButton=[&](Focus id,const std::string& value,const char* fallback) {
        const auto rect=header(id);
        button(ui,rect,TextFormat("%s  ↓",value.empty()?fallback:value.c_str()),!value.empty());
    };
    filterButton(Mode,filter.mode,"All modes");
    filterButton(Difficulty,filter.difficulty,"All difficulties");
    filterButton(Ship,filter.ship,"All ships");
    button(ui,header(Clear),"Reset");
    button(ui,header(Export),"Export");
    button(ui,header(Deck),"Open Deck");
    DrawRectangle(32,76,1218,1,grid);
    drawTotals();
    constexpr const char* names[]={"Ships","Builds","Pairs","Gear & cards","Fatal hits","Attackers","Recent form","Wave risk"};
    for (int i=0;i<Sections;++i) button(ui,tab(i),names[i],i==section);
    drawList(ui);
    drawDetail(ui);
    const char* note=section==Waves?"Hull is averaged over visits. Risk uses clears and deaths only. Grey bars have fewer than 5 results.":
        section==Recent?"Last 10 results vs career. Early exits are excluded. Breakouts need two minutes of boss-free Rift data. A dash means insufficient data.":
        fatal()?"Deaths after a win count here. Boost and full hull refer to the moment before the fatal hit.":
        section==Ships?"Win rates exclude early exits. Gold marks fewer than 3 results. Best wave uses Rift flights only.":
        section==Builds?"Equipment at first victory or flight end, grouped across ranks. Gold marks fewer than 3 results.":
        "Only confirmed choices before victory count. Late upgrades favour longer runs. Gold marks fewer than 3 results.";
    label(messageTime>0?message.c_str():note,32,611,16,messageTime>0?accent:secondary,1210);
    if (pageCount()>1) {
        button(ui,prev,"←  Prev");
        const auto page=TextFormat("%d / %d",1+index/visible(),pageCount());
        label(page,196-ArcadeWidth(page,17)/2,664,17,bright);
        button(ui,next,"Next  →");
    } else label(TextFormat("%d older logs included",report.total.legacy),32,663,16,secondary);
    button(ui,sort,TextFormat("Order   ·   %s   →",sortName()));
    moveHint(ArcadePad()>=0);
    if (option<0) focusRing(focused());
    else {
        DrawRectangle(0,65,1280,655,Fade(background,.84f));
        const int start=optionStart,end=std::min(int(options().size())+1,start+pickerLimit);
        for (int i=start;i<end;++i)
            button(ui,optionRect(i),i?options()[i-1].c_str():allLabel(),i==option);
        focusRing(optionRect(option));
        if (int(options().size())>=pickerLimit)
            label(TextFormat("↑↓   %d / %d",option+1,int(options().size())+1),int(header(focus).x),81+48*(end-start),16,bright);
        moveHint(ArcadePad()>=0);
    }
    EndMode2D();
}
} // namespace passage
