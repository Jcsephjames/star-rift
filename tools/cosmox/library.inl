#pragma once

namespace studio {
// Purchases and renames never implicitly save the unfinished paint job.
// Swap the in-memory profile only after the preview file was replaced.
inline bool Workshop::persist(Profile& next) {
    next.selected=id;
    if (!write(next)) {
        notify("Could not save your CosmoX designs");
        return false;
    }
    original=next;
    return true;
}

inline void Workshop::nameShip() {
    Profile next=original;
    next.designs[id].name=buffer;
    if (!persist(next)) return;
    design().name=buffer;
    notify(buffer.empty()?"Ship name reset":"Ship renamed to "+buffer);
}

inline void Workshop::saveDesign() {
    Profile next=original;
    const bool rename=field==Input::RenameDesign;
    if (rename) next.slots[id][slot].name=buffer.empty()?entry().name:buffer;
    else if (!next.store(id,slot,buffer,paint())) {
        notify("Unable to save this design");
        return;
    }
    if (!persist(next)) return;
    gallery.libraryShip=-1;
    refresh=id;
    choosingSlot=false;
    notify(entry().name+(rename?" renamed":" saved and equipped"));
    if (leaveAfterSave) endSession();
}

inline void Workshop::beginSave() {
    if (previewEffect>=0) { notify("Apply the style or end its preview before saving"); return; }
    if (trying()) { notify("End the trial before saving"); return; }
    if (tab==Tab::Designs && choosingSlot) { selectSlot(); return; }
    changeTab(int(Tab::Designs));
    choosingSlot=true;
    for (int i=0;i<slotCount;++i) if (!original.slots[id][i].used) { slot=i; break; }
}

inline void Workshop::selectSlot() {
    if (!entry().used) { focus(Input::NewDesign); return; }
    ask(choosingSlot?Dialog::Overwrite:Dialog::Manage);
}

inline void Workshop::requestLeave(bool close) {
    if (dialog==Dialog::Leave) return;
    if (close) {
        previewEffect=-1;
        if (field==Input::Nickname) commit();
        field=Input::None;
        if (editing) finishColour(false);
    }
    closeAfterSave=close;
    if (dirty(id)) ask(Dialog::Leave);
    else endSession();
}

inline void Workshop::endSession() {
    if (closeAfterSave) quit=true;
    else moveShip(true);
    closeAfterSave=leaveAfterSave=false;
}

inline void Workshop::back() {
    if (previewEffect>=0) {
        previewEffect=-1;
        effectStart=clock;
        noticeUntil=0;
    }
    else if (trying()) endTrial();
    else if (choosingSlot) {
        choosingSlot=leaveAfterSave=closeAfterSave=false;
        changeTab(int(Tab::Paint));
    } else requestLeave(false);
}

inline void Workshop::decide(int action) {
    const auto active=dialog;
    dialog=Dialog::None;
    if (action<0) {
        if (active==Dialog::Leave) closeAfterSave=false;
        return;
    }
    if (active==Dialog::Manage) {
        if (action==1) { focus(Input::RenameDesign); return; }
        if (action==2) { ask(Dialog::Overwrite); return; }
        if (action==3) { ask(Dialog::Delete); return; }
        if (dirty(id)) { ask(Dialog::Equip); return; }
    } else if (action==0) {
        if (active==Dialog::Leave) closeAfterSave=false;
        return;
    }
    if (active==Dialog::Leave) {
        if (action==2) {
            leaveAfterSave=true;
            trial=trialPreset=-1;
            choosingSlot=false;
            beginSave();
        } else {
            design()=original.designs[id];
            history[id]={};
            endSession();
        }
        return;
    }
    if (active==Dialog::BuyEffect) {
        const auto kind=effectKind();
        const auto& item=effectItem(kind,previewEffect);
        Profile next=original;
        if (!next.buy(kind,previewEffect)) { notify("Could not purchase this effect"); return; }
        if (persist(next)) {
            applyEffect();
            notify(std::string(item.name)+" unlocked for every ship");
        }
        return;
    }
    if (active==Dialog::Buy) {
        Profile next=original;
        if (!next.buy(palette)) { notify(embedded?"Not enough Arcade credits":"Not enough preview credits"); return; }
        if (persist(next)) {
            applySwatch();
            notify(std::string(palettes[palette].name)+" unlocked for every ship");
        }
        return;
    }
    if (active==Dialog::Overwrite) {
        choosingSlot=true;
        focus(Input::NewDesign);
        return;
    }
    Profile next=original;
    const bool remove=active==Dialog::Delete;
    const bool keepDraft=remove && dirty(id);
    if (!(remove?next.erase(id,slot):next.equip(id,slot)) || !persist(next)) return;
    if (!keepDraft) {
        design()=original.designs[id];
        history[id]={};
    }
    refresh=id;
    gallery.libraryShip=-1;
    slot=std::max(0,original.equipped[id]);
    notify(remove?"Design deleted":entry().name+" equipped");
}

inline void Workshop::updateDialog() {
    const int count=dialog==Dialog::Manage?4:dialog==Dialog::Leave?3:2;
    choice=(choice+nav.dy+nav.dx+count)%count;
    if (nav.back) decide(-1);
    else if (nav.accept) decide(choice);
}

inline void Workshop::drawDialog(Pointer input) {
    using namespace cosmox;
    std::string title,info;
    const char* options[4]={"Cancel",nullptr,nullptr,nullptr};
    int count=2;
    switch (dialog) {
        case Dialog::Manage:
            title=entry().name;
            info=ships[id].name;
            options[0]="Equip design";
            options[1]="Rename design";
            options[2]="Overwrite with current look";
            options[3]="Delete design";
            count=4;
            break;
        case Dialog::Buy:
            title=std::string("Unlock ")+palettes[palette].name+"?";
            info=TextFormat("%d %s credits   /   %d left after purchase",
                            palettes[palette].price,embedded?"Arcade":"preview",original.credits-palettes[palette].price);
            options[1]=palette==precision?"Unlock for all ships":"Unlock and apply";
            break;
        case Dialog::BuyEffect: {
            const auto& item=effectItem(effectKind(),previewEffect);
            title=std::string("Buy ")+item.name+" for all ships?";
            info=TextFormat("%d %s credits   /   %d left after purchase",
                            item.price,embedded?"Arcade":"preview",original.credits-item.price);
            options[1]="Buy and apply";
            break;
        }
        case Dialog::Delete:
            title="Delete "+entry().name+"?";
            info="This design will be permanently removed.";
            options[1]="Delete design";
            break;
        case Dialog::Overwrite:
            title="Replace "+entry().name+"?";
            info="Save your current paint and effects in this slot.";
            options[1]="Replace and name";
            break;
        case Dialog::Equip:
            title="Equip "+entry().name+"?";
            info="This will discard your unsaved changes.";
            options[1]="Discard changes and equip";
            break;
        case Dialog::Leave:
            title="Save this design?";
            info="Your current paint or effects have changed.";
            options[0]="Keep editing";
            options[1]="Discard changes";
            options[2]="Save design";
            count=3;
            break;
        default: return;
    }
    const float h=168+count*61, y=(height-h)*.5f;
    DrawRectangle(0,0,width,height,Fade(ink,.69f));
    box({446,y,548,h},panel,border);
    text(title,720,y+46,27,paper,.5f,0,478);
    text(info,720,y+91,17,muted,.5f,0,480);
    for (int i=0;i<count;i++) {
        if (input.button({480,y+131+61*i,480,49},options[i],choice==i)) {
            decide(i);
            break;
        }
    }
    mouse.cursor=input.cursor;
}

inline void Workshop::designsPage() {
    text(choosingSlot?"Save to slot":"My Designs",1020,134,24,paper);
    text(ships[id].name,1410,134,15,muted,1,0,186);
    const auto& stats=original.stats[id];
    text(TextFormat("%d logged runs    /    %d kills    /    %d logged wins",stats.sorties,stats.kills,stats.wins),
         1020,173,16,muted,0,0,390);
    for (int n=0;n<slotCount;n++) {
        const auto& look=original.slots[id][n];
        const bool equipped=original.equipped[id]==n;
        const float y=207+118.f*n;
        Rectangle r{1006,y,418,109};
        const bool hot=mouse.hot(r),focus=n==slot;
        box(r,focus?selected:hot?raised:ink,focus?mint:border,focus?2:1);
        if (look.used) {
            if (gallery.libraryShip==id) texture(gallery.designs[n],{1012,y+14,140,78});
            text(look.name,1164,y+34,18,focus?mint:paper,0,0,241);
            if (equipped) {
                check(1170,y+73,mint);
                text("Equipped",1189,y+73,15,mint);
            } else text(effectItem(EffectKind::Trail,look.paint.trail).name,1164,y+73,15,muted,0,0,136);
            for (int c=0;c<3;++c) DrawCircleV({1351+c*21.f,y+73},8,look.paint.colors[c]);
        } else {
            line(1063,y+54,1091,y+54,focus?mint:muted,2);
            line(1077,y+40,1077,y+68,focus?mint:muted,2);
            text(TextFormat("Empty slot  %02d",n+1),1164,y+54,18,focus?paper:muted);
        }
        if (hot && mouse.click) { slot=n; selectSlot(); }
    }
}
} // namespace studio
