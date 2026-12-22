#pragma once

// Included inside passage::boothArt. Use the same faceplate coordinates for
// the small cassettes on the desk and the larger tape in the player.
inline void cassette(Rectangle r, Color accent, const char* upper, const char* lower,
                     float angle, float energy, bool loaded) {
    const float scale = std::min(r.width / 210.f, r.height / 126.f);
    if (scale <= 0) return;
    const float left = r.x + (r.width - 210 * scale) * .5f;
    const float top = r.y + (r.height - 126 * scale) * .5f;
    auto point = [&](float x, float y) { return Vector2{left + x * scale, top + y * scale}; };
    auto rect = [&](float x, float y, float w, float h) {
        return Rectangle{left + x * scale, top + y * scale, w * scale, h * scale};
    };
    auto line = [&](float x, float y, float endX, float endY, float width, Color colour) {
        DrawLineEx(point(x,y), point(endX,endY), width * scale, colour);
    };
    const Color plastic{42,42,52,255}, shadow{8,9,15,255}, steel{154,153,153,255};
    const Color paper = loaded ? cream : Color{208,199,184,255};
    const Color print = loaded ? accent : ColorLerp(accent, bevel, .28f);

    // Moulded shell, top catchlight and the ribbed grips on both edges.
    DrawRectangleRounded(rect(0,0,210,126), .12f, 5, shadow);
    DrawRectangleRounded(rect(1,1,208,122), .11f, 5, bevel);
    DrawRectangleRounded(rect(2,3,206,119), .1f, 5, plastic);
    line(12,2,198,2,1,steel);
    for (float x : {4.f,200.f}) {
        for (int y = 28; y <= 87; y += 4) line(x,y,x+6,y,1.7f,bevel);
    }

    // Two-colour screen print with a diagonal break between band and part.
    DrawRectangleRounded(rect(11,9,188,84), .13f, 4, ink);
    DrawRectangleRounded(rect(13,11,184,79), .1f, 4, paper);
    DrawRectangleRounded(rect(107,11,90,29), .23f, 4, print);
    DrawTriangle(point(107,11),point(98,40),point(107,40),print);
    DrawRectangleRec(rect(107,11,8,14),print);
    const int font = int(17 * scale + .5f);
    centre(upper, rect(13,11,90,26), font, ink);
    centre(lower, rect(105,11,92,26), font, ink);
    DrawRectangleRec(rect(13,37,184,4),ink);
    DrawRectangleRec(rect(13,41,184,19),print);
    DrawRectangleRec(rect(13,63,184,8),print);
    DrawRectangleRec(rect(13,74,184,4),print);
    DrawRectangleRec(rect(13,81,184,2),print);

    // Smoked window. The wound tape sits behind the two toothed hubs.
    DrawRectangleRounded(rect(28,38,154,43), 1, 9, paper);
    DrawRectangleRounded(rect(29,39,152,41), 1, 9, ink);
    DrawRectangleRounded(rect(74,46,62,27), .35f, 4, shadow);
    DrawRectangleRounded(rect(76,48,58,22), .27f, 4, Color{105,93,82,255});
    DrawRing(point(50,59),27*scale,40*scale,-15,15,10,plastic);
    DrawRing(point(160,59),27*scale,35*scale,162,198,10,plastic);
    for (int x = 82; x <= 128; x += 5) {
        line(x,50,x,(x-82)%10 ? 53 : 56,1.2f,paper);
    }
    line(78,68,132,68,1.3f,muted);
    for (float x : {50.f,160.f}) {
        const auto hub = point(x,59.5f);
        DrawCircleV(hub,18*scale,shadow);
        DrawCircleV(hub,15.5f*scale,paper);
        DrawCircleV(hub,11*scale,ink);
        for (int i = 0; i < 6; ++i) {
            const float turn = angle + i * 60 + (x > 105 ? 17.f : 0.f);
            DrawRectanglePro({hub.x,hub.y,4.5f*scale,5*scale},
                             {2.25f*scale,11.5f*scale},turn,paper);
        }
        DrawRing(hub,11.5f*scale,15.5f*scale,angle,angle+43,6,print);
    }

    // Recessed lower guide with a pair of metal bushings and tape apertures.
    const Vector2 guide[]{point(105,109),point(43,96),point(33,122),point(177,122),
                          point(167,96),point(43,96)};
    DrawTriangleFan(guide,6,inset);
    line(33,122,43,96,2,bevel);
    line(43,96,167,96,2,bevel);
    line(167,96,177,122,2,shadow);
    for (float x : {54.f,156.f}) {
        DrawCircleV(point(x,113),5.4f*scale,steel);
        DrawCircleV(point(x,113),4*scale,shadow);
    }
    for (float x : {75.f,135.f}) {
        DrawRectangleRounded(rect(x-5,108,10,8),.55f,3,shadow);
        line(x-3,116,x+3,116,1,bevel);
    }
    for (float x : {9.f,201.f}) {
        for (float y : {9.f,114.f}) {
            DrawCircleV(point(x,y),4.5f*scale,shadow);
            DrawCircleV(point(x,y),3.1f*scale,steel);
            line(x-1.8f,y+1.8f,x+1.8f,y-1.8f,1.45f,ink);
        }
    }
    line(94,111,116,111,6,shadow);
    line(96,111,114,111,3,loaded ? ColorLerp(print,cream,energy) : bevel);
}
