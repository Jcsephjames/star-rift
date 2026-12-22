#pragma once
namespace passage {
inline bool Jukebox::input(Vector2 p,float dt) {
    const bool click=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    const bool held=IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    const float wheel=GetMouseWheelMove();
    const bool accept=ConfirmPressed();
    const int dx=int(IsKeyPressed(KEY_RIGHT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
                -int(IsKeyPressed(KEY_LEFT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
    const int dy=int(IsKeyPressed(KEY_DOWN) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN))
                -int(IsKeyPressed(KEY_UP) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_UP));
    // Keep the selection when a stationary mouse is over a newly opened view.
    const bool moved=lastPointer.x!=-1000 && (std::abs(p.x-lastPointer.x)>.25f || std::abs(p.y-lastPointer.y)>.25f);
    lastPointer=p;
    if (page==Naming) return nameInput(p,dx,dy,click,moved);
    if (IsKeyPressed(KEY_SPACE)) toggle();
    if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_D)) seek(audio.elapsed()+(IsKeyPressed(KEY_D)?5:-5));
    if (!held && (dragging || seeking)) finishEdit();
    auto slider=[&](){return page==Tone ? eq(band) : level(column);};
    auto drag=[&](){
        if (seeking) {
            auto bar=timeline();
            if (prepare()) seek(audio.length()*(p.x-bar.x)/bar.width);
        } else {
            const auto r=slider();
            const float f=std::clamp((p.x-r.x-16)/(r.width-32),0.f,1.f);
            change(int(std::round(minValue(band)+f*(maxValue(band)-minValue(band)))));
        }
    };
    if (dragging || seeking) {drag();return true;}
    // Confirm a slider to adjust it with the same directions used to navigate.
    if (adjusting && !click) {
        if (accept || dy) {finishEdit();return false;}
        const float x=PadAxis(GAMEPAD_AXIS_LEFT_X);
        const int key=int(IsKeyDown(KEY_RIGHT)||PadDown(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)||x>.6f)
                     -int(IsKeyDown(KEY_LEFT)||PadDown(GAMEPAD_BUTTON_LEFT_FACE_LEFT)||x<-.6f);
        const int direction=dx?dx:key;
        if (!direction) heldDirection=0;
        else {
            repeat-=dt;
            if (dx || direction!=heldDirection || repeat<=0) {
                if (focus==Position) seek(audio.elapsed()+5.f*direction);
                else change(selected().value[band]+direction*(band?1:5));
                repeat=heldDirection==direction ? (focus==Position?.2f:.085f) : .32f;
            }
            heldDirection=direction;
        }
        return false;
    }
    if (adjusting) finishEdit();
    bool pointer=false;
    auto hit=[&](Rectangle r) {
        if (!CheckCollisionPointRec(p,r)) return false;
        pointer=true;
        return click || wheel || (moved && !dx && !dy && !accept);
    };
    auto wrap=[](int n,int size){return (n+size)%size;};
    const int delta=dy?dy:wheel>0?-1:wheel<0?1:0;

    if (page==Editions || page==Sources) {
        const bool sources=page==Sources;
        const int count=sources?int(std::size(records::mixSongs)):records::cutCount(list()[row]);
        if (sources) {
            if (delta) choice=wrap(choice+delta,count);
            if (dx && column<3) action=1-action;
        } else if (focus==Done) {
            if (delta) {choice=delta>0?0:count-1;focus=Songs;}
        } else {
            if (delta) {
                const int next=choice+delta;
                if (next<0 || next>=count) focus=Done;
                else choice=next;
            }
        }
        if (!sources && hit(doneButton())) focus=Done;
        for (int i=0;i<count;++i) {
            if (sources) {
                if (hit({18.f,105.f+83*i,315,72})) {choice=i;focus=Songs;}
                for (int k=0;k<(column==3?1:2);++k)
                    if (hit(sourceCell(i,k,column))) {choice=i;action=k;focus=Songs;}
            } else if (hit(versionRow(i))) {choice=i;focus=Songs;}
        }
        if (accept || (click && pointer)) {
            if (focus==Done) back();
            else if (sources) loadTape(records::mixSongs[choice],action!=0);
            else setCut(choice);
        }
        return pointer;
    }

    if (page==Crate || page==Desk) {
        if (hit(playButton())) focus=Play;
        if (hit(timeline())) {
            focus=Position;
            if (wheel) seek(audio.elapsed()+(wheel>0?5:-5));
        }
        if (pointer && (click || moved || wheel)) hover={-1,-1};
        if ((focus==Play || focus==Position) && !(click && !pointer)) {
            if (dx) focus=focus==Play?Position:Play;
            if (accept || (click && pointer)) {
                if (focus==Play) toggle();
                else if (click) {seeking=true;drag();}
                else adjusting=true;
            }
            if (dy) {
                if (page==Desk) focus=dy>0?Switch:Detail;
                else if (dy>0 || list().empty()) focus=Shelves;
                else {focus=Songs;row=int(list().size())-1;}
            }
            if (dx || dy || accept || pointer) return pointer;
        }
        if (page==Crate) return crateInput(p,dx,dy,accept,click,moved,wheel);
    }

    if (page==Tone) {
        if (focus==Control && dx) action=wrap(action+dx,3);
        if (dy) {
            if (focus==Done) {focus=dy>0?Fader:Control;band=1;}
            else if (focus==Control) {focus=dy>0?Done:Fader;band=3;}
            else if (band+dy<1) focus=Done;
            else if (band+dy>3) focus=Control;
            else band+=dy;
        }
        if (hit(doneButton())) focus=Done;
        for (int b=1;b<4;++b) if (hit(eq(b))) {focus=Fader;band=b;}
        for (int a=0;a<3;++a) if (hit(tapeAction(a))) {focus=Control;action=a;}
    } else {
        if (focus==Switch || focus==Save) {
            if (dx) focus=focus==Switch?Save:Switch;
            if (dy) focus=dy>0?Tape:Play;
        } else if (focus==Tape || focus==Fader || focus==Detail) {
            if (dx) column=wrap(column+dx,4);
            if (dy) {
                if (focus==Tape) focus=dy>0?Fader:column==3?Switch:Save;
                else if (focus==Fader) focus=dy>0?Detail:Tape;
                else focus=dy>0?Play:Fader;
            }
        }
        if (hit(switchButton())) focus=Switch;
        if (hit(saveButton())) focus=Save;
        for (int i=0;i<4;++i) {
            if (hit(slot(i))) {focus=Tape;column=i;}
            if (hit(level(i))) {focus=Fader;column=i;}
            if (hit(detail(i))) {focus=Detail;column=i;}
        }
    }
    if (focus==Fader && wheel && CheckCollisionPointRec(p,slider()))
        change(selected().value[band]+(wheel>0?1:-1)*(band?1:5));
    if (accept || (click && pointer)) {
        switch(focus) {
        case Switch:openCrate();break;
        case Save:beginNaming();break;
        case Tape:openSources(column);break;
        case Detail:page=Tone;focus=Fader;band=1;action=0;break;
        case Done:back();break;
        case Control:channelAction();break;
        case Fader:
            if (click) {dragging=true;drag();}
            else adjusting=true;
            break;
        default:break;
        }
    }
    return pointer;
}
} // namespace passage
