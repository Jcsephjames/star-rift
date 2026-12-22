#include "mainMenu.hpp"
#include "arcadeInput.hpp"
#include "audio.hpp"
#include "campaign.hpp"
#include "campaignStyle.hpp"
#include "flightDeck.hpp"
#include "gameCanvas.hpp"
#include "menuState.hpp"
#include "opening.hpp"
#include "savePaths.hpp"
#include "settings.hpp"
#include "uiHelpers.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {
using namespace campaign;
using settingsMenu::Setting;
constexpr Color sidebar{16,23,22,255}, panel{18,32,30,255}, idle{29,40,38,255};
constexpr Color text{244,242,229,255}, secondary{177,193,185,255}, gold{255,202,90,255};
constexpr Color danger{255,135,119,255}, dangerPanel{60,35,35,255};
enum class Scene { Hangar, Bridge, Rift };
struct Row {
    std::string label, detail, value;
    Setting setting=Setting::Controls;
    Rectangle rect{},trash{};
    bool small=false;
    Row(std::string name,std::string sub={},std::string val={},Setting option=Setting::Controls)
        : label(std::move(name)),detail(std::move(sub)),value(std::move(val)),setting(option) {}
};
bool occupied(const Command& command,int i) {
    return i>=0 && i<slotCount && command.campaignSlot(i).state==SlotState::Occupied;
}
int newest(const Command& command) {
    int best=-1;
    long long latest=-1;
    for (int i=0;i<slotCount;++i) if (occupied(command,i)) {
        const auto stamp=menuState::modified(i);
        if (best<0 || stamp>latest) { best=i; latest=stamp; }
    }
    return best;
}
std::string status(const Profile& p) {
    if (p.map.defending()) return "Incoming raid";
    if (p.map.won()) return "Campaign won";
    if (p.map.phase!=Side::Friendly)
        return std::string(styleFor(p.factionFor(p.map.phase)).name)+" to move";
    if (p.assaultReady()) return "Last Stand ready";
    return TextFormat("Round %03d",p.map.rounds+1);
}
void chevron(float x,float y,float direction,Color color) {
    DrawLineEx({x-direction*5,y-10},{x+direction*5,y},4,color);
    DrawLineEx({x+direction*5,y},{x-direction*5,y+10},4,color);
}
void trashIcon(float x,float y,Color color) {
    DrawRectangleRec({x-13,y-10,26,3},color);
    DrawRectangleRec({x-5,y-14,10,4},color);
    DrawRectangleLinesEx({x-10,y-6,20,19},2,color);
    for (int i : {-1,1}) DrawRectangleRec({x+i*3-1,y-3,2,12},color);
}
void fit(const std::string& value,int x,int y,int size,int width,Color color) {
    while (size>12 && ArcadeWidth(value.c_str(),size)>width) --size;
    DrawArcadeText(value.c_str(),x,y,size,color);
}
void musicDisplay(Rectangle art,Color accent,const MusicPlayback& music) {
    if(music.state==MusicPlayback::Stopped)return;
    const int x=int(art.x)+26,y=int(art.y+art.height)-106,w=294;
    const Color tint=music.state==MusicPlayback::Playing ? accent : secondary;
    DrawRectangle(x,y,w,80,{6,17,19,232});

    // The two reels follow the playhead, including after a loop.
    DrawRectangleRounded({float(x+15),float(y+17),63,43},.14f,4,tint);
    DrawRectangle(x+20,y+21,53,26,sidebar);
    DrawRectangle(x+35,y+31,23,6,secondary);
    for (int offset:{32,61}) {
        const Vector2 reel{float(x+offset),float(y+34)};
        DrawCircleV(reel,9,tint);
        DrawCircleV(reel,4,sidebar);
        for(int i=0;i<3;++i) {
            const float angle=music.elapsed*2.4f+i*2*PI/3;
            DrawCircleV({reel.x+6*std::cos(angle),reel.y+6*std::sin(angle)},1.5f,sidebar);
        }
    }
    DrawRectangle(x+31,y+53,31,7,sidebar);
    DrawArcadeText(music.heading(),x+94,y+12,16,tint);
    fit(music.title,x+94,y+34,26,w-105,text);
    if(music.duration>0) {
        const int sec=int(music.elapsed);
        const char* clock=TextFormat("%d:%02d",sec/60,sec%60);
        DrawArcadeText(clock,x+w-15-ArcadeWidth(clock,16),y+12,16,secondary);
        DrawRectangle(x,y+76,w,4,{49,73,73,255});
        DrawRectangle(x,y+76,std::max(2,int(w*music.progress())),4,tint);
    }
}
void wrap(const std::string& value,int x,int y,int size,int width) {
    std::string line;
    for (size_t pos=0;pos<value.size();) {
        size_t end=value.find(' ',pos);
        auto word=value.substr(pos,end-pos);
        auto next=line.empty()?word:line+" "+word;
        if (!line.empty() && ArcadeWidth(next.c_str(),size)>width) {
            DrawArcadeText(line.c_str(),x,y,size,secondary);
            y+=size+8;
            line=word;
        } else line=next;
        if (end==std::string::npos) break;
        pos=end+1;
    }
    DrawArcadeText(line.c_str(),x,y,size,secondary);
}

