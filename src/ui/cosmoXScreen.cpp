#include "cosmoXScreen.hpp"
#include "arcadeCosmox.hpp"
#include "audio.hpp"
#include "globals.hpp"
#include "metaProgression.hpp"
#include "runHistory.hpp"
#include "savePaths.hpp"
#include "unlocks.hpp"
#include "../../tools/cosmox/career.hpp"
#include "../../tools/cosmox/workshop.hpp"
#include "../../tools/cosmox/transferAudio.hpp"
#include "../../tools/hangar/deckScene.hpp"

namespace {
// The pilot's credits and current run records can change between visits.
// Only supplementary achievements and sortie counts come from the logs.
void refreshCareer(cosmox::Profile& live) {
    using namespace cosmox::profileData;
    Career career;
    career.victory=riftVictories>0;
    career.hasWinCount=true;
    career.bestWave=GetBestRiftRound();
    live.wins=riftVictories;
    live.credits=playerCredits;
    live.stats={};
    for (int i=0;i<cosmox::shipCount;++i) live.stats[i].kills=shipKills[i];
    const auto directory=std::string(savePaths::directory)+"playtest-logs";
    if (DirectoryExists(directory.c_str())) {
        const auto logs=LoadDirectoryFilesEx(directory.c_str(),".csv",false);
        for (unsigned i=0;i<logs.count;++i) readRun(logs.paths[i],live,career);
        UnloadDirectoryFiles(logs);
    }
    applyCareer(live,career);
}
}

struct CosmoXScreen::State {
    std::unique_ptr<studio::Workshop> editor;
    cosmox::TransferAudio audio;
    int cursor=MOUSE_CURSOR_DEFAULT;
    cosmox::CoatedHull coating;
    int padLightLoc=-1;
    const Model* model=nullptr; // Borrowed from Open Deck.
    int hull=-1;
    hangarPreview::DeckScene* deck=nullptr;
    std::string padName;
    bool victory=false;

    void exitEditor() {
        if (!editor) return;
        if (cursor!=MOUSE_CURSOR_DEFAULT) SetMouseCursor(MOUSE_CURSOR_DEFAULT);
        cursor=MOUSE_CURSOR_DEFAULT;
        audio.close();
        editor->close();
        editor.reset();
        deck=nullptr;
    }

    // Both directions use the native framebuffer and Open Deck's physical
    // berth. The inspection UI has a fixed layout, but the 3D world does not.
    void transfer(Vector2 extent,float dt);
};

void CosmoXScreen::SetDeck(hangarPreview::DeckScene& deck,bool victory) {
    if (!state) state=std::make_unique<State>();
    state->deck=&deck;
    state->victory=victory;
}

void CosmoXScreen::State::transfer(Vector2 extent,float dt) {
    namespace booth=cosmox::transfer;
    using hangarPreview::ramp;
    auto& scene=*deck;
    const int id=editor->id;
    const float p=editor->progress;
    const float extend=ramp(0,.15f,p), travel=ramp(.10f,.76f,p), dock=ramp(.72f,1,p);
    const float z=booth::berth*travel, lift=.047f*extend;
    auto& ship=editor->gallery.hulls[id];
    const auto& name=editor->design().name;
    booth::depot.prepareSign(studio::font);
    if (name!=padName) {
        scene.instruments.printName(name.empty()?cosmox::ships[id].name:name.c_str());
        padName=name;
    }
    // Finish any interrupted arrival as the lift starts, without replacing
    // the current hull, animation clock, paint or orbit on the first frame.
    scene.time=std::max(scene.time+dt,(hangarPreview::touchdown+.7f)*ramp(0,.30f,p));
    scene.terminal*=expf(-14*dt);
    const float t=scene.time;
    const auto pose=scene.pose(victory);
    const Vector3 move{0,lift,z};
    const auto placement=MatrixMultiply(pose.placement,MatrixTranslate(0,lift,z));
    const auto world=MatrixMultiply(MatrixInvert(ship.fitting),placement);
    const auto centre=pose.centre+move;
    auto camera=scene.camera();
    const float sweep=sinf(PI*travel), follow=ramp(0,.57f,p);
    camera.position=Vector3Lerp(camera.position,{1.1f*sweep,4.85f-1.25f*sweep,9.04f-.66f*sweep},follow);
    camera.position.z+=z;
    camera.target=Vector3Lerp(camera.target,pose.centre,follow)+move;

    if (p<.8f) {
        scene.docks.setMusic(GetBackgroundMusic());
        hangarPreview::fleetBay::radar(scene.instruments.display,t,scene.flightMode,scene.signal);
    }
    ClearBackground(booth::ink);
    BeginMode3D(camera);
    booth::frame(dock,extent);
    if (p<.8f) {
        scene.docks.draw(scene.models,t,scene.accent(),scene.walls[scene.faction],scene.floor,0,0);
        scene.drawTerminal();
    }
    // Keep the side walls out of the first frame, even at a wide orbit.
    rlPushMatrix();
    rlTranslatef(0,0,7.f*(1-extend));
    booth::workshop(z,t,p,scene.floor);
    const auto left=booth::paintArm(-1,p,t),right=booth::paintArm(1,p,t);
    booth::spill(left,right,p,t);
    rlPopMatrix();
    const auto status=ColorLerp(ColorLerp(scene.accent(),booth::amber,extend),booth::mint,ramp(.62f,.82f,p));
    rlPushMatrix();
    rlTranslatef(0,lift,z);
    hangarPreview::drawPlatform(t,pose.compression,status,scene.instruments.stencil.texture);
    hangarPreview::drawShadow(pose.centre,scene.half,pose.clearance);
    rlPopMatrix();
    if (p<.8f) {
        hangarPreview::drawCrew(t,t-hangarPreview::touchdown,pose.centre,scene.half,scene.accent(),
                                victory,id,pose.placement,camera,ramp(0,.18f,p));
        hangarPreview::pilots::draw(scene.hull,t-hangarPreview::touchdown,ramp(0,.16f,p));
    }
    EndMode3D();

    // Convert the inspection camera into the carrier's coordinate system.
    // Tall hulls can have a different deck scale, so use the real fitting.
    const Camera3D inspection=editor->gallery.camera.view(editor->gallery.heightByHull[id]);
    camera.position=Vector3Lerp(camera.position,Vector3Transform(inspection.position,world),dock);
    camera.target=Vector3Lerp(camera.target,centre,dock);
    BeginMode3D(camera);
    booth::frame(dock,extent);
    if (dock>0) {
        const float units=scene.scale/ship.fitting.m0;
        booth::inspectionLens(dock,Vector3Distance(camera.position,centre),inspection.fovy*units,extent);
    }
    const float factory=arcadeCosmox::equipped(id)?0:1-ramp(.23f,.68f,p);
    ship.draw(editor->displayed(),t,camera.position,world,factory);
    if (p<.72f) scene.livery.drawEffects(placement,t,t-hangarPreview::touchdown,victory);
    EndMode3D();
}

