#pragma once
#include "blackBox.hpp"
#include "flightCareer.hpp"
#include "careerExport.hpp"
#include <chrono>

namespace passage {

// The hall keeps this index separate from the full-resolution replay. It
// contains only per-flight totals, so switching filters never reads a CSV.
struct CareerScreen {
    using Layout=BlackBox::Layout;
    using Action=BlackBox::Action;
    enum Section { Ships, Builds, Pairs, Picks, Causes, Sources, Recent, Waves, Sections };
    enum Focus { Back, Mode, Difficulty, Ship, Clear, Export, Deck, Tabs, Rows, Watch, Prev, Next, Sort };
    static constexpr int pickerLimit=9;

    FlightCareer archive;
    CareerFilter filter;
    CareerReport report;
    std::vector<std::string> paths;
    size_t scanned=0;
    bool active=false, reviewing=false, loaded=false;
    Section section=Ships;
    Focus focus=Tabs;
    int index=0, order=0, option=-1, optionStart=0;
    int heldStep=0;
    float repeatAfter=0;
    std::string message;
    float messageTime=0;

    static Rectangle header(int i) {
        constexpr Rectangle buttons[]={{30,21,51,42},{263,21,203,42},{474,21,181,42},{663,21,260,42},
                                       {931,21,91,42},{1030,21,100,42},{1138,21,112,42}};
        return buttons[i];
    }
    static Rectangle tab(int n) { return {32.f+153*n,185,147,46}; }
    int visible() const { return section==Recent?10:6; }
    Rectangle row(int n) const {
        return section==Recent?Rectangle{32,278.f+32*n,777,31}:Rectangle{32,278.f+53*n,777,51};
    }
    static constexpr Rectangle watch{850,539,382,44},prev{32,651,104,44},next{256,651,104,44},sort{382,651,323,44};
    bool fatal() const { return section==Causes || section==Sources; }
    bool scanning() const { return scanned<paths.size(); }
    auto group() const {
        static constexpr std::vector<CareerRow> CareerReport::* groups[]={
            &CareerReport::ships,&CareerReport::setups,&CareerReport::loadouts,&CareerReport::builds,
            &CareerReport::causes,&CareerReport::sources,&CareerReport::form,&CareerReport::spikes
        };
        return groups[section];
    }
    const std::vector<CareerRow>& rows() const { return report.*group(); }
    int count() const { return int(rows().size()); }
    int first() const { return index/visible()*visible(); }
    int pageCount() const { return (count()+visible()-1)/visible(); }
    const CareerRow* current() const { return index<count()?&rows()[index]:nullptr; }
    bool playable() const { return current() && !current()->file.empty(); }