// Source frames are in the game's 1920 x 1080 scene, independent of UI scaling.
// Keep the focal point in shot as the window changes shape.
Rectangle framing(Scene scene,Rectangle dest,float progress) {
    const float aspect=dest.width/dest.height;
    float x=915,y=490,h=810;
    if (scene==Scene::Bridge) {x=946; y=477; h=855;}
    if (scene==Scene::Rift) {x=1136; y=373; h=460;}
    h=std::min(float(screenHeight),std::min(float(screenWidth)/aspect,
        std::max(h,h*1.24f/aspect)*(1.055f-.055f*progress)));
    const float w=std::min(float(screenWidth),h*aspect);
    x=std::clamp(x-w/2,0.f,screenWidth-w);
    y=std::clamp(y-h/2,0.f,screenHeight-h);
    constexpr float ratio=1.f/gameCanvas::divisor;
    return {x*ratio,(screenHeight-y-h)*ratio,w*ratio,-h*ratio};
}
}

struct MainMenu::View {
    std::vector<Row> rows;
    int divider=-1, profile=-1;
    Scene scene=Scene::Bridge;
    Color accent=campaign::mint;
    std::string heading, tag, title, description;
    float scale=1;
    Rectangle art{},caption{},back{},deleteHint{},dialog{},cancel{},remove{};
    float titleX=0,titleY=0;
    int logoPixel=9;
};

bool MainMenu::Load(const campaign::Command& command) {
    const bool seen=menuState::load(recent);
    if (!occupied(command,recent)) recent=newest(command);
    selection[Campaigns]=std::max(0,recent);
    return !seen && recent<0 && !FileExists(savePaths::arcade);
}

void MainMenu::IntroFinished() const { menuState::save(recent); }

void MainMenu::RememberSlot(int slot) {
    recent=slot;
    selection[Campaigns]=slot;
    menuState::save(slot);
}

void MainMenu::refresh(campaign::Command& command) {
    command.refreshSlots();
    if (!occupied(command,recent)) recent=newest(command);
    if (recent<0) selection[Home]=0;
}

void MainMenu::ReturnFromCampaign(campaign::Command& command) {
    refresh(command);
    page=command.returningToSlots()?Campaigns:Home;
    if (page==Campaigns) selection[Campaigns]=command.slotIndex();
    sceneId=-1;
}

