#pragma once

#include "designs.hpp"
#include "coating.hpp"
#include "../../header/ui/flybyHull.hpp"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <string>

namespace cosmox {

static_assert(shipCount == std::size(flyby::sockets));

inline Color engineColor(const Paint& paint) {
    // Awards change the plume or the hull pattern, never the selected tint.
    return paint.colors[4];
}

// Editing a single stock region retains the original GLB artwork and decals
// elsewhere. Use the same mask for the workshop, flybys and overhead combat.
inline int paintChannels(int shipId,const Paint& paint,Vector3 (&channels)[6]) {
    const auto stock = factoryPaint(shipId);
    int stockMask = 0;
    for (int i=0; i<6; ++i) {
        const Color c = i==4 ? engineColor(paint) : paint.colors[i];
        channels[i] = {c.r/255.f,c.g/255.f,c.b/255.f};
        if (paint.preset<=0 && ColorToInt(c)==ColorToInt(stock.colors[i])) stockMask |= 1<<i;
    }
    return stockMask;
}

// FlightDeck and the workshop own their respective GLBs. Only the shader
// belongs to this pass, and temporary material copies keep shared models intact.
struct CoatedHull : flyby::Hull {
    Shader shader{};
    int colorsLoc = -1, finishLoc = -1, cameraLoc = -1, presetLoc = -1, awardLoc = -1;
    int stockLoc = -1;

    void unloadShader() {
        if (shader.id) UnloadShader(shader);
        shader = {};
    }

    bool prepare(int id,const Model& model,const char* output=coating::preview) {
        if (id<0 || id>=shipCount || !model.meshCount) return false;
        fit(id,model);
        if (!shader.id) {
            // GLES can still draw the hull, coloured fittings and particle
            // effects. Custom render passes bind additional uniforms and must
            // fall back to their own lighting when this program is unavailable.
            const bool allowTint=output==coating::preview;
            if (rlGetVersion()!=RL_OPENGL_33 && rlGetVersion()!=RL_OPENGL_43) return allowTint;
            const std::string fragment=std::string(coating::surface)+output;
            shader = LoadShaderFromMemory(coating::vertex,fragment.c_str());
            if (!IsShaderValid(shader) || shader.id == rlGetShaderIdDefault()) {
                if (shader.id && shader.id!=rlGetShaderIdDefault()) UnloadShader(shader);
                else if (shader.locs && shader.locs!=rlGetShaderLocsDefault()) MemFree(shader.locs);
                shader = {};
                return allowTint;
            }
            colorsLoc = GetShaderLocation(shader,"paint[0]");
            finishLoc = GetShaderLocation(shader,"finish");
            cameraLoc = GetShaderLocation(shader,"eye");
            presetLoc = GetShaderLocation(shader,"collection");
            awardLoc = GetShaderLocation(shader,"award");
            stockLoc = GetShaderLocation(shader,"stockMask");
        }
        SetShaderValue(shader,GetShaderLocation(shader,"ship"),&id,SHADER_UNIFORM_INT);
        SetShaderValue(shader,GetShaderLocation(shader,"badge"),&flyby::sockets[id].badge,SHADER_UNIFORM_VEC2);
        return true;
    }

    void apply(const Paint& paint,float time,Vector3 camera) const {
        Vector3 channels[6]{};
        const int stockMask = paintChannels(shipId,paint,channels);
        const Vector3 finish{paint.metal,paint.wear,time};
        SetShaderValueV(shader,colorsLoc,channels,SHADER_UNIFORM_VEC3,6);
        SetShaderValue(shader,finishLoc,&finish,SHADER_UNIFORM_VEC3);
        SetShaderValue(shader,cameraLoc,&camera,SHADER_UNIFORM_VEC3);
        SetShaderValue(shader,presetLoc,&paint.preset,SHADER_UNIFORM_INT);
        SetShaderValue(shader,awardLoc,&paint.reward,SHADER_UNIFORM_INT);
        SetShaderValue(shader,stockLoc,&stockMask,SHADER_UNIFORM_INT);
    }

    void draw(const Model& model,const Paint& paint,float time,Vector3 camera,Matrix placement,
              bool fittings=true) const {
        if (!model.meshCount) return;
        const auto transform = MatrixMultiply(model.transform,MatrixMultiply(fitting,placement));
        if (shader.id) {
            apply(paint,time,camera);
            for (int i=0; i<model.meshCount; ++i) {
                Material material = model.materials[model.meshMaterial[i]];
                material.shader = shader;
                DrawMesh(model.meshes[i],material,transform);
            }
        } else {
            auto copy=model;
            copy.transform=transform;
            const bool stock=paint.preset<=0 && ColorToInt(paint.colors[0])==ColorToInt(factoryPaint(shipId).colors[0]);
            DrawModel(copy,{},1,paint.reward==0 ? GOLD : stock ? WHITE : paint.colors[0]);
        }
        if (fittings)
            drawFittings(placement,time,engineColor(paint),paint.colors[5],paint.colors[2],paint.reward==2,paint.reward==3);
    }
};

struct Renderer : CoatedHull {
    Model model{};
    int deckLight=-1;
    bool borrowed=false;

    void unload() {
        // The in-game editor rides the very same GLB back to its berth.
        // Only independently loaded preview assets belong to the renderer.
        if (borrowed) model={};
        borrowed=false;
        for (int i=0; i<model.materialCount; ++i) {
            Texture tex = model.materials[i].maps[MATERIAL_MAP_ALBEDO].texture;
            if (tex.id && tex.id != rlGetTextureIdDefault()) UnloadTexture(tex);
        }
        if (model.meshes) UnloadModel(model);
        unloadShader();
        model = {};
        engineCount = muzzleCount = 0;
    }

    bool load(int id, const char* path,const Model* active=nullptr) {
        unload();
        if (id<0 || id>=shipCount || (!active && !FileExists(path))) return false;
        borrowed=active!=nullptr;
        model=active?*active:LoadModel(path);
        if (!IsModelValid(model) || !model.meshCount || !prepare(id,model)) {
            unload();
            return false;
        }
        deckLight=shader.id?GetShaderLocation(shader,"deckLight"):-1;
        return true;
    }

    void draw(const Paint& paint, float time, Vector3 camera, Matrix placement,float factory=0) const {
        if (deckLight>=0) SetShaderValue(shader,deckLight,&factory,SHADER_UNIFORM_FLOAT);
        CoatedHull::draw(model,paint,time,camera,placement,factory<.5f);
    }
};
}
