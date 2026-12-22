#pragma once

#if !defined(STAR_RIFT_VITA) && !defined(STAR_RIFT_KODI_BUILD)
#include "profile.hpp"
#endif
#include "gallery.hpp"
#include "navigation.hpp"
#include "keypad.hpp"
#include "transfer.hpp"
#include "effects.hpp"
#include <cctype>
#include <deque>
#include <utility>

namespace studio {
enum class Tab { Paint, Collections, Effects, Awards, Designs, Count };
enum class Dialog { None, Buy, BuyEffect, Manage, Overwrite, Delete, Equip, Leave };
enum class Input { None, Nickname, Hex, NewDesign, RenameDesign };
enum class Slider { None, Tone, Hue, Metal, Wear };
enum class Scene { Hangar, Transfer, Workshop };

inline bool matches(const Paint& a,const Paint& b) {
    if (a.metal!=b.metal || a.wear!=b.wear || a.preset!=b.preset || a.reward!=b.reward) return false;
    if (a.exhaust!=b.exhaust || a.trail!=b.trail || a.victory!=b.victory ||
        ColorToInt(a.trailColor)!=ColorToInt(b.trailColor) ||
        ColorToInt(a.victoryColor)!=ColorToInt(b.victoryColor)) return false;
    for (int i=0;i<6;i++) if (ColorToInt(a.colors[i])!=ColorToInt(b.colors[i])) return false;
    return true;
}

inline bool matches(const Design& a,const Design& b) {
    return a.name==b.name && matches(a.paint,b.paint);
}

inline std::string hexValue(Color color) {
    return TextFormat("%02X%02X%02X",color.r,color.g,color.b);
}

struct Edits {
    std::deque<Paint> undo,redo;
    void before(const Paint& design) {
        if (undo.size()>=64) undo.pop_front();
        undo.push_back(design);
        redo.clear();
    }
    void step(Paint& design,bool forward) {
        auto& from=forward?redo:undo;
        auto& to=forward?undo:redo;
        if (from.empty()) return;
        to.push_back(design);
        design=from.back();
        from.pop_back();
    }
};

struct Workshop {
    using Writer=bool (*)(const Profile&);
    Writer write;
    Profile original;
    Workshop(const Profile& source,Writer save) : write(save),original(source) {}
#if !defined(STAR_RIFT_VITA) && !defined(STAR_RIFT_KODI_BUILD)
    Workshop() : Workshop(loadProfile(),saveProfile) {}
#endif
    std::array<Design,shipCount> drafts=original.designs;
    std::array<Edits,shipCount> history{};
    // Locked finishes get their own paint and undo stack. They can visit the
    // colour and effects editors, but can never enter a saved design.
    Paint trialPaint{};
    Edits trialEdits{};
    int id=original.selected, trial=-1, trialPreset=-1;
    int row=0, collection=0, award=0, effect=0, slot=0, choice=0;
    // Browsing a style changes only the renderer, never the draft or undo stack.
    int previewEffect=-1;
    int channel=0, palette=0, swatch=0;
    float effectStart=0;
    Dialog dialog=Dialog::None;
    bool precise=false, choosingSlot=false, leaveAfterSave=false, closeAfterSave=false;
    Navigation nav;
    Keypad keypad;
    Gallery gallery;
    Tab tab=Tab::Paint;
    Scene scene=Scene::Hangar;
    bool embedded=false;
    float progress=0, clock=0;
    bool reverse=false;
    CameraRig departure{};
    float toWorkshop=4.4f, toHangar=3.2f;
    bool editing=false, adjusting=false;
    Color pending{};
    Vector3 hsv{};
    Input field=Input::None;
    Slider drag=Slider::None;
    std::string buffer,notice;
    bool replaceText=false, quit=false;
    float noticeUntil=0;
    int refresh=-1;
    Pointer mouse;

    static constexpr Rectangle picker{1020,213,390,325}, spectrum{1020,575,390,23};
    static constexpr const char* parts[]{"Primary hull","Secondary hull","Accent","Cockpit glass","Engine glow","Weapons","Trail colour","Victory colour"};