MainMenu::View MainMenu::buildView(const campaign::Command& command,int width,int height) const {
    using namespace campaign;
    View v;
    v.profile=recent;
    if (recent>=0) v.accent=styleFor(command.campaignSlot(recent).profile.faction).accent;
    const int selected=selection[page];
    auto preview=[&](int slot) {
        const auto& entry=command.campaignSlot(slot);
        const auto& p=entry.profile;
        const auto& style=styleFor(p.faction);
        v.scene=Scene::Hangar;
        v.profile=slot;
        v.accent=style.accent;
        v.tag=TextFormat("SLOT %02d    /    ROUND %03d",slot+1,p.map.rounds+1);
        v.title=style.headquarters;
        if (entry.unsaved) v.description="Progress unsaved. Check available disk space.";
        else if (p.map.defending()) v.description="Your territory is under attack. Choose how to defend it.";
        else if (p.map.phase!=Side::Friendly) v.description="Resume the round as rival fleets move.";
        else if (p.map.won()) v.description="Campaign won. Return to the bridge to fly more contracts.";
        else if (p.assaultReady()) v.description="Your fleet is ready for the final assault.";
        else v.description="Return to the Bridge and choose your next mission.";
    };

    if (page==Home) {
        int used=0;
        for (int i=0;i<slotCount;++i)
            if (command.campaignSlot(i).state!=SlotState::Empty) ++used;
        if (recent>=0) {
            const auto& p=command.campaignSlot(recent).profile;
            v.rows.emplace_back("Continue",std::string(styleFor(p.faction).name)+"  ·  "+status(p));
            if (selected==0) preview(recent);
        } else {
            v.rows.emplace_back("New campaign","Choose your faction");
            v.tag="CAMPAIGN";
            v.title="Take command";
            v.description="Choose a faction, a commander and your first ship.";
        }
        // Damaged saves still need a way to reach their slots.
        if (used) {
            v.rows.emplace_back("Campaigns");
            if (selected==1) {
                v.tag=TextFormat("CAMPAIGNS    /    %d OF %d SLOTS USED",used,slotCount);
                v.title="Choose a save";
                v.description="Manage saved campaigns or start a new one in an empty slot.";
            }
        }
        const int arcade=int(v.rows.size());
        v.rows.emplace_back("Arcade");
        v.divider=int(v.rows.size());
        v.rows.emplace_back("Settings");
        v.rows.emplace_back("Quit");
        if (selected==arcade) {
            v.scene=Scene::Rift;
            v.tag="ARCADE    /    OPEN DECK";
            v.title="Enter the hangar";
            v.description="Choose your ship, visit the workshop or launch an Arcade run.";
        } else if (selected==arcade+1) {
            v.tag="BOTH MODES";
            v.title="Settings";
            v.description="Adjust audio and display, check the controls or replay the opening.";
        } else if (selected==arcade+2) {
            v.tag="RIFT WARS";
            v.title="Quit game";
            v.description="Return to the desktop.";
        }
    } else if (page==Campaigns) {
        v.heading="Campaigns";
        for (int i=0;i<slotCount;++i) {
            const auto& entry=command.campaignSlot(i);
            const auto& p=entry.profile;
            const std::string number=TextFormat("%02d    ",i+1);
            if (entry.state==SlotState::Occupied) {
                v.rows.emplace_back(number+styleFor(p.faction).name,status(p)+
                    (entry.unsaved?"  ·  Unsaved":i==recent?"  ·  Last played":""));
                if(i==selected) preview(i);
            } else {
                const bool empty=entry.state==SlotState::Empty;
                v.rows.emplace_back(number+(empty?"New campaign":"Save unavailable"));
                if (i==selected) {
                    v.tag=TextFormat("SLOT %02d",i+1);
                    v.title=empty?"Start a campaign":"Save unavailable";
                    v.description=empty?"This slot stays empty until you confirm your lead ship."
                                       :"This save could not be read. The original file is preserved.";
                }
            }
        }
        if (slotNotice) v.description=slotNotice;
    } else if (page==Options) {
        v.heading="Settings";
        for(const auto& opt:settingsMenu::options()) v.rows.emplace_back(opt.name,"",opt.value,opt.id);
        const auto& row=v.rows[std::min(selected,int(v.rows.size())-1)];
        v.tag="SETTINGS";
        v.title=row.label;
        switch (row.setting) {
            case Setting::Master: v.description="Overall volume for Campaign and Arcade.";break;
            case Setting::Music: v.description="Soundtrack volume in menus and in flight.";break;
            case Setting::Effects: v.description="Flight effects and faction radio volume.";break;
            case Setting::Mute: v.description="Silence all game audio without changing the mix.";break;
            case Setting::Display: v.description="Switch between borderless fullscreen and a resizable window.";break;
            case Setting::Style: v.description="Fly Flight Deck models in 2.5D or choose an Arcade sprite style.";break;
            case Setting::Pointer: v.description="Show a direction marker for your Arcade ship.";break;
            case Setting::Fps: v.description="Show frames per second in every mode. Updates twice a second.";break;
            case Setting::Controls: v.description="View keyboard and controller bindings.";break;
            case Setting::Intro: v.scene=Scene::Rift; v.title="The Fracture";v.description="Watch the opening story again.";break;
            default: v.tag="DEVELOPMENT";v.description="Arcade testing options.";break;
        }
    } else {
        v.heading="Quit Rift Wars?";
        v.rows={{"Cancel"},{"Quit game"}};
        v.tag="EXIT";
        v.title=selected?"Return to desktop":"Stay in the game";
        for(int i=0;i<slotCount;++i) if(command.campaignSlot(i).unsaved)
            v.description="There is unsaved campaign progress. Quitting may lose these changes.";
    }

    // The menu draws directly into the window. Gameplay keeps its original,
    // letterboxed coordinates. Use the same virtual rectangles for input and drawing.
    const bool stacked=width<height*1.2f;
    v.scale=stacked ? std::min(width/760.f,height/1350.f) : std::min(width/1160.f,height/810.f);
    const float w=width/v.scale,h=height/v.scale;
    const float panelW=stacked?std::min(w,850.f):std::clamp(w*.40f,500.f,740.f);
    const float offset=stacked?(w-panelW)/2:0, top=stacked?h-690:0;
    const float pad=std::round(panelW*.076f), x=offset+pad, rowWidth=panelW-2*pad;
    v.caption=stacked ? Rectangle{0,top-180,w,180} : Rectangle{panelW,h-211,w-panelW,211};
    v.art={v.caption.x,0,v.caption.width,v.caption.y};
    if (page==Campaigns) {
        if (command.campaignSlot(selected).state!=SlotState::Empty)
            v.deleteHint={w-233,v.caption.y+(stacked?12.f:26.f),196,44};
        v.dialog={(w-640)/2,(h-278)/2,640,278};
        v.cancel={v.dialog.x+32,v.dialog.y+178,276,66};
        v.remove={v.dialog.x+332,v.dialog.y+178,276,66};
    }
    const float available=h-top;
    v.logoPixel=stacked?8:9;
    float rowY=page==Home ? v.logoPixel*16+46 : 90;
    const float settingsHeight=std::min(61.f,(available-144)/v.rows.size()-5);
    for (int i=0;i<int(v.rows.size());++i) {
        Row& row=v.rows[i];
        if (i==v.divider) rowY+=27;
        row.small=v.divider>=0 && i>=v.divider;
        const float rowH=page==Options?settingsHeight:row.small?67.f:row.detail.empty()?76.f:99.f;
        row.rect={x,rowY,rowWidth,rowH};
        rowY+=rowH+6;
    }
    const float y=top+std::max(12.f,(available-rowY+6)*.5f);
    v.titleX=x;
    v.titleY=y;
    v.back={x-10,y-2,60,60};
    for (int i=0;i<int(v.rows.size());++i) {
        auto& row=v.rows[i];
        row.rect.y+=y;
        if (page==Campaigns && command.campaignSlot(i).state!=SlotState::Empty) {
            row.rect.width-=68;
            row.trash={row.rect.x+row.rect.width+6,row.rect.y,62,row.rect.height};
        }
    }
    return v;
}

