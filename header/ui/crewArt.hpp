#pragma once
#include <raylib.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>

// Shared flight crew geometry. Units inside the model are hundredths of a
// bridge unit. The shoes sit at the origin and the face looks along +Z.
namespace crewArt {
enum Role { Ward, Vex, Rusk, Engineer };
constexpr Color rgb(unsigned value) {
    return {static_cast<unsigned char>(value>>16),static_cast<unsigned char>(value>>8),
            static_cast<unsigned char>(value),255};
}
constexpr Color ink=rgb(0x101923), boot=rgb(0x20303b), steel=rgb(0x566b77), ivory=rgb(0xf5e6bd),
    brass=rgb(0xd99443), gold=rgb(0xffcb72), aqua=rgb(0x7afbf4), clay=rgb(0xd9612f),
    orange=rgb(0xff8339), teal=rgb(0x157279), sea=rgb(0x3cb9b1), scarlet=rgb(0xb13938);
struct Suit { Color shell,shade,trim,mark,skin; };
constexpr Suit suits[]={
    {teal,rgb(0x164452),ivory,sea,rgb(0x9d5239)},
    {rgb(0x942e35),rgb(0x481f2b),brass,scarlet,rgb(0xbd6a43)},
    {rgb(0x35404e),rgb(0x1c2530),rgb(0xb66b3c),orange,rgb(0xcc8757)},
    {clay,rgb(0x663e32),ivory,rgb(0xffb52e),rgb(0x995435)}
};

inline void at(float x,float y,float z,float roll=0,float pitch=0,float yaw=0) {
    rlPushMatrix(); rlTranslatef(x,y,z);
    if(yaw) rlRotatef(yaw,0,1,0);
    if(roll) rlRotatef(roll,0,0,1);
    if(pitch) rlRotatef(pitch,1,0,0);
}
inline void pop(){rlPopMatrix();}

// Cut the vertical corners off a block like the hull plates. Horizontal
// surfaces catch warm work lights, shaded edges pick up the cool deck light.
inline void block(float x,float y,float z,float w,float h,float d,Color c,float cut=0,float taper=1) {
    float a=w*.5f,b=d*.5f,k=std::min({cut,a*.98f,b*.98f});
    const Vector2 corners[]={{-a+k,b},{a-k,b},{a,b-k},{a,-b+k},{a-k,-b},{-a+k,-b},{-a,-b+k},{-a,b-k}};
    const Color shadow=ColorLerp(c,rgb(0x071321),.42f), rim=ColorLerp(shadow,rgb(0x6ad3e7),.18f);
    const Color colours[]={c,ColorLerp(c,rim,.48f),shadow,rim,shadow,shadow,
                           ColorLerp(c,ink,.23f),ColorLerp(c,rgb(0xffcf91),.19f)};
    auto vertex=[&](int i,bool top) {
        const Vector2 p=corners[i%8];
        const float scale=top?1.f:taper;
        rlVertex3f(x+p.x*scale,y+(top?.5f:-.5f)*h,z+p.y*scale);
    };
    auto paint=[](Color col){rlColor4ub(col.r,col.g,col.b,255);};
    rlBegin(RL_QUADS);
    for(int i=0;i<8;i+=k>0?1:2) {
        paint(colours[i]);
        vertex(i,false);vertex(i+1,false);vertex(i+1,true);vertex(i,true);
    }
    for(bool top:{false,true}) {
        paint(top?ColorLerp(c,rgb(0xffefd2),.24f):ColorLerp(c,ink,.56f));
        // Three coplanar quads also cover the uncut rectangular case.
        for(int i=0;i<3;++i) {
            const int v[]={i,i+1,6-i,7-i};
            for(int n=0;n<4;++n)vertex(v[top?n:3-n],top);
        }
    }
    rlEnd();
}
inline void bar(float x,float y,float z,float w,float h,float depth,Color c,float roll) {
    at(x,y,z,roll);block(0,0,0,w,h,depth,c);pop();
}
inline void disc(float x,float y,float z,float radius,float depth,Color c) {
    at(x,y,z,0,90);block(0,0,0,2*radius,depth,2*radius,c,radius*.5858f);pop();
}
inline void headset(Color accent) {
    for(float s:{-1.f,1.f}){
        at(s*24,21,0,0,0,s*90);
        disc(0,0,0,10,6,ink);disc(0,0,3,7,2,steel);
        disc(0,0,4,5,2,boot);block(0,0,5.2f,2.8f,6,1,accent);
        pop();
    }
    block(27,15,10,2,2.5f,23,ink);
    at(23,14,23,-6,0,29);block(0,0,0,11,2,2.5f,ink);pop();
    block(17,13.4f,26,6,3.5f,4,boot,1);block(18,13.7f,28,2,1,1,accent);
}

enum class Expression { Default, Stern, Grin };
inline void face(int role, Color skin, Expression expression=Expression::Default) {
    const bool vex=role==Vex,ward=role==Ward;
    const auto shade=ColorLerp(skin,rgb(0x481b22),.38f);
    const float w=ward?45:49;
    block(0,28,0,w,32,41,skin,6);
    block(0,7.5f,1,w-.5f,11,38,skin,6,ward?.68f:.87f);
    block(0,8,15,w-14,12,11.9f,skin,3,ward?.78f:.94f);
    for(float side:{-1.f,1.f}) {
        if(vex && side>0)continue;
        const auto x=side*10;
        const float y=22;
        const auto brow=rgb(0x2b1c21);
        const float lift=ward && side<0?2:vex?1:0;
        if(expression==Expression::Stern)bar(x,29,22,14,3,2,brow,side*15);
        else bar(x,y+(ward?6.8f:5.5f)+lift,21.7f,11.7f,ward?1.9f:3.4f,2.5f,brow,
                 ward?(side>0?-3.f:-10.f):vex?-14.f:side*15);
        block(x,y,21,10,5.2f,1.6f,ivory);
        block(x-side*.9f,y,22,6,5.8f,1.6f,ward?rgb(0x75412a):rgb(0x301f21));
        block(x-side*.9f,y+.4f,23,4.2f,5,1,ink);
        block(x-side*.9f-1.2f,y+1,23.7f,1.8f,1.7f,.6f,WHITE);
        bar(x,y+2.5f,22.4f,11.7f,ward?1.5f:1.9f,1.7f,ink,side*(ward?1:9));
        if(ward)bar(x+side*5.4f,y+3.4f,22.5f,3,1.5f,1.6f,ink,14*side);
        else bar(x,y-4,21,7,1.2f,1.2f,shade,-side*5);
    }
    block(0,17,22,ward?4:5,7,5,ColorLerp(skin,shade,.52f),1.2f);
    block(0,14.5f,23,ward?5:7,2.5f,4.5f,shade,1);
    if(expression==Expression::Stern) {
        for(float s:{-1.f,1.f})bar(s*4,9,22,9,2.1f,2,rgb(0x672e30),-s*10);
    } else if(expression==Expression::Grin) {
        bar(0,9,22,11,3,2,rgb(0x943937),4);
        bar(0,9.6f,23.4f,9,1.4f,1,ivory,4);
    } else if(ward) {
        bar(.3f,9.1f,21.5f,10,1.7f,1.5f,rgb(0x53212a),6);
        bar(5.7f,10.4f,21.5f,3.5f,1.6f,1.4f,rgb(0x53212a),29);
        block(0,7.8f,21.5f,6,1.2f,1.2f,rgb(0xc56752));
    } else if(vex) {
        bar(-1,9,22,17,4.3f,2.8f,rgb(0x48202a),-8);
        bar(-1,9.7f,23.6f,13.5f,1.8f,.8f,ivory,-8);
        block(-5,10.2f,24,2,1.8f,.9f,gold);
    } else {
        bar(0,8.7f,21.6f,13,2.1f,1.5f,rgb(0x67322b),-1);
        if(role==Rusk)bar(-12,28.5f,23.4f,1.6f,10,1.1f,rgb(0xf4b284),-17);
    }
}

inline void face(int role) { face(role,suits[role].skin); }

// Raised brass glasses, a high crown of twists and a teal forelock.
inline void wardHair() {
    constexpr Color hair=rgb(0x231e30),curl=rgb(0x3d2d3b);
    block(0,36,-7,52,30,38,hair,8);
    block(0,46,0,53,18,48,hair,8);
    for(int i=-2;i<=2;i++) {
        const float h=55-std::abs(i)*2;
        at(i*9.1f,h,-2,-14,-23);
        block(0,0,0,11,13,39,i%2?curl:hair,4);
        if(i==1 || i==-2) block(0,0,11,11.3f,13.4f,3,brass,3);
        pop();
    }
    for(float side:{-1.f,1.f}) {
        for(int j=0;j<3;j++) {
            at(side*(22+2.f*j),35.f+4*j,11.f-12*j,side*13,-19);
            block(0,0,0,9,21,12,j==1?curl:hair,3);
            block(0,-4,0,9.6f,3,12.6f,j?hair:brass,3);
            pop();
        }
        block(side*20,29,15,4.5f,16,7,hair,1.7f);
        block(side*24,43,1,4,6,43,boot,1);
    }
    at(-12,51,20,-21);
    block(0,0,0,8,19,8,teal,2); block(-2,2,4,3,15,2,sea); pop();
    bar(0,42,24,43,4,4,brass,0);
    for(float side:{-1.f,1.f}) {
        const float x=side*11.6f;
        disc(x,42,25,9.8f,5,ink); disc(x,42,28,8.9f,3,brass);
        disc(x,42,30,7.4f,2,ink); disc(x,42,31,6.2f,1.7f,rgb(0x15637b));
        bar(x-1,43,32.1f,8,2,1,aqua,27);
        bar(x+1.8f,40.5f,32.1f,4,1,1,sea,27);
    }
}

inline void vexHair() {
    constexpr auto white=rgb(0xeee5d7), silver=rgb(0xbab9bb), grey=rgb(0x777d87);
    block(0,36,-9,54,30,32,silver,6);
    block(0,44,-1,55,16,45,silver,6);
    for(int i=-2;i<=2;++i) {
        at(i*10,48+3*(2-std::abs(i)),-1,-18+i*4,-19+i*3,-10+i*6);
        block(0,0,0,13,14,43,i%2?white:rgb(0xd4d1cb),3);
        block(-3,5,1,4,6,38,white,1);
        pop();
    }
    // Sweep the fringe into the crown, leaving the brow clear of the lens.
    for(int i=0;i<4;++i) {
        at(-19+9*i,43+i*3,19-i*2,-33,-24);
        block(0,0,0,11,14,13,i%2?white:rgb(0xe0dad1),3,.62f);
        pop();
    }
    for(float s:{-1.f,1.f}){
        bar(s*22,35,12,8,17,14,silver,-s*9);
        bar(s*19,11,15,7,18,10,grey,-s*11);
        bar(s*14,5,19,8,11,8,silver,-s*11);
        bar(s*9,3,21,6,8,7,grey,-s*9);
    }
    block(0,1,18,23,8,13,silver,3,.74f);
    block(0,.5f,24,10,9,3,white,1,.75f);
    bar(18,24,21,16,8,6,boot,14);
    disc(11,23,24,10.6f,7,ink);disc(11,23,28,9.1f,3,brass);
    disc(11,23,30,7.3f,2,boot);disc(11,23,32,5.9f,3,orange);
    disc(11,23,34,4.2f,1.4f,rgb(0xffbf33));
    block(9.6f,24.7f,35,3.1f,3,1,rgb(0xfff4af));
    for(float s:{-1.f,1.f})block(11+s*8.4f,23,30,1.8f,2,1.8f,gold);
}

inline void ruskHair() {
    constexpr auto hair=rgb(0x1b1a27), edge=rgb(0x36303c);
    block(0,33,-11,51,28,25,hair,5);
    block(0,43,0,54,15,45,hair,5);
    for(int i=-2;i<=2;++i) {
        at(i*9.5f,50-std::abs(i)*2,0,-6,-14,0);
        block(0,0,0,10.8f,14,44,i%2?hair:rgb(0x262431),2);
        block(1,7,1,4,2,39,edge,1);
        pop();
    }
    for(float s:{-1.f,1.f}) {
        block(s*23,34,-2,6,12,36,edge,2);
        block(s*24,33,7,5,5,19,rgb(0xaba8a4),1);
    }
    bar(17,42,21,4,13,5,rgb(0xdcd8c9),-19);
}

inline void helmet() {
    block(0,29,0,53,47,48,ivory,8,.89f);
    block(0,24,17,53,30,23,ink,6,.89f);
    block(0,25,22,48,21,17,rgb(0x153848),5,.94f);
    block(0,28,30.7f,32,3,1,aqua);
    block(-7,31,30.7f,16,2,1,rgb(0x63aab9));
    block(0,46,-2,57,18,54,rgb(0xe39429),8);
    block(0,53,-2,43,12,47,rgb(0xffb637),6);
    block(0,41,3,62,6,62,rgb(0xffbe43),6);
    block(0,39,31,43,2,6,brass,1);
    for(float s:{-1.f,1.f})block(s*9,56,-1,5,10,41,rgb(0xffc555),2);
    block(0,8,21,29,7,8,steel,3);
    for(int i=-1;i<=1;i++)block(i*6,8,25,3,3,1,ink);
}

inline void collar(int role, const Suit& p) {
    block(0,146,0,40,19,34,ink,6);
    if(role==Ward) {
        block(0,144,0,52,12,43,rgb(0xc9ae83),7);
        bar(-3,145,20,43,9,8,ivory,10);
        bar(8,141,22,31,7,7,rgb(0xe4c997),-17);
        bar(-13,132,21,12,27,5,ivory,-19);
    } else if(role==Vex) {
        block(0,146,-16,66,27,20,rgb(0x56232d),6,.83f);
        for(float side:{-1.f,1.f}) {
            at(side*29,146,-1,-side*16,0,side*17);
            block(0,0,0,9,30,41,p.mark,3);
            block(0,13,0,10,3,42,ColorLerp(p.mark,gold,.3f),2);
            block(0,-2,21,5,5,2,brass);pop();
        }
        bar(10,130,20.2f,12,39,6,p.mark,-33);
        bar(-14,132,21,10,35,6,ColorLerp(p.shell,p.shade,.42f),32);
    } else if(role==Rusk) {
        block(0,147,-7,58,21,37,ink,5,.87f);
        for(float s:{-1.f,1.f}) {
            at(s*24,144,5,-s*9);block(0,0,0,7,23,33,boot,2);
            block(0,7,1,8,3,34,p.mark,2);pop();
        }
        block(0,141,18,47,13,8,boot,3,.78f);
        block(0,141,22,37,3,2,p.mark);
        block(0,140,23,10,9,3,ink,1);
        block(0,140,25,5,5,1,gold);
    } else {
        block(0,143,0,50,11,40,boot,6);
        block(0,145,0,51,4,41,ivory,6);
    }
}

inline void collar(int role) { collar(role,suits[role]); }

// One step is the distance covered while one boot stays on the floor.
// A zero weight preserves the stance used by the radio and bridge portraits.
struct Gait {
    static constexpr float stepLength=56;
    float steps=0, weight=0, lookUp=0;
    float swing() const { return cosf(PI*steps); }
    float dip() const { return weight*(.7f+6.f*swing()*swing()); }
};

inline void arm(int role,float s,float width,const Suit& p,Gait gait={}) {
    const float folded=role==Ward && s<0 ? 1-gait.weight : 0;
    const bool heavy=role==Rusk || (role==Vex && s>0);
    const float swing=s*gait.swing()*gait.weight;
    at(s*(width*.5f+7),130,0,s*(role==Rusk?6.f:10.f+15*folded),3+7*folded+22*swing);
    block(0,-14,0,18,33,26,p.shell,4,.9f);
    block(0,0,0,heavy?25:22,heavy?19:16,34,heavy?p.shade:p.shell,5,.96f);
    block(0,5,0,heavy?26:23,6,35,role==Rusk?steel:p.trim,4);
    block(0,-2,0,heavy?26:23,4,35,p.mark,4);
    if(heavy)for(float i:{-1.f,1.f})disc(i*5,-6,17,1.5f,2,brass);
    block(0,-24,0,18,5,25,p.shade,3);
    at(0,-31,0,-s*(11+47*folded),(role==Vex?-23.f:-13.f)-36*folded-7*gait.weight+6*swing);
    block(0,0,0,17,14,21,ink,4);
    block(0,-14,0,18,23,24,role==Rusk?boot:p.shell,4,.88f);
    block(0,-21,0,18,5,23,p.trim,3);
    block(0,-26,0,17,6,22,ink,3);
    block(0,-34,1,15,15,18,boot,4,.88f);
    block(-s*6,-32,7,6,9,9,ink,2);
    if(s<0) {
        block(0,-13,12,13,13,5,ink,2);block(0,-12,15,8,4,2,role==Rusk?orange:aqua);
    }
    pop();pop();
}

inline void arm(int role,float s,float width) { arm(role,s,width,suits[role]); }

inline void body(int role,const Suit& p,bool limbs=true,Gait gait={}) {
    const float width=role==Ward?54:role==Rusk?66:role==Vex?63:59;
    if(limbs)for(float s:{-1.f,1.f}) {
        const float x=(role==Ward?14:16)*s;
        // Solve hip and knee angles to the planted ankle. On the return
        // stroke the boot lifts over the deck, with the sole kept level.
        const float phase=fmodf(gait.steps+(s<0?1.f:0.f),2.f);
        const float u=phase-1;
        const float forward=phase<1 ? .5f-phase : u*u*(3-2*u)-.5f;
        const float z=forward*Gait::stepLength*gait.weight;
        const float lift=phase<1 ? 0 : 12*sinf(PI*u)*sinf(PI*u)*gait.weight;
        const float drop=64-gait.dip()-lift;
        const float bend=acosf(std::min(1.f,std::hypot(drop,z)/64))*RAD2DEG;
        const float pitch=-atan2f(z,drop)*RAD2DEG;
        at(x,77,0,0,pitch-bend,s*8*(1-gait.weight));
        block(0,-15,0,25,43,28,role==Rusk?p.shade:boot,4,.89f);
        block(s*10,-16,0,9,18,21,p.shade,2);
        at(0,-32,0,0,2*bend);
        block(0,-15,0,21,33,23,ink,4);
        block(0,-5,11,17,16,7,p.shell,3,.8f);
        block(0,1,12,16,3,7,role==Engineer?ivory:p.mark,1);
        pop();pop();
        at(x,77-drop,z,0,0,s*8*(1-gait.weight));
        block(0,4,0,23,17,26,boot,4);
        block(0,-4,5,25,13,37,boot,5);
        block(0,-10,5,26,6,38,ink,4);
        block(0,-1,17.4f,23,5,13,steel,3);
        pop();
    }
    block(0,76,0,width-9,19,31,boot,5);
    block(0,109,0,width,64,37,p.shell,6,.85f);
    block(0,133,0,width+6,14,37,p.shell,5);
    block(0,82,0,width-4,10,37,ink,4);
    block(0,82,19,15,9,4,role==Vex?brass:steel,1);
    block(1,82,21,7,4,2,ink);
    block(0,112,-20,width-11,42,13,p.shade,4);
    block(0,122,-27,width-17,6,3,p.mark);
    for(int n=-1;n<=1;n++)block(7*n,108,-27,4,13,3,ink);
    for(float s:{-1.f,1.f}) {
        if(role==Ward || role==Engineer) {
            const float x=(width*.5f-10)*s;
            bar(x,111,18,8,51,5,boot,-s*4);
            block(x,113,21,10,9,3,brass);
            block(x,113,23,6,4,2,ink);
        }
        if(s<0 || role==Engineer) {
            block(s*(width/2-7),81,17,13,14,9,p.shade,1);
            block(s*(width/2-7),85,22,13,5,2,steel);
        }
        if(limbs)arm(role,s,width,p,gait);
    }
    if(role==Vex) {
        bar(0,108,21,9,68,6,boot,-42);
        for(int i=0;i<3;++i)bar(-11+5*i,96+5.5f*i,24,12,3,4,gold,-42);
        bar(11,119,25,13,12,4,brass,-42);
        bar(11,119,27,8,6,2,ink,-42);
    } else if(role==Rusk) {
        block(0,112,18,3,50,4,p.trim);
        block(0,128,19,53,7,4,ink);block(0,128,22,45,2,3,p.mark);
        for(int i=0;i<3;i++)block(9+5*i,116,19,4,6,4,i==2?ivory:p.trim);
        for(int i=0;i<3;i++)block(-8,96+10*i,18,4,4,4,brass);
    } else {
        block(0,104,19,22,19,8,ink,2);
        block(0,107,23,16,5,2,aqua);
        for(int n=-1;n<=1;++n)block(n*5,100,23,3,3,2,n<0?gold:steel);
        block(5,127,19,13,5,4,ivory);
    }
    collar(role,p);
}
inline void body(int role) { body(role,suits[role]); }

inline void draw(int role,float glance=0,float lean=0,Gait gait={}) {
    rlPushMatrix();rlScalef(.01f,.01f,.01f);
    rlTranslatef(0,-gait.dip(),0);
    body(role,suits[role],true,gait);
    at(0,148,0,lean,-gait.lookUp,glance);
    if(role==Engineer)helmet();
    else {
        face(role);
        if(role==Ward) wardHair();
        else if(role==Vex)vexHair();
        else ruskHair();
    }
    headset(role==Vex?gold:role==Rusk?orange:aqua);
    pop();pop();
}
} // namespace crewArt
