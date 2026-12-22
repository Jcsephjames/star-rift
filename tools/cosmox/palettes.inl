#pragma once

namespace studio {
inline void Workshop::editColour(int index) {
    editing=true;
    precise=false;
    channel=index;
    if (tab==Tab::Paint) row=index;
    pending=tint(paint(),index);
    palette=swatch=0;
    // Start on the nearest owned shade. An exact legacy colour can always
    // be retained by cancelling, even when no swatch represents it.
    int nearest=3*256*256;
    for (int i=0;i<precision;++i) {
        if (!original.owns(i)) continue;
        for (int j=0;j<swatchCount;++j) {
            const Color c=palettes[i].colors[j];
            const int r=int(c.r)-pending.r,g=int(c.g)-pending.g,b=int(c.b)-pending.b;
            const int distance=r*r+g*g+b*b;
            if (distance<nearest) { nearest=distance; palette=i; swatch=j; }
        }
    }
    selectPalette(palette);
    if (tab==Tab::Paint && (index==4 || index==5)) gallery.camera.focus(index==4);
}

inline void Workshop::finishColour(bool apply) {
    if (apply && ColorToInt(pending)!=ColorToInt(tint(paint(),channel))) {
        before();
        // A temporary exhaust, trail or victory preview must never come along
        // with a swatch, even if it was visible throughout colour editing.
        applyTint(paint());
    }
    editing=precise=false;
    drag=Slider::None;
    if (tab==Tab::Paint && channel==4) gallery.camera.focus(false);
}

inline void Workshop::selectPalette(int index) {
    palette=(index+paletteCount)%paletteCount;
    pending=palette==precision ? tint(paint(),channel) : palettes[palette].colors[swatch];
}

inline void Workshop::applySwatch() {
    if (!original.owns(palette)) {
        if (original.credits>=palettes[palette].price) ask(Dialog::Buy);
        return;
    }
    if (palette==precision) {
        precise=true;
        hsv=ColorToHSV(pending);
    } else {
        pending=palettes[palette].colors[swatch];
        finishColour(true);
    }
}

inline void Workshop::updatePalette(float dt) {
    if (precise) { adjustColour(dt); return; }
    if (nav.back) { finishColour(false); return; }
    if (nav.shoulder) selectPalette(palette+nav.shoulder);
    if (palette!=precision && (nav.dx || nav.dy)) {
        const int x=(swatch%4+nav.dx+4)%4, y=(swatch/4+nav.dy+4)%4;
        swatch=y*4+x;
        pending=palettes[palette].colors[swatch];
    }
    if (nav.accept) applySwatch();
}

inline void Workshop::palettePanel() {
    const bool pad=ArcadePad()>=0;
    prompts::surface();
    text(parts[channel],1020,49,26,paper,0,0,235);
    text(TextFormat(embedded?"%d Arcade CR":"%d CR",original.credits),1410,48,18,copper,1,0,180);
    line(1020,86,1410,86,border);
    if (mouse.chevron({1020,115,48,42},-1)) selectPalette(palette-1);
    if (mouse.chevron({1362,115,48,42},1)) selectPalette(palette+1);
    const bool owned=original.owns(palette);
    const auto& set=palettes[palette];
    text(set.name,1215,135,23,paper,.5f,0,275);
    text(pad?"LB   /   RB     Change palette":"Q   /   E     Change palette",1215,182,15,muted,.5f);
    for (int i=0;i<paletteCount;i++) {
        const auto p=Vector2{1215+(i-3.5f)*21,213};
        DrawCircleV(p,palette==i?5:3.2f,palette==i?mint:original.owns(i)?paper:border);
    }
    if (palette!=precision) {
        for (int i=0;i<swatchCount;++i) {
            Rectangle r{1020+(i%4)*100.f,247+(i/4)*92.f,90,82};
            const bool hot=mouse.hot(r);
            if (hot && mouse.click) {
                swatch=i;
                pending=set.colors[i];
            }
            if (i==swatch || hot) box({r.x-4,r.y-4,98,90},ink,i==swatch?mint:paper,2);
            box(r,set.colors[i],Fade(paper,.18f));
            if (ColorToInt(set.colors[i])==ColorToInt(tint(paint(),channel))) {
                DrawCircleV({r.x+68,r.y+21},13,ink);
                check(r.x+68,r.y+21,mint);
            }
        }
        const Color current=tint(paint(),channel);
        box({1020,646,44,38},current,border);
        text("#"+hexValue(current),1076,665,16,muted);
        arrow(1215,665,1,muted);
        box({1260,646,44,38},set.colors[swatch],border);
        text("#"+hexValue(set.colors[swatch]),1316,665,16,paper);
    } else {
        for (int i=0;i<390;i++) {
            const auto hue=ColorFromHSV(i*360.f/390,1,1);
            DrawRectangleGradientV(1020+i,260,1,79,WHITE,hue);
            DrawRectangleGradientV(1020+i,339,1,96,hue,ink);
        }
        text("Mix any colour",1215,488,25,paper,.5f);
        text("Full shade control and exact hex entry",1215,535,17,muted,.5f);
        if (!owned) text(TextFormat("Rift Fight wins     %d / 10",original.wins),1215,610,19,mint,.5f);
    }
    const bool available=original.credits>=set.price;
    std::string line1=owned ? "Unlocked for every ship" :
        std::string("Unlock palette    /    ")+std::to_string(set.price)+" CR";
    if (palette==0) line1="Free for every ship";
    text(line1,1215,739,18,owned?mint:copper,.5f);
    if (!owned) {
        const char* note=embedded ? (available?"Uses your Arcade balance":"Not enough Arcade credits")
                                  : (available?"Uses preview credits only":"Not enough preview credits");
        text(note,1215,771,16,muted,.5f);
    }
    else if (channel==6 && !shownStyle(EffectKind::Trail)) text("Colour preview on Ion ribbons",1215,771,16,muted,.5f);
    else if (channel==7 && shownStyle(EffectKind::Victory)==victoryCount-1) text("Colour preview on Salute",1215,771,16,muted,.5f);
    line(1020,804,1410,804,border);
    if (mouse.button({1020,828,138,49},pad?"B   Back":"Back")) finishColour(false);
    const char* action=owned ? (palette==precision?"Mix colour":"Apply") :
                       palette==precision?"Unlock kit":"Unlock & apply";
    std::string label=std::string(pad?"A   ":"")+action;
    if (mouse.button({1170,828,240,49},label.c_str(),true,owned || available)) applySwatch();
}
}
