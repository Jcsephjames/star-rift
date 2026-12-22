#pragma once
#include "commandCrew.hpp"
#include "wingCrew.hpp"
#include "textures.hpp"
#include <iterator>

// The flight deck, museum, combat HUD and radio all borrow the same upright
// textures. Render before the main canvas opens, never inside a UI draw call.
namespace flightCrew {
struct Member {
    Texture2D* portrait;
    const char* name;
    void (*model)(int,float,float,crewArt::Gait);
    int variant;
    float turn,glance,lean;
    Color accent;
    void draw(float rotation=0) const {
        crewArt::at(0,0,0,0,0,turn+rotation);
        model(variant,glance,lean,{});
        crewArt::pop();
    }
};
namespace cmd=crewArt::command;
namespace wing=crewArt::wing;
constexpr Color relay{111,227,210,255},foundry{255,153,76,255},outcast{255,128,116,255};
enum class Id { Ward, Vex, Rusk, Keel, Ash, Holt, Ian, Nell, Krail, Harker, Mox, Dace, Pip, Voss, Count };
inline constexpr Member roster[]={
    {&captainWardPortrait, "Iona Ward",  crewArt::draw,crewArt::Ward,28,-13,-3,relay},
    {&captainVexPortrait,  "Vex",        crewArt::draw,crewArt::Vex,-26,10,3,outcast},
    {&captainRuskPortrait, "Sable Rusk", crewArt::draw,crewArt::Rusk,21,-10,0,foundry},
    {&admiralKeelPortrait, "Sol Keel",   cmd::draw,cmd::Keel,-30,12,0,relay},
    {&admiralAshPortrait,  "Juno Ash",   cmd::draw,cmd::Ash,25,-10,4,outcast},
    {&admiralHoltPortrait, "Edda Holt",  cmd::draw,cmd::Holt,24,-11,-2,foundry},
    {&wingIanPortrait,     "Ian Bell",   crewArt::drawWing,wing::Ian,28,-10,1,relay},
    {&wingNellPortrait,    "Nell Sayer", crewArt::drawWing,wing::Nell,-27,11,-3,relay},
    {&wingKrailPortrait,   "Elias Krail",crewArt::drawWing,wing::Krail,-18,8,0,foundry},
    {&wingHarkerPortrait,  "Gus Harker", crewArt::drawWing,wing::Harker,27,-11,-2,foundry},
    {&wingMoxPortrait,     "Mox",        crewArt::drawWing,wing::Mox,29,-10,3,outcast},
    {&wingDacePortrait,    "Ren Dace",   crewArt::drawWing,wing::Dace,-26,9,-1,outcast},
    {&pipPortrait,         "Pip",        cmd::draw,cmd::Pip,29,-13,-4,relay},
    {&vossPortrait,        "Voss",       cmd::draw,cmd::Voss,-23,9,0,foundry}
};
static_assert(std::size(roster)==int(Id::Count));
constexpr const Member& member(Id id) { return roster[int(id)]; }
#if defined(STAR_RIFT_VITA) || defined(__vita__)
constexpr int size=128;
#else
constexpr int size=256;
#endif

inline void render(const Member& person, RenderTexture2D studio) {
    const int w=studio.texture.width;
    constexpr auto navy=crewArt::rgb(0x08151f);
    const auto top=ColorLerp(crewArt::rgb(0x1c3041),person.accent,person.accent.r==255?.14f:.05f);
    BeginTextureMode(studio);
    ClearBackground(navy);
    DrawRectangleGradientV(0,0,w,w,top,ColorLerp(navy,person.accent,.28f));
    BeginMode3D({{0,1.96f,5},{0,1.752f,0},{0,1,0},.89f,CAMERA_ORTHOGRAPHIC});
    person.draw();
    EndMode3D();
    EndTextureMode();
}

inline void load() {
    RenderTexture2D studio{};
    for(const auto& person:roster) {
        if(person.portrait->id)continue;
        if(!studio.id) {
            studio=LoadRenderTexture(size*2,size*2);
            if(!studio.id) {
                TraceLog(LOG_WARNING,"Unable to allocate the crew portrait render target");
                return;
            }
            SetTextureFilter(studio.texture,TEXTURE_FILTER_BILINEAR);
        }
        auto target=LoadRenderTexture(size,size);
        if(!target.id) {
            TraceLog(LOG_WARNING,"Unable to render the portrait of %s",person.name);
            continue;
        }
        render(person,studio);
        // A positive source height deliberately reverses the framebuffer's Y
        // axis. The resulting texture uses the same UVs as an ordinary sprite.
        BeginTextureMode(target);
        ClearBackground(BLACK);
        DrawTextureEx(studio.texture,{},0,.5f,WHITE);
        EndTextureMode();
        auto& texture=*person.portrait;
        texture=target.texture;
        target.texture={}; // Transfer colour ownership, release depth and FBO now.
        UnloadRenderTexture(target);
        GenTextureMipmaps(&texture);
        SetTextureFilter(texture,TEXTURE_FILTER_TRILINEAR);
    }
    if(studio.id)UnloadRenderTexture(studio);
}

inline void unload() {
    for(const auto& person:roster) {
        auto& texture=*person.portrait;
        if(texture.id)UnloadTexture(texture);
        texture={};
    }
}
} // namespace flightCrew