    void open() {
        active=true;
        reviewing=false;
        messageTime=0;
        heldStep=0;
        option=-1;
        // Imported or newly finished flights can appear between hall visits.
        auto available=FlightCareer::files();
        if (loaded && available==paths) return;
        paths=std::move(available);
        loaded=true;
        scanned=0;
        archive={};
        report={};
        index=0;
        focus=Tabs;
        if (!scanning()) refresh();
    }
    void scan() {
        using namespace std::chrono;
        const auto until=steady_clock::now()+milliseconds(7);
        while (scanning()) {
            archive.addFile(paths[scanned++]);
            if (!scanning()) refresh();
            if (steady_clock::now()>=until) break;
        }
    }
    void notify(std::string text) {
        message=std::move(text);
        messageTime=4;
    }
    const char* sortName() const {
        if (section==Recent) return order?"Oldest first":"Newest first";
        if (section==Waves) return order==0?"Fatality rate":order==1?"Hull loss":order==2?"Wave number":"Lowest entry hull";
        if (fatal()) return order==0?"Deaths":order==1?"While boosting":"From full hull";
        return order==0?"Win rate":order==1?"Total wins":"Best Rift wave";
    }
    void refresh() {
        report=archive.report(filter);
        index=0;
        if (!order) return;
        if (section==Recent) {
            std::reverse(report.form.begin(),report.form.end());
            return;
        }
        auto key=[&](const CareerRow& r)->float {
            if (section==Waves && order==3) return r.entrySamples?-r.meanEntryHull():-101.f;
            if (section==Waves) return order==1?r.damagePerFlight():-float(r.wave);
            if (fatal()) return order==1?r.boostDeaths:r.fullHullDeaths;
            return order==1?r.wins:r.bestWave;
        };
        auto& list=report.*group();
        std::stable_sort(list.begin(),list.end(),[&](const CareerRow& a,const CareerRow& b) {
            if (section==Waves && order==1 && (a.flights>=5)!=(b.flights>=5)) return a.flights>=5;
            if (section==Waves && order==3 && (a.entrySamples>=5)!=(b.entrySamples>=5)) return a.entrySamples>=5;
            return key(a)>key(b);
        });
    }
    void changeSection(int to) {
        if (to==section) return;
        section=Section((to+Sections)%Sections);
        // Restore the default ranking when leaving a custom sort.
        if (order) report=archive.report(filter);
        order=index=0;
    }
    const std::vector<std::string>& options() const {
        return focus==Mode?archive.modes:focus==Difficulty?archive.difficulties:archive.ships;
    }
    std::string& selection() {
        return focus==Mode?filter.mode:focus==Difficulty?filter.difficulty:filter.ship;
    }
    const char* allLabel() const {
        return focus==Mode?"All modes":focus==Difficulty?"All difficulties":"All ships";
    }
    Rectangle optionRect(int n) const {
        const float left=header(focus).x;
        return {left,70.f+48*(n-optionStart),284,46};
    }
    void pick(const Layout& ui,bool click,bool moved,int y) {
        const int n=int(options().size())+1;
        const int firstOption=optionStart;
        if (BackPressed()) { option=-1; return; }
        if (click || moved) {
            int hovered=-1;
            for (int i=firstOption;i<std::min(n,firstOption+pickerLimit);++i)
                if (ui.over(optionRect(i))) hovered=i;
            if (hovered>=0) option=hovered;
            else if (click) { option=-1; return; }
        }
        const float wheel=GetMouseWheelMove();
        if (wheel!=0) y=wheel>0?-1:1;
        option=(option+n+y)%n;
        optionStart=std::clamp(optionStart,std::max(0,option-pickerLimit+1),option);
        if (ConfirmPressed() || click) {
            selection()=option?options()[option-1]:std::string{};
            option=-1;
            refresh();
            focus=Tabs;
        }
    }
    // A row opens the exact flight behind that statistic. Do not substitute
    // the next flight if the file has gone away since the index was built.
    void play(BlackBox& box) {
        if (!playable()) {
            notify("This result has statistics only. No compatible replay was recorded.");
            return;
        }
        const auto& entry=*current();
        auto file=std::find(box.files.begin(),box.files.end(),entry.file);
        if (file==box.files.end()) { notify("This recording is unavailable."); return; }
        if (box.record.file!=*file) {
            FlightRecording loadedFlight;
            if (!loadedFlight.read(*file)) { notify("This recording could not be opened."); return; }
            box.record=std::move(loadedFlight);
        }
        box.selected=int(file-box.files.begin());
        box.resetView();
        if (section==Recent && focus==Watch && box.record.build.breakout>=0) {
            box.changeTab(BlackBox::Power);
            box.focus=BlackBox::PowerMarker;
            box.playing=false;
            box.cursor=box.record.build.breakoutMinute.start;
        } else if (fatal() && box.record.outcome=="death") box.finalMoments();
        else if (section==Waves) {
            const auto& path=box.record.path;
            const auto at=std::find_if(path.begin(),path.end(),[&](const auto& s){return s.wave==entry.wave;});
            if (at!=path.end()) {
                const auto after=std::find_if(at,path.end(),[&](const auto& s){return s.wave!=entry.wave;});
                box.start=box.cursor=at->time;
                box.end=after==path.end()?box.record.duration():after->time;
                box.clip=true;
                if (after==path.end() && box.record.outcome=="death") box.changeTab(BlackBox::Impact);
            }
        }
        active=false;
        reviewing=true;
    }
    Action activate(BlackBox& box) {
        switch (focus) {
            case Back: return Action::Back;
            case Deck: return Action::Deck;
            case Mode: case Difficulty: case Ship: {
                const auto& choices=options();
                const auto it=std::find(choices.begin(),choices.end(),selection());
                option=it==choices.end()?0:1+int(it-choices.begin());
                optionStart=std::max(0,option-pickerLimit+1);
                break;
            }
            case Clear: filter={}; refresh(); focus=Tabs; break;
            case Export: {
                if (!report.total.flights) { notify("No flights match these filters."); break; }
                const auto result=exportCareer(archive.report(filter),filter);
                notify(result.empty()?"Could not save the career report. Check free space.":"Saved to "+result);
                break;
            }
            case Tabs: if (count()) focus=Rows; break;
            case Watch: case Rows: play(box); break;
            case Prev: case Next:
                if (pageCount()>1) index=((index/visible()+(focus==Next?1:-1)+pageCount())%pageCount())*visible();
                break;
            case Sort: order=(order+1)%(section==Recent?2:section==Waves?4:3); refresh(); break;
        }
        return Action::None;
    }
    void move(int x,int y) {
        if (x) {
            if (focus<=Deck) focus=Focus((int(focus)+x+Deck+1)%(Deck+1));
            else if (focus==Tabs) changeSection(section+x);
            else if (focus==Rows || focus==Watch) {
                if (focus==Rows && x>0 && playable()) focus=Watch;
                else if (focus==Watch && x<0) focus=Rows;
                else { changeSection(section+x); focus=Tabs; }
            } else {
                if (pageCount()<2) focus=Sort;
                else focus=Focus(Prev+(focus-Prev+x+3)%3);
            }
        } else if (y) {
            const auto bottom=pageCount()>1?Next:Sort;
            if (focus<=Deck) focus=y>0?Tabs:bottom;
            else if (focus==Tabs) {
                if (y<0) focus=Focus(Mode+std::min(int(section),int(Deck-Mode)));
                else focus=count()?Rows:bottom;
            } else if (focus==Rows) {
                if (index+y<0) focus=Tabs;
                else if (index+y>=count()) focus=bottom;
                else index+=y;
            } else if (focus==Watch) focus=y<0?Tabs:bottom;
            else focus=y<0?(count()?Rows:Tabs):Back;
        }
    }
    bool point(const Layout& ui,bool click) {
        for (int i=Back;i<=Deck;++i)
            if (ui.over(header(i))) { focus=Focus(i); return true; }
        for (int i=0;i<Sections;++i) {
            if (!ui.over(tab(i))) continue;
            if (click) { changeSection(i); focus=Tabs; }
            return click;
        }
        for (int i=first();i<std::min(count(),first()+visible());++i)
            if (ui.over(row(i-first()))) { index=i; focus=Rows; return true; }
        if (playable() && ui.over(watch)) focus=Watch;
        else if (pageCount()>1 && ui.over(prev)) focus=Prev;
        else if (pageCount()>1 && ui.over(next)) focus=Next;
        else if (ui.over(sort)) focus=Sort;
        else return false;
        return true;
    }
    Action controls(float dt,const Layout& ui,BlackBox& box) {
        messageTime=std::max(0.f,messageTime-dt);
        if (IsKeyPressed(KEY_H) || PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1)) return Action::Deck;
        if (scanning()) {
            if (BackPressed() || ui.pressed(header(Back)) || ConfirmPressed()) return Action::Back;
            scan();
            return Action::None;
        }
        const bool click=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        const bool moved=Vector2LengthSqr(GetMouseDelta())>0;
        int y=MenuVerticalStep();
        // Only lists repeat. Keep the cursor in the list when a held
        // direction reaches the end, so it cannot drift onto an action.
        if (y) {
            heldStep=y;
            repeatAfter=.35f;
        } else if (heldStep && (option>=0 || focus==Rows)) {
            const bool down=heldStep>0;
            const bool held=IsKeyDown(down?KEY_DOWN:KEY_UP) ||
                PadDown(down?GAMEPAD_BUTTON_LEFT_FACE_DOWN:GAMEPAD_BUTTON_LEFT_FACE_UP) ||
                PadAxis(GAMEPAD_AXIS_LEFT_Y)*heldStep>.64f;
            if (!held) heldStep=0;
            else if ((repeatAfter-=dt)<=0) {
                const int target=(option>=0?option:index)+heldStep;
                const int limit=option>=0?int(options().size())+1:count();
                if (target>=0 && target<limit) y=heldStep;
                repeatAfter=.085f;
            }
        } else heldStep=0;
        if (option>=0) { pick(ui,click,moved,y); return Action::None; }
        if (BackPressed()) return Action::Back;
        if ((click || moved) && point(ui,click) && click) {
            if (focus==Tabs) return Action::None;
            return activate(box);
        }
        const bool left=IsKeyPressed(KEY_LEFT)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
        const bool right=IsKeyPressed(KEY_RIGHT)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
        const int x=int(right)-int(left);
        if (x || y) move(x,y);
        const float wheel=GetMouseWheelMove();
        if (wheel && count()) {
            index=std::clamp(index+(wheel>0?-1:1),0,count()-1);
            focus=Rows;
        }
        return ConfirmPressed()?activate(box):Action::None;
    }
    Rectangle focused() const {
        if (focus<=Deck) return header(focus);
        if (focus==Tabs) return tab(section);
        if (focus==Rows) return row(index-first());
        if (focus==Watch) return watch;
        if (focus==Prev) return prev;
        if (focus==Next) return next;
        return sort;
    }
    void draw(const Layout& ui) const;
    void drawTotals() const;
    void drawList(const Layout& ui) const;
    void drawDetail(const Layout& ui) const;
};
} // namespace passage
#include "blackBoxCareerView.inl"
