#pragma once

#include <raylib.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace flyby {
namespace detail {

// Paint the fleet once, one texel at a time. The local keel is y = 0 and
// the bow faces right. Smaller ships have their own silhouettes at distance.
constexpr Color ink{8, 13, 22, 255}, recess{13, 22, 33, 255}, girders{20, 32, 45, 255};
constexpr Color dark{27, 42, 56, 255}, steel{40, 58, 73, 255}, blue{54, 75, 89, 255};
constexpr Color silver{75, 94, 103, 255}, rim{96, 116, 124, 255};
constexpr Color copper{126, 68, 38, 255}, gold{171, 108, 53, 255}, cabin{208, 155, 85, 255};
constexpr Color ice{101, 176, 190, 255};

inline Color tone(Color c, int n) {
    auto adjust = [n](int v) { return static_cast<unsigned char>(std::clamp(v+n, 0, 255)); };
    return {adjust(c.r), adjust(c.g), adjust(c.b), c.a};
}

struct Yard {
    Image art;
    int side = 1;
    std::uint32_t state = 7891;
    int random(int n) {
        state = state*1664525u + 1013904223u;
        return int((state >> 10) % n);
    }
    void box(int x, int y, int w, int h, Color c) {
        ImageDrawRectangle(&art, x, art.height/2 + (side>0 ? y : 1-y-h), w, h, c);
    }
    void disc(int x, int y, int r, Color c) {
        ImageDrawCircle(&art, x, art.height/2 + side*y, r, c);
    }
    // Chamfered plates catch light along the top and bow edges.
    void plate(int x, int y, int w, int h, Color c, int cut = 2) {
        for (int j=0; j<h; ++j) {
            int d = std::max({cut-j, cut+j+1-h, 0});
            const int top = side>0 ? j : h-1-j;
            Color base = tone(c, top == 0 ? 17 : top == h-1 ? -19 : top > h-4 ? -9 : 0);
            box(x+d,y+j,w-2*d,1,base);
            box(x+d,y+j,1,1,tone(base,-14));
            box(x+w-1-d,y+j,1,1,tone(base,12));
        }
    }
    void windows(int x, int y, int w, Color lamp) {
        box(x,y-1,w,3,recess);
        for (int i=1; i<w-1; i+=3)
            box(x+i,y,1+random(2),1,random(5) ? tone(lamp,-random(40)) : steel);
    }
    void vent(int x, int y, int w, int h) {
        box(x,y,w,h,ink);
        for (int i=1; i<w-1; i+=3) box(x+i,y+1,1,h-2,steel);
    }
    void engine(int x, int y, int h) {
        plate(x,y,25,h,steel,3);
        box(x+2,y+2,3,h-4,recess);
        box(x+1,y+3,2,h-6,ice);
        for (int i : {6,10,14}) {
            box(x+i,y+1,3,h-2,recess);
            box(x+i,y+2,1,h-4,blue);
        }
        box(x+18,y+3,2,h-6,copper);
    }
    void battery(int x, int y, int r) {
        disc(x-1,y+side,r+2,ink);
        disc(x,y,r+1,steel);
        disc(x,y,r,recess);
        disc(x,y,r-2,blue);
        for (int k : {-2,2}) {
            box(x+2,y+k-1,r+8,3,ink);
            box(x+2,y+k-1,r+7,1,silver);
            box(x+r+6,y+k-1,2,2,steel);
        }
        plate(x-r+2,y-r+3,2*r-3,2*r-5,steel);
        box(x-r+4,y-2,2,5,copper);
        box(x+2,y,1,1,ice);
    }
    void stripe(int x, int y, int h, int width, Color c) {
        for (int j=0; j<h; ++j) box(x-j/2,y+j,width,1,c);
    }
    void flank() {
        const int light = side < 0 ? 4 : -8;
        // Recessed structural deck, including the two outboard drive spars.
        plate(23,0,155,42,recess,6);
        plate(42,24,91,37,girders,7);
        plate(16,50,130,24,recess,5);
        plate(80,0,204,33,girders,7);
        plate(244,0,98,29,recess,6);
        plate(302,0,68,22,girders,4);
        plate(351,5,50,11,steel,2);
        box(371,8,38,2,silver);
        box(370,11,28,1,ink);
        box(403,8,2,1,cabin);
        for (int x=49; x<126; x+=9) {
            box(x,36,6,20,ink);
            box(x,38,3,18,steel);
        }
        for (int x=57; x<344; x+=5) {
            int y = 17+random(x<172 ? 22 : x<328 ? 11 : 4);
            box(x,y,2+random(7),1+random(3),random(3) ? dark : recess);
        }
        // Mirror the machinery, but light the two sides differently.
        engine(11,10,17);
        engine(20,28,13);
        engine(6,52,19);
        plate(29,8,62,16,tone(steel,light),4);
        plate(38,25,109,20,tone(steel,light),3);
        plate(51,43,38,9,tone(blue,light));
        plate(105,42,17,14,tone(steel,light));
        for (int x : {34,53,72}) {
            plate(x,10,18,13,tone(blue,light),2);
            vent(x+4,13,10,6);
        }
        windows(46,28,41,cabin);
        for (int x : {47,68,89,110,131}) {
            plate(x,31,19,10,tone(blue,light-random(9)));
            box(x+3,34,6,1,tone(steel,light));
            box(x+15,36,1,1,silver);
        }
        plate(24,48,112,27,tone(steel,light),5);
        plate(72,51,88,20,tone(blue,light),5);
        plate(113,54,59,13,tone(steel,light),4);
        plate(29,51,28,21,tone(blue,light),4);
        vent(34,55,15,11);
        plate(58,50,49,22,tone(silver,light-10),3);
        stripe(78,51,20,9,copper);
        stripe(91,51,20,2,gold);
        box(58,64,8,2,steel);
        windows(98,68,45,ice);
        plate(112,53,37,10,tone(dark,light));
        windows(116,58,27,cabin);
        box(149,59,36,2,blue);
        box(172,59,9,1,silver);
        box(166,55,13,2,dark);
        box(33,74,41,2,girders);
        box(39,76,2,3,steel);
        box(41,74,8,1,ice);
        box(108,72,13,2,girders);
        // Armored waist, gun decks and split ram.
        plate(91,9,92,18,tone(blue,light),4);
        windows(117,25,54,cabin);
        plate(149,21,43,18,tone(steel,light),5);
        plate(183,12,65,18,tone(steel,light),3);
        for (int x : {187,207,227}) {
            plate(x,16,18,11,tone(blue,light),2);
            box(x+3,19,10,1,tone(dark,light));
            box(x+3,21,6,1,tone(dark,light));
        }
        windows(190,30,47,ice);
        plate(244,13,82,20,tone(steel,light),5);
        plate(253,16,61,14,tone(silver,light-8),2);
        stripe(294,16,14,8,copper);
        stripe(305,16,14,2,gold);
        plate(316,12,36,15,tone(blue,light),3);
        windows(319,23,22,cabin);
        plate(339,4,45,16,tone(blue,light),4);
        stripe(369,5,14,5,copper);
        box(345,15,11,1,silver);
        for (int x : {101,137,164,262,326}) battery(x, x==164 ? 30 : x==326 ? 16 : 19, x==164 ? 7 : 8);
    }
    void carrier() {
        for (int s : {-1,1}) { side=s; flank(); }
        side=1;
        engine(3,-10,21);
        plate(23,-9,363,19,dark,4);
        plate(44,-7,41,15,steel,3);
        vent(51,-4,27,9);
        plate(81,-15,105,31,recess,8);
        plate(88,-13,88,27,steel,5);
        plate(98,-10,40,21,blue,4);
        windows(102,-6,30,ice);
        windows(102,6,30,cabin);
        plate(104,-4,25,9,silver,2);
        box(113,-3,6,7,steel);
        box(115,-2,1,5,rim);
        plate(138,-9,28,19,blue,4);
        vent(142,-5,19,11);
        plate(174,-13,80,27,blue,5);
        plate(178,-10,73,21,steel,4);
        for (int y : {-8,8}) windows(186,y,55,ice);
        for (int x : {188,204,220,236}) {
            plate(x,-5,14,11,dark,2);
            box(x+2,-2,8,5,recess);
            box(x+3,-1,6,1,steel);
        }
        plate(251,-12,69,25,silver,6);
        plate(312,-10,53,21,steel,4);
        plate(329,-6,46,13,blue,3);
        vent(337,-3,26,7);
        // Bow pennant and broken chevrons.
        for (int j=-10; j<=10; ++j) {
            box(305-std::abs(j)/2,j,5,1,copper);
            box(314-std::abs(j)/2,j,2,1,gold);
            box(284-std::abs(j),j,std::abs(j)<3 ? 11 : 4,1,steel);
        }
        for (int x : {70,83,226,299}) {
            box(x,-1,3,3,ink);
            box(x+1,0,1,1,cabin);
        }
    }
    void frigate() {
        for (int s : {-1,1}) {
            side=s;
            plate(12,0,64,11,dark,3);
            plate(26,5,25,14,steel,3);
            plate(3,13,54,10,blue,2);
            box(3,15,2,6,ice);
            vent(9,15,10,6);
            stripe(32,13,10,5,copper);
            plate(46,15,22,5,steel,1);
            plate(43,2,51,7,blue,2);
            windows(59,7,18,cabin);
            box(79,3,32,3,steel);
        }
        side=1;
        plate(6,-6,98,13,silver,3);
        plate(12,-5,43,11,dark,2);
        vent(17,-3,19,7);
        windows(40,0,10,ice);
        plate(62,-5,23,11,blue,2);
        box(75,-5,4,11,copper);
    }
};

inline Texture2D capital{}, escort{}, glow{};
inline Texture2D build(int width, int height, bool large) {
    Yard yard{GenImageColor(width,height,BLANK)};
    if (large) yard.carrier();
    else yard.frigate();
    Texture2D texture = LoadTextureFromImage(yard.art);
    UnloadImage(yard.art);
    return texture;
}

// Draw in hull coordinates to keep exhaust and lights on their mounts.
inline void halo(float x, float y, float w, float h, Color c) {
    DrawTexturePro(glow, {0,0,float(glow.width),float(glow.height)},
                   {x,y,w,h}, {w*.5f,h*.5f}, 0, c);
}

inline void engineWake(float x, float y, float r, float time) {
    const float beat = .93f + .04f*std::sin(11*time+y) + .03f*std::sin(23*time-x);
    const float length = r*beat;
    halo(x-length*3,y, length*17, r*5, {22,107,204,62});
    halo(x-length*1.4f,y, length*7, r*2.6f, {49,168,235,94});
    for (int i=-6; i<=6; ++i) {
        float k = i/6.f;
        float flow = 1+.10f*std::sin(17*time+4*i+y);
        const float extent = length*(1-k*k*.92f)*flow;
        DrawRectangleRec({x-extent*9,y+r*k*.78f-r*.07f,extent*9,r*.14f}, {44,119,204,31});
        DrawRectangleRec({x-extent*3.8f,y+r*k*.78f-r*.07f,extent*3.8f,r*.14f}, {48,155,224,78});
        DrawRectangleRec({x-extent*1.1f,y+r*k*.78f-r*.07f,extent*1.1f,r*.14f}, {128,220,231,148});
    }
    for (int i=0; i<13; ++i) {
        const float phase = time*(.8f+.07f*(i%4))+i*.38197f;
        const float t = phase - std::floor(phase);
        float pos = std::sin(7.1f*i+y)*(1+t)*r;
        DrawRectangleRec({x-t*length*12,y+pos,r*(1-t)*1.65f,r*.13f}, Fade(ice,(1-t)*.45f));
    }
}

inline void vessel(float seconds, float offset, float lane, float speed, float size, unsigned char light, bool large=false) {
    constexpr float heading = -13.f;
    const float along = offset+(seconds-3.8f)*speed;
    const float cx = 960 + along*std::cos(heading*DEG2RAD)-lane*std::sin(heading*DEG2RAD);
    const float cy = 540 + along*std::sin(heading*DEG2RAD)+lane*std::cos(heading*DEG2RAD);
    Texture2D sprite = large ? capital : escort;
    if (cx < -sprite.width*size*.6f || cx > 1920+sprite.width*size*.9f) return;
    rlPushMatrix();
    rlTranslatef(cx,cy,0);
    rlRotatef(heading,0,0,1);
    rlScalef(size,size,1);
    rlTranslatef(-sprite.width*.5f,-sprite.height*.5f,0);
    if (large) {
        engineWake(5,84.5f,8.5f,seconds);
        for (int s : {-1,1}) {
            engineWake(13,84.5f+s*18,6,seconds);
            engineWake(22,84.5f+s*34,4,seconds);
            engineWake(8,84.5f+s*61,7,seconds);
        }
    } else {
        for (int s : {-1,1}) engineWake(5,25.5f+s*18,3.2f,seconds+lane);
    }
    DrawTexture(sprite,0,0,{light,light,light,255});
    if (large) {
        for (int s : {-1,1}) {
            halo(10,84.5f+s*61,26,34,{70,175,252,69});
            halo(14,84.5f+s*18,34,36,{70,175,252,65});
            const float blink = std::pow(std::max(0.f,std::cos(seconds*4.2f+.3f*s)),9.f);
            for (Vector2 p : {Vector2{40,84.5f+s*76}, Vector2{366,84.5f+s*18}}) {
                halo(p.x,p.y,15,15,Fade(gold,blink*.65f));
                DrawRectangleRec({p.x-1,p.y-1,2,2},Fade(cabin,.25f+.6f*blink));
            }
        }
        halo(6,84,32,34,{80,190,244,80});
        halo(119,79,55,14,{50,178,208,32});
    }
    rlPopMatrix();
}
} // namespace detail

inline void load() {
    using namespace detail;
    if (capital.id) return;
    capital = build(416,169,true);
    escort = build(116,51,false);
    Image falloff = GenImageGradientRadial(96,96,0,WHITE,{255,255,255,0});
    glow = LoadTextureFromImage(falloff);
    UnloadImage(falloff);
    SetTextureFilter(glow,TEXTURE_FILTER_BILINEAR);
}

inline void draw(float seconds) {
    using detail::vessel;
    if (!detail::capital.id) return;
    vessel(seconds, 1050,-347,405,1.30f,122);
    vessel(seconds,  810,-443,405,1.12f,117);
    vessel(seconds, -380,-468,427,1.75f,174);
    vessel(seconds,  360, 355,518,2.28f,156);
    vessel(seconds,  156, 458,518,1.42f,125);
    vessel(seconds, -970, 334,387,1.52f,155);
    vessel(seconds,-1190, 194,387,1.18f,128);
    vessel(seconds,    0,   0,680,4.24f,162,true);
}

inline void unload() {
    for (Texture2D* texture : {&detail::capital,&detail::escort,&detail::glow}) {
        if (texture->id) UnloadTexture(*texture);
        *texture = {};
    }
}
} // namespace flyby
