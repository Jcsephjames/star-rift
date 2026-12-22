#pragma once

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <iterator>

namespace flyby {
// Coordinates in the authored GLBs. The right-side muzzle and engine are
// mirrored except on asymmetric or single-engine ships.
struct Hardpoints {
    Vector3 nozzle;
    Vector3 gun;
    Vector2 badge;
    float radius;
};
inline constexpr Hardpoints sockets[] = {
    {{1.20f,.40f,1.63f}, {2.38f,.75f,-.54f}, {2.22f,.60f}, .20f}, // Kestrel
    {{1.35f,.54f,2.85f}, {1.35f,.54f,-2.21f}, {1.35f,.39f}, .16f},
    {{2.03f,1.11f,2.21f}, {2.03f,1.11f,-2.66f}, {0,.04f}, .20f},
    {{1.28f,.83f,2.33f}, {1.28f,.98f,-2.31f}, {1.28f,.15f}, .19f},
    {{.74f,.58f,2.79f}, {1.89f,.71f,-.13f}, {1.28f,1.04f}, .17f},
    {{.52f,.50f,2.71f}, {.87f,.61f,-.58f}, {.80f,.56f}, .14f},
    {{0,.61f,3.00f}, {.34f,.62f,-1.96f}, {0,.77f}, .21f},
    {{.73f,.54f,2.94f}, {.69f,.65f,-3.47f}, {.69f,.85f}, .18f},
    {{.75f,.55f,2.95f}, {1.06f,.77f,-2.72f}, {1.1f,-.24f}, .20f},
    {{.52f,.54f,2.31f}, {.89f,.60f,-1.21f}, {-1.16f,.15f}, .18f},
    {{1.36f,.65f,3.04f}, {1.36f,.76f,-.29f}, {1.28f,.67f}, .30f},
    {{.72f,.56f,2.11f}, {2.09f,.74f,-1.65f}, {2.53f,.11f}, .20f},
    {{1.37f,.68f,2.81f}, {1.83f,.79f,-2.14f}, {1.83f,-.12f}, .23f},
    {{0,.61f,2.29f}, {2.16f,.67f,-1.36f}, {0,.47f}, .18f},
};

// Normalise each hull around its centre so the same camera and hardpoints
// work for the flight deck's models and the workshop's painted copies.
struct Hull {
    int shipId = 0;
    Matrix fitting{};
    Vector3 halfSize{};
    int engineCount = 0, muzzleCount = 0;

    void fit(int id, const Model& model) {
        shipId = id;
        const BoundingBox box = GetModelBoundingBox(model);
        const Vector3 size = Vector3Subtract(box.max,box.min);
        const Vector3 middle = Vector3Scale(Vector3Add(box.min,box.max),.5f);
        const float scale = 5.f/std::max({size.x,size.y,size.z,.001f});
        halfSize = Vector3Scale(size,.5f*scale);
        fitting = MatrixMultiply(MatrixTranslate(-middle.x,-middle.y,-middle.z),MatrixScale(scale,scale,scale));
        engineCount = (id==6 || id==7 || id==13) ? 1 : (id==12 ? 4 : 2);
        muzzleCount = 2;
    }

    Vector3 engine(int i) const {
        Vector3 p = sockets[shipId].nozzle;
        if (i>=2) p.x = 2.29f;
        if (i%2) p.x = shipId==8 ? -1.05f : -p.x;
        return Vector3Transform(p,fitting);
    }

    Vector3 muzzle(int i) const {
        Vector3 p = sockets[shipId].gun;
        if (i==1) {
            if (shipId==7) p={-2.19f,.64f,-1.66f};
            else if (shipId==8) p={-.55f,.74f,-3.05f};
            else p.x = -p.x;
        }
        return Vector3Transform(p,fitting);
    }

    void drawFittings(Matrix placement, float time, Color exhaust, Color beam, Color trim,
                      bool blades = false, bool ghost = false) const {
        // The original showcase models have no barrels. Fit actual emissive
        // rails so the workshop and launch effects use the same gun positions.
        rlPushMatrix();
        rlMultMatrixf(MatrixToFloat(placement));
        const Color steel = {43,53,63,255};
        // The Kestrel's stabilisers sit above the tapered hull. Join the
        // roots to the fuselage with two short, canted braces on each side.
        if (shipId==0) for (float side : {-1.f,1.f}) {
            for (float z : {1.45f,2.07f}) {
                const Vector3 foot = Vector3Transform({side*.25f,.74f,z},fitting);
                const Vector3 top = Vector3Transform({side*.47f,1.06f,z},fitting);
                DrawCylinderEx(foot,top,.072f,.05f,6,steel);
            }
        }
        for (int i=0; i<muzzleCount; ++i) {
            const auto tip = muzzle(i);
            auto gun = [&](float z,float length,float radius,Color tint) {
                Vector3 end = tip;
                end.z += z;
                DrawCylinderEx(end,{end.x,end.y,end.z+length},radius,radius,8,tint);
            };
            gun(.18f,.27f,.064f,steel);
            gun(.14f,.09f,.068f,trim);
            gun(.01f,.13f,.039f,beam);
            gun(0,.04f,.053f,steel);
            gun(-.004f,.006f,.035f,beam);
            if (blades) {
                const float side = tip.x<0 ? -1.f : 1.f;
                const Vector3 root = Vector3Add(tip,{0,0,.23f});
                const Vector3 edge = Vector3Add(root,{side*.30f,0,-.51f});
                const Vector3 back = Vector3Add(root,{0,0,.19f});
                DrawTriangle3D(root,edge,back,{227,42,75,255});
                DrawTriangle3D(back,edge,root,{227,42,75,255});
                DrawCylinderEx(root,edge,.018f,.004f,5,{255,174,140,255});
            }
        }

        const float radius = sockets[shipId].radius*fitting.m0;
        for (int i=0; i<engineCount; ++i) {
            const auto p = engine(i);
            const float stretch = ghost ? .66f : .16f;
            const auto end = Vector3Add(p,{0,0,stretch*(1+.07f*std::sin(time*12))});
            const auto lip = Vector3Lerp(p,end,.22f);
            const auto flame = Vector3Lerp(p,end,.68f);
            DrawCylinderEx(p,lip,radius,radius*.86f,12,ColorLerp(exhaust,steel,.24f));
            DrawCylinderEx(lip,flame,radius*.86f,radius*.55f,12,exhaust);
            DrawCylinderEx(flame,end,radius*.55f,0,12,ColorLerp(exhaust,WHITE,.72f));
        }
        rlPopMatrix();
    }
};
} // namespace flyby
