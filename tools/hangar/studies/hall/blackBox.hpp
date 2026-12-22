#pragma once

#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include "flightExport.hpp"
#include <raymath.h>

namespace passage {
struct BlackBox {
    enum Tab { Highlights, Impact, Report, Equipment, Power, TabCount };
    enum class Action { None, Back, Deck, Career };
    // Left-to-right order within each row. Only visible controls participate
    // in navigation, including when a flight has no fatal hit or no samples.
    enum Control {
        Close, Previous, Next, Career, Export, Home,
        HighlightsTab, ImpactTab, ReportTab, GearTab, PowerTab,
        HighlightRow, Replay, PageUp, PageDown, PowerMarker, PowerRow,
        Timeline, PlayPause, SkipBack, SkipAhead, Rate, Whole, ControlCount
    };
    struct Layout {
        float scale=std::max(.001f,std::min(GetScreenWidth()/1280.f,GetScreenHeight()/720.f));
        Vector2 origin{(GetScreenWidth()-1280*scale)/2,(GetScreenHeight()-720*scale)/2};
        Vector2 mouse=Vector2Scale(Vector2Subtract(GetMousePosition(),origin),1/scale);
        Rectangle back{30,21,51,42},career{922,21,104,42},save{1035,21,96,42},home{1140,21,110,42};
        Rectangle prev{710,21,44,42},next{866,21,44,42};
        Rectangle timeline{32,587,1024,38};
        Rectangle replay{768,484,482,52};
        Rectangle pause{32,649,147,46},slower{391,649,118,46},whole{519,649,190,46};
        Rectangle skip(int direction) const { return {direction<0?189.f:290.f,649,91,46}; }
        Rectangle page(int direction) const { return {direction<0?1096.f:1206.f,541,44,34}; }
        Rectangle tab(int index,bool death) const {
            const float width=484.f/(death?TabCount:TabCount-1);
            if (!death && index>Impact) --index;
            return {768.f+width*index,93,width-2,43};
        }
        Rectangle highlight(int index) const { return {768,146.f+65*index,482,62}; }
        Rectangle marker(int i) const { return {768.f+i*244,146,238,62}; }
        Rectangle window(int i) const { return {768,219.f+64*i,482,61}; }
        static constexpr Rectangle graph{83,235,609,117};
        bool over(Rectangle rect) const { return CheckCollisionPointRec(mouse,rect); }
        bool pressed(Rectangle rect) const { return over(rect) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT); }
    };

    // Keep a filename index, but decode only the selected flight. A long run
    // can include hundreds of thousands of positions across the fleet.
    std::vector<std::string> files;
    FlightRecording record;
    int selected=0;
    Tab tab=Highlights;
    Control focus=PlayPause, transport=PlayPause;
    Control heldSkip=ControlCount;
    float repeatAfter=0;
    int highlighted=0, first=0, scroll=0;
    static constexpr int shown=6;
    static constexpr int powerRows=5;
    int powerIndex=0, powerFirst=0, marker=-1, heldRow=0;
    float rowRepeat=0;
    bool watchingPower=false;
    float cursor=0, start=0, end=0, speed=1;
    bool playing=true, clip=false, direct=false, dragging=false;
    std::string message;
    float messageTime=0;

