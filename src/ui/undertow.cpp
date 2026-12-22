#include "undertow.hpp"
#include "etherZombie.hpp"
#include <algorithm>
#include <cmath>

namespace campaign {
namespace {
// The Volatile atlas contains its resting core and three fuse stages.
constexpr int tile = 40, frames = 16, pitch = tile * frames;
constexpr Color ink[] = {
    BLANK, {8, 3, 25, 255}, {34, 11, 70, 255}, {66, 25, 123, 255},
    {98, 42, 180, 255}, {129, 62, 223, 255}, {168, 100, 248, 255},
    {207, 153, 255, 255}, {247, 211, 255, 255}, WHITE
};

// Bake the crew's cut-corner plates into the same local grid as the contact
// patches. Subpixels keep the angled edges intact when a creature turns.
Texture2D spectralCrew(bool skull) {
    const auto& hull=skull?etherZombie::skullHull:etherZombie::crewmanHull;
    constexpr int scale=4;
    Image image=GenImageColor(hull.width*scale,hull.height*scale,BLANK);
    if(!image.data)return {};
    auto* pixels=static_cast<Color*>(image.data);
    for(int i=0;i<hull.count;++i) {
        const auto b=hull.blocks[i];
        ImageDrawRectangle(&image,b.x*scale,b.y*scale,b.w*scale,b.h*scale,ink[3]);
    }
    // Shade the exposed top and left planes, keeping the lower edges dark.
    auto plate=[&](float x,float y,float w,float h,int tone,float cut=.5f) {
        const int width=int(w*scale),height=int(h*scale);
        for(int row=0;row<height;++row)for(int col=0;col<width;++col) {
            const int u=int(x*scale)+col,v=int(y*scale)+row;
            if(u<0 || v<0 || u>=image.width || v>=image.height)continue;
            auto& pixel=pixels[v*image.width+u];
            if(!pixel.a)continue;
            const int side=std::min(col,width-1-col),end=std::min(row,height-1-row);
            if(side+end<cut*scale)continue;
            const int shade=row<2?1:row>=height-2?-2:col<2?1:col>=width-2?-1:0;
            pixel=ink[std::clamp(tone+shade,1,9)];
        }
    };
    for(float side:{-1.f,1.f}) {
        const float hand=9.5f+side*5;
        plate(hand-3.5f,1,7,6,7,0);
        plate(hand-2,4,4,3,6);
        plate(hand-1.5f,6,3,2,4);
        const float arm=9.5f+side*6;
        plate(arm-2.5f,8,5,6,skull?6:4);
        plate(arm-2.5f,13,5,1.5f,skull?4:6);
        plate(arm-2.5f,14.5f,5,7,skull?6:4);
        const float shoulder=9.5f+side*5.5f;
        plate(shoulder-3,skull?21:18,6,8,5,1);
        plate(shoulder-3,skull?23:20,6,1.5f,7);
    }
    if(skull) {
        // Floating bone mask, two pin lights, and a rib cage above torn cloth.
        plate(3,26,13,13,4,1);
        plate(5,22,9,11,2,1);
        for(int n=0;n<3;++n) {
            plate(5.5f+n*.5f,24+n*2.5f,8-n,1.75f,6);
        }
        plate(8.75f,23,1.5f,9,5);
        plate(6,16,7,7,7,1);
        plate(7,21,5,3,6);
        for(float x:{7.f,10.f}) {
            plate(x,19,2,2.5f,1,.25f);
            plate(x+.5f,19.75f,1,1,9,0);
        }
        for(float x:{8.f,9.5f,11.f})plate(x,22,.5f,1.5f,2,0);
    } else {
        // Deck helmet, recessed luminous visor, pressure harness and boots.
        plate(4,23,11,10,4,1);
        for(float x:{5.f,12.f}) {
            plate(x,23,2,9,2);plate(x,26,2,2,7);
            plate(x-1,33,6,6,4,1);
            plate(x,37,4,5,5);
            plate(x,42,4,6,3);
            plate(x,43,4,1.5f,6,0);
        }
        plate(3,31,13,2,2);
        plate(8,31,3,2,6);
        plate(7,25,5,5,2);
        plate(8,26,3,1.5f,8,0);
        plate(5,15,9,9,6,1);
        plate(5,16.5f,9,1.5f,8);
        plate(6,18,7,4,1);
        plate(7,19,5,1.5f,9,0);
        plate(8,22,3,1,3,0);
    }
    // The fringe and trailing vapour sit outside the solid silhouette.
    for(int y=0;y<image.height;y++)for(int x=0;x<image.width;x++) {
        Color& pixel=pixels[y*image.width+x];
        if(pixel.a)continue;
        const auto solid=[&](int u,int v) {
            return u>=0 && v>=0 && u<image.width && v<image.height &&
                   pixels[v*image.width+u].a==255;
        };
        if(solid(x-2,y)||solid(x+2,y)||solid(x,y-2)||solid(x,y+2))
            pixel=Fade(ink[6],.3f);
        else if(skull && y>=34*scale) {
            const float t=(y/float(scale)-34)/14;
            const float d=std::abs(x/float(scale)-9.5f+std::sin(t*7));
            if(d<4*(1-t))pixel=Fade(ink[d<1?7:5],.32f*(1-t));
        }
    }
    const auto result=LoadTextureFromImage(image);
    UnloadImage(image);
    if(result.id)SetTextureFilter(result,TEXTURE_FILTER_BILINEAR);
    return result;
}

void vortex(Color* origin, float phase, int charge) {
    for (int y = -9; y <= 9; ++y) {
        for (int x = -9; x <= 9; ++x) {
            const float r = std::sqrt(float(x*x + y*y));
            if (r > 9) continue;
            Color c = ink[r < 4 ? 5 : r < 6 ? 4 : r < 8 ? 3 : 2];
            if (charge) {
                const float d = r - charge;
                if (d < 1.3f) c = WHITE;
                else if (d < 2.3f) c = {255, 167, 248, 255};
                else if (d < 3.4f) c = {231, 63, 244, 255};
                else if (d < 5.f) c = {149, 35, 203, 255};
            } else if ((x == -2 && y == -2) || (x == -1 && y == -3)) {
                c = ink[8];
            }
            origin[y*pitch+x] = c;
        }
    }

    // Three tapered curls. A third of a turn gives an exact animation loop.
    for (int arm = 0; arm < 3; ++arm) {
        const float a = (phase + arm*2*PI)/3;
        const float cs = std::cos(a), sn = std::sin(a);
        for (int i = 0; i <= 40; ++i) {
            const float t = i/40.f, u = 1-t;
            const float x = -8*u*u*u - 3*u*u*t + 30*u*t*t + 4*t*t*t;
            const float y = -8*u*u*u - 48*u*u*t - 33*u*t*t - 5*t*t*t;
            const float cx = x*cs - y*sn, cy = x*sn + y*cs;
            const float width = .55f + 1.6f*std::sin(t*2.7f);
            for (int dy = -2; dy <= 2; ++dy) {
                for (int dx = -2; dx <= 2; ++dx) {
                    const int px = int(std::round(cx)) + dx, py = int(std::round(cy)) + dy;
                    const float d = (px-cx)*(px-cx) + (py-cy)*(py-cy);
                    if (d <= width*width)
                        origin[py*pitch+px] = ink[5 + int(3.5f*t) - (d > 2.8f)];
                }
            }
        }
    }
}
} // namespace

void Undertow::load() {
    if (!crewman.id) crewman=spectralCrew(false);
    if (!skullHusk.id) skullHusk=spectralCrew(true);
    if (atlas.id) return;
    Image sheet = GenImageColor(pitch, tile*4, BLANK);
    if (!sheet.data) return;
    for (int frame = 0; frame < frames; ++frame) {
        const float phase = 2*PI*frame/frames;
        Color* left = static_cast<Color*>(sheet.data) + frame*tile + tile/2;
        for (int charge = 0; charge <= 3; ++charge)
            vortex(left + pitch*(charge*tile + tile/2), phase, charge);
    }
    atlas = LoadTextureFromImage(sheet);
    UnloadImage(sheet);
    if (atlas.id) SetTextureFilter(atlas, TEXTURE_FILTER_POINT);
}

void Undertow::unload() {
    for (auto sprite : {atlas,crewman,skullHusk})
        if (sprite.id) UnloadTexture(sprite);
    atlas = crewman = skullHusk = {};
}

void Undertow::drawZombie(Vector2 pos, Vector2 facing, bool skull, float time) const {
    const auto sprite = skull ? skullHusk : crewman;
    if (!sprite.id) return;
    const auto body = etherZombie::pose(pos,facing,skull,time);
    const float width = body.model.sprite.width*body.across;
    const float height = body.model.sprite.height*body.along;
    const float rotation = std::atan2(facing.x,-facing.y)*RAD2DEG;
    DrawTexturePro(sprite,{0,0,float(sprite.width),float(sprite.height)},
                   {pos.x,pos.y,width,height},{width*.5f,height*.5f},rotation,WHITE);
}

void Undertow::drawVolatile(Vector2 pos, float fuse, float time) const {
    if (!atlas.id) return;
    const int frame = int(time*22) % frames;
    int row = 0;
    if (fuse > 0) {
        const float glow = fuse*1.9f + .9f*std::sin(6*PI*fuse);
        row += std::clamp(1 + int(std::round(glow)), 1, 3);
    }
    const float scale=1.f - fuse*.14f;
    DrawTexturePro(atlas, {float(frame*tile), float(row*tile), tile, tile},
                   {pos.x, pos.y, tile*scale, tile*scale}, {20*scale, 20*scale}, 0, WHITE);
}
} // namespace campaign
