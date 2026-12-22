#pragma once

#include "studio.hpp"
#include "arcadeInput.hpp"
#include "designs.hpp"
#include "renderer.hpp"

namespace studio {
using namespace cosmox;

struct CameraRig {
    float yaw=.78f, pitch=.52f, scale=1;
    bool drag=false;
    float turnLeft=0, tiltLeft=0, zoomLeft=0;

    void cancelAim() { turnLeft=tiltLeft=zoomLeft=0; }
    void aim(float angle,float tilt,float zoom) {
        turnLeft=std::remainder(angle-yaw,2*PI);
        tiltLeft=tilt-pitch;
        zoomLeft=zoom-scale;
    }
    void focus(bool engines) {
        aim(engines?2.53f:.78f,.52f,scale);
    }

    Camera3D view(float size) const {
        Vector3 eye{std::sin(yaw)*std::cos(pitch),std::sin(pitch),-std::cos(yaw)*std::cos(pitch)};
        return {Vector3Scale(eye,13),{}, {0,1,0},size/scale,CAMERA_ORTHOGRAPHIC};
    }

    void update(Pointer& mouse,float dt) {
        // The model is the interaction surface. No separate camera toolbar.
        const float dx=PadAxis(GAMEPAD_AXIS_RIGHT_X), dy=PadAxis(GAMEPAD_AXIS_RIGHT_Y);
        if (std::hypot(dx,dy)>.17f) {
            cancelAim();
            yaw+=dx*dt*2.7f;
            pitch=Clamp(pitch+dy*dt*2.f,-1.56f,1.56f);
        }
        const float zoom=PadAxis(GAMEPAD_AXIS_RIGHT_TRIGGER)-PadAxis(GAMEPAD_AXIS_LEFT_TRIGGER);
        if (std::abs(zoom)>.12f) {
            zoomLeft=0;
            scale=Clamp(scale*std::exp(zoom*dt*.67f),.56f,2.25f);
        }
        Rectangle orbit{0,87,left,height-170};
        if (mouse.inside(orbit)) {
            if (mouse.click) { drag=true; cancelAim(); }
            const float wheel=GetMouseWheelMove();
            if (wheel!=0) zoomLeft=0;
            scale=Clamp(scale*std::pow(1.10f,wheel),.56f,2.25f);
        }
        if (!mouse.down) drag=false;
        if (drag) {
            mouse.cursor=MOUSE_CURSOR_RESIZE_ALL;
            const float factor=std::max(float(width)/GetScreenWidth(),float(height)/GetScreenHeight());
            yaw+=GetMouseDelta().x*.009f*factor;
            pitch=Clamp(pitch+GetMouseDelta().y*.008f*factor,-1.56f,1.56f);
        }
        auto approach=[&](float& current,float& remaining) {
            const float step=std::abs(remaining)<.001f ? remaining : remaining*(1-std::exp(-10*dt));
            current+=step;
            remaining-=step;
        };
        approach(yaw,turnLeft);
        approach(pitch,tiltLeft);
        approach(scale,zoomLeft);
    }
};

struct Gallery {
    std::array<Renderer,shipCount> hulls{};
    std::array<RenderTexture2D,shipCount> fleet{};
    std::array<RenderTexture2D,presetCount> finishes{};
    std::array<RenderTexture2D,slotCount> designs{};
    int libraryShip=-1;
    CameraRig camera;
    int shown=-1;
    std::array<float,shipCount> heightByHull{};

    // Frame the silhouette at the inspection angle. A slim courier and a
    // twin-pod fighter can share a wingspan and occupy very different heights.
    static float frameHeight(const Renderer& hull,Camera3D camera,float maxWidth,float maxHeight) {
        Matrix transform=MatrixMultiply(hull.model.transform,hull.fitting);
        transform=MatrixMultiply(transform,GetCameraMatrix(camera));
        float size=0;
        for (int i=0;i<hull.model.meshCount;++i) {
            const Mesh& mesh=hull.model.meshes[i];
            for(int v=0;v<mesh.vertexCount;++v) {
                const auto* p=mesh.vertices+3*v;
                auto view=Vector3Transform({p[0],p[1],p[2]},transform);
                size=std::max({size,2*std::abs(view.x)/maxWidth,2*std::abs(view.y)/maxHeight});
            }
        }
        return std::max(3.3f,size);
    }

    static void paintModel(Renderer& hull,const Paint& paint,Camera3D view,float time) {
        BeginMode3D(view);
        hull.draw(paint,time,view.position,MatrixIdentity());
        EndMode3D();
    }

    static void thumbnail(RenderTexture2D& slot,Renderer& hull,const Paint& paint) {
        if (!slot.id) {
            slot=LoadRenderTexture(384,208);
            SetTextureFilter(slot.texture,TEXTURE_FILTER_BILINEAR);
        }
        BeginTextureMode(slot);
        ClearBackground(BLANK);
        auto view=CameraRig{.88f,.48f}.view(1);
        view.fovy=frameHeight(hull,view,1.61f,.90f);
        paintModel(hull,paint,view,1.5f);
        EndTextureMode();
    }

    bool load(const Profile& profile,int singleHull=-1,const Model* active=nullptr) {
        for (int i=0;i<shipCount;i++) {
            if (singleHull>=0 && singleHull!=i) continue;
            if (!hulls[i].load(i,ships[i].asset,i==singleHull?active:nullptr)) return false;
            heightByHull[i]=frameHeight(hulls[i],camera.view(1),1.14f,.56f);
            if (singleHull<0) thumbnail(fleet[i],hulls[i],profile.designs[i].paint);
        }
        return true;
    }

    void prepareFinishes(int id) {
        if (shown==id) return;
        for(int i=1;i<presetCount;++i) thumbnail(finishes[i],hulls[id],presets[i].paint);
        shown=id;
    }

    void prepareLibrary(int id,const Profile& profile) {
        if (libraryShip==id) return;
        for (int i=0;i<slotCount;i++) {
            const auto& entry=profile.slots[id][i];
            if (entry.used) thumbnail(designs[i],hulls[id],entry.paint);
        }
        libraryShip=id;
    }

    void unload() {
        for (auto& h:hulls) h.unload();
        for (auto target:fleet) if (target.id) UnloadRenderTexture(target);
        for (auto target:designs) if (target.id) UnloadRenderTexture(target);
        for (auto target:finishes) if (target.id) UnloadRenderTexture(target);
    }
};
}