    void unload() { *this=BlackBox{}; }
    void fullFlight() {
        start=0;
        end=record.duration();
        clip=false;
    }
    void resetView() {
        fullFlight();
        highlighted=first=scroll=0;
        powerFirst=powerIndex=heldRow=0;
        marker=-1;
        watchingPower=false;
        cursor=0;
        speed=1;
        tab=Highlights;
        focus=transport=PlayPause;
        heldSkip=ControlCount;
        playing=true;
        dragging=false;
        messageTime=0;
    }
    void finalMoments() {
        tab=Impact;
        start=std::max(0.f,record.duration()-8);
        end=record.duration();
        cursor=start;
        speed=.25f;
        clip=true;
        playing=true;
    }
    bool openDeath(const std::string& path) {
        unload();
        if (path.empty() || !record.read(path) || record.outcome!="death") {
            unload();
            return false;
        }
        direct=true;
        finalMoments();
        return true;
    }
    void chooseFlight(int index,int direction) {
        while (!files.empty()) {
            const int count=int(files.size());
            index=(index+count)%count;
            if (record.file==files[index]) {
                selected=index;
                return;
            }
            FlightRecording loaded;
            if (loaded.read(files[index]) && (loaded.duration()>=2 || loaded.outcome=="death")) {
                record=std::move(loaded);
                selected=index;
                resetView();
                return;
            }
            files.erase(files.begin()+index);
            if (direction<0) --index;
        }
        unload();
    }
    void load() {
        auto available=recordings();
        if (available.empty()) return unload();
        if (available==files) return;
        files=std::move(available);
        chooseFlight(0,1);
    }
    void watch(int index) {
        const auto& h=record.analysis.highlights[index];
        highlighted=index;
        if (h.fatal) {
            finalMoments();
            return;
        }
        start=std::clamp(h.time,0.f,record.duration());
        end=std::clamp(h.end,start,record.duration());
        cursor=start;
        speed=1;
        clip=true;
        playing=true;
    }
    void advance(float dt) {
        messageTime=std::max(0.f,messageTime-dt);
        if (playing && end>0) {
            cursor=std::min(end,cursor+dt*speed);
            if (cursor>=end) playing=false;
        }
    }
    void changeTab(int index) {
        if (index==Impact && record.outcome!="death") index=Report;
        tab=Tab(index);
        scroll=0;
        watchingPower=false;
        if (tab==Power && !record.build.windows.empty()) {
            if (markerAt(0)>=0) selectPower(markerAt(0),0);
            else if (markerAt(1)>=0) selectPower(markerAt(1),1);
            else selectPower(windowAt(cursor));
        }
    }
    int markerAt(int i) const { return i==0?record.build.breakout:record.build.spike; }
    int windows() const { return int(record.build.windows.size()); }
    int windowAt(float time) const {
        const auto& list=record.build.windows;
        const auto it=std::lower_bound(list.begin(),list.end(),time,[](const auto& w,float t){ return w.end<t; });
        return std::min(int(it-list.begin()),windows()-1);
    }
    void selectPower(int index,int pin=-1) {
        if (index<0 || index>=windows()) return;
        if (watchingPower && (index!=powerIndex || pin!=marker)) watchingPower=playing=false;
        powerIndex=index;
        marker=pin;
        if (pin>=0 || index<powerFirst || index>=powerFirst+powerRows)
            powerFirst=std::clamp(index-powerRows/2,0,std::max(0,windows()-powerRows));
    }
    void watchPower() {
        if (watchingPower) {
            watchingPower=playing=false;
            return;
        }
        const auto& w=marker==0?record.build.breakoutMinute:record.build.windows[powerIndex];
        start=cursor=std::max(0.f,w.start-(marker>=0?5.f:0.f));
        end=std::min(w.end,record.duration());
        speed=1;
        clip=playing=watchingPower=true;
    }
    int overflow() const {
        if (tab==Equipment) return std::max(0,int(record.analysis.equipment.size())-7);
        if (tab==Report) return std::max(0,int(record.analysis.damage.size())-5);
        return 0;
    }
    void navigate(int step) {
        if (tab==Highlights && !record.analysis.highlights.empty()) {
            const int count=int(record.analysis.highlights.size());
            highlighted=(highlighted+step+count)%count;
            first=std::clamp(first,std::max(0,highlighted-shown+1),highlighted);
        } else scroll=std::clamp(scroll+step,0,overflow());
    }
    void toggle() {
        if (cursor>=end) cursor=start;
        playing=!playing;
    }
    void focusCareer() { focus=Career; }
    bool onHighlight() const { return focus==HighlightRow; }
    bool onTimeline() const { return focus==Timeline; }

