#pragma once
#include <raylib.h>
#include <cmath>

inline Font arcadeFont{};
inline void LoadArcadeFont() {
    int points[102];
    for (int i = 0; i < 95; ++i) points[i] = 32 + i;
    points[95] = 0x00B7; points[96] = 0x2013; points[97] = 0x2014;
    points[98] = 0x2190; points[99] = 0x2192; points[100] = 0x2191; points[101] = 0x2193;
    arcadeFont = LoadFontEx("assets/fonts/DejaVuSans-Bold.ttf", 48, points, 102);
    if (arcadeFont.texture.id && arcadeFont.texture.id != GetFontDefault().texture.id)
        SetTextureFilter(arcadeFont.texture, TEXTURE_FILTER_BILINEAR);
}
inline void UnloadArcadeFont() {
    if (arcadeFont.texture.id && arcadeFont.texture.id != GetFontDefault().texture.id) UnloadFont(arcadeFont);
    arcadeFont = {};
}
inline Font ArcadeFont() { return arcadeFont.texture.id ? arcadeFont : GetFontDefault(); }
inline int ArcadeWidth(const char* text, int size) {
    return int(std::ceil(MeasureTextEx(ArcadeFont(), text, float(size), 1.0f).x));
}
inline void DrawArcadeText(const char* text, int x, int y, int size, Color color) {
    DrawTextEx(ArcadeFont(), text, {float(x), float(y)}, float(size), 1.0f, color);
}
