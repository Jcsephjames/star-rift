#include "fusion/deckView.hpp"
#include "fusion/scene.hpp"
#include "arcadeButtons.hpp"
#include "arcadeText.hpp"
#include "playfield.hpp"

namespace fusion {
namespace {
constexpr Color night{11,21,21,255}, ink{11,29,23,255}, frost{238,242,222,255};
constexpr Color text{225,231,215,255}, muted{160,180,169,255}, rule{53,77,70,255};
constexpr int railCannon=3, solarEngine=1;
static_assert(recipes.size()==7);

void label(const char* s,float x,float y,float size,Color color,float anchor=0,float spacing=.55f) {
    const auto font=ArcadeFont();
    const float width=anchor ? MeasureTextEx(font,s,size,spacing).x : 0;
    DrawTextEx(font,s,{x-anchor*width,y-size*.5f},size,spacing,color);
}

void panel(Rectangle r,Color fill,Color edge=BLANK,float radius=4,float width=1.05f) {
    const float round=2*radius/std::min(r.width,r.height);
    DrawRectangleRounded(r,round,12,fill);
    if (edge.a) DrawRectangleRoundedLinesEx(r,round,12,width,edge);
}

void button(float x,float y,const char* s,Color fill,Color letters,float radius=11) {
    DrawCircleV({x,y},radius,fill);
    label(s,x,y-.15f,radius*1.25f,letters,.5f,0);
}

void chevron(float x,float y,int sign,Color c,float size=6) {
    const Vector2 tip{x+sign*size*.43f,y};
    for (int edge:{-1,1}) DrawLineEx({x-sign*size*.58f,y+edge*size},tip,2.5f,c);
}

void lock(float x,float y) {
    constexpr Color c{146,164,151,255};
    DrawRing({x,y-3},3.8f,5.6f,180,360,24,c);
    for (float side:{-1.f,1.f}) DrawRectangleRec({x+side*4.6f-1,y-3,2,5},c);
    panel({x-6.5f,y-1,13,9.5f},c,BLANK,1.5f);
    DrawCircleV({x,y+3},1.5f,night);
    DrawRectangleRec({x-.6f,y+3,1.2f,3},night);
}
} // namespace

void DeckView::update(const DeckState& s,DeckAction action,float dt) {
    // Aim at the mounting point rather than using a separate showroom
    // camera. Locked rows always use the neutral hull view.
    const float factor=action==DeckAction::Open ? 1.f : 1-std::exp(-9.f*dt);
    railGun=Lerp(railGun,s.known() && s.recipe()==railCannon ? 1.f : 0.f,factor);
    aft=Lerp(aft,s.known() && s.recipe()==solarEngine ? 1.f : 0.f,factor);
}

Camera3D DeckView::camera(const DeckState& s,Camera3D wide,float x,float height,
                          int from,int to,float blend) const {
    // Leave room above the card for long rail muzzles and engine nozzles.
    // Interpolate the lens and centre continuously between berths.
    auto length=[](int id) { return Clamp((-mountsFor(id).bow().z-2.90f)/.60f,0,1); };
    auto stern=[](int id) { return Clamp((mountsFor(id).engine.z-1.65f)/1.1f,0,1); };
    const float longitudinal=Lerp(length(from),length(to),blend);
    const float roof=Lerp(mountsFor(from).deck.y,mountsFor(to).deck.y,blend);
    const float lift=.64f-.1f*railGun+.40f*std::max(0.f,roof-1.1f)-.4f*aft*Lerp(stern(from),stern(to),blend);
    const float size=Lerp(8.62f-.12f*longitudinal,8.05f+.2f*longitudinal,railGun);
    Vector3 focal{x,height+1.4f+lift,.72f+Lerp(-.04f,-.8f-.56f*longitudinal,railGun)};
    const float yaw=15*DEG2RAD, pitch=22*DEG2RAD;
    const Vector3 eye{std::sin(yaw)*std::cos(pitch),std::sin(pitch),-std::cos(yaw)*std::cos(pitch)};
    const auto right=Vector3Normalize(Vector3CrossProduct(Vector3Negate(eye),{0,1,0}));
    const auto up=Vector3CrossProduct(right,Vector3Negate(eye));
    focal=focal-right*(size*(155-29*longitudinal*railGun)/uiHeight)-up*(size*(103-36*railGun)/uiHeight);
    const float distance=13.98f-.53f*railGun;
    return {Vector3Lerp(wide.position,focal+eye*distance,s.inside),Vector3Lerp(wide.target,focal,s.inside),
            {0,1,0},Lerp(wide.fovy,2*std::atan(size/(2*distance))*RAD2DEG,s.inside),CAMERA_PERSPECTIVE};
}

ShipInspection DeckView::pose(const DeckState& s,const ShipInspection& user,float focus) const {
    auto result=user;
    result.yaw+=s.inside*(.35f+1.72f*aft)*rig::ease(0,.47f,focus);
    return result;
}

void DeckView::drawRig(const DeckState& s,int id,Matrix placement,const Model& escort) {
    const auto& hull=mountsFor(id);
    if (s.fit<1) {
        const float y=hull.deck.y;
        auto fitting=MatrixMultiply(MatrixTranslate(0,-y,0),MatrixScale(1,s.fit,1));
        fitting=MatrixMultiply(fitting,MatrixTranslate(0,y-(1-s.fit)*.42f,0));
        placement=MatrixMultiply(fitting,placement);
    }
    rlPushMatrix();
    rlMultMatrixf(MatrixToFloat(placement));
    drawFitting(s.recipe(),hull,s.assembly,s.clock,escort);
    rlPopMatrix();
}

void DeckView::drawLights(const DeckState& s,int id,Matrix placement,Camera3D camera) {
    const auto& hull=mountsFor(id);
    const float pulse=(.80f+.14f*std::sin(s.clock*4))*s.fit;
    const Vector3 eye=Vector3Normalize(camera.position-camera.target);
    const Vector3 forward=Vector3Normalize(Vector3Transform({0,0,-1},placement)-Vector3Transform({},placement));
    const float facing=Vector3DotProduct(eye,forward);
    auto light=[&](Vector3 at,float radius,Color color,float amount) {
        if (amount<=0) return;
        const auto p=GetWorldToScreenEx(Vector3Transform(at,placement),camera,uiWidth,uiHeight);
        BeginBlendMode(BLEND_ADDITIVE);
        for (int k=0;k<10;++k)
            DrawCircleV(p,radius*(1-k*.098f),Fade(color,amount*(.012f+k*.013f)));
        EndBlendMode();
    };
    if (s.recipe()==railCannon) {
        const auto bow=rig::pos(hull.bow());
        for (int side:{-1,1}) light(bow+Vector3{.55f*side,.2f,-1.706f},41,{82,225,255,255},
            pulse*rig::ease(.84f,1,s.assembly)*rig::ease(.08f,.55f,facing));
        light(bow+Vector3{0,.28f,-.4f},101,{86,231,255,255},1-rig::ease(.03f,.18f,std::abs(s.assembly-.83f)));
    } else if (s.recipe()==solarEngine) {
        for (int side:{-1,1}) if (side>0 || !hull.singleEngine())
            light(rig::pos(hull.engineFor(side))+Vector3{0,0,.68f},112,{255,126,35,255},
                  pulse*.84f*rig::ease(.77f,1,s.assembly)*rig::ease(.08f,.55f,-facing));
    }
}

// Render only on a hull change, before the main canvas is bound. Cache one
// ship's seven previews on the GPU without reading textures back to the CPU.
void DeckView::prepare(int id,const Model& ship,const Model& escort) {
    if (cachedHull==id) return;
    cachedHull=id;
    for (int i=0;i<int(icons.size());++i) {
        auto& icon=icons[i];
        if (!icon.id) {
            icon=LoadRenderTexture(192,112);
            if (!icon.id) continue;
            SetTextureFilter(icon.texture,TEXTURE_FILTER_BILINEAR);
        }
        Preview preview;
        preview.hull=id;
        preview.select(i);
        preview.inspect(View::Fused);
        preview.zoom=.216f;
        const auto camera=cameraFor(preview,ship,{},float(icon.texture.height));
        BeginTextureMode(icon);
        ClearBackground(BLANK);
        BeginMode3D(camera);
        DrawModel(ship,{},1,WHITE);
        drawFitting(i,mountsFor(id),1,1.1f,escort);
        EndMode3D();
        EndTextureMode();
    }
}

void DeckView::unload() {
    for (auto& icon:icons) {
        if (icon.id) UnloadRenderTexture(icon);
        icon={};
    }
    cachedHull=-1;
}

void DeckView::drawEntry(const DeckState& s,Rectangle rect,Color accent) {
    const float press=!s.busy() && arcadeButtons::hovered(rect) ? 1.f : s.activate;
    const Color bg=ColorLerp(night,accent,press),fg=ColorLerp(accent,night,press);
    panel(rect,bg,accent,4,1.4f);
    button(rect.x+25,rect.y+19,PAD_WEST_TEXT,fg,bg);
    label("View fusions",rect.x+112,rect.y+18,17,fg,.5f);
}

void DeckView::drawPanels(const DeckState& s,int id,int berth,Color accent) const {
    if (s.inside<=.20f) return;
    const bool pad=ArcadePad()>=0;
    rlPushMatrix();
    rlTranslatef(s.drawerX(),0,0);
    panel({24,110,350,524},Fade(night,.963f),Fade(accent,.56f),6);
    label("FUSIONS",44,140,21,frost,0,1.35f);
    label(TextFormat("%d / %d FOUND",s.found,int(icons.size())),354,141,13,accent,1,1.18f);
    DrawLineEx({41,166},{357,166},1,rule);
    for (int i=0;i<int(icons.size());++i) {
        const auto row=DeckState::row(i);
        const float cy=row.y+row.height*.5f;
        const bool on=i==s.item,known=s.known(i);
        if (on) panel(row,known ? accent : Color{45,67,63,255},known ? BLANK : accent);
        if (i && !on && i-1!=s.item) DrawLineEx({46,cy-30},{352,cy-30},1,{38,57,53,255});
        if (!known) panel({46,cy-20,71,40},{27,42,40,255});
        const auto& icon=icons[s.recipe(i)];
        if (icon.id) DrawTexturePro(icon.texture,{0,0,float(icon.texture.width),-float(icon.texture.height)},
                                    {47,cy-20,68,40},{},0,known ? WHITE : BLACK);
        if (!known) lock(81,cy);
        label(known ? recipes[s.recipe(i)].name : "Undiscovered",132,cy-.6f,known ? 19 : 16,
              known ? (on ? ink : text) : Color{129,151,141,255});
        if (on) chevron(343,cy,1,known ? ink : accent);
    }
    DrawLineEx({41,590},{357,590},1,rule);
    label("↑  ↓",47,611,19,accent);
    label("Browse",97,611,15,muted);
    if (pad) button(265,612,PAD_EAST_TEXT,ColorLerp(accent,WHITE,s.back),night,10+3*s.back);
    else label("Esc",278,611,15,accent,1);
    label("Back",286,611,15,muted);
    rlPopMatrix();

    rlPushMatrix();
    rlTranslatef(0,s.infoY(),0);
    constexpr float x=902,top=619;
    const auto& recipe=recipes[s.recipe()];
    panel({x-320,top,640,165},Fade(night,.966f),Fade(accent,.64f),8);
    label(TextFormat("BERTH  %02i",berth+1),x,top+19,13,accent,.5f,1.82f);
    label(mountsFor(id).name,x,top+47,28,frost,.5f,.4f);
    for (int side:{-1,1}) {
        const float press=std::max(0.f,s.slide*side);
        chevron(x+side*(282+press*7),top+45,side,ColorLerp(accent,WHITE,press),8+2*press);
    }
    if (s.known()) {
        label(s.compare ? "Original hull" : TextFormat("%s   +   %s",recipe.first,recipe.second),
              x,top+80,18,accent,.5f);
        label(s.compare ? "Release to show the fusion." : recipe.effect,x,top+103,16,text,.5f);
    } else {
        label("Undiscovered fusion",x,top+80,18,muted,.5f);
        label("Combine compatible equipment in Rift Fight to reveal it.",x,top+103,16,text,.5f);
    }
    DrawLineEx({x-297,top+122},{x+297,top+122},1,rule);
    label("←  →",x-280,top+143,18,accent);
    label("Ship",x-224,top+143,15,text);
    if (s.known()) {
        if (pad) button(x-93,top+143,PAD_SOUTH_TEXT,accent,night);
        else label("Enter",x-81,top+143,15,accent,1);
        label("Replay fusion",x-72,top+143,15,text);
        if (s.compare) panel(DeckState::compareButton,accent);
        button(x+104,top+143,PAD_NORTH_TEXT,s.compare ? night : accent,s.compare ? accent : night);
        label("Hold to compare",x+125,top+143,15,s.compare ? night : text);
    }
    rlPopMatrix();
}
} // namespace fusion
