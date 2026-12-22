#pragma once
#include "hangarBay.hpp"
#include "shipHullArt.hpp"
#include <array>
#include <string>

namespace hangarPreview::battle {
constexpr Color fire{255,106,42,255}, ion{88,208,255,255};
inline void flare(Vector3 at,float r,Color tint,float strength) {
    crew::glow(at,{r,0,0},{0,r,0},Fade(tint,strength*.43f));
    crew::glow(at,{r*.36f,0,0},{0,r*.36f,0},Fade(tint,strength));
    crew::glow(at,{r*.71f,0,0},{0,r*.066f,0},Fade(WHITE,strength*.75f));
}

// Slice the original paint and geometry in model space. The torn edges stay
// attached to each section even as it separates and rolls away from the hull.
struct DebrisField {
    struct Wreck {
        const Model* hull=nullptr; // Owned by the flight deck.
        bool station=false;
        Vector4 fit{};  // Centre and reciprocal radius in model space.
    };
    std::array<Wreck,3> wrecks{};
    Shader shader{};
    int fitLoc=-1,stateLoc=-1;

    void load() {
        const bool es=rlGetVersion()==RL_OPENGL_ES_20 || rlGetVersion()==RL_OPENGL_ES_30;
        const std::string version=es?"#version 100\n":"#version 330\n";
        constexpr auto vertex=R"glsl(
            #ifdef GL_ES
            precision highp float;
            #define ATTR attribute
            #define PASS varying mediump
            #else
            #define ATTR in
            #define PASS out
            #endif
            ATTR vec3 vertexPosition,vertexNormal;
            ATTR vec2 vertexTexCoord;
            ATTR vec4 vertexColor;
            uniform mat4 mvp, matModel;
            uniform vec4 fit;
            PASS vec3 local,normal,shade;
            PASS vec2 uv;
            void main(){
                local=(vertexPosition-fit.xyz)*fit.w;
                normal=normalize(mat3(matModel)*vertexNormal);
                uv=vertexTexCoord;
                shade=vertexColor.rgb;
                gl_Position=mvp*vec4(vertexPosition,1);
            }
        )glsl";
        constexpr auto fragment=R"glsl(
            #ifdef GL_ES
            precision mediump float;
            #define PASS varying
            #define SAMPLE texture2D
            #define finalColor gl_FragColor
            #else
            #define PASS in
            #define SAMPLE texture
            out vec4 finalColor;
            #endif
            PASS vec3 local,normal,shade;
            PASS vec2 uv;
            uniform sampler2D texture0;
            uniform vec3 state; // Section, station, residual heat
            void main(){
                vec2 p=vec2(local.x,mix(local.z,-local.y,state.y));
                float jag=0.055*sin(p.y*29.0)+0.022*sin(p.y*67.0);
                float a=p.x+0.28*p.y-0.33+jag;
                float b=p.y-0.48+0.15*p.x+0.048*sin(p.x*38.0);
                float region=a>0.0 ? 1.0 : (b>0.0 ? 2.0 : 0.0);
                if (region!=state.x) discard;
                float d=min(abs(a),max(a,abs(b)));
                vec3 n=normalize(normal);
                vec3 base=SAMPLE(texture0,uv).rgb*shade;
                float key=max(0.0,dot(n,vec3(0.58,0.72,0.38)));
                vec3 lit=base*(vec3(0.38,0.46,0.62)+key*vec3(0.61,0.54,0.46));
                lit+=vec3(0.15,0.35,0.47)*pow(max(0.0,dot(n,vec3(-0.83,0.53,-0.16))),5.0);
                float slag=0.54+0.28*sin(57.0*p.y+18.0*p.x)+0.18*cos(95.0*p.x);
                lit*=0.18+0.82*smoothstep(0.02,0.24,d+0.06*slag);
                lit+=vec3(1.55,0.43,0.065)*slag*state.z*exp(-24.0*d);
                finalColor=vec4(lit+vec3(0.018,0.032,0.06),1);
            }
        )glsl";
        shader=LoadShaderFromMemory((version+vertex).c_str(),(version+fragment).c_str());
        if(!shader.id || shader.id==rlGetShaderIdDefault()) {
            if(shader.locs && shader.locs!=rlGetShaderLocsDefault())MemFree(shader.locs);
            shader={};
        } else {
            fitLoc=GetShaderLocation(shader,"fit");
            stateLoc=GetShaderLocation(shader,"state");
        }
    }
    void set(int slot,int id,const Model* hull) {
        auto& w=wrecks[slot];
        if(w.hull==hull)return;
        w={};
        if(!hull || !hull->meshCount)return;
        const auto bounds=GetModelBoundingBox(*hull);
        const Vector3 centre=(bounds.min+bounds.max)*.5f, size=bounds.max-bounds.min;
        if(size.x<=0 || size.z<=0)return;
        w={hull,id==flight::art::furnaceId,{centre.x,centre.y,centre.z,2.f/std::max(size.x,size.z)}};
    }

    void draw(int slot,float time) const {
        const Wreck& w=wrecks[slot];
        if(!w.hull)return;
        // Keep the player's approach corridor clear all the way out of the gate.
        constexpr Vector3 anchors[]={{-6.45f,.52f,-22},{6.28f,-.25f,-21},{11.45f,1.73f,-33}};
        constexpr float radii[]={1.84f,1.26f,1.14f}, rolls[]={-.32f,.86f,-1.05f};
        const float r=radii[slot],t=time*(.063f+.013f*slot)+slot*2.7f;
        const Vector3 centre=anchors[slot]+Vector3{.71f*cosf(t),.36f*sinf(1.27f*t),.69f*sinf(.73f*t)};
        const float pitch=w.station?.13f+.23f*sinf(t):1.09f+.34f*sinf(t);
        const float yaw=w.station?2.73f+.34f*cosf(t):.17f+.26f*cosf(t);
        Matrix attitude=MatrixMultiply(MatrixRotateY(yaw),MatrixRotateX(pitch));
        attitude=MatrixMultiply(attitude,MatrixRotateZ(rolls[slot]+.28f*sinf(t*.82f)));
        const auto fit=w.fit;
        Matrix base=MatrixMultiply(MatrixTranslate(-fit.x,-fit.y,-fit.z),MatrixScale(fit.w,fit.w,fit.w));
        const float heat=.92f+.13f*sinf(7.1f*time+slot)+.11f*sinf(12.4f*time);
        if(shader.id)SetShaderValue(shader,fitLoc,&fit,SHADER_UNIFORM_VEC4);
        const auto& model=*w.hull;
        rlDisableBackfaceCulling();
        for(int part=0;part<(shader.id?3:1);++part) {
            const float gap=(w.station?.37f:.28f)+.061f*sinf(t+part);
            const float twist=part==0?0:(part==1?-.18f:.21f)+.13f*cosf(t+part);
            const Vector3 offset=part==1?Vector3{gap,.06f,-.07f}:
                part==2?(w.station?Vector3{-.14f,-gap,.07f}:Vector3{-.09f,.05f,gap}):Vector3{};
            Matrix m=MatrixMultiply(base,MatrixRotateZ(twist));
            m=MatrixMultiply(m,MatrixTranslate(offset.x,offset.y,offset.z));
            m=MatrixMultiply(m,attitude);
            m=MatrixMultiply(m,MatrixScale(r,r,r));
            m=MatrixMultiply(m,MatrixTranslate(centre.x,centre.y,centre.z));
            if(!shader.id) {
                Model fallback=model;
                fallback.transform=m;
                DrawModel(fallback,{},1,{101,115,134,255});
                break;
            }
            Vector3 state{float(part),w.station?1.f:0.f,heat};
            SetShaderValue(shader,stateLoc,&state,SHADER_UNIFORM_VEC3);
            for(int j=0;j<model.meshCount;++j) {
                Material material=model.materials[model.meshMaterial[j]];
                material.shader=shader;
                DrawMesh(model.meshes[j],material,m);
            }
        }
        rlEnableBackfaceCulling();

        // Broken armour plates carry different angular velocities and catch
        // the light as they turn. All motion follows the local deck clock.
        for(int i=0;i<22;++i) {
            const float phase=i*2.39996f+slot+t*(i%2?-.35f:.46f);
            const float reach=r*(1.17f+.19f*(i%6)+.13f*sinf(t+i));
            const Vector3 p=centre+Vector3{cosf(phase),.74f*sinf(phase),.66f*cosf(i*4.7f)}*reach;
            const float size=r*(.022f+.014f*(i%5)),turn=t*6.f+i*8.3f;
            const Color c=ColorLerp(bay::shadow,{143,162,182,255},.44f+.38f*sinf(turn));
            rlPushMatrix();
            rlTranslatef(p.x,p.y,p.z);
            rlRotatef(turn*RAD2DEG,.41f,.78f,.54f);
            DrawCube({},size*1.64f,size*.44f,size,c);
            rlPopMatrix();
        }
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        for(int k=0;k<2;++k) {
            const float x=k?-.24f:.29f,y=k?.50f:.12f;
            Vector3 vent=w.station?Vector3{x,-y,-.9f}:Vector3{x,.18f,y};
            Vector3 p=centre+Vector3Transform(vent,attitude)*r;
            flare(p,r*(k?.31f:.5f),fire,heat);
            for(int i=0;i<8;++i) {
                const float f=crew::cycle(time*(.19f+.027f*i)+i*.632f);
                const float a=i*2.4f+slot;
                Vector3 v={cosf(a),sinf(a),.35f};
                const Vector3 ember=p+v*(r*f*(.6f+.16f*i));
                crew::glow(ember,{r*.032f,0,0},{0,r*.026f,0},Fade({255,147,59,255},1-f));
            }
        }
        EndBlendMode();
        rlEnableDepthMask();
    }
};
} // namespace hangarPreview::battle
