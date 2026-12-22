#pragma once
#include <raylib.h>
#include <cmath>

namespace particleArt {
inline constexpr const char* smokeRows[] = {
    "0011000", "0122210", "1233220", "1233221", "0122221", "0112110", "0001100"
};
inline constexpr const char* fragmentRows[] = {"023", "123", "110"};

inline Texture2D atlas{};
inline constexpr Rectangle solid{124,60,1,1};
// Each palette contributes three smoke and three fragment variants.
inline constexpr int variantCount = 4 * 6;

// Each eight-pixel slot holds the pattern at one of its four quarter-turns.
inline constexpr Rectangle source(int variant,int turn) {
    const int slot=variant*4+(turn&3);
    const float side=variant%6<3 ? 7.f : 3.f;
    return {float(slot%16*8),float(slot/16*8),side,side};
}

template<class Palette>
inline void load(const Palette* const (&palettes)[4]) {
    if (atlas.id) return;
    Image image=GenImageColor(128,64,BLANK);
    if (!image.data) return;
    for (int variant=0; variant<variantCount; ++variant) {
        const bool smoke=variant%6<3;
        const auto rows=smoke ? smokeRows : fragmentRows;
        const int side=smoke ? 7 : 3;
        const auto& palette=*palettes[variant/6];
        const Color base=(smoke ? palette.smoke : palette.fragments)[variant%3];
        const Color shades[]{ColorBrightness(base,smoke ? -.35f : -.45f),base,
                             ColorBrightness(base,smoke ? .22f : .3f)};
        for (int y=0; y<side; ++y) for (int x=0; x<side; ++x) {
            const int shade=rows[y][x]-'1';
            if (shade<0) continue;
            int u=x, v=y;
            for (int turn=0; turn<4; ++turn) {
                const auto tile=source(variant,turn);
                ImageDrawPixel(&image,int(tile.x)+u,int(tile.y)+v,shades[shade]);
                const int next=side-1-v;
                v=u;
                u=next;
            }
        }
    }
    // Sparks can share the same texture batch as the debris between them.
    ImageDrawRectangle(&image,123,59,3,3,WHITE);
    atlas=LoadTextureFromImage(image);
    UnloadImage(image);
    if (atlas.id) SetTextureFilter(atlas,TEXTURE_FILTER_POINT);
}

inline void unload() {
    if (atlas.id) UnloadTexture(atlas);
    atlas={};
}

inline bool draw(Vector2 position,int variant,int cell,int turn,float opacity) {
    if (!atlas.id || variant>=variantCount) return false;
    auto tile=source(variant,turn);
    // At half resolution a pixel centre can fall exactly on a cell edge.
    // Match the rectangle rasterizer's edge ownership without moving the quad.
    const float bias=.001f/cell;
    tile.x+=bias;
    tile.y-=bias;
    const int size=int(tile.width)*cell;
    // Integer division keeps the original centre cell aligned at odd sizes.
    const Rectangle dest{std::round(position.x)-size/2,std::round(position.y)-size/2,
                         float(size),float(size)};
    DrawTexturePro(atlas,tile,dest,{},0,Fade(WHITE,opacity));
    return true;
}
} // namespace particleArt
