#pragma once
#include "campaignStyle.hpp"
#include "crewArt.hpp"

namespace campaign::crew {
using crewArt::at;
using crewArt::bar;
using crewArt::block;
using crewArt::disc;
using crewArt::pop;
using crewArt::rgb;

// Indexed exactly like campaign::rosters. The bridge, barracks and HUD all
// use this model, including helmet paint and the player's faction badge.
enum class Cut { Sweep, Bun, Braid, Helmet, Bob, Crop, Crest, Ponytail };
struct Look {
    Cut cut;
    Color skin,hair,highlight;
    float tilt;
};
constexpr Look commanders[]={
    {Cut::Sweep,rgb(0xaf6b47),rgb(0x35252a),rgb(0x91857b),0},
    {Cut::Bun,rgb(0xd88b61),rgb(0x762f26),rgb(0xc55c32),-2}
};
constexpr Look pilots[][pilotCount]={
    { // Mara Voss, Eli Cross, Nia Vale
        {Cut::Braid,rgb(0xc17a51),rgb(0x762d25),rgb(0xce5b32),-4},
        {Cut::Helmet,rgb(0x8f5037),crewArt::ivory,crewArt::teal,0},
        {Cut::Bob,rgb(0x8b4936),rgb(0x352c4b),rgb(0xaa9dc9),2}
    },
    { // Rook, Tess Flint, Bram Pike
        {Cut::Crop,rgb(0xb46642),rgb(0x2a2426),rgb(0x594339),0},
        {Cut::Helmet,rgb(0xe69b6c),crewArt::clay,crewArt::ivory,-3},
        {Cut::Sweep,rgb(0xae6544),rgb(0x777477),rgb(0xe2d5b7),0}
    },
    { // Kit Ravel, Jax Bell, Ora Flint
        {Cut::Crest,rgb(0xd88957),rgb(0x522233),rgb(0xe35751),3},
        {Cut::Helmet,rgb(0x824330),rgb(0x602637),crewArt::brass,2},
        {Cut::Ponytail,rgb(0x995439),rgb(0x342443),rgb(0x9151a3),-3}
    }
};
static_assert(std::size(pilots)==playableFactionCount);

inline void flightHelmet(const Look& look, Faction faction, Color accent) {
    block(0,31,-13,57,43,30,look.hair,7);
    block(0,47,0,58,21,54,look.hair,8);
    block(0,57,0,42,8,43,look.hair,5);
    for(float s:{-1.f,1.f}) {
        block(s*25,26,-2,8,31,41,look.hair,3);
        block(s*26,14,9,7,12,20,look.highlight,2);
    }
    // Raised shield with a visor reflection. Leave both eyes visible.
    block(0,42,26,53,17,7,crewArt::ink,3);
    block(0,42,30,46,11,3,crewArt::boot,1);
    block(-4,44,32,29,2,1,accent);
    block(-16,42,32,7,2,1,crewArt::ivory);
    if(faction==Faction::Relay) {
        block(0,61,0,9,3,43,look.highlight,1);
        block(0,54,25,9,8,6,look.highlight,1);
        block(0,55,28,16,3,2,accent);
    } else if(faction==Faction::Foundry) {
        for(float s:{-1.f,1.f}) {
            bar(7*s,55,26,15,5,4,look.highlight,s*19);
            block(s*10,61,0,6,3,41,look.highlight,1);
        }
    } else {
        for(int i=-1;i<=1;++i)bar(6*i,54,27,3,8,3,accent,-24);
        block(23,49,22,11,21,13,look.highlight,3);
        disc(23,50,30,5.5f,4,crewArt::ink);
        disc(23,50,33,3.5f,2,accent);
    }
}

inline void hair(const Look& look, Color accent) {
    const auto base=look.hair, light=look.highlight;
    const auto cut=look.cut;
    block(0,33,-12,51,35,22,base,5);
    block(0,44,0,53,16,45,base,6);
    for(float s:{-1.f,1.f})block(s*23,35,2,6,12,32,base,2);
    if(cut==Cut::Sweep) {
        for(int i=-2;i<=2;++i) {
            at(9*i,50-std::abs(i)*2,-1,-22,-10);
            block(0,0,0,12,13,42,base,3);
            block(-3,6,0,4,3,37,ColorLerp(base,light,.42f),1);
            pop();
        }
        for(float s:{-1.f,1.f}) {
            block(s*23,30,7,6,10,19,light,2);
            bar(s*18,10,16,7,15,10,base,-s*14);
            bar(s*12,4,20,10,8,8,light,-s*12);
        }
        block(0,2,19,21,8,10,base,3,.8f);
        block(0,2,24,8,7,2,light);
    } else if(cut==Cut::Crop) {
        block(0,51,-1,47,8,38,light,6);
        for(int i=-2;i<=2;++i)block(i*8,55,0,6,4,31,base,2);
        for(float s:{-1.f,1.f})bar(s*6,11,24,12,4,4,base,-s*12);
    } else if(cut==Cut::Crest) {
        for(int i=-1;i<=2;++i) {
            at(-3+5*i,54,-i*10,-27,-14);
            block(0,0,0,19,23,15,light,5,.6f);
            block(4,10,0,5,5,12,accent,2);
            pop();
        }
    } else {
        for(int i=-2;i<=2;++i) {
            at(9*i,45+2*i,20,-27);
            block(0,0,0,13,16,9,base,3);
            block(-2,5,5,8,3,2,light);pop();
        }
        if(cut==Cut::Bun || cut==Cut::Ponytail) {
            block(0,52,-19,28,8,22,accent,4);
            block(0,61,-23,34,14,27,base,6,.86f);
            for(int i=-1;i<=1;++i) {
                at(i*9,64-std::abs(i)*2,-18,-18,0,i*15);
                block(0,0,0,13,14,21,base,5);
                block(-2,5,8,6,3,6,light,2);
                pop();
            }
            if(cut==Cut::Ponytail) {
                bar(-17,48,-26,17,30,19,light,-31);
                block(-26,25,-25,15,35,15,base,5,.67f);
            }
        }
        for(float s:{-1.f,1.f}) {
            const bool bob=cut==Cut::Bob;
            bar(s*20,28,16,6,bob?31:20,9,base,s*5);
            if(bob) {
                block(s*23,21,-9,11,34,31,base,3);
                block(s*22,28,21,3,20,2,light);
            } else if(cut==Cut::Braid) {
                for(int j=0;j<4;j++)block(s*(23+j%2*3),32-7*j,-13,10,10,14,j==3?accent:base,3);
            }
        }
    }
}

inline void flightGear(int pilot, Color accent) {
    if(pilot==0) {
        block(0,42,25,44,5,5,crewArt::boot,1);
        for(float s:{-1.f,1.f}) {
            const float x=11*s;
            disc(x,42,27,9,5,crewArt::brass);
            disc(x,42,30,7.5f,3,crewArt::ink);
            disc(x,42,32,5.6f,2,ColorLerp(crewArt::boot,accent,.52f));
            bar(x-1,43,34,8,2,1,crewArt::ivory,26);
        }
    } else if(pilot==2) {
        block(21,22,15,7,6,20,crewArt::boot,2);
        block(11,22,25,20,13,6,crewArt::ink,2);
        block(11,22,28,16,9,3,crewArt::steel,1);
        block(11,22,30,13,5,2,accent);
        block(7,23,31,4,2,1,WHITE);
    }
}

inline void badge(const FactionStyle& style) {
    block(0,109,-28,26,20,4,crewArt::ink,2);
    if(style.emblem==Emblem::Cross) {
        block(0,109,-31,17,5,2,style.accent);
        block(0,109,-31,5,16,2,style.accent);
    } else if(style.emblem==Emblem::Stacks) {
        for(int i=-1;i<=1;i++)block(i*6,109,-31,4,i?9:15,2,style.accent);
        block(0,101,-31,18,2,2,style.accent);
    } else {
        for(int i=-1;i<=1;i++)bar(i*6,109,-31,3,14,2,style.accent,23);
    }
}

// A negative pilot selects the player's commander. Assignment and recruitment
// stay in the campaign profile and never affect an individual's appearance.
inline void draw(Faction faction,bool commanderFemale,int pilot,float time) {
    const auto& style=styleFor(faction);
    const bool female=pilot<0 ? commanderFemale : pilotFor(faction,pilot).female;
    const Look& look=pilot<0 ? commanders[female] : pilots[static_cast<int>(faction)][pilot];
    const Color shell=pilot==1 ? crewArt::clay : pilot==2 ? rgb(0x374567) :
                      ColorLerp(style.uniform,style.trim,.25f);
    int jacket=female ? crewArt::Ward : crewArt::Rusk;
    if(pilot==0 && faction==Faction::Outcasts)jacket=crewArt::Vex;
    if(pilot==1)jacket=crewArt::Engineer;
    if(pilot==2)jacket=crewArt::Rusk;
    const crewArt::Suit uniform{shell,style.metal,style.trim,style.accent,look.skin};
    at(0,.005f*sinf(time*1.85f),0);
    rlScalef(.01f,.01f,.01f);
    crewArt::body(jacket,uniform);
    badge(style);
    at(0,148,0,look.tilt,0,5*sinf(time*.67f));
    crewArt::face(female?crewArt::Ward:crewArt::Engineer,look.skin);
    if(look.cut==Cut::Helmet)flightHelmet(look,faction,style.accent);
    else hair(look,style.accent);
    flightGear(pilot,style.accent);
    crewArt::headset(style.accent);
    pop();pop();
}
} // namespace campaign::crew