void MainMenu::back() {
    slotNotice=nullptr;
    if (page==Home) {
        page=Exit;
        selection[Exit]=0;
    } else page=Home;
}

MainMenu::Action MainMenu::Update(campaign::Command& command,int width,int height) {
    using namespace campaign;
    const bool click=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    const bool help=IsKeyPressed(KEY_C) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP);
    if (controls) {
        if (help || BackPressed() || ConfirmPressed() || PausePressed() || click) controls=false;
        return Action::None;
    }
    const auto v=buildView(command,width,height);
    const Vector2 mouse{GetMouseX()/v.scale,GetMouseY()/v.scale};
    const int horizontal=int(IsKeyPressed(KEY_RIGHT)||IsKeyPressed(KEY_D)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
                       - int(IsKeyPressed(KEY_LEFT)||IsKeyPressed(KEY_A)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
    int step=MenuVerticalStep();
    if (!step && page!=Options) step=horizontal;
    if (confirmingDelete) {
        // Keep the slot fixed. Neither a hover nor the shortcut that opened
        // the dialog can switch focus from Cancel to Delete.
        const bool cancel=click && CheckCollisionPointRec(mouse,v.cancel);
        const bool remove=click && CheckCollisionPointRec(mouse,v.remove);
        if (BackPressed() || cancel) confirmingDelete=false;
        else if (step) {
            deleteSelected=!deleteSelected;
            PlaySfx(SfxId::MENU_NAVIGATE);
        } else if (remove || ConfirmPressed()) {
            confirmingDelete=false;
            if (remove || deleteSelected) {
                const int slot=selection[Campaigns];
                const bool deleted=!command.campaignSlot(slot).unsaved && deleteSlot(slot,deleteRevision);
                refresh(command);
                if (deleted) menuState::save(recent);
                slotNotice=deleted ? "Save deleted. This slot is ready for a new campaign." :
                    "Could not delete this save. Check the slot and try again.";
                PlaySfx(SfxId::MENU_CONFIRM);
            }
        }
        return Action::None;
    }
    if (help && page!=Exit) { controls=true; return Action::None; }
    if (BackPressed() || ((page==Home || page==Exit) && PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT))) {
        back();
        return Action::None;
    }
#ifdef DEV_BUILD
    if (page==Options && IsKeyPressed(KEY_GRAVE)) {
        settingsMenu::adjust(Setting::Debug,1);
        selection[Options]=0;
        return Action::None;
    }
#endif
    if (page!=Home && click && CheckCollisionPointRec(mouse,v.back)) {
        back();
        return Action::None;
    }
    int& index=selection[page];
    const int count=int(v.rows.size());
    index=std::clamp(index,0,count-1);
    const auto delta=GetMouseDelta();
    int over=-1,trash=-1;
    for(int i=0;i<count;++i) {
        if (CheckCollisionPointRec(mouse,v.rows[i].rect)) over=i;
        if (v.rows[i].trash.width && CheckCollisionPointRec(mouse,v.rows[i].trash)) trash=i;
    }
    if (page==Campaigns && (IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_X) ||
        PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT) || (click && (trash>=0 ||
        (v.deleteHint.width && CheckCollisionPointRec(mouse,v.deleteHint)))))) {
        if (click && trash>=0) index=trash;
        if (command.campaignSlot(index).state==SlotState::Empty) return Action::None;
        refresh(command);
        slotNotice=nullptr;
        if (command.campaignSlot(index).unsaved) {
            slotNotice="Save your pending progress before deleting this campaign.";
        } else if ((deleteRevision=slotRevision(index))!=0) {
            confirmingDelete=true;
            deleteSelected=false;
            PlaySfx(SfxId::MENU_CONFIRM);
        } else slotNotice="Save unavailable. Check the file and its permissions.";
        return Action::None;
    }
    const int old=index;
    if (click && over>=0) index=over;
    else if (step) index=(index+count+step)%count;
    else if (delta.x || delta.y) {
        if (over>=0) index=over;
        else if (trash>=0) index=trash;
    }
    if (index!=old) {
        slotNotice=nullptr;
        PlaySfx(SfxId::MENU_NAVIGATE);
    }
    const bool confirm=ConfirmPressed() || (click && over>=0);
    const auto& row=v.rows[index];
    if (page==Options && !row.value.empty()) {
        if (!horizontal && !confirm) return Action::None;
        const int direction=horizontal?horizontal:
            (click && mouse.x<row.rect.x+row.rect.width-64?-1:1);
        settingsMenu::adjust(row.setting,direction);
        index=std::min(index,int(settingsMenu::options().size())-1);
        PlaySfx(SfxId::MENU_NAVIGATE);
        return Action::None;
    }
    if (!confirm) return Action::None;
    slotNotice=nullptr;
    PlaySfx(SfxId::MENU_CONFIRM);
    auto enter=[&](int slot,bool create) {
        if (!command.enterSlot(slot,create,page==Campaigns)) {
            refresh(command);
            page=Campaigns;
            selection[Campaigns]=slot;
            return Action::None;
        }
        if (!create) RememberSlot(slot);
        return Action::Campaign;
    };
    switch (page) {
        case Home:
            if (index==0) {
                if (recent>=0) return enter(recent,false);
                for(int i=0;i<slotCount;++i)
                    if(command.campaignSlot(i).state==SlotState::Empty) return enter(i,true);
                page=Campaigns;
            } else if (index==count-3) return Action::Arcade;
            else if (index==count-2) page=Options;
            else if (index==count-1) back();
            else {refresh(command); page=Campaigns;}
            break;
        case Campaigns: return enter(index,command.campaignSlot(index).state==SlotState::Empty);
        case Options:
            if (row.setting==Setting::Intro) return Action::Intro;
            controls=true;
            break;
        case Exit:
            if (index==1) return Action::Quit;
            back();
            break;
        default: break;
    }
    return Action::None;
}

