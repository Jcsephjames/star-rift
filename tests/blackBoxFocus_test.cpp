// Headless input test. Real layout transforms and controls, no window or saves.
#include "../tools/hangar/studies/hall/blackBoxCareer.hpp"
#include <cassert>
#include <cstdio>

using Box=passage::BlackBox;
using Action=Box::Action;
namespace {
int pad=-1, key=0;
Vector2 mouse{},delta{},stick{};
bool pressed=false,held=false;
bool holdingConfirm=false;
float wheel=0;
constexpr int up=GAMEPAD_BUTTON_LEFT_FACE_UP,down=GAMEPAD_BUTTON_LEFT_FACE_DOWN;
constexpr int left=GAMEPAD_BUTTON_LEFT_FACE_LEFT,right=GAMEPAD_BUTTON_LEFT_FACE_RIGHT;
constexpr int accept=GAMEPAD_BUTTON_RIGHT_FACE_DOWN,back=GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
}

int GetScreenWidth() { return 1600; }
int GetScreenHeight() { return 1000; }
bool IsKeyPressed(int k) { return key==k; }
bool IsKeyDown(int) { return false; }
bool IsGamepadButtonDown(int,int b) { return b==accept && holdingConfirm; }
bool IsGamepadAvailable(int index) { return index==0; }
bool IsGamepadButtonPressed(int,int b) { return pad==b; }
float GetGamepadAxisMovement(int,int axis) {
    if (axis==GAMEPAD_AXIS_LEFT_X) return stick.x;
    if (axis==GAMEPAD_AXIS_LEFT_Y) return stick.y;
    return 0;
}
Vector2 GetMousePosition() { return mouse; }
Vector2 GetMouseDelta() { return delta; }
bool IsMouseButtonPressed(int b) { return b==MOUSE_BUTTON_LEFT && pressed; }
bool IsMouseButtonDown(int b) { return b==MOUSE_BUTTON_LEFT && held; }
float GetMouseWheelMove() { return wheel; }