    Rectangle bounds(const Layout& ui,Control item) const {
        if (item==Close) return ui.back;
        if (item==Home) return direct?Rectangle{}:ui.home;
        if (item==Career) return direct?Rectangle{}:ui.career;
        if (record.path.empty()) return {};
        const bool death=record.outcome=="death";
        switch (item) {
            case Previous: return direct?Rectangle{}:ui.prev;
            case Next: return direct?Rectangle{}:ui.next;
            case Export: return ui.save;
            case HighlightsTab: case ImpactTab: case ReportTab: case GearTab: case PowerTab:
                if (item==ImpactTab && !death) return {};
                return ui.tab(item-HighlightsTab,death);
            case HighlightRow:
                if (tab!=Highlights || record.analysis.highlights.empty()) return {};
                return ui.highlight(highlighted-first);
            case Replay: return tab==Impact?ui.replay:Rectangle{};
            case PowerMarker: return tab==Power && marker>=0?ui.marker(marker):Rectangle{};
            case PowerRow: return tab==Power && windows()?ui.window(powerIndex-powerFirst):Rectangle{};
            case PageUp: case PageDown: return overflow()?ui.page(item==PageUp?-1:1):Rectangle{};
            case Timeline: return ui.timeline;
            case PlayPause: return ui.pause;
            case SkipBack: case SkipAhead: return ui.skip(item==SkipBack?-1:1);
            case Rate: return ui.slower;
            case Whole: return ui.whole;
            default: return {};
        }
    }
    Rectangle focusRect(const Layout& ui) const {
        const auto rect=bounds(ui,focus);
        if (rect.width) return rect;
        if (!record.path.empty()) return ui.pause;
        return direct?ui.back:ui.career;
    }