void MainMenu::Draw(campaign::Command& command,FlightDeck& deck,RenderTexture2D canvas,int width,int height) {
    const auto v=buildView(command,width,height);
    const int id=int(v.scene)*(campaign::slotCount+1)+v.profile+1;
    // Freeze the outgoing crop only on a scene change. No extra 3D pass or
    // readback is needed, and the new scene is live throughout the transition.
    if (sceneId<0) transition=1;
    if (sceneId!=id && sceneId>=0) {
        if (!previous.id) {
            previous=LoadRenderTexture(960,540);
            if (previous.id) SetTextureFilter(previous.texture,TEXTURE_FILTER_BILINEAR);
        }
        if (previous.id) {
            BeginTextureMode(previous);
            DrawTexturePro(canvas.texture,lastFrame,{0,0,960,540},{},0,WHITE);
            EndTextureMode();
            transition=0;
        }
    }
    sceneId=id;
    transition=std::min(1.f,transition+GetFrameTime()*4.8f);
    const float ease=transition*transition*(3-2*transition);
    static const campaign::Profile starter{};
    const auto& profile=v.profile<0?starter:command.campaignSlot(v.profile).profile;
    gameCanvas::begin(canvas);
    ClearBackground(sidebar);
    if (v.scene==Scene::Hangar) {
        ShipInspection pose;
        pose.yaw=.10f*std::sin(float(GetTime())*.37f);
        deck.DrawCampaignBay(float(profile.leadBerth()),profile,FlightDeck::BayView::Hangar,pose);
    } else command.drawMenuBridge(deck,profile,v.scene==Scene::Rift);
    EndTextureMode();
    lastFrame=framing(v.scene,v.art,ease);
    ClearBackground(sidebar);
    BeginMode2D({{},{},0,v.scale});
    DrawTexturePro(canvas.texture,lastFrame,v.art,{},0,WHITE);
    if (ease<1 && previous.id)
        DrawTexturePro(previous.texture,{0,0,960,-540},v.art,{},0,Fade(WHITE,1-ease));
    musicDisplay(v.art,v.accent,GetBackgroundMusic());

    DrawRectangleRec(v.caption,panel);
    const int cx=int(v.caption.x)+42,cy=int(v.caption.y)+(v.caption.height<200?24:39);
    const int cw=int(v.caption.width)-84;
    const Vector2 mouse{GetMouseX()/v.scale,GetMouseY()/v.scale};
    fit(v.tag,cx,cy,19,cw-(v.deleteHint.width?202:0),v.accent);
    if (v.deleteHint.width) {
        if (CheckCollisionPointRec(mouse,v.deleteHint)) DrawRectangleRec(v.deleteHint,dangerPanel);
        campaign::right(ArcadePad()>=0 ? PAD_WEST_TEXT "   Delete save" : "X   Delete save",cx+cw,cy,19,danger);
    }
    fit(v.title,cx,cy+32,37,cw,text);
    wrap(v.description,cx,cy+86,22,cw);
    if (page==Home) DrawRiftTitle(int(v.titleX)+12*v.logoPixel,int(v.titleY)+8*v.logoPixel,v.logoPixel,1);
    else {
        if (CheckCollisionPointRec(mouse,v.back))
            DrawRectangleRec(v.back,Fade(v.accent,.13f));
        chevron(v.back.x+30,v.back.y+30,-1,v.accent);
        fit(v.heading,int(v.titleX)+63,int(v.titleY)+6,40,int(v.rows[0].rect.width)-65,text);
    }
    for(int i=0;i<int(v.rows.size());++i) {
        const auto& row=v.rows[i];
        const auto r=row.rect;
        const bool active=selection[page]==i;
        const Color fg=active?sidebar:row.small?secondary:text;
        if (v.divider==i) DrawRectangle(r.x,r.y-17,r.width,1,{58,76,70,255});
        if (active || !row.small) DrawRectangleRec(r,active?v.accent:idle);
        if (row.trash.width) {
            const bool hover=!confirmingDelete && CheckCollisionPointRec(mouse,row.trash);
            DrawRectangleRec(row.trash,hover ? danger : active ? dangerPanel : idle);
            trashIcon(row.trash.x+row.trash.width*.5f,row.trash.y+row.trash.height*.5f,
                      hover ? sidebar : active ? danger : secondary);
        }
        const int x=int(r.x)+24,mid=int(r.y+r.height*.5f),end=int(r.x+r.width);
        const int size=page==Options?(r.height<50?19:23):row.small?24:28;
        int labelWidth=int(r.width)-75;
        if (!row.value.empty()) {
            const int valSize=std::min(21,size);
            const int valWidth=std::min(int(r.width*.40f),ArcadeWidth(row.value.c_str(),valSize));
            fit(row.value,end-52-valWidth,mid-valSize/2,valSize,valWidth,fg);
            chevron(end-30,mid,1,fg);
            chevron(end-76-valWidth,mid,-1,fg);
            labelWidth=int(r.width)-valWidth-125;
        } else if (active) chevron(end-32,mid,1,fg);
        fit(row.label,x,mid-(row.detail.empty()?size/2:31),size,labelWidth,fg);
        if (!row.detail.empty()) fit(row.detail,x,mid+8,20,labelWidth,active?sidebar:secondary);
    }
    if (confirmingDelete) {
        const int slot=selection[Campaigns];
        const auto& entry=command.campaignSlot(slot);
        const auto& p=entry.profile;
        const int x=int(v.dialog.x)+32,y=int(v.dialog.y);
        DrawRectangle(0,0,int(width/v.scale)+1,int(height/v.scale)+1,{3,9,10,192});
        DrawRectangleRec(v.dialog,panel);
        DrawRectangle(int(v.dialog.x),y,int(v.dialog.width),4,danger);
        campaign::label(TextFormat("Delete save %02d?",slot+1),x,y+30,35,text);
        campaign::label(entry.state==campaign::SlotState::Occupied ?
            TextFormat("%s    ·    Round %d",campaign::styleFor(p.faction).name,p.map.rounds+1) :
            "Save unavailable",x,y+85,23,v.accent);
        campaign::label("This permanently removes the campaign from this slot.",x,y+123,18,secondary);
        auto button=[&](Rectangle bounds,const char* title,bool active,Color color) {
            DrawRectangleRec(bounds,active ? color : sidebar);
            DrawRectangleLinesEx(bounds,CheckCollisionPointRec(mouse,bounds) ? 4 : 2,color);
            campaign::centre(title,int(bounds.x+bounds.width*.5f),int(bounds.y)+20,24,active ? sidebar : color);
        };
        button(v.cancel,"Cancel",!deleteSelected,campaign::mint);
        button(v.remove,"Delete save",deleteSelected,danger);
    }
    EndMode2D();
    if (controls) {
        DrawRectangle(0,0,width,height,{0,0,0,135});
        const float scale=std::min(width/730.f,height/705.f);
        BeginMode2D({{width*.5f,height*.5f},{uiWidth*.5f,uiHeight*.5f},0,scale});
        DrawControlsOverlay("");
        EndMode2D();
    }
}

void MainMenu::Unload() {
    if (previous.id) UnloadRenderTexture(previous);
    previous={};
}