    Design& design() { return drafts[id]; }
    Paint& paint() { return trying()?trialPaint:design().paint; }
    Edits& edits() { return trying()?trialEdits:history[id]; }
    void endTrial() {
        if (trial==3 && tab!=Tab::Effects) gallery.camera.focus(false);
        trial=trialPreset=-1;
        trialEdits={};
        noticeUntil=0;
    }
    bool dirty(int ship) const { return !matches(original.designs[ship],drafts[ship]); }
    bool trying() const { return trial>=0 || trialPreset>=0; }
    const Slot& entry() const { return original.slots[id][slot]; }
    static Color& tint(Paint& p,int component) {
        if (component==6) return p.trailColor;
        if (component==7) return p.victoryColor;
        return p.colors[component];
    }
    static int& style(Paint& p,EffectKind kind) {
        if (kind==EffectKind::Exhaust) return p.exhaust;
        if (kind==EffectKind::Trail) return p.trail;
        return p.victory;
    }
    EffectKind effectKind() const { return EffectKind(effect/2); }
    int shownStyle(EffectKind kind) {
        return previewEffect>=0 && effectKind()==kind ? previewEffect : style(paint(),kind);
    }
    void applyTint(Paint& p) {
        if (channel<6 && !p.preset && ColorToInt(pending)!=ColorToInt(tint(p,channel)))
            p.preset=-1;
        tint(p,channel)=pending;
    }
    Paint presetPaint(int index) {
        Paint result=index==0 ? factoryPaint(id) : presets[index].paint;
        if (index!=0) {
            result.reward=paint().reward;
            result.exhaust=paint().exhaust;
            result.trail=paint().trail;
            result.victory=paint().victory;
            result.trailColor=paint().trailColor;
            result.victoryColor=paint().victoryColor;
        }
        return result;
    }
    Paint displayed() {
        Paint result=paint();
        if (previewEffect>=0) style(result,effectKind())=previewEffect;
        if (scene==Scene::Workshop && tab==Tab::Designs && !choosingSlot && entry().used && dialog!=Dialog::Leave && dialog!=Dialog::Overwrite)
            result=entry().paint;
        if (editing) {
            applyTint(result);
            // Preview the tint even when the corresponding effect is off.
            if (channel==6 && !result.trail) result.trail=1;
            if (channel==7 && result.victory==victoryCount-1) result.victory=0;
        }
        return result;
    }
    void notify(const std::string& value) {
        notice=value;
        noticeUntil=clock+2.f;
    }
    void before() {
        noticeUntil=0;
        edits().before(paint());
    }
    void step(bool forward) {
        if ((forward?edits().redo:edits().undo).empty()) return;
        previewEffect=-1;
        edits().step(paint(),forward);
        noticeUntil=0;
    }
    void chooseShip(int ship) {
        if (scene!=Scene::Hangar) return;
        id=(ship+shipCount)%shipCount;
        trial=-1;
        noticeUntil=0;
        gallery.camera={};
    }
    void choosePreset(int index) {
        collection=index;
        const bool wasTrying=trialPreset==index;
        endTrial();
        if (wasTrying) return;
        if (!original.collectionUnlocked[id][index]) {
            trialPaint=presetPaint(index);
            trialPreset=index;
            return;
        }
        Paint applied=presetPaint(index);
        if (!matches(applied,paint())) {
            before();
            paint()=applied;
        }
        trialPreset=-1;
    }
    void toggleAward(int index) {
        award=index;
        const bool wasTrying=trial==index;
        endTrial();
        if (wasTrying) return;
        const bool wasGhost=paint().reward==3;
        if (!original.unlocked[id][index]) {
            trialPaint=paint();
            trialPaint.reward=index;
            trial=index;
        } else {
            before();
            paint().reward=paint().reward==index ? -1 : index;
        }
        const bool isGhost=paint().reward==3;
        if (wasGhost!=isGhost) gallery.camera.focus(isGhost);
    }
    void setEffect(int index) {
        if (index/2!=effect/2) previewEffect=-1;
        const bool enteringVictory=index>=4;
        if ((effect>=4)!=enteringVictory) {
            gallery.camera.aim(enteringVictory?.83f:2.20f,enteringVictory?.50f:.54f,1);
            effectStart=clock;
        }
        effect=index;
    }
    void changeEffect(int delta) {
        const auto kind=effectKind();
        const int count=effectCount(kind);
        const int next=(shownStyle(kind)+count+delta)%count;
        previewEffect=next==style(paint(),kind) ? -1 : next;
        noticeUntil=0;
        effectStart=clock;
    }
    void applyEffect() {
        if (previewEffect<0) { changeEffect(1); return; }
        const auto kind=effectKind();
        if (!original.owns(kind,previewEffect)) {
            const int shortfall=effectItem(kind,previewEffect).price-original.credits;
            if (shortfall>0) notify(TextFormat("You need %d more %s credits",shortfall,embedded?"Arcade":"preview"));
            else ask(Dialog::BuyEffect);
            return;
        }
        before();
        style(paint(),kind)=previewEffect;
        previewEffect=-1;
        effectStart=clock;
    }
    void changeTab(int index) {
        previewEffect=-1;
        if (tab==Tab::Effects) gallery.camera.aim(.78f,.52f,1);
        constexpr int count=int(Tab::Count);
        tab=Tab((index+count)%count);
        if (tab==Tab::Designs && trying()) endTrial();
        adjusting=false;
        drag=Slider::None;
        choosingSlot=false;
        if (tab==Tab::Collections) collection=std::max(0,paint().preset);
        if (tab==Tab::Awards && paint().reward>=0) award=paint().reward;
        if (tab==Tab::Designs) slot=std::max(0,original.equipped[id]);
        if (tab==Tab::Effects) {
            effectStart=clock;
            effect=0;
            gallery.camera.aim(2.20f,.54f,1);
        }
    }