    void seek(float seconds) {
        cursor=std::clamp(cursor+seconds,start,end);
        if (cursor>=end) playing=false;
    }
    Control panelControl(Control fallback) const {
        if (tab==Highlights && !record.analysis.highlights.empty()) return HighlightRow;
        if (tab==Impact) return Replay;
        if (tab==Power && windows()) return marker>=0?PowerMarker:PowerRow;
        if (overflow()) return scroll==overflow()?PageUp:PageDown;
        return fallback;
    }
    void moveFocus(const Layout& ui,int x,int y) {
        const auto activeTab=Control(HighlightsTab+tab);
        if (x) {
            if (focus==Timeline) return seek(5.f*x);
            if (focus==Whole && x>0) {
                focus=panelControl(activeTab);
                return;
            }
            if (focus==PowerMarker) {
                const int next=marker+x;
                if (next>=0 && next<2 && markerAt(next)>=0) selectPower(markerAt(next),next);
                else focus=activeTab;
                return;
            }
            if (focus==PowerRow) {
                if (x<0 && powerIndex==0) focus=activeTab;
                else if (x>0 && powerIndex==windows()-1) focus=Timeline;
                else selectPower(std::clamp(powerIndex+x*powerRows,0,windows()-1));
                return;
            }
            if (focus>=HighlightRow && focus<=PageDown) {
                if (focus==PageUp && x>0) focus=PageDown;
                else if (focus==PageDown && x<0) focus=PageUp;
                else focus=x<0?transport:activeTab;
                return;
            }
            const int lo=focus<=Home?Close:focus<=PowerTab?HighlightsTab:PlayPause;
            const int hi=focus<=Home?Home:focus<=PowerTab?PowerTab:Whole;
            do {
                const int next=int(focus)+x;
                focus=Control(next>hi?lo:next<lo?hi:next);
            } while (!bounds(ui,focus).width);
            if (focus>=PlayPause) transport=focus;
        } else if (y && !record.path.empty()) {
            if (focus<=Home) focus=y<0?transport:activeTab;
            else if (focus<=PowerTab) {
                if (y<0) focus=direct?Export:Career;
                else {
                    // Down enters the panel in one step. A can also open a
                    // tab while leaving the selection on its title.
                    if (focus!=activeTab) changeTab(focus-HighlightsTab);
                    focus=panelControl(Timeline);
                }
            } else if (focus==PowerMarker) {
                if (y<0) focus=PowerTab;
                else { selectPower(powerIndex); focus=PowerRow; }
            } else if (focus==PowerRow) {
                if (powerIndex+y>=windows()) focus=Timeline;
                else if (powerIndex+y>=0) selectPower(powerIndex+y);
                else { changeTab(Power); focus=marker>=0?PowerMarker:PowerTab; }
            } else if (focus==HighlightRow && highlighted+y>=0 &&
                       highlighted+y<int(record.analysis.highlights.size())) navigate(y);
            else if (focus<Timeline) focus=y<0?activeTab:Timeline;
            else if (focus==Timeline) focus=y<0?panelControl(activeTab):transport;
            else focus=y<0?Timeline:direct?Close:Career;
        }
    }
    bool pointAt(const Layout& ui) {
        if (tab==Power && windows()) {
            for (int i=0;i<2;++i) if (markerAt(i)>=0 && ui.over(ui.marker(i))) {
                selectPower(markerAt(i),i);
                focus=PowerMarker;
                return true;
            }
            for (int i=powerFirst;i<std::min(powerFirst+powerRows,windows());++i) if (ui.over(ui.window(i-powerFirst))) {
                selectPower(i);
                focus=PowerRow;
                return true;
            }
            if (!watchingPower && ui.over(ui.graph)) {
                selectPower(windowAt(record.duration()*(ui.mouse.x-ui.graph.x)/ui.graph.width));
                focus=PowerRow;
                return true;
            }
        }
        if (tab==Highlights) {
            const int count=int(record.analysis.highlights.size());
            for (int i=first;i<std::min(first+shown,count);++i) {
                if (!ui.over(ui.highlight(i-first))) continue;
                highlighted=i;
                focus=HighlightRow;
                return true;
            }
        }
        for (int i=0;i<ControlCount;++i) {
            const auto item=Control(i);
            const auto rect=bounds(ui,item);
            if (!rect.width || !ui.over(rect)) continue;
            focus=item;
            if (focus>=PlayPause) transport=focus;
            return true;
        }
        return false;
    }
    void saveFlight() {
        const auto dir=exportRecording(record);
        message=dir.empty()?"Could not save this flight. Check free space and folder permissions.":"Saved to "+dir;
        messageTime=5;
    }
    void restartFlight() {
        fullFlight();
        watchingPower=tab==Power;
        cursor=0;
        speed=1;
        playing=true;
    }
    Action activate() {
        switch (focus) {
            case Close: return Action::Back;
            case Career: return Action::Career;
            case Home: return Action::Deck;
            case Previous: case Next: {
                const Control arrow=focus;
                const int step=arrow==Next?1:-1;
                chooseFlight(selected+step,step);
                focus=record.path.empty()?Career:arrow;
                break;
            }
            case Export: saveFlight(); break;
            case HighlightsTab: case ImpactTab: case ReportTab: case GearTab: case PowerTab:
                if (tab!=focus-HighlightsTab || tab==Power) changeTab(focus-HighlightsTab);
                if (tab==Power) focus=panelControl(PowerTab);
                break;
            case HighlightRow:
                watch(highlighted);
                if (tab==Impact) focus=Replay;
                break;
            case Replay: finalMoments(); break;
            case PowerMarker: case PowerRow: watchPower(); break;
            case PageUp: case PageDown:
                navigate((focus==PageUp?-1:1)*(tab==Report?5:7));
                break;
            case Timeline: case PlayPause: toggle(); break;
            case SkipBack: case SkipAhead:
                seek(focus==SkipBack?-5:5);
                heldSkip=focus;
                repeatAfter=.4f;
                break;
            case Rate: speed=speed==1?.25f:1; break;
            case Whole: restartFlight(); break;
            default: break;
        }
        return Action::None;
    }
    Action controls(float dt,const Layout& ui) {
        if (tab==Power && watchingPower && BackPressed()) {
            watchPower();
            focus=panelControl(PowerTab);
            return Action::None;
        }
        if (BackPressed()) return Action::Back;
        if (!direct && (IsKeyPressed(KEY_H) || PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1))) return Action::Deck;
        advance(dt);
        if (!bounds(ui,focus).width) focus=!record.path.empty()?PlayPause:direct?Close:Career;

