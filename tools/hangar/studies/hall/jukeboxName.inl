#pragma once
namespace passage {
namespace mixKeys {
inline constexpr char letters[]="1234567890" "QWERTYUIOP" "ASDFGHJKL&" "ZXCVBNM-!'";
enum { Shift=40,Space,Erase,Cancel,Submit,Count };
static_assert(sizeof(letters)==Shift+1);
inline char glyph(int key,bool uppercase) {
    const char c=letters[key];
    return !uppercase && c>='A' && c<='Z' ? char(c+'a'-'A') : c;
}
} // namespace mixKeys

inline void Jukebox::beginNaming() {
    finishEdit();
    page=Naming;
    mixName.clear();
    nameError="";
    noticeTime=0;
    nameCursor=10;
    uppercase=true;
}

inline void Jukebox::saveMix() {
    if (!mixing || page!=Naming) return;
    const auto first=mixName.find_first_not_of(' ');
    if (first==std::string::npos) { nameError="Enter a name for your mix."; return; }
    const auto name=mixName.substr(first,mixName.find_last_not_of(' ')-first+1);
    if (library.nameTaken(name)) {nameError="That song name is taken. Choose another.";return;}

    // Publish the new song only after the complete profile reaches disk.
    auto next=library;
    const int id=next.addSong(name);
    if (id<0) {nameError="Choose a different name.";return;}
    if (solo>=0) {
        // Capture exactly what was audible without changing the working mix.
        for (int i=0;i<4;++i) next.saved.back().mix.parts[i].mute=silent(i);
    }
    if (!next.save()) {nameError="Could not save the song. Check free space and try again.";return;}
    library=std::move(next);
    dirty=false;
    // The active audio already contains these four tapes. Keep its playhead.
    mixing=false;
    solo=-1;
    index=id;
    queue=records::Albums;
    mixName.clear();
    openCrate();
    notify("Mix saved to Songs");
}

inline bool Jukebox::nameInput(Vector2 p,int dx,int dy,bool click,bool moved) {
    using namespace mixKeys;
    if (IsKeyPressed(KEY_ESCAPE) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) ||
        IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {back();return false;}
    if (dy) {
        const int row=nameCursor/10;
        const int column=row==4 ? (nameCursor-Shift)*2+1 : nameCursor%10;
        const int next=(row+dy+5)%5;
        nameCursor=next*10+(next==4?column/2:column);
    } else if (dx) {
        const int width=nameCursor>=Shift?5:10;
        const int base=nameCursor/10*10;
        nameCursor=base+(nameCursor-base+dx+width)%width;
    }
    bool pointer=false;
    for (int i=0;i<Count;++i) if (CheckCollisionPointRec(p,nameKey(i))) {
        pointer=true;
        if (click || (moved && !dx && !dy)) nameCursor=i;
    }
    auto append=[&](int c) {
        if (c<32 || c>126) {nameError="Use letters, numbers or standard punctuation.";return;}
        if (mixName.size()>=records::nameLimit) {nameError="Name is at the character limit.";return;}
        mixName+=char(c);
        nameError="";
    };
    // Physical typing never reaches the playback, seeking or hall shortcuts.
    while (const int c=GetCharPressed()) append(c);
    int key=-1;
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT)) key=Submit;
    else if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE) ||
             PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) key=Erase;
    else if (PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)) key=Space;
    else if ((pointer && click) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) key=nameCursor;
    if (key==Submit) saveMix();
    else if (key==Cancel) back();
    else if (key==Shift) uppercase=!uppercase;
    else if (key==Erase) {
        if (!mixName.empty()) mixName.pop_back();
        nameError="";
    } else if (key==Space) append(' ');
    else if (key>=0) append(glyph(key,uppercase));
    return pointer;
}
} // namespace passage

namespace passage::boothArt {
inline void namingPage(const Jukebox& j) {
    using namespace mixKeys;
    DrawArcadeText("Name your mix",35,15,36,cream);
    pulse(j.audio,{672,36},24,247,36);
    DrawRectangleRounded({34,66,892,64},.18f,5,inset);
    DrawRectangle(34,127,892,3,tone[0]);
    if (j.mixName.empty()) DrawArcadeText("Song name",53,81,29,muted);
    else {
        const char* s=j.mixName.c_str();
        int size=31;
        while (ArcadeWidth(s,size)>732 && size>14) --size;
        DrawArcadeText(s,53,97-size/2,size,cream);
        DrawRectangle(59+ArcadeWidth(s,size),80,3,34,tone[0]);
    }
    centre(TextFormat("%d / %d",int(j.mixName.size()),int(records::nameLimit)),{800,68,120,59},20,muted);
    if (*j.nameError) DrawArcadeText(j.nameError,36,135,19,tone[2]);
    for(int i=0;i<Shift;++i) {
        auto r=j.nameKey(i);
        const bool selected=j.nameCursor==i;
        DrawRectangleRounded(r,.19f,4,selected?brass:inset);
        char text[]={glyph(i,j.uppercase),0};
        centre(text,r,26,selected?ink:cream);
    }
    const char* actions[]={j.uppercase?"abc":"ABC","Space","Delete","Cancel","Save song"};
    for(int i=Shift;i<Count;++i)
        lamp(j.nameKey(i),actions[i-Shift],i==Submit?tone[0]:brass,j.nameCursor==i);
}
} // namespace passage::boothArt
