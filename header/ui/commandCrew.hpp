#pragma once
#include "crewArt.hpp"

namespace crewArt::command {
enum Officer { Holt, Keel, Ash, Pip, Voss, Count };
struct Uniform { int cut,features; Suit cloth; };
constexpr Uniform uniforms[Count]={
    {Rusk,Ward,{rgb(0x262a3a),rgb(0x161c28),brass,orange,rgb(0xd59477)}},
    {Rusk,Engineer,{ivory,rgb(0xc9aa77),brass,sea,rgb(0x965237)}},
    {Vex,Ward,{rgb(0x712743),rgb(0x421e34),brass,rgb(0xb53a52),rgb(0xbf6c42)}},
    {Engineer,Ward,{teal,rgb(0x1c414d),ivory,sea,rgb(0xeda16e)}},
    {Rusk,Engineer,{rgb(0x445362),boot,steel,orange,rgb(0xc99473)}}
};

inline void cap(Color fabric,Color band,bool tall) {
    const float y=tall?46.f:43.f;
    block(0,y,-1,54,13,47,fabric,7);
    block(0,y+7,-1,63,12,53,fabric,8,.89f);
    block(0,y+13,-1,55,3,47,ColorLerp(fabric,steel,.3f),6);
    block(0,y-3,0,56,4,49,band,6);
    at(0,y-7,24,0,7);
    block(0,0,0,56,3,19,ink,5);
    block(0,-1,8,42,1,3,steel,1);pop();
    if(tall) {
        bar(0,y+4,26,9,14,4,brass,-14);
        for(float dy:{0.f,6.f})disc(0,y+dy,29,1.6f,1,gold);
    } else {
        block(0,y+3,26,19,8,3,ink,1);
        for(int i=-1;i<=1;++i)block(5*i,y+3,28,3,i?4:7,2,ivory);
    }
}

inline void holt() {
    constexpr Color silver=rgb(0xd7d3ce),crease=rgb(0x995346);
    block(0,32,-11,52,33,27,silver,6);
    block(5,17,-26,28,23,22,silver,8);
    for(float s:{-1.f,1.f}) {
        block(s*22,33,6,7,14,23,silver,2,.76f);
        bar(s*10,17,21.5f,8,1.3f,1,crease,-s*5);
    }
    bar(-14,14,22,1.2f,9,1,rgb(0xffc295),22);
    cap(rgb(0x2a2c3c),orange,true);
}

inline void keel() {
    constexpr Color grey=rgb(0xafaca4),white=rgb(0xf1e1c7);
    block(0,33,-11,52,35,25,grey,5);
    block(0,43,-2,53,13,46,grey,6);
    for(int n=-2;n<=2;n++) {
        at(n*9.7f,49-std::abs(n)*2,-1,9*n,-8);
        for(int j=-1;j<=1;j++)block(0,j%2?0:2,14*j,12,12,16,(n+j)%2?white:grey,4,.87f);
        pop();
    }
    for(float s:{-1.f,1.f}) {
        block(s*23,32,5,7,16,25,grey,3);
        bar(s*18,10,16,9,19,10,grey,-s*13);
        bar(s*12,4,19,9,13,8,white,-s*19);
        bar(s*6,12,24,12,3.4f,4,white,-s*13);
        bar(s*10,28,23,13,3,2,grey,s*6);
        at(s*28,21,0,0,0,s*90);
        disc(0,0,0,10,4,brass);disc(0,0,3,8,3,ink);
        disc(0,0,5,6,2,sea);bar(0,1,6,8,2,1,aqua,37);pop();
    }
    block(0,1,18,24,10,15,grey,4,.77f);
    block(0,1,24,12,10,4,white,1,.78f);
    bar(0,8,23,14,2,2,rgb(0x512a29),5);
}

inline void ash() {
    constexpr auto copper=rgb(0xb12c22),flare=rgb(0xf06430),umber=rgb(0x552333);
    block(0,34,-10,51,30,29,umber,6);
    block(0,43,0,52,14,45,copper,5);
    for(int i=-2;i<=2;++i) {
        at(i*10-4,51+2*(2-std::abs(i)),0,28,-18,-12);
        block(0,0,0,14,16,44,i%2?copper:rgb(0xcf4324),4,.84f);
        block(-2,6,1,6,6,42,flare,2);pop();
    }
    for(int i=0;i<3;i++) {
        at(-22-3*i,36-8*i,8-8*i,18-i*13);
        block(0,0,0,13,19,22,i%2?flare:copper,4,.76f);pop();
    }
    bar(-18,39,21,29,9,9,copper,36);
    bar(-16,41,26,22,2,2,flare,36);
    bar(5,32,23,39,4,4,ink,28); bar(11,35,26,6,6,2,brass,28);
    disc(-10,22,25,9.5f,4,ink);
    for(int i=-1;i<=1;i++)disc(-6,22+i*4,28,1.1f,1,gold);
    block(10,22,23,5,5,1,sea); block(10,22,24,2,4,1,ink);
    block(9,23,25,1.6f,1.5f,1,WHITE);
    for(float s:{-1.f,1.f})bar(27+s*4,5,6,2.4f,12,3,brass,s*10);
    block(27,-1,6,8,2,3,gold);
    bar(13,15,21.6f,8,1,1,rgb(0x8e4531),10);
}

inline void pip() {
    // The flight controller's crescent headset wraps over her short copper bob.
    constexpr auto hair=rgb(0x923e29),sun=rgb(0xe57336);
    block(0,30,-12,54,42,29,hair,7);
    block(0,43,-1,54,15,45,hair,6);
    for(int k=-2;k<=2;k++) {
        at(9*k,49-std::abs(k)*2,0,-18,-10);
        block(0,0,0,12,12,43,k%2?hair:rgb(0xc1582b),3);pop();
    }
    for(float s:{-1.f,1.f}) {
        bar(22*s,27,13,6,24,9,hair,s*7);
        block(27*s,36,-3,5,31,10,teal,1);
        bar(22*s,53,-3,6,16,10,sea,s*40);
        at(29*s,21,0,0,0,90*s);
        disc(0,0,0,11,6,teal);disc(0,0,4,8,3,ivory);disc(0,0,6,5,2,sea);pop();
        for(int i=0;i<3;++i)block(s*(9+i*3),16+i%2,21.4f,1.4f,1.3f,1,rgb(0xb66140));
    }
    block(0,58,-3,40,5,10,sea,2);
    bar(-10,41,22,30,9,8,hair,24);bar(-11,43,26,26,3,2,sun,24);
    bar(15,41,21,15,9,8,sun,-28);
}

inline void voss() {
    constexpr auto hair=rgb(0x473636);
    block(0,31,-10,52,29,26,hair,5);
    for(float s:{-1.f,1.f}) {
        block(s*23,31,6,6,13,22,steel,2);
        bar(s*7,11.5f,23,14,4,4,hair,-s*10);
        bar(s*12,15.5f,21.7f,6,1.2f,1,rgb(0x9e6248),s*10);
    }
    cap(rgb(0x445467),brass,false);
}

inline void draw(int officer,float glance,float lean,Gait gait={}) {
    const auto& kit=uniforms[officer];
    rlPushMatrix();rlScalef(.01f,.01f,.01f);
    rlTranslatef(0,-gait.dip(),0);
    body(kit.cut,kit.cloth,true,gait);
    if(officer==Keel || officer==Holt) {
        for(float s:{-1.f,1.f}) {
            for(int j=0;j<3;j++)block(s*(34+6*j),136,1,4,6,36,j==1?brass:gold,1);
            if(officer==Keel)bar(23*s,145,17,13,28,14,ivory,-s*17);
        }
        if(officer==Keel) {
            block(0,144,0,47,15,51,teal,9);
            bar(0,145,25,38,6,5,sea,9);
        }
    } else if(officer==Ash) {
        bar(0,143,24,47,11,8,rgb(0xad2650),13);
        bar(-10,134,24,32,6,8,rgb(0x681539),-15);
    } else if(officer==Pip) {
        block(0,144,0,49,12,46,rgb(0x135264),6);
        bar(-2,145,23,40,5,5,sea,8);
    }
    at(0,148,0,lean,-gait.lookUp,glance);
    face(kit.features,kit.cloth.skin,officer==Holt ? Expression::Stern :
         officer==Pip ? Expression::Grin : Expression::Default);
    headset(officer==Pip||officer==Keel?aqua:gold);
    switch(officer) {
    case Holt:holt();break;
    case Keel:keel();break;
    case Ash:ash();break;
    case Pip:pip();break;
    case Voss:voss();break;
    }
    pop();pop();
}
} // namespace crewArt::command
