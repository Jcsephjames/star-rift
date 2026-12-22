#pragma once
#include "../deckScene.hpp"
#include "campaignStyle.hpp"
#include "cardDraft.hpp"
#include "deckFinds.hpp"

namespace deckInterior {
using namespace hangarPreview;
constexpr Color iron{41,57,68,255}, slate{64,84,98,255}, trim{111,137,149,255};
constexpr Color black{12,22,30,255}, brass{187,135,69,255}, paper{221,226,211,255};
constexpr Color hot{255,155,54,255}, light{177,234,250,255}, rust{106,66,43,255};

inline void box(float x,float y,float z,float w,float h,float d,Color tone) {
    DrawCube({x,y,z},w,h,d,tone);
}
inline void pin(float x,float y,float z,float radius,Color tone) {
    DrawCylinderEx({x,y,z},{x,y,z+.018f},radius,radius,8,tone);
}
inline void textAt(const char* word,int x,int y,int size,Color col) {
    DrawArcadeText(word,x-ArcadeWidth(word,size)/2,y,size,col);
}
inline void finish(RenderTexture2D& panel) {
    EndTextureMode();
    GenTextureMipmaps(&panel.texture);
    SetTextureFilter(panel.texture,TEXTURE_FILTER_TRILINEAR);
}
inline void face(Texture2D texture,float x,float y,float z,float width,float height) {
    rlPushMatrix();
    rlTranslatef(x,y,z);
    screen(texture,width,height);
    rlPopMatrix();
}

struct Graphics {
    RenderTexture2D cloth=LoadRenderTexture(256,512);
    RenderTexture2D score=LoadRenderTexture(768,312);
    RenderTexture2D plate=LoadRenderTexture(576,128);
    RenderTexture2D badges[6]{};
    std::vector<Find> parts;
    int kills=0;
    Color dye=mint;
    void load() {
        parts=capturedParts();
        const auto* record=GetRiftBossRecord("Furnace");
        kills=record?record->defeated:0;
        for(size_t i=0;i<parts.size();i++) {
            badges[i]=LoadRenderTexture(288,280);
            BeginTextureMode(badges[i]);
            ClearBackground({10,22,35,255});
            // Same glyph and gold ink as the Captured Technology offer in Arcade.
            DrawUpgradeIcon(riftGear::id(parts[i].kind),{144,109},154,
                            GetUpgradeRarityColor(UpgradeRarity::LEGENDARY));
            textAt(riftGear::name(parts[i].kind),144,221,30,paper);
            finish(badges[i]);
        }
        BeginTextureMode(score);
        ClearBackground({5,25,35,255});
        for(int i=0;i<312;i+=6)DrawRectangle(0,i,768,1,{18,48,57,255});
        DrawRectangle(0,0,768,7,mint);
        textAt("PERSONAL BEST",384,23,51,mint);
        const auto best=number(GetBestRiftScore());
        textAt(best.c_str(),384,76,std::min(132,68900/std::max(1,ArcadeWidth(best.c_str(),100))),frost);
        DrawRectangle(37,221,694,2,{66,114,118,255});
        textAt("RIFT FIGHT",208,243,36,muted);
        textAt(TextFormat("%d %s",riftVictories,riftVictories==1?"WIN":"WINS"),548,243,36,mint);
        finish(score);
        BeginTextureMode(plate);
        ClearBackground({53,37,24,255});
        DrawRectangleLinesEx({6,6,564,116},5,brass);
        textAt("FURNACE",288,10,55,{255,218,150,255});
        textAt(TextFormat("DESTROYED  ×%d",kills),288,70,38,{230,188,119,255});
        finish(plate);
    }
    void sew(int faction) {
        const auto& style=campaign::factionStyles[faction];
        dye=style.accent;
        const auto fabric=ColorLerp(black,style.uniform,.82f);
        BeginTextureMode(cloth);
        ClearBackground(BLANK);
        DrawRectangle(0,0,256,430,fabric);
        DrawTriangle({0,429},{128,510},{256,429},fabric);
        for(float s:{-1.f,1.f}) {
            for(int i:{0,1}) {
                const float x=128+s*(116-11*i);
                DrawLineEx({x,0},{x,424.f-6*i},i?2:6,dye);
                DrawLineEx({x,422.f-6*i},{128,494.f-12*i},i?2:6,dye);
            }
            for(int i=0;i<3;i++)
                DrawLineEx({128+99*s,46.f+12*i},{128+60*s,46.f+12*i},5,dye);
        }
        DrawRing({128,202},84,89,0,360,64,dye);
        if(style.emblem==campaign::Emblem::Cross)campaign::cross(128,202,52,paper);
        else if(style.emblem==campaign::Emblem::Claws)campaign::drawClaws(128,202,91,paper);
        else {
            for(int k=-1;k<=1;k++)DrawRectangle(117+k*36,150+std::abs(k)*26,23,86-std::abs(k)*26,paper);
            DrawRectangle(81,242,94,8,paper);
        }
        textAt(style.shortName,128,319,34,paper);
        for(int i=0;i<std::min(5,riftVictories/10);i++)
            DrawPoly({128.f+26*(i-(std::min(5,riftVictories/10)-1)*.5f),398},4,10,0,gold);
        finish(cloth);
    }
    void unload() {
        for(auto badge:badges)if(badge.id)UnloadRenderTexture(badge);
        for(auto target:{score,cloth,plate})UnloadRenderTexture(target);
    }
};

// Both pennants are fastened to the existing door lintel. The lower hem moves
// independently of the top seam, so the fasteners never slide off the rail.
inline void banner(const Graphics& g,int side,float time,bool deep) {
    if(!riftVictories)return;
    rlPushMatrix();
    rlTranslatef(side*(deep?3.93f:4.40f),3.94f,-6.44f);
    const float w=deep?1.04f:.97f;
    for(float sign:{-1.f,1.f}) {
        box(sign*w*.35f,.048f,-.18f,.075f,.19f,.41f,slate);
        pin(sign*w*.35f,.03f,.039f,.04f,brass);
    }
    box(0,0,0,w+.16f,.05f,.056f,brass);
    rlSetTexture(g.cloth.texture.id);
    rlBegin(RL_QUADS);
    auto point=[&](float u,float v) {
        float phase=u*12+v*2.8f+side*.7f-.66f*time;
        float depth=.051f*sinf(phase)*v+.019f*sinf(u*31)*(.3f+.7f*v);
        unsigned char shade=static_cast<unsigned char>(226+24*cosf(phase));
        rlColor4ub(shade,shade,shade,255);
        rlTexCoord2f(u,1-v);
        rlVertex3f((u-.5f)*w,-v*(2*w+.025f*sinf(phase)),depth+.004f);
    };
    for(int i=0;i<26;i++)for(int j=0;j<9;j++) {
        float u=i/26.f,v=j/9.f;
        point(u,v);point(u,v+1/9.f);point(u+1/26.f,v+1/9.f);point(u+1/26.f,v);
    }
    rlEnd();
    rlSetTexture(0);
    rlPopMatrix();
}

struct Bay {
    float x,z,yaw,width,top;
    Vector3 at(float u,float y,float depth) const {
        return Vector3{x,y,z}+Vector3RotateByAxisAngle({u,0,depth},{0,1,0},yaw*DEG2RAD);
    }
    void enter() const {
        rlPushMatrix();rlTranslatef(x,0,z);rlRotatef(yaw,0,1,0);
    }
};
inline Bay bayAt(int side,bool deep) {
    if(deep)return {side*5.51f,-3.08f,-side*32.f,3.30f,1.17f};
    return {side*5.64f,-2.89f,-side*24.f,2.65f,1.10f};
}

// Worn drawer units, a mat in the working area, a lipped back edge and a
// suspended strip light. The depth of the top leaves a clear space for tools.
inline void bench(Bay b,Color accent,bool deep) {
    using fusion::rig::beam;
    const float w=b.width,top=b.top;
    box(0,.075f,0,w+.18f,.15f,1.14f,black);
    box(0,.16f,.51f,w,.065f,.065f,slate);
    box(0,top*.5f,-.06f,w-.1f,top-.17f,.9f,iron);
    for(float side:{-1.f,1.f}) {
        float x=side*(w*.5f-.09f);
        box(x,top*.5f,.39f,.094f,top-.05f,.11f,slate);
        box(x,.27f,.46f,.055f,.14f,.025f,hot);
        for(int j=0;j<3;j++) {
            float y=top-.245f-.222f*j;
            box(x*.50f,y,.411f,w*.5f-.18f,.204f,.091f,j==0?slate:iron);
            box(x*.50f,y+.023f,.461f,w*.21f,.042f,.03f,black);
            box(x*.50f,y+.04f,.478f,w*.19f,.019f,.03f,trim);
            box(x*.50f-w*.16f,y,.462f,.069f,.028f,.017f,j==0?accent:trim);
        }
    }
    box(0,top-.091f,0,w+.07f,.18f,1.06f,slate);
    box(0,top-.018f,0,w+.11f,.054f,1.085f,trim);
    box(0,top-.097f,.538f,w,.048f,.017f,black);
    for(float s:{-1.f,1.f})box(s*(w*.5f-.21f),top-.1f,.551f,.31f,.031f,.02f,hot);
    box(0,top+.018f,.04f,w-.13f,.024f,.83f,{26,48,53,255});
    box(0,top+.61f,-.473f,w,1.26f,.10f,iron);
    for(int j=0;j<7;j++)box(0,top+.14f+j*.135f,-.413f,w-.06f,.012f,.008f,black);
    for(float s:{-1.f,1.f}) {
        float x=s*(w*.5f-.035f);
        box(x,1.77f,-.48f,.115f,3.56f,.19f,slate);
        box(x,1.78f,-.374f,.046f,3.45f,.035f,black);
        for(int i=0;i<6;++i)pin(x,.35f+i*.56f,-.353f,.026f,trim);
        beam({x,top+.84f,-.40f},{x,top+1.24f,.15f},.07f,.075f,slate);
        box(x,top+1.24f,-.12f,.085f,.08f,.68f,iron);
        if(deep) {
            box(x,1.69f,-.78f,.22f,3.38f,.47f,black);
            box(x,1.76f,-.275f,.048f,.72f,.032f,accent);
        }
    }
    box(0,top+1.24f,-.235f,w+.07f,.086f,.70f,iron);
    box(0,top+1.20f,.088f,w-.19f,.027f,.07f,light);
    box(0,top+1.258f,.12f,w+.07f,.074f,.04f,slate);
    for(float s:{-1.f,1.f}) {
        box(s*(w*.5f-.128f),top+1.27f,.141f,.13f,.03f,.015f,brass);
        box(s*(w*.5f-.11f),top+.062f,.27f,.068f,.065f,.28f,black);
    }
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    crew::glow({0,top+1.159f,.107f},{w*.59f,0,0},{0,.21f,0},Fade(light,.26f));
    crew::glow({0,top+.038f,.008f},{w*.62f,0,0},{0,0,-.72f},Fade(light,.21f));
    // Flush the additive batch while depth writes are disabled. Otherwise
    // its transparent edge hides the top of the equipment icons behind it.
    EndBlendMode();
    rlEnableDepthMask();
}

inline void recordScreen(const Graphics& g,float w,float y) {
    // The score is a second physical monitor, above the right bench. The
    // radar in DeckScene::drawTerminal keeps its original texture and role.
    float span=std::min(w-.21f,2.5f),h=span*.407f;
    box(0,y,-.408f,w-.06f,1.20f,.18f,black);
    box(0,y,-.277f,span+.128f,h+.122f,.163f,slate);
    box(0,y,-.187f,span+.079f,h+.067f,.031f,ink);
    face(g.score.texture,0,y,-.164f,span,h);
    for(float s:{-1.f,1.f})for(float v:{-1.f,1.f})
        pin(s*(span*.5f+.04f),y+v*(h*.5f+.037f),-.176f,.018f,trim);
    box(0,y+h*.5f+.083f,-.27f,span+.19f,.042f,.43f,iron);
}

// A cut section of the Furnace's circular exhaust, bolted flat like a piece
// of recovered armour. Each credited destruction adds a cut in the brass.
inline void vent(const Graphics& g,float x,float y,float z,float scale) {
    rlPushMatrix();rlTranslatef(x,y,z);rlScalef(scale,scale,scale);
    for(float s:{-1.f,1.f}) {
        box(s*.27f,0,-.02f,.112f,.88f,.116f,black);
        for(float v:{-1.f,1.f})pin(s*.27f,v*.39f,.044f,.027f,trim);
    }
    pin(0,0,.034f,.438f,black);
    for(int j=0;j<12;++j) {
        rlPushMatrix();
        rlRotatef(30.f*j,0,0,1);
        box(0,.345f,.082f,.173f,.15f,.112f,j%4==1?rust:j%3?brass:Color{144,94,53,255});
        box(0,.394f,.145f,.151f,.016f,.023f,j%3?rust:trim);
        pin(0,.338f,.141f,.021f,iron);
        rlPopMatrix();
    }
    pin(0,0,.14f,.284f,black);
    for(int i=-3;i<=3;i++) {
        float hw=sqrtf(.249f*.249f-.065f*.065f*i*i);
        box(0,i*.065f,.164f,2*hw,.046f,.036f,i==2?rust:Color{166,91,39,255});
        box(0,i*.065f+.020f,.186f,2*hw,.01f,.008f,i==2?brass:hot);
    }
    for(int j=0;j<5;j++) {
        Vector3 p={-.317f+.026f*j,.227f+.009f*j,.163f};
        fusion::rig::beam(p,p+Vector3{.063f,-.086f,.045f},.014f,.009f,j%2?black:rust);
    }
    float start=.84f;
    box(start,0,.018f,.78f,.48f,.093f,rust);
    face(g.plate.texture,start,.059f,.072f,.74f,.223f);
    for(int i=0;i<std::min(10,g.kills);i++) {
        auto p=Vector3{start-.292f+i*.062f,-.175f,.085f};
        fusion::rig::beam(p,p+Vector3{.03f,.086f,0},.022f,.017f,gold);
    }
    rlPopMatrix();
}
inline void wallMount(const Graphics& g,float w,float y,bool lower) {
    const float depth=lower?-.395f:-.33f;
    box(0,y,depth-.12f,w-.04f,1.12f,.19f,iron);
    for(int i=-4;i<=4;i++)box(0,y+i*.115f,depth-.018f,w-.10f,.021f,.02f,black);
    for(float side:{-1.f,1.f}) {
        box(side*(w*.5f-.19f),y,depth+.009f,.064f,.95f,.045f,slate);
        for(int j=0;j<4;j++)pin(side*(w*.5f-.19f),y-.395f+j*.26f,depth+.035f,.024f,trim);
    }
    if(g.kills>0)vent(g,-.412f,y,depth+.01f,1.03f);
    else for(int i=0;i<3;i++) {
        float x=(i-1)*.305f;
        box(x,y,depth+.035f,.060f,.47f+.067f*i,.053f,trim);
        pin(x,y+.27f+.033f*i,depth+.052f,.079f,slate);
        box(x,y-.17f,depth+.044f,.093f,.234f,.051f,i==1?hot:mint);
    }
    box(0,y+.58f,depth,w+.05f,.063f,.47f,black);
    box(0,y+.54f,depth+.207f,w-.32f,.028f,.032f,{255,208,144,255});
}
} // namespace deckInterior