    void editColour(int index);
    void finishColour(bool apply);
    void selectPalette(int index);
    void applySwatch();
    void updatePalette(float dt);
    void palettePanel();
    bool persist(Profile& next);
    void nameShip();
    void saveDesign();
    void beginSave();
    void selectSlot();
    void requestLeave(bool close);
    void endSession();
    void ask(Dialog kind) { dialog=kind; choice=0; mouse.click=false; }
    void decide(int action);
    void updateDialog();
    void drawDialog(Pointer input);
    void designsPage();
    void effectsPage();
    void back();

    void startScene(Scene selected) {
        scene=selected;
        gallery.camera.drag=false;
    }
    void moveShip(bool returning) {
        if (returning) {
            // Re-centre the inspection camera smoothly on the way out.
            departure=gallery.camera;
            refresh=id;
        } else {
            gallery.camera={};
            departure={};
            tab=Tab::Paint;
            row=award=0;
        }
        editing=adjusting=choosingSlot=false;
        previewEffect=-1;
        trial=trialPreset=-1;
        drag=Slider::None;
        noticeUntil=0;
        reverse=returning;
        startScene(Scene::Transfer);
    }

    void travel(float dt,bool skip,bool back) {
        if (back) reverse=true;
        progress=Clamp(progress+(reverse ? -dt/toHangar : dt/toWorkshop),0,1);
        if (skip) progress=reverse ? 0 : 1;
        if (reverse) {
            const float restore=hangarPreview::ramp(.80f,1,progress);
            auto& rig=gallery.camera;
            rig={};
            rig.yaw+=std::remainder(departure.yaw-rig.yaw,2*PI)*restore;
            rig.pitch=Lerp(rig.pitch,departure.pitch,restore);
            rig.scale=Lerp(1,departure.scale,restore);
        }
        if (progress<=0 || progress>=1)
            startScene(progress<=0 ? Scene::Hangar : Scene::Workshop);
    }