namespace {
Action frame(Box& box,int button=-1,int k=0) {
    pad=button;
    key=k;
    UpdateMenuStick();
    const auto action=box.controls(0,{});
    pad=-1;
    key=0;
    pressed=held=false;
    delta={};
    wheel=0;
    return action;
}
Action click(Box& box,Rectangle rect) {
    const Box::Layout ui;
    mouse=Vector2Add(ui.origin,Vector2Scale({rect.x+.5f*rect.width,rect.y+.5f*rect.height},ui.scale));
    pressed=held=true;
    return frame(box);
}
Box flight() {
    Box box;
    auto& run=box.record;
    run.path.resize(2);
    run.path.back().time=40;
    run.file="example.csv";
    box.files.push_back(run.file);
    run.outcome="victory";
    for (int i=0;i<9;i++) run.analysis.highlights.push_back({"Moment","",float(i),float(i+3)});
    run.analysis.damage.resize(8);
    run.analysis.equipment.resize(9);
    box.resetView();
    return box;
}

void playback() {
    auto box=flight();
    frame(box);
    assert(box.focus==Box::PlayPause);
    frame(box,accept);
    assert(!box.playing);
    frame(box,right);
    frame(box,right);
    assert(box.focus==Box::SkipAhead && box.cursor==0);
    frame(box,accept);
    frame(box,accept);
    assert(box.cursor==10 && box.focus==Box::SkipAhead && !box.playing);
    holdingConfirm=true;
    box.controls(.2f,{});
    assert(box.cursor==10);
    box.controls(.21f,{});
    assert(box.cursor==15);
    holdingConfirm=false;
    box.controls(.5f,{});
    assert(box.cursor==15);
    frame(box,left);
    frame(box,accept);
    assert(box.cursor==10);
    stick.x=1;
    frame(box);
    frame(box); // A held stick should move once until released.
    assert(box.focus==Box::SkipAhead);
    stick={};
    frame(box);
    frame(box,-1,KEY_RIGHT);
    frame(box,-1,KEY_ENTER);
    assert(box.speed==.25f);
    frame(box,right);
    frame(box,accept);
    assert(box.speed==1 && box.cursor==0 && box.playing);
    frame(box,up);
    assert(box.onTimeline());
    frame(box,right);
    frame(box,accept);
    assert(box.cursor==5 && !box.playing);
    frame(box,down);
    assert(box.focus==Box::Whole);
    frame(box,down);
    assert(frame(box,accept)==Action::Career);
    box.focusCareer();
    frame(box,left);
    assert(box.focus==Box::Next);
    frame(box,accept);
    assert(box.focus==Box::Next);
    frame(box,left);
    assert(box.focus==Box::Previous);
    frame(box,left);
    assert(frame(box,accept)==Action::Back);
    frame(box,left);
    assert(frame(box,accept)==Action::Deck);
    frame(box,left);
    assert(box.focus==Box::Export);
}

void panels() {
    auto box=flight();
    box.messageTime=5;
    frame(box,down); // Career
    assert(box.messageTime==0);
    frame(box,down); // active tab
    frame(box,right);
    assert(box.focus==Box::ReportTab && box.tab==Box::Highlights); // no Impact on victory
    frame(box,accept);
    assert(box.tab==Box::Report);
    frame(box,down);
    frame(box,accept);
    assert(box.scroll==3);
    frame(box,left);
    frame(box,accept);
    assert(box.scroll==0);
    frame(box,up);
    frame(box,right);
    frame(box,down);
    frame(box,accept);
    assert(box.tab==Box::Equipment && box.scroll==2);
    frame(box,up);
    frame(box,right);
    assert(box.focus==Box::PowerTab);
    frame(box,right);
    frame(box,down);
    for (int i=0;i<7;i++) frame(box,down);
    assert(box.onHighlight() && box.highlighted==7 && box.first==2);
    frame(box,accept);
    assert(box.start==7 && box.end==10);
    frame(box,left);
    assert(box.focus==Box::PlayPause);
    box.record.outcome="death";
    box.record.analysis.highlights.front().fatal=true;
    box.direct=true;
    box.resetView();
    box.finalMoments();
    frame(box,up);
    frame(box,up);
    assert(box.focus==Box::Replay);
    box.advance(3);
    frame(box,accept);
    assert(box.cursor==32 && box.speed==.25f);
    frame(box,up);
    frame(box,up);
    frame(box,left);
    assert(box.focus==Box::Close && frame(box,accept)==Action::Back);
    frame(box,right);
    assert(box.focus==Box::Export);
}

void progressionControls() {
    const Box::Layout ui;
    auto box=flight();
    auto& b=box.record.build;
    box.record.path.back().time=420;
    for (int i=0;i<14;++i) {
        passage::BuildProgression::Window w;
        w.start=30*i;
        w.end=w.start+30;
        b.windows.push_back(w);
    }
    b.breakout=4;
    b.breakoutMinute.start=120;
    b.breakoutMinute.end=180;
    b.spike=10;
    frame(box,down);
    frame(box,down);
    frame(box,left); // One step left from Highlights.
    assert(box.focus==Box::PowerTab);
    frame(box,accept);
    assert(box.tab==Box::Power && box.focus==Box::PowerMarker && box.marker==0 && box.powerIndex==4);
    frame(box,accept);
    assert(box.watchingPower && box.playing && box.start==115 && box.end==180);
    assert(frame(box,back)==Action::None && !box.watchingPower && !box.playing);
    frame(box,right);
    frame(box,accept);
    assert(box.marker==1 && box.start==295 && box.end==330 && box.watchingPower);
    frame(box,accept);
    assert(!box.watchingPower && box.focus==Box::PowerMarker);
    frame(box,down);
    assert(box.focus==Box::PowerRow && box.powerIndex==10 && box.marker==-1);
    frame(box,left);
    assert(box.powerIndex==5);
    frame(box,down);
    frame(box,accept);
    assert(box.start==180 && box.end==210 && box.watchingPower);
    frame(box,back);
    click(box,ui.graph); // Centre of the graph is the end of the preceding bin.
    assert(box.powerIndex==6 && box.watchingPower && box.cursor==180);
    click(box,ui.marker(0));
    assert(box.marker==0 && box.watchingPower && box.cursor==115);
    click(box,ui.window(0));
    assert(box.marker==-1 && box.powerIndex==2 && box.cursor==60);
    wheel=-1;
    frame(box);
    assert(box.powerIndex==3 && !box.watchingPower);
    b.breakout=b.spike=-1;
    box.resetView();
    box.cursor=395;
    click(box,ui.tab(Box::Power,false));
    assert(box.focus==Box::PowerRow && box.powerIndex==13);
    frame(box,down);
    assert(box.onTimeline());
    frame(box,up);
    assert(box.focus==Box::PowerRow && frame(box,back)==Action::Back);
    using Career=passage::CareerScreen;
    Career screen;
    screen.report.form.resize(10);
    screen.changeSection(Career::Recent);
    assert(screen.pageCount()==1);
    screen.focus=Career::Rows;
    for (int i=0;i<9;++i) screen.move(0,1);
    assert(screen.index==9 && screen.first()==0);
    b.breakout=4;
    screen.report.form.back().file=box.record.file;
    screen.report.form.back().breakoutWave=9;
    screen.move(1,0);
    assert(screen.focus==Career::Watch);
    screen.activate(box);
    assert(screen.reviewing && box.tab==Box::Power && box.focus==Box::PowerMarker);
    assert(!box.playing && box.cursor==120);
    frame(box,accept);
    assert(box.watchingPower && box.start==115 && box.end==180);
}

void pointerAndEmptyState() {
    const Box::Layout ui;
    Box empty;
    assert(frame(empty,accept)==Action::Career);
    frame(empty,right);
    assert(frame(empty,accept)==Action::Deck);
    frame(empty,right);
    assert(frame(empty,accept)==Action::Back);
    assert(click(empty,ui.career)==Action::Career);
    assert(frame(empty,back)==Action::Back);
    empty.direct=true;
    frame(empty,left);
    frame(empty,right);
    assert(frame(empty,accept)==Action::Back);

    auto box=flight();
    click(box,ui.skip(1));
    assert(box.cursor==5);
    frame(box,left);
    frame(box,accept); // Stationary mouse still over +5.
    assert(box.cursor==0);
    click(box,ui.timeline);
    assert(box.cursor==20 && !box.playing);
    held=true;
    mouse.x=2000;
    frame(box);
    assert(box.cursor==40);
    frame(box);
    assert(!box.dragging);
    click(box,ui.highlight(3));
    assert(box.highlighted==3 && box.start==3);
    wheel=-1;
    frame(box);
    assert(box.highlighted==4);
    assert(click(box,ui.home)==Action::Deck);
    assert(click(box,ui.back)==Action::Back);
    assert(click(box,ui.career)==Action::Career);
}
void careerControls() {
    using Career=passage::CareerScreen;
    Career screen;
    auto box=flight();
    screen.active=true;
    screen.report.ships.resize(14);
    for (int i=0;i<12;++i) screen.archive.ships.push_back("Ship "+std::to_string(i));
    auto press=[&](int b) {
        pad=b;
        UpdateMenuStick();
        auto action=screen.controls(.016f,{},box);
        pad=-1;
        return action;
    };
    press(accept);
    assert(screen.focus==Career::Rows);
    press(accept);
    assert(screen.active && screen.messageTime>0 && box.record.file=="example.csv");
    for (int i=0;i<6;++i) press(down);
    assert(screen.index==6 && screen.first()==6 && screen.pageCount()==3);
    press(left);
    assert(screen.section==Career::Waves && screen.focus==Career::Tabs);
    press(right);
    assert(screen.section==Career::Ships && screen.focus==Career::Tabs);
    press(up);press(right);press(right);press(accept);
    assert(screen.focus==Career::Ship && screen.option==0);
    press(up);
    assert(screen.option==12 && screen.optionStart==4);
    press(back);
    assert(screen.option==-1 && screen.filter.ship.empty());
    press(accept);press(down);press(accept);
    assert(screen.option==-1 && screen.filter.ship=="Ship 0" && screen.focus==Career::Tabs);
    press(up);press(right);press(right);press(right);press(accept);
    assert(screen.filter.ship.empty() && !screen.count());
    press(down);
    assert(screen.focus==Career::Sort);
    press(accept);
    assert(screen.order==1 && screen.focus==Career::Sort);
    assert(press(back)==Action::Back);
    assert(press(GAMEPAD_BUTTON_LEFT_TRIGGER_1)==Action::Deck);
}
}

int main() {
    playback();
    panels();
    progressionControls();
    pointerAndEmptyState();
    careerControls();
    std::puts("Black Box D-pad, stick, keyboard, pointer and empty-state controls passed");
}
