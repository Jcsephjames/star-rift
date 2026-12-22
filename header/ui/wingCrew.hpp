#pragma once
#include "crewArt.hpp"

namespace crewArt {
namespace wing {
// Pairs follow the roster order within the Relay, Foundry and Outcasts.
enum Pilot { Ian, Nell, Krail, Harker, Mox, Dace, Count };
struct Kit {
    int cut,features;
    Suit cloth;
};
constexpr Kit kits[Count]={
    {Engineer,Engineer,{rgb(0xe2d2ad),rgb(0x28565d),teal,sea,rgb(0xd38c63)}},
    {Engineer,Ward,    {rgb(0x165560),rgb(0x103742),ivory,sea,rgb(0x90513a)}},
    {Rusk,Engineer,    {rgb(0x414d56),rgb(0x202a38),steel,clay,rgb(0xbf805d)}},
    {Rusk,Engineer,    {rgb(0x834228),rgb(0x34313a),brass,orange,rgb(0xc2754f)}},
    {Vex,Ward,         {rgb(0x793439),rgb(0x40202b),rgb(0xc88d49),rgb(0x9e4940),rgb(0xba7350)}},
    {Engineer,Engineer,{rgb(0xcd842e),rgb(0x63372b),rgb(0x933b30),gold,rgb(0xb66e46)}}
};

inline void pressureSeal(Color metal,Color latch) {
    block(0,144,0,56,12,46,metal,9,.92f);
    block(0,148,0,56.5f,3,46.5f,steel,9);
    block(0,143,23,14,10,5,ink,1);
    block(0,144,26,9,5,2,latch);
}

// Distinct chin silhouettes survive the reduction to a small radio square.
inline void beard(Color hair,Color streak,float length) {
    for(float s:{-1.f,1.f}) {
        bar(19*s,11,15,7,18,10,hair,-13*s);
        bar(14*s,5,19,8,13,8,hair,-17*s);
        bar(9*s,2,21,6,9,6,streak,-9*s);
        bar(5.5f*s,11.5f,22.8f,12,3.2f,3,hair,-10*s);
    }
    block(0,3-length*.5f,18,24,5+length,13,hair,3,.74f);
    block(0,3-length*.5f,24,10,5+length,4,streak,1,.76f);
}

inline void courier() {
    // Bell's ivory flight shell with a single teal stripe and smoked visor.
    block(0,32,-12,56,39,30,ivory,6);
    block(0,45,-1,59,15,52,ivory,7);
    block(0,54,-2,45,8,45,ivory,6);
    block(0,58,-2,12,2,44,teal);
    block(0,54,21,12,8,3,teal);
    block(0,49,25,12,6,2,teal);
    block(0,40,20,58,14,16,ink,6);
    block(0,41,25,51,9,8,rgb(0x25394b),3);
    bar(-9,43,29.3f,22,1.6f,1,rgb(0x78a6b9),3);
    for(float s:{-1.f,1.f}) {
        block(26*s,26,-1,9,36,40,ivory,4,.88f);
        block(23*s,24,16,5,28,7,ink,2);
        at(30*s,26,0,0,0,s*90);
        disc(0,0,0,10,4,boot);disc(0,0,2,8,3,teal);disc(0,0,4,4,2,ivory);
        pop();
        bar(s*16,8,17,6,9,8,rgb(0x895847),-s*24);
    }
    block(0,3,17,30,6,10,rgb(0x895847),3,.79f);
    bar(0,17.8f,24.7f,7,1.4f,1,rgb(0xeaa47b),18);
}

inline void rescue() {
    constexpr Color hair=rgb(0x221c29);
    block(0,29,-12,50,35,27,hair,7);
    block(0,43,-1,50,13,45,hair,7);
    block(0,51,-4,40,8,36,rgb(0x332735),6);
    for(float s:{-1.f,1.f}) {
        bar(s*16,38,17,15,7,8,hair,-s*24);
        block(s*25,35,-4,4,24,8,steel,1);
        block(s*20,48,-4,11,5,8,boot,1);
        at(s*27,21,0,0,0,s*90);
        disc(0,0,0,12,7,ivory);disc(0,0,4,8.5f,3,teal);
        block(0,0,6,10,2.8f,1,ivory);block(0,0,6,2.8f,10,1,ivory);
        pop();
    }
    block(0,54,-4,35,5,8,boot,2);
    block(0,56,-4,32,2,5,steel,1);
    at(15,17,-27,12,-16);
    block(0,0,0,27,22,22,hair,7,.8f);
    block(0,1,0,28,5,23,rgb(0x483338),7);
    pop();
}

inline void interceptor() {
    // Krail wears a short grey fade, leaving his flat crown easy to recognise.
    block(0,32,-11,51,30,24,rgb(0x68616a),4);
    block(0,43,0,52,10,45,rgb(0x46434b),4);
    for(int n=-2;n<=2;++n) {
        at(n*9.6f,48-std::abs(n),0,-5,-5);
        block(0,0,0,10,8,41,n%2?rgb(0x58535a):rgb(0x69626a),2);
        pop();
    }
    for(float s:{-1.f,1.f}) {
        block(s*22,35,-1,8.5f,13,37,rgb(0x918987),2);
        block(s*21,31,14,5,12,10,rgb(0xc3bab0),1,.6f);
        bar(s*13,16,21,7,1.2f,1,rgb(0x9f674c),s*8);
        bar(s*14,7,19,6,11,5,rgb(0x936452),-s*21);
    }
    block(0,3,18,26,5,9,rgb(0x996b59),3,.87f);
    bar(13,28,23.3f,1.5f,5,1,rgb(0xe1a37f),16);
    bar(-1,32,21,14,1,1,rgb(0xa86d54),-2);
}

inline void furnace() {
    // Harker's heavy shield pivots above the brow on two big hinge pins.
    block(0,34,-10,57,39,33,clay,7);
    block(0,47,-2,61,16,50,clay,7);
    block(0,55,-3,45,7,42,orange,6);
    for(float s:{-1.f,1.f}) {
        block(s*26,28,-4,9,35,36,clay,4);
        at(s*30,34,1,0,0,s*90);
        disc(0,0,0,10,4,boot);disc(0,0,2,7,3,steel);disc(0,0,4,3,2,brass);
        pop();
    }
    at(0,44,23,0,-19);
    block(0,0,0,59,20,13,ink,4);
    block(0,0,6,55,17,5,steel,2);
    block(0,0,9,48,12,3,ink,1);
    block(0,2,11,42,4,1,rgb(0x443d43));
    block(-12,3,12,14,1.5f,1,brass);
    pop();
    beard(rgb(0x663d32),rgb(0xaea093),6);
}

inline void salvager() {
    constexpr Color hair=rgb(0x42252a), lock=rgb(0x663831);
    block(0,31,-13,49,36,27,hair,6);
    block(0,45,-1,52,16,46,hair,7);
    for(int i=-2;i<=2;i++) {
        at(i*9,49+2*(2-std::abs(i)),0,-19,-12);
        block(0,0,0,11,12,40,i%2?lock:hair,3);
        pop();
    }
    bar(-13,40,21,25,8,8,lock,29);
    bar(-13,41,25,23,2.5f,2,rgb(0xd5c6af),29);
    bar(-20,31,18,5,17,7,hair,-14);
    // The braid falls outside the collar and is visible on the headset side.
    for(int n=0;n<6;n++) {
        at(-22-std::min(n,3)*5,26-9*n,-18+n*2,n%2?-23:24);
        block(0,0,0,13,13,16,n%2?lock:hair,4,.85f);pop();
    }
    block(-37,-23,-8,10,4,13,brass,2);
    for(float s:{-1.f,1.f}) {
        at(s*27,21,0,0,0,s*90);
        disc(0,0,0,11,7,boot);bar(0,0,4,18,4,2,gold,19);pop();
    }
    bar(13,15,21.3f,9,1.4f,1,rgb(0xe3a580),38);
    bar(-11,16,21.3f,10,2.4f,1,rgb(0x71413b),13);
}

inline void mercenary() {
    constexpr Color leather=rgb(0x3d2b2d);
    block(0,33,-10,54,33,29,leather,6);
    block(0,44,0,55,16,46,leather,7);
    block(0,52,-2,45,9,39,boot,6);
    block(0,42,22,52,6,7,ink,2);
    for(float s:{-1.f,1.f}) {
        block(26*s,42,0,5,7,44,brass,2);
        at(27*s,21,0,0,0,s*90);
        disc(0,0,0,10.6f,7,brass);disc(0,0,4,7,2,boot);
        for(int j=-1;j<=1;j++)block(0,j*3,6,9,1.5f,1,brass);
        pop();
        at(s*12,43,25,s*6);
        block(0,0,0,23,17,8,ink,3);
        block(0,0,4,21,15,3,brass,1);
        block(0,0,6,17,11,3,rgb(0xbd5e13),1);
        bar(-3,1,8,9,3,1,gold,42);
        if(s>0)bar(4,-1,8,2,8,1,ivory,33);
        pop();
    }
    beard(rgb(0x2a2027),rgb(0x3a2829),4);
    bar(12,27,23.4f,1.5f,10,1,rgb(0xeab488),13);
}

inline void uniform(int i,Gait gait) {
    body(kits[i].cut,kits[i].cloth,true,gait);
    switch(i) {
    case Ian: pressureSeal(boot,brass);break;
    case Nell:
        block(0,144,0,54,13,45,rgb(0x123943),7);
        bar(0,146,23,39,5,4,teal,6);
        for(float s:{-1.f,1.f})bar(s*19,124,22,8,33,4,ivory,-s*8);
        break;
    case Krail: case Harker:
        for(float s:{-1.f,1.f}) {
            at(23*s,147,20,-s*12);
            block(0,0,0,14,17,9,boot,3);
            if(i==Krail)for(float x:{-3.f,3.f})block(x,1,5,3,9,2,orange);
            else {disc(0,0,5,5,3,steel);disc(0,0,7,2.5f,2,ivory);}
            pop();
        }
        if(i==Harker) {
            pressureSeal(ink,steel);
            block(0,140,26,13,8,4,steel,1);
            block(0,140,28,8,4,2,ink);
        }
        break;
    case Mox:
        block(0,144,0,51,12,44,rgb(0x99602d),7);
        bar(0,144,23,41,8,5,rgb(0xd19141),-8);
        bar(-12,136,24,20,7,5,brass,29);
        break;
    case Dace:
        block(0,143,0,58,14,45,rgb(0x792e2c),7);
        bar(-11,142,22,29,8,7,scarlet,-13);
        bar(12,142,22,29,8,7,rgb(0x973931),13);
        break;
    }
}
} // namespace wing

inline void drawWing(int index,float glance=0,float lean=0,Gait gait={}) {
    if(index<0 || index>=wing::Count)return;
    const auto& kit=wing::kits[index];
    rlPushMatrix();rlScalef(.01f,.01f,.01f);
    rlTranslatef(0,-gait.dip(),0);
    wing::uniform(index,gait);
    at(0,148,0,lean,-gait.lookUp,glance);
    face(kit.features,kit.cloth.skin);
    headset(index<2?aqua:index<4?orange:gold);
    switch(index) {
    case wing::Ian: wing::courier();break;
    case wing::Nell: wing::rescue();break;
    case wing::Krail: wing::interceptor();break;
    case wing::Harker: wing::furnace();break;
    case wing::Mox: wing::salvager();break;
    case wing::Dace: wing::mercenary();break;
    }
    pop();pop();
}
} // namespace crewArt