        // A stationary mouse never steals the stick's selection. Clicking a
        // control and pressing A dispatch the same action, including repeats.
        const bool click=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        const bool down=IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        if (!down) dragging=false;
        if (!dragging && (click || Vector2LengthSqr(GetMouseDelta())>0)) {
            if (pointAt(ui)) {
                if (click || (focus>=HighlightsTab && focus<=PowerTab)) messageTime=0;
                if (click) {
                    if (focus!=Timeline) return activate();
                    dragging=true;
                }
            }
        }
        if (dragging) {
            const float fraction=std::clamp((ui.mouse.x-ui.timeline.x)/ui.timeline.width,0.f,1.f);
            cursor=start+(end-start)*fraction;
            playing=false;
            return Action::None;
        }
        const bool left=IsKeyPressed(KEY_LEFT)||IsKeyPressed(KEY_A)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
        const bool right=IsKeyPressed(KEY_RIGHT)||IsKeyPressed(KEY_D)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
        int vertical=MenuVerticalStep();
        if (focus!=PowerRow) heldRow=0;
        else if (vertical) {
            heldRow=vertical;
            rowRepeat=.35f;
        } else if (heldRow) {
            const bool downRow=heldRow>0;
            const bool held=IsKeyDown(downRow?KEY_DOWN:KEY_UP) ||
                PadDown(downRow?GAMEPAD_BUTTON_LEFT_FACE_DOWN:GAMEPAD_BUTTON_LEFT_FACE_UP) ||
                PadAxis(GAMEPAD_AXIS_LEFT_Y)*heldRow>.64f;
            if (!held) heldRow=0;
            else if ((rowRepeat-=dt)<=0 && powerIndex+heldRow>=0 && powerIndex+heldRow<windows()) {
                vertical=heldRow;
                rowRepeat=.085f;
            }
        }
        const bool confirm=ConfirmPressed();
        if (left || right || vertical || confirm) messageTime=0;
        moveFocus(ui,int(right)-int(left),vertical);
        if (confirm) return activate();
        if (record.path.empty()) return Action::None;
        if (heldSkip!=ControlCount) {
            const bool held=IsKeyDown(KEY_ENTER) || PadDown(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) ||
                            (down && ui.over(bounds(ui,heldSkip)));
            if (focus!=heldSkip || !held) heldSkip=ControlCount;
            else if ((repeatAfter-=dt)<=0) {
                seek(focus==SkipBack?-5:5);
                repeatAfter=.13f;
            }
        }

        const float wheel=GetMouseWheelMove();
        if (wheel && tab==Power && windows() && (ui.over({768,146,482,390}) || (!watchingPower && ui.over(ui.graph)))) {
            selectPower(std::clamp(powerIndex+(wheel>0?-1:1),0,windows()-1));
            focus=PowerRow;
        } else if (wheel && ui.over({768,146,482,390}) && (tab==Highlights || overflow())) {
            navigate(wheel>0?-1:1);
            focus=panelControl(focus);
        } else if (wheel) seek(wheel*2);
        // Keep established shortcuts as optional accelerators.
        if (IsKeyPressed(KEY_TAB) || PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) {
            messageTime=0;
            changeTab((tab+1)%TabCount);
            focus=Control(HighlightsTab+tab);
        }
        if (IsKeyPressed(KEY_E) || PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT)) saveFlight();
        if (IsKeyPressed(KEY_SPACE) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) toggle();
        if (IsKeyPressed(KEY_V) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)) speed=speed==1?.25f:1;
        if (IsKeyPressed(KEY_F) || dodgeFlick.y<-.7f) restartFlight();
        if (IsKeyPressed(KEY_J) || dodgeFlick.x<-.71f) seek(-5);
        if (IsKeyPressed(KEY_L) || dodgeFlick.x>.71f) seek(5);
        return Action::None;
    }
    bool viewer(float dt) {
        const Layout ui;
        const auto action=controls(dt,ui);
        drawScreen(ui);
        return action==Action::Back;
    }
    void draw() const;
    void drawScreen(const Layout& ui) const;
    void drawMap(Rectangle bounds,bool heat,const Vector2* mouse=nullptr) const;
    void drawPowerChart() const;
    void drawPowerList(const Layout& ui) const;
    void drawPanel(const Layout& ui) const;
    void drawPlayback(const Layout& ui) const;
};
} // namespace passage

#include "blackBoxView.inl"
#include "blackBoxPower.inl"
