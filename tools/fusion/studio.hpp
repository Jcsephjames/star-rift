#pragma once
#include "../../header/ui/fusion/scene.hpp"
#include <cstdio>

namespace fusion {
struct Fleet {
    Model models[mounts.size()]{};
    bool load() {
        for (unsigned i=0;i<mounts.size();++i) {
            const char* path=TextFormat("assets/flight-deck/%s.glb",mounts[i].asset);
            if (!FileExists(path)) { std::fprintf(stderr,"Missing hull %s\n",path); return false; }
            models[i]=LoadModel(path);
            if (!IsModelValid(models[i])) return false;
            auto& texture=models[i].materials[0].maps[MATERIAL_MAP_ALBEDO].texture;
            SetTextureFilter(texture,TEXTURE_FILTER_BILINEAR);
        }
        return true;
    }
    void unload() {
        for (auto& model:models) if (model.meshCount) {
            Texture2D atlas=model.materials[0].maps[MATERIAL_MAP_ALBEDO].texture;
            if (atlas.id!=rlGetTextureIdDefault()) UnloadTexture(atlas);
            UnloadModel(model);
        }
    }
};

inline void drawScene(const Preview& state, const Fleet& fleet, const Camera3D& camera) {
    drawScene(state,fleet.models[state.hull],fleet.models[5],fleet.models[9],camera);
}
} // namespace fusion
