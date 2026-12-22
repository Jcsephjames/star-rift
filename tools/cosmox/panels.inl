#pragma once

namespace studio {
namespace prompts {
// Match the face-button order used in Arcade. These are inline hints, not a
// second row of controls taking space away from the model.
inline void badge(const char* label,float x,float y,Color tone) {
    DrawCircleV({x,y},13,tone);
    text(label,x,y,16,ink,.5f);
}
inline void bumper(const char* label,float x,float y) {
    box({x-17,y-11,34,22},raised,border);
    text(label,x,y,13,paper,.5f);
}
inline void surface() {
    DrawRectangle(left,0,width-left,height,panel);
    line(left,0,left,height,border);
}
inline void focus(Rectangle r) {
    DrawRectangleRec(r,selected);
    DrawRectangle(int(r.x),int(r.y),4,int(r.height),mint);
}
}

inline void Workshop::controls() {
    const bool pad=ArcadePad()>=0;
    DrawRectangleGradientV(0,0,left,114,Fade(ink,.94f),Fade(ink,0));
    const bool nameHot=!choosingSlot && mouse.hot({27,17,386,52});
    if (pad) prompts::badge("Y",50,43,copper);
    const float nameX=pad?77:38;
    const std::string label=design().name.empty() ? "Name your ship" : design().name;
    text(label,nameX,43,22,nameHot?mint:paper,0,0,310);
    const float pen=nameX+std::min(310.f,MeasureTextEx(font,label.c_str(),22,0).x)+22;
    line(pen-5,48,pen+5,38,nameHot?mint:muted,4);
    line(pen+6,37,pen+8,35,nameHot?mint:muted,4);
    line(pen-8,51,pen-6,49,nameHot?mint:muted,2);
    if (nameHot && mouse.click && !choosingSlot) focus(Input::Nickname);

    const bool canSave=!trying() && previewEffect<0;
    const bool saveHot=canSave && mouse.hot({left-209,17,185,52});
    if (pad) prompts::badge("X",left-172,43,canSave?Color{124,204,255,255}:muted);
    text(choosingSlot?"Select slot":"Save design",left-35,43,19,!canSave?muted:saveHot?paper:mint,1);
    if (dirty(id)) DrawCircleV({left-20,43},4,copper);
    if (saveHot && mouse.click) beginSave();
}

inline void Workshop::inspection() {
    const bool pad=ArcadePad()>=0;
    DrawRectangleGradientV(0,742,left,158,Fade(ink,0),Fade(ink,.92f));
    const bool hot=mouse.hot({24,822,160,60});
    if (pad) prompts::badge("B",49,854,{255,143,139,255});
    else arrow(43,854,-1,hot?mint:paper);
    text(previewEffect>=0?"End preview":trying()?"End trial":choosingSlot?"Cancel":"Hangar",pad?75:62,854,18,hot?mint:paper);
    if (hot && mouse.click) back();
    if (trying() || noticeUntil>clock) {
        std::string msg=notice;
        if (noticeUntil<=clock) msg=trial>=0 ? std::string(rewards[trial].name)+" trial   /   "+rewards[trial].goal :
            std::string(presets[trialPreset].name)+" trial   /   "+collectionGoals[trialPreset];
        const float w=std::min(870.f,MeasureTextEx(font,msg.c_str(),17,0).x+36);
        box({(left-w)/2,760,w,43},Fade(ink,.97f),border);
        text(msg,left/2,781,17,trying()?copper:mint,.5f,0,w-22);
    }
    text(pad?"LB / RB   Tabs       RS   Rotate       LT / RT   Zoom":"Drag to rotate     Scroll to zoom",
         left-35,854,16,muted,1);
}

inline void Workshop::paintPage() {
    const int preset=paint().preset;
    text("COLOURS",1020,124,15,muted,0,2);
    text(preset<0?"Custom":presets[preset].name,1410,124,16,paper,1);
    for (int i=0;i<6;++i) {
        const float y=157+70.f*i;
        const Rectangle r{1006,y,418,66};
        const bool hot=mouse.hot(r), active=row==i;
        if (active) prompts::focus(r);
        else if (hot) DrawRectangleRec(r,raised);
        if (hot && mouse.click) editColour(i);
        box({1025,y+15,52,36},paint().colors[i],Fade(paper,.33f));
        text(parts[i],1098,y+33,20,active?mint:paper);
        if (active || hot) arrow(1396,y+33,1,active?mint:muted);
    }

    line(1020,596,1410,596,border);
    text("SURFACE",1020,632,15,muted,0,2);
    for (int i=0;i<2;++i) {
        const float y=661+i*80.f;
        const Slider slider=i==0 ? Slider::Metal : Slider::Wear;
        const Rectangle area{1006,y,418,74};
        float& amount=i==0?paint().metal:paint().wear;
        const bool hot=mouse.hot(area,MOUSE_CURSOR_RESIZE_EW);
        if (hot && mouse.click) {
            row=i+6;
            drag=slider;
            before();
        }
        if (drag==slider) amount=Clamp((mouse.pos.x-1027)/375,0,1);
        if (row==i+6) prompts::focus(area);
        else if (hot) DrawRectangleRec(area,raised);
        text(i==0?"Metallic finish":"Weathering",1027,y+23,18,paper);
        text(TextFormat("%d%%",int(std::round(amount*100))),1403,y+23,17,mint,1);
        const float x=1027+375*amount;
        line(1027,y+51,1402,y+51,border,5);
        if (x>1027) line(1027,y+51,x,y+51,mint,5);
        DrawCircleV({x,y+51},7,paper);
    }
}

inline void Workshop::colourPanel() {
    const bool pad=ArcadePad()>=0;
    prompts::surface();
    text(parts[channel],1020,64,29,paper);
    text("Original",1020,123,16,muted);
    text("New",1222,123,16,muted);
    box({1020,146,189,41},tint(paint(),channel),border);
    box({1221,146,189,41},pending,border);

    const auto hue=ColorFromHSV(hsv.x,1,1);
    DrawRectangleGradientH(int(picker.x),int(picker.y),int(picker.width),int(picker.height),WHITE,hue);
    DrawRectangleGradientV(int(picker.x),int(picker.y),int(picker.width),int(picker.height),Fade(BLACK,0),BLACK);
    Vector2 target{picker.x+picker.width*hsv.y,picker.y+picker.height*(1-hsv.z)};
    DrawCircleV(target,11,ink);
    DrawCircleV(target,9,paper);
    DrawCircleV(target,6,pending);
    for (int i=0;i<6;i++) {
        int x=int(spectrum.x+i*spectrum.width/6);
        DrawRectangleGradientH(x,int(spectrum.y),int(spectrum.width/6),int(spectrum.height),
                               ColorFromHSV(i*60.f,1,1),ColorFromHSV((i+1)*60.f,1,1));
    }
    float hx=spectrum.x+spectrum.width*hsv.x/360;
    box({hx-5,spectrum.y-5,10,33},WHITE,ink);
    text(pad?"Left stick   Shade":"Arrow keys   Shade",1020,640,16,muted);
    text(pad?"LB / RB   Hue":"Q / E   Hue",1410,640,16,muted,1);
    const bool hot=mouse.hot({1019,694,391,63},MOUSE_CURSOR_IBEAM);
    if (pad) prompts::badge("X",1034,725,{124,204,255,255});
    text("Hex colour",pad?1060:1020,725,18,paper);
    box({1254,702,156,46},ink,hot?mint:border);
    text("#"+hexValue(pending),1332,725,18,hot?mint:paper,.5f,1.6f);
    if (hot && mouse.click) focus(Input::Hex);
    line(1020,804,1410,804,border);
    if (mouse.button({1020,828,178,49},pad?"B   Back":"Back")) { precise=false; pending=tint(paint(),channel); }
    if (mouse.button({1210,828,200,49},pad?"A   Apply":"Apply",true)) finishColour(true);
}

inline void Workshop::collectionPage() {
    const Rectangle factory{1006,104,418,57};
    const bool reset=mouse.hot(factory);
    if (collection==0) prompts::focus(factory);
    else if (reset) DrawRectangleRec(factory,raised);
    text("Factory finish",1021,132,18,collection==0?mint:paper);
    if (paint().preset==0) check(1397,132,mint);
    if (reset && mouse.click) choosePreset(0);
    for (int i=1;i<presetCount;i++) {
        float x=1006+214.f*((i-1)%2), y=176+130.f*((i-1)/2);
        Rectangle r{x,y,204,120};
        bool hot=mouse.hot(r), focused=collection==i;
        if (hot && mouse.click) choosePreset(i);
        box(r,focused?selected:hot?raised:ink,focused?mint:BLANK,2);
        if (gallery.shown==id) texture(gallery.finishes[i],{x+21,y,162,88});
        if (!original.collectionUnlocked[id][i]) {
            DrawCircleV({x+183,y+19},14,ink);
            DrawRing({x+183,y+16},4,6,180,360,16,copper);
            box({x+176,y+16,14,11},copper);
        } else if (paint().preset==i) check(x+182,y+19,mint);
        text(presets[i].name,x+102,y+100,17,focused?mint:paper,.5f);
    }
}

inline void Workshop::awardsPage() {
    const int count=int(std::count(original.unlocked[id].begin(),original.unlocked[id].end(),true));
    text(TextFormat("%d OF %d EARNED",count,rewardCount),1020,126,15,muted,0,2);
    for (int i=0;i<rewardCount;++i) {
        const float y=160+93.f*i;
        const Rectangle r{1006,y,418,88};
        const bool hot=mouse.hot(r),earned=original.unlocked[id][i];
        if (hot && mouse.click) toggleAward(i);
        const bool active=(trial<0 ? paint().reward:trial)==i;
        if (i==award) prompts::focus(r);
        else if (hot) DrawRectangleRec(r,raised);
        if (earned) check(1034,y+43,mint);
        else {
            DrawRing({1034,y+40},6,8,180,360,20,muted);
            box({1025,y+39,18,14},muted);
            DrawCircleV({1034,y+45},2,ink);
        }
        text(rewards[i].name,1064,y+29,18,paper);
        text(rewards[i].goal,1064,y+57,15,muted,0,0,346);
        if (active) text(earned?"Equipped":"Trial",1406,y+29,14,earned?mint:copper,1);
    }
}

inline void Workshop::editor() {
    const bool pad=ArcadePad()>=0;
    prompts::surface();
    constexpr const char* pages[]{"Paint","Collections","Effects","Rewards","My Designs"};
    constexpr float edge[]{990,1055,1164,1243,1332,1440};
    line(left,87,width,87,border);
    for (int i=0;i<int(Tab::Count);i++) {
        Rectangle r{edge[i],0,edge[i+1]-edge[i],86};
        const bool hot=mouse.hot(r);
        if (hot && mouse.click && !choosingSlot) changeTab(i);
        const bool active=tab==Tab(i);
        if (active) line(edge[i],86,edge[i+1],86,mint,3);
        const auto tint=active?mint:hot?paper:muted;
        const float x=r.x+r.width/2;
        if (i==0) {
            DrawCircleV({x,33},8,tint);
            DrawTriangle({x,17},{x-7,30},{x+7,30},tint);
            line(x-4,33,x-2,36,panel,2);
        } else if (i==1) {
            for (int j=0;j<3;j++) {
                const float y=22+j*6;
                line(x-11,y,x,y+5,tint,2);
                line(x,y+5,x+11,y,tint,2);
            }
        } else if (i==2) {
            for (int j=-1;j<=1;j++) line(x-10,33.f+j*7,x+(j?4:10),33.f+j*7-6,tint,2.5f);
        } else if (i==3) {
            DrawRing({x,27},6,9,0,360,24,tint);
            line(x-3,34,x-6,41,tint,4);
            line(x+3,34,x+6,41,tint,4);
        } else {
            for (int j=0;j<4;j++) DrawRectangle(int(x-10+12*(j%2)),20+12*(j/2),8,8,tint);
        }
        text(pages[i],x,61,15,tint,.5f,0,r.width-6);
    }
    switch (tab) {
        case Tab::Paint: paintPage(); break;
        case Tab::Collections: collectionPage(); break;
        case Tab::Awards: awardsPage(); break;
        case Tab::Designs: designsPage(); break;
        case Tab::Effects: effectsPage(); break;
        case Tab::Count: break;
    }
    line(1020,829,1410,829,border);
    const char* action=tab==Tab::Designs ? (choosingSlot?"Save here":entry().used?"Manage":"Save here") :
        tab==Tab::Effects ? (effect%2?"Edit colour":previewEffect<0?"Next style":
            original.owns(effectKind(),previewEffect)?"Apply style":"Buy style") :
        tab==Tab::Collections ? (trialPreset==collection?"End trial":original.collectionUnlocked[id][collection]?"Apply":"Try on") :
        tab==Tab::Paint ? "Edit colour" :
        original.unlocked[id][award] ? (paint().reward==award ? "Remove" : "Equip") :
        trial==award ? "End trial" : "Try on";
    if (tab==Tab::Effects && effect%2==0 && previewEffect>=0 &&
        !original.owns(effectKind(),previewEffect) && effectItem(effectKind(),previewEffect).price>original.credits)
        text(TextFormat("Need %d more CR",effectItem(effectKind(),previewEffect).price-original.credits),
             1020,864,16,copper,0,0,184);
    else if (tab==Tab::Paint && row>=6) text("Left / right   Adjust",1019,864,16,muted);
    else if (pad) {
        prompts::badge("A",1032,864,mint);
        text(action,1056,864,17,paper);
    } else text(std::string("Enter   ")+action,1020,864,16,muted);

    if (tab==Tab::Designs) {
        text(choosingSlot?"Choose a slot":"Five slots per ship",1410,864,15,muted,1);
        return;
    }
    auto& edits=this->edits();
    auto undo=[&](float x,const char* name,bool redo) {
        if ((redo?edits.redo:edits.undo).empty()) return;
        const bool hot=mouse.hot({x-50,840,100,50});
        text(name,x,864,16,hot?mint:muted,.5f);
        if (hot && mouse.click) step(redo);
    };
    undo(1260,pad?"L3   Undo":"Undo",false);
    undo(1371,pad?"R3   Redo":"Redo",true);
}

inline void Workshop::effectsPage() {
    constexpr const char* labels[]{"ENGINE EXHAUST","FLIGHT TRAIL","VICTORY"};
    constexpr int fields[]{4,6,7};
    text(TextFormat(embedded?"%d Arcade CR":"%d CR",original.credits),1410,132,18,copper,1,0,184);
    for (int i=0;i<3;i++) {
        const float y=132+238.f*i;
        text(labels[i],1020,y,15,muted,0,2);
        const int n=i*2;
        const auto kind=EffectKind(i);
        const Rectangle selector{1006,y+27,418,72}, colour{1006,y+104,418,72};
        bool hot=mouse.hot(selector);
        const int direction=mouse.pos.x<1080 ? -1 : mouse.pos.x>1350 ? 1 : 0;
        if (hot && mouse.click) {
            setEffect(n);
            if (direction) changeEffect(direction);
            else applyEffect();
        }
        if (effect==n) prompts::focus(selector);
        else if (hot) DrawRectangleRec(selector,raised);
        arrow(1035,y+63,-1,hot && direction<0?mint:muted);
        arrow(1395,y+63,1,hot && direction>0?mint:muted);
        const int index=shownStyle(kind);
        const auto& item=effectItem(kind,index);
        const bool owned=original.owns(kind,index);
        const bool browsing=index!=style(paint(),kind);
        text(item.name,1215,y+(browsing?49:63),21,effect==n?mint:paper,.5f);
        if (browsing) {
            if (!owned) {
                const char* label=TextFormat("Buy for %d CR",item.price);
                const float x=1215-MeasureTextEx(font,label,16,0).x/2-11;
                DrawRing({x,y+74},4,6,180,360,16,copper);
                box({x-7,y+74,14,11},copper);
                text(label,1226,y+77,16,copper,.5f);
            } else text(item.price?"Owned   /   Apply":"Free   /   Apply",1215,y+77,16,paper,.5f);
        }
        hot=mouse.hot(colour);
        if (hot && mouse.click) { setEffect(n+1); editColour(fields[i]); }
        if (effect==n+1) prompts::focus(colour);
        else if (hot) DrawRectangleRec(colour,raised);
        box({1025,y+123,54,34},tint(paint(),fields[i]),Fade(paper,.35f));
        text(parts[fields[i]],1098,y+140,19,effect==n+1?mint:paper);
        arrow(1395,y+140,1,muted);
        if (i<2) line(1020,y+204,1410,y+204,border);
    }
}
} // namespace studio
