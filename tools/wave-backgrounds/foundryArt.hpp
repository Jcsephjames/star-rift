#pragma once
#include "flyby.hpp"

// Offline pixel art for the Foundry blockade fleet. Both hulls face right.
// The yard mirrors its local y coordinates about the ship's centreline.
namespace foundryArt {
namespace detail {
using flyby::detail::tone;

constexpr Color soot{18,14,21,255}, coal{31,24,30,255}, scale{48,38,42,255};
constexpr Color gunmetal{59,51,56,255}, iron{78,68,70,255}, edge{109,94,88,255};
constexpr Color rust{100,47,35,255}, oxide{144,63,42,255}, paint{178,79,50,255};
constexpr Color bronze{144,88,49,255}, brass{187,126,64,255}, gilt{231,169,87,255};
constexpr Color ember{207,60,18,255}, fire{255,123,27,255}, heat{255,209,100,255};

struct Forge : flyby::detail::Yard {
    Forge(int w, int h) : Yard{GenImageColor(w,h,BLANK)} {}

    void rivet(int x, int y) {
        box(x-1,y,3,2,coal);
        box(x,y-1,1,3,bronze);
        box(x,y,1,1,gilt);
    }
    void cast(int x,int y,int w,int h,Color c,int k) {
        plate(x-1,y-1,w+2,h+2,soot,k);
        plate(x,y,w,h,c,k);
        for (int xx : {x+3,x+w-4}) for (int yy : {y+3,y+h-4}) rivet(xx,yy);
    }
    // A highlight on the upper quarter gives the pressure vessels their curve.
    void cylinder(int x, int y, int w, int r, Color c) {
        for (int j=-r; j<=r; ++j) {
            int arc = j*side;
            int light = arc == -r ? -22 : arc < -r*.7f ? 4 : arc < -r*.35f ? 22 :
                        arc <= 0 ? 9 : arc < r*.6f ? -4 : arc == r ? -29 : -15;
            int inset = std::max(0,std::abs(j)-r*2/3);
            box(x+inset,y+j,w-2*inset,1,tone(c,light));
        }
    }
    void pipe(int x, int y, int w) {
        box(x,y-2,w,5,soot);
        box(x,y-1,w,3,bronze);
        box(x,y-side,w,1,brass);
        for (int i=4; i<w; i+=13) {
            box(x+i,y-2,3,5,scale);
            box(x+i+1,y-2,1,4,edge);
        }
    }
    void grate(int x, int y, int n, int h) {
        plate(x-2,y-2,4*n+4,h+4,rust,2);
        box(x-1,y-1,4*n+2,h+2,soot);
        for (int i=0; i<n; ++i) {
            box(x+4*i,y,3,h,ember);
            box(x+4*i+1,y+1,2,h-2,fire);
            box(x+4*i+1,y+2,1,h-4,heat);
        }
    }
    void thruster(int x,int y,int r) {
        cylinder(x+1,y,60,r,gunmetal);
        plate(x,y-r,7,2*r+1,bronze,2);
        box(x,y-r+2,3,2*r-3,fire);
        box(x+1,y-r+3,1,2*r-5,heat);
        for (int join : {8,14,20}) {
            box(x+join,y-r,3,2*r+1,soot);
            box(x+join,y-r+3,1,2*r-5,rust);
            box(x+join+1,y-r+4,1,2*r-7,fire);
        }
        plate(x+24,y-r-1,8,2*r+3,oxide,2);
        box(x+27,y-r+1,2,2*r-1,bronze);
    }
    void crucible(int x,int y) {
        disc(x,y,34,soot);
        disc(x,y,32,edge);
        disc(x,y,31,gunmetal);
        disc(x,y,28,scale);
        disc(x,y,26,soot);
        disc(x,y,25,bronze);
        disc(x,y,24,oxide);
        disc(x,y,21,rust);
        disc(x,y,20,coal);
        for (int i=0; i<16; ++i) {
            float a = i*PI/8;
            int dx = int(std::lround(std::cos(a)*29)), dy = int(std::lround(std::sin(a)*29));
            if (i%4 == 0) {
                plate(x+dx-5,y+dy-5,11,11,oxide);
                box(x+dx-2,y+dy-2,5,5,rust);
            }
            rivet(x+dx,y+dy);
        }
        disc(x,y,18,rust);
        disc(x,y,16,ember);
        disc(x,y,14,fire);
        disc(x,y,11,heat);
        for (int k=-2; k<=2; ++k) {
            int h = 17-std::abs(k)*2;
            box(x+k*6-1,y-h,3,2*h+1,coal);
            box(x+k*6-1,y-h,1,2*h+1,oxide);
        }
        box(x-17,y-1,35,3,scale);
        box(x-16,y-side,33,1,bronze);
        plate(x-5,y-5,11,11,oxide,3);
        disc(x,y,3,coal);
        disc(x,y,2,brass);
        box(x-1,y-side,2,1,heat);
    }
    void cannon(int muzzle,int y,int r) {
        cylinder(muzzle-81,y,81,r+1,coal);
        cylinder(muzzle-80,y,79,r,iron);
        box(muzzle-65,y-1,57,3,scale);
        box(muzzle-47,y,33,1,bronze);
        for (int d : {8,16,41,46}) {
            plate(muzzle-d,y-r-1,5,2*r+3,gunmetal,1);
            box(muzzle-d+1,y-r,1,2*r+1,d<20 ? brass : edge);
        }
        box(muzzle-3,y-r+1,3,2*r-1,soot);
        box(muzzle-2,y-r+3,2,2*r-5,ember);
    }
    void broadside() {
        const int light = side<0 ? 6 : -6;
        // Ribbed engine block and the red casting around each traction motor.
        plate(36,-1,285,51,coal,11);
        plate(54,6,127,56,gunmetal,14);
        plate(87,28,92,40,scale,10);
        plate(170,13,90,43,scale,7);
        thruster(12,25,11);
        thruster(28,53,9);
        cylinder(43,25,77,14,tone(iron,light));
        cylinder(57,53,62,12,tone(iron,light));
        for (int x : {50,78,98}) {
            plate(x,10,9,31,oxide,2);
            rivet(x+4,15);
            rivet(x+4,35);
        }
        for (int x : {65,91}) plate(x,40,8,26,bronze,2);
        grate(62,21,3,9);
        grate(77,50,3,7);
        pipe(28,39,88);
        pipe(94,66,82);
        // The long run of exposed steam lines is broken by transverse girders.
        for (int y : {21,31,42}) pipe(154,y,150);
        for (int x : {173,205,237}) {
            cast(x,13,25,40,tone(iron,light),4);
            plate(x+3,17,19,15,scale);
            grate(x+6,20,3,8);
            box(x+6,37,13,7,coal);
            for (int j : {0,3,6,9}) box(x+7+j,38,1,5,edge);
            box(x+8,46,9,1,bronze);
        }
        pipe(174,56,103);
        for (int x : {190,222,254}) {
            plate(x,49,9,14,oxide,2);
            rivet(x+4,58);
        }
        // A heavily armored hammerhead protects the three forward siege guns.
        plate(264,-2,97,70,coal,11);
        plate(285,32,65,49,scale,10);
        plate(293,67,55,15,gunmetal,4);
        for (int x : {281,303,325}) {
            cast(x,56,20,21,tone(oxide,light),4);
            box(x+6,62,8,8,rust);
            box(x+8,63,4,6,coal);
        }
        cannon(394,43,6);
        cylinder(306,43,60,12,tone(iron,light));
        for (int x : {331,351}) {
            plate(x,30,9,27,bronze,2);
            rivet(x+4,34);
            rivet(x+4,52);
        }
        cast(266,16,34,49,tone(gunmetal,light),6);
        windows(273,56,20,gilt);
        cast(291,27,37,32,tone(oxide,light),7);
        grate(299,38,5,11);
        plate(297,4,70,25,tone(iron,light),5);
        cast(337,5,40,25,tone(gunmetal,light),5);
        windows(344,21,26,gilt);
        pipe(277,24,54);
        for (int x : {304,315,326}) plate(x,10,7,12,bronze);
        crucible(139,35);
    }
    void dreadnought() {
        for (int s : {-1,1}) { side=s; broadside(); }
        side=1;
        thruster(4,0,12);
        cylinder(35,0,78,11,iron);
        for (int x : {44,89}) plate(x,-12,10,25,bronze,2);
        grate(59,-4,6,9);
        pipe(99,0,87);
        cast(167,-14,114,29,gunmetal,6);
        windows(177,-10,94,gilt);
        windows(177,10,94,fire);
        cylinder(176,0,99,6,iron);
        for (int x : {185,196,248,259}) plate(x,-6,6,13,oxide,1);
        // The Foundry's three-stack insignia on a circular bridge shield.
        disc(224,0,23,soot);
        disc(224,0,21,bronze);
        disc(224,0,19,rust);
        disc(224,0,17,scale);
        box(213,7,23,4,brass);
        box(214,-5,5,12,brass);
        box(222,-11,5,18,gilt);
        box(230,-5,5,12,brass);
        cannon(411,0,9);
        cylinder(272,0,81,15,iron);
        for (int x : {280,297,333,345}) {
            plate(x,-16,9,33,oxide,2);
            for (int y : {-11,11}) rivet(x+4,y);
        }
        grate(310,-6,5,13);
    }
    void monitor() {
        for (int s : {-1,1}) {
            side=s;
            plate(13,-1,76,19,scale,5);
            thruster(3,11,6);
            cylinder(29,11,37,8,iron);
            plate(32,2,6,18,oxide);
            grate(42,8,3,7);
            pipe(53,17,31);
            cast(68,3,20,20,oxide,4);
            plate(74,7,8,11,coal);
            box(77,9,2,7,fire);
            plate(88,3,12,14,iron,3);
            windows(89,10,10,gilt);
        }
        side=1;
        cylinder(18,0,96,4,iron);
        plate(30,-5,30,11,gunmetal);
        windows(35,0,19,fire);
        cylinder(60,0,34,6,bronze);
        for (int x : {62,72,82}) plate(x,-7,5,15,gunmetal,1);
        plate(105,-5,7,11,oxide,1);
        box(112,-2,2,5,ember);
    }
};
} // namespace detail

inline Image carrier() {
    detail::Forge forge(416,169);
    forge.dreadnought();
    return forge.art;
}

inline Image escort() {
    detail::Forge forge(116,51);
    forge.monitor();
    return forge.art;
}
} // namespace foundryArt