bool CosmoXScreen::Open(int hull) {
    if (hull<0 || hull>=cosmox::shipCount || !IsShipUnlocked(hull)) return false;
    if (!state) state=std::make_unique<State>();
    if (state->editor) return false;
    auto& live=arcadeCosmox::profile;
    refreshCareer(live);
    auto editor=std::make_unique<studio::Workshop>(live,arcadeCosmox::commit);
    if (state->deck && state->deck->hull!=hull) state->deck=nullptr;
    if (!editor->open(hull,state->deck ? &state->deck->models[hull] : nullptr)) {
        editor->close();
        return false;
    }
    state->editor=std::move(editor);
    state->padName=arcadeCosmox::nickname(hull);
    if (IsAudioDeviceReady()) state->audio.open(GetEffectiveSfxVolume(),state->editor->toWorkshop,state->editor->toHangar);
    return true;
}

bool CosmoXScreen::Frame(int width,int height) {
    if (!state || !state->editor) return true;
    auto& editor=*state->editor;
    const float scale=std::min(float(std::max(1,width))/studio::width,
                              float(std::max(1,height))/studio::height);
    const Vector2 origin{(width-studio::width*scale)*.5f,(height-studio::height*scale)*.5f};
    const Vector2 mouse=Vector2Scale(Vector2Subtract(GetMousePosition(),origin),1.f/scale);
    const studio::Pointer input{mouse,IsMouseButtonPressed(MOUSE_BUTTON_LEFT),IsMouseButtonDown(MOUSE_BUTTON_LEFT)};
    const float dt=std::min(.05f,GetFrameTime());
    editor.advance(input,dt);
    if (state->deck && state->deck->hull==editor.id &&
        !(editor.scene==studio::Scene::Workshop && editor.tab==studio::Tab::Effects)) {
        state->transfer({width/scale,height/scale},dt);
        editor.overlay(input,{origin,{},0,scale});
    } else {
        editor.renderCanvas(input);
        ClearBackground(studio::ink);
        studio::texture(editor.canvas,{origin.x,origin.y,studio::width*scale,studio::height*scale});
    }
    state->audio.update(editor.progress,editor.scene==studio::Scene::Transfer,editor.reverse);
    if (editor.mouse.cursor!=state->cursor) {
        state->cursor=editor.mouse.cursor;
        SetMouseCursor(state->cursor);
    }
    if (!editor.quit && editor.scene!=studio::Scene::Hangar) return false;
    // Finish sampling the transfer frame before releasing its canvas.
    rlDrawRenderBatchActive();
    state->exitEditor();
    return true;
}

void CosmoXScreen::RefreshLook(int hull,const Model& model) {
    if (!state) state=std::make_unique<State>();
    state->hull=hull;
    state->model=arcadeCosmox::equipped(hull) && state->coating.prepare(hull,model) ? &model : nullptr;
    if(state->model && state->coating.shader.id)
        state->padLightLoc=GetShaderLocation(state->coating.shader,"padLight");
}

const char* CosmoXScreen::HullName() const {
    return state ? arcadeCosmox::nickname(state->hull).c_str() : "";
}

bool CosmoXScreen::DrawLook(Matrix placement,Vector3 camera,float time,Vector3 padLight) const {
    if (!state || !state->model) return false;
    const auto* look=arcadeCosmox::equipped(state->hull);
    if (!look) return false;
    const auto& hull=state->coating;
    // The deck uses raw GLB coordinates. Cancel the workshop fit, including
    // for the extra gun mounts and engine bells.
    const Matrix world=MatrixMultiply(MatrixInvert(hull.fitting),placement);
    if(hull.shader.id) SetShaderValue(hull.shader,state->padLightLoc,&padLight,SHADER_UNIFORM_VEC3);
    hull.draw(*state->model,*look,time,camera,world);
    return true;
}

void CosmoXScreen::Unload() {
    if (state && IsWindowReady()) {
        state->exitEditor();
        state->coating.unloadShader();
    }
    state.reset();
}

CosmoXScreen::CosmoXScreen()=default;
CosmoXScreen::~CosmoXScreen() { Unload(); }