    static bool command() {
        return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) ||
               IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);
    }
    void focus(Input value) {
        field=value;
        if (value==Input::Hex) buffer=hexValue(pending);
        else if (value==Input::Nickname) buffer=design().name;
        else if (entry().used) buffer=entry().name;
        else buffer=paint().preset>0 ? presets[paint().preset].name : TextFormat("Design %d",slot+1);
        keypad.open(value==Input::Hex);
        replaceText=true;
    }
    void commit() {
        while (!buffer.empty() && buffer.back()==' ') buffer.pop_back();
        if (field==Input::Nickname) nameShip();
        else if (field==Input::Hex) {
            if (buffer.size()!=6) return;
            pending=GetColor((std::stoul(buffer,nullptr,16)<<8)|255u);
            hsv=ColorToHSV(pending);
        } else if (field==Input::NewDesign || field==Input::RenameDesign) saveDesign();
        field=Input::None;
    }

    void type() {
        if (nav.back) { field=Input::None; return; }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) { commit(); return; }
        if (command() && IsKeyPressed(KEY_A)) replaceText=true;
        if (command() && IsKeyPressed(KEY_C)) SetClipboardText(buffer.c_str());
        auto append=[&](int ch) {
            if (ch<32 || ch>126 || (field==Input::Hex && !std::isxdigit(ch))) return;
            if (replaceText) { buffer.clear(); replaceText=false; }
            if (buffer.size()<(field==Input::Hex?6u:24u))
                buffer.push_back(char(field==Input::Hex?std::toupper(ch):ch));
        };
        if (command() && IsKeyPressed(KEY_V)) {
            if (const char* value=GetClipboardText()) {
                for (const char* c=value;*c;c++) append(*c);
            }
        }
        for (int ch=GetCharPressed();ch>0;ch=GetCharPressed()) if (!command()) append(ch);
        if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE) || IsKeyPressed(KEY_DELETE)) {
            if (replaceText) buffer.clear();
            else if (!buffer.empty()) buffer.pop_back();
            replaceText=false;
        }
        const auto action=keypad.update(buffer,replaceText,nav.dx,nav.dy,nav.accept,nav.back,mouse);
        if (action==Keypad::Result::Cancel) field=Input::None;
        if (action==Keypad::Result::Done) commit();
    }

    void adjustColour(float dt) {
        if (nav.back) { precise=false; drag=Slider::None; pending=tint(paint(),channel); return; }
        if (nav.accept) { finishColour(true); return; }
        if (PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) { focus(Input::Hex); return; }
        if (mouse.hot(picker,MOUSE_CURSOR_CROSSHAIR) && mouse.click) drag=Slider::Tone;
        if (mouse.hot({spectrum.x,spectrum.y-9,spectrum.width,41},MOUSE_CURSOR_CROSSHAIR) && mouse.click)
            drag=Slider::Hue;
        if (drag==Slider::Tone) {
            hsv.y=Clamp((mouse.pos.x-picker.x)/picker.width,0,1);
            hsv.z=1-Clamp((mouse.pos.y-picker.y)/picker.height,0,1);
        } else if (drag==Slider::Hue) {
            hsv.x=Clamp((mouse.pos.x-spectrum.x)/spectrum.width,0,1)*359.99f;
        } else {
            if (!nav.horizontal && !nav.vertical && !nav.hue) return;
            hsv.y=Clamp(hsv.y+nav.horizontal*dt*.70f,0,1);
            hsv.z=Clamp(hsv.z-nav.vertical*dt*.70f,0,1);
            hsv.x=std::fmod(hsv.x+360+nav.hue*dt*141.f,360.f);
        }
        pending=ColorFromHSV(hsv.x,hsv.y,hsv.z);
    }

    void navigatePaint(float dt) {
        if (nav.dy) {
            row=(row+8+nav.dy)%8;
            adjusting=false;
            return;
        }
        if (row<6) {
            if (nav.accept) editColour(row);
            return;
        }
        // One undo step covers a whole hold, however long the adjustment lasts.
        if (std::abs(nav.horizontal)<std::max(.35f,std::abs(nav.vertical))) {
            adjusting=false;
            return;
        }
        float& amount=row==6 ? paint().metal : paint().wear;
        const float delta=nav.horizontal*(adjusting ? dt*.52f : .01f);
        const float next=Clamp(amount+delta,0,1);
        if (amount!=next) {
            if (!adjusting) before();
            adjusting=true;
            amount=next;
        }
    }

    void update(Pointer p,float dt) {
        mouse=p;
        nav.read(dt);
        if (dialog!=Dialog::None) {
            updateDialog();
            mouse={{-1,-1}};
            return;
        }
        if (scene==Scene::Transfer) {
            travel(dt,nav.accept || IsKeyPressed(KEY_SPACE) || mouse.click,nav.back);
            mouse={{-1,-1}};
            return;
        }
        if (scene==Scene::Hangar) {
            if (nav.back) quit=true;
            else if (nav.accept) moveShip(false);
            else if (nav.dx) chooseShip(id+nav.dx);
            return;
        }
        if (field!=Input::None) {
            type();
            // Never pass keypad presses through to the panel underneath.
            mouse={{-1,-1},false,false,mouse.cursor};
            return;
        }
        if (!p.down) drag=Slider::None;
        gallery.camera.update(mouse,dt);
        if (editing) { updatePalette(dt); return; }
        if (nav.back) { back(); return; }
        if (choosingSlot) {
            if (nav.dy) slot=(slot+nav.dy+slotCount)%slotCount;
            if (nav.accept || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) selectSlot();
            return;
        }
        if (PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)) { focus(Input::Nickname); return; }
        if (PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT) || (command() && IsKeyPressed(KEY_S))) {
            beginSave();
            return;
        }
        if (PadPressed(GAMEPAD_BUTTON_LEFT_THUMB)) { step(false); return; }
        if (PadPressed(GAMEPAD_BUTTON_RIGHT_THUMB)) { step(true); return; }
        if (command() && IsKeyPressed(KEY_Z)) { step(IsKeyDown(KEY_LEFT_SHIFT)||IsKeyDown(KEY_RIGHT_SHIFT)); return; }
        if (nav.shoulder) { changeTab(int(tab)+nav.shoulder); return; }
        if (drag!=Slider::None) return;
        if (tab==Tab::Paint) navigatePaint(dt);
        else if (tab==Tab::Collections) {
            // Factory spans the full first row. Ten finishes follow in pairs.
            if (!collection && nav.dy) collection=nav.dy>0 ? 1 : presetCount-2;
            else if (nav.dy) {
                collection+=nav.dy*2;
                if (collection<1 || collection>=presetCount) collection=0;
            } else if (collection && nav.dx) collection=1+((collection-1)^1);
            if (nav.accept) choosePreset(collection);
        } else if (tab==Tab::Effects) {
            if (nav.dy) setEffect((effect+6+nav.dy)%6);
            if (effect%2==0) {
                if (nav.dx) changeEffect(nav.dx);
                else if (nav.accept) applyEffect();
            } else if (nav.accept) editColour(effect==1?4:effect==3?6:7);
        } else if (tab==Tab::Designs) {
            if (nav.dy) slot=(slot+slotCount+nav.dy)%slotCount;
            if (nav.accept) selectSlot();
        } else {
            award=(award+rewardCount+nav.dy)%rewardCount;
            if (nav.accept) toggleAward(award);
        }
    }

    void hangarTitle() {
        DrawRectangleGradientV(0,0,width,81,ink,Fade(ink,.75f));
        DrawRectangleGradientV(0,81,width,120,Fade(ink,.75f),Fade(ink,0));
        emblem(55,51);
        text("RIFT WARS",94,38,15,mint,0,2.4f);
        text("Arcade hangar",92,73,35,paper,0,-.6f);
        text("COSMOX   /   PREVIEW",1396,49,16,muted,1,2.f);
    }

    void fleetBar() {
        DrawRectangle(0,740,width,160,ink);
        line(0,740,width,740,border);
        line(928,760,928,881,border);
        const auto& d=design();
        const auto& ship=ships[id];
        text(d.name.empty()?ship.name:d.name,964,781,28,paper,0,-.5f,433);
        std::string label=d.name.empty()?ship.faction:std::string(ship.name)+"   /   "+ship.faction;
        if (original.equipped[id]>=0) label+="   /   "+original.slots[id][original.equipped[id]].name;
        else if (!d.name.empty()) label+="   /   Factory";
        text(label,965,814,16,dirty(id)?copper:muted,0,0,431);
        if (mouse.button({964,837,437,45},ArcadePad()>=0?"A    Enter CosmoX":"Enter CosmoX",true)) moveShip(false);
        if (mouse.chevron({22,798,40,48},-1)) chooseShip(id-1);
        if (mouse.chevron({866,798,40,48},1)) chooseShip(id+1);
        int first=std::clamp(id-2,0,shipCount-5);
        for (int i=0;i<5;i++) {
            int ship=first+i;
            float x=77+i*157.f;
            Rectangle cell{x,757,146,125};
            bool hot=mouse.hot(cell);
            box(cell,id==ship ? selected : (hot?raised:panel),id==ship?mint:divider,id==ship?2:1);
            texture(gallery.fleet[ship],{x,760,146,79});
            text(drafts[ship].name.empty()?ships[ship].name:drafts[ship].name,x+73,856,15,ship==id?mint:paper,.5f,0,138);
            if (dirty(ship)) DrawCircleV({x+132,770},4,copper);
            if (hot && mouse.click && ship!=id) chooseShip(ship);
        }
    }

    void controls();
    void inspection();
    void editor();
    void colourPanel();
    void paintPage();
    void collectionPage();
    void awardsPage();

    void overlay(Pointer input,Camera2D view={{},{},0,1}) {
        const bool modal=dialog!=Dialog::None;
        auto layer=[&](float x,float y) {
            auto transform=view;
            transform.offset+=Vector2{x,y}*view.zoom;
            BeginMode2D(transform);
        };
        // Slide the controls off the moving platform. Both endpoints use the
        // same physical scene and the same model as the transfer itself.
        if (scene==Scene::Transfer) mouse={{-1,-1}};
        if (!embedded && progress < .09f) {
            const float hide=hangarPreview::ramp(0,.09f,progress);
            layer(0,-206*hide);
            hangarTitle();
            EndMode2D();
            layer(0,164*hide);
            fleetBar();
            EndMode2D();
        }
        if (progress > .86f) {
            const float hide=1-hangarPreview::ramp(.86f,1,progress);
            const float extra=view.offset.x/view.zoom;
            layer((width-left+1+extra)*hide,0);
            if (extra>0 || view.offset.y>0) {
                const float pad=view.offset.y/view.zoom;
                DrawRectangleRec({left,-pad,width-left+extra,height+2*pad},panel);
            }
            if (field!=Input::None) keypad.draw(buffer,replaceText,
                field==Input::Hex?"Hex colour":field==Input::Nickname?"Ship name":
                field==Input::RenameDesign?"Rename design":"Name design");
            else if (editing && precise) colourPanel();
            else if (editing) palettePanel();
            else editor();
            EndMode2D();
            if (!editing && field==Input::None) {
                layer(0,-118*hide);
                controls();
                EndMode2D();
                layer(0,162*hide);
                inspection();
                EndMode2D();
            }
        }
        if (dialog!=Dialog::None) {
            BeginMode2D(view);
            drawDialog(modal?input:Pointer{{-1,-1}});
            EndMode2D();
        }
    }

    void advance(Pointer input,float dt) {
        clock+=dt;
        update(input,dt);
        if (refresh>=0) {
            if (!embedded) Gallery::thumbnail(gallery.fleet[refresh],gallery.hulls[refresh],drafts[refresh].paint);
            refresh=-1;
        }
        if (scene==Scene::Workshop && tab==Tab::Collections) gallery.prepareFinishes(id);
        if (scene==Scene::Workshop && tab==Tab::Designs) gallery.prepareLibrary(id,original);
    }

    void renderCanvas(Pointer input) {
        BeginTextureMode(canvas);
        ClearBackground(ink);
        const auto camera=gallery.camera.view(gallery.heightByHull[id]);
        if (scene==Scene::Workshop && tab==Tab::Effects)
            drawEffects(gallery.hulls[id],displayed(),font,design().name,effect>=4,clock-effectStart,camera);
        else drawTransfer(gallery.hulls[id],displayed(),font,progress,clock,camera,design().name);
        overlay(input);
        EndTextureMode();
    }

    void draw(Pointer input,float dt) {
        advance(input,dt);
        renderCanvas(input);
    }

    RenderTexture2D canvas{};
    bool open(int hull=-1,const Model* active=nullptr) {
        if (hull>=shipCount) return false;
        embedded=hull>=0;
        if (embedded) {
            toWorkshop=2.75f;
            toHangar=2.2f;
            chooseShip(hull);
            moveShip(false);
        }
        loadFont();
        canvas=LoadRenderTexture(width,height);
        if (!canvas.id) return false;
        SetTextureFilter(canvas.texture,TEXTURE_FILTER_BILINEAR);
        return gallery.load(original,hull,active);
    }
    void close() {
        // The game owns the shared orbit textures for the duration of play.
        if (!embedded) unloadEffects();
        unloadTransfer();
        gallery.unload();
        if (canvas.id) UnloadRenderTexture(canvas);
        if (font.texture.id && font.texture.id!=GetFontDefault().texture.id) UnloadFont(font);
        font={};
    }
};
}

#include "panels.inl"
#include "palettes.inl"
#include "library.inl"
