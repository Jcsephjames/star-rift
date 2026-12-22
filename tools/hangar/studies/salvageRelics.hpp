#pragma once
#include "../hangarCrew.hpp"

// Local exhibit space. The caller supplies the berth, scale and viewing angle.
namespace salvageRelics {
namespace detail {
using namespace fusion::rig;

inline void flare(Vector3 p, Color light, float radius) {
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    hangarPreview::crew::glow(p,X*radius,Y*radius,Fade(light,.56f));
    hangarPreview::crew::glow(p,X*radius,Y*(radius*.13f),Fade(WHITE,.44f));
    EndBlendMode();
    rlEnableDepthMask();
}

inline void relay(float time, bool powered, Color light) {
    box({0,-.25f,0},.61f,.13f,.23f,iron);
    box({0,-.245f,.12f},.32f,.057f,.014f,black);
    for (int i=-2;i<=2;++i) {
        float pulse=.55f+.45f*cosf(time*6-i);
        box({i*.055f,-.245f,.13f},.035f,.032f,.012f,ColorLerp(iron,light,pulse));
    }
    for (float side : {-1.f,1.f}) {
        Vector3 stem=X*(.226f*side);
        beam(stem-Y*.28f,stem+Y*.18f,.15f,.16f,steel,.67f);
        for (int i=0;i<4;++i) {
            auto centre=stem+Y*(i*.074f-.14f);
            drum(centre,.102f,.05f,iron);
            drum(centre+Y*.035f,.079f,.014f,light);
        }
        drum(stem+Y*.165f,.088f,.035f,brass);
        beam(stem+Y*.18f,{side*.159f,.245f,0},.105f,.088f,steel,.63f);
        DrawSphereEx({side*.153f,.245f,0},.044f,5,9,light);
    }
    if (!powered) return;
    // Anchor both ends of the discharge. A stepped clock gives it a sharp crackle.
    const float tick=floorf(time*19);
    for (int fork=0;fork<2;++fork) {
        Vector3 previous{-.153f,.245f,0};
        for (int i=1;i<=10;++i) {
            float u=i*.1f, envelope=sinf(PI*u);
            float offset=(fork?.045f:-.035f)+.04f*sinf(3.9f*i+tick*1.64f+fork);
            Vector3 next{.306f*u-.153f,.245f+offset*envelope,.035f*envelope*cosf(i+tick)};
            DrawCylinderEx(previous,next,.009f,.007f,5,fork?light:WHITE);
            previous=next;
        }
    }
    flare({0,.245f,.06f},light,.154f+.025f*sinf(41*time));
}

inline Vector3 spoke(float angle) { return {cosf(angle),sinf(angle),0}; }

inline void siege(float time, bool powered, Color light) {
    // Six armoured leaves slide apart when the field charges.
    const float opening=powered?.021f*(1+sinf(time*2.8f)):0;
    DrawCylinderEx(Z*(-.12f),Z*.045f,.32f,.30f,12,iron);
    DrawCylinderEx(Z*.045f,Z*.067f,.24f,.237f,6,light);
    for (int i=0;i<6;++i) {
        const float angle=i*PI/3;
        const auto out=spoke(angle), along=spoke(angle+PI/2);
        const auto plate=out*(.288f+opening);
        beam(plate-along*.145f,plate+along*.145f,.15f,.126f,bronze);
        beam(plate-along*.126f+Z*.072f,plate+along*.126f+Z*.072f,.063f,.11f,brass);
        beam(plate-along*.091f+Z*.111f,plate+along*.091f+Z*.111f,.016f,.022f,light);
    }
    DrawCylinderEx(Z*.066f,Z*.136f,.171f,.149f,6,black);
    for (float side : {-1.f,1.f}) {
        beam({side*.094f,.042f,.143f},{0,-.084f,.143f},.025f,.039f,light);
        beam({side*.086f,.07f,.143f},{0,.097f,.143f},.018f,.026f,light);
    }
    if (powered) flare(Z*.154f,light,.20f+opening);
}

inline void siphon(float time, bool powered, Color light) {
    constexpr Color alloy{104,76,147,255};
    DrawCylinderEx(Z*(-.134f),Z*.012f,.25f,.38f,16,black);
    arc({},.391f,.043f,.094f,steel,0,2*PI,X,Y);
    for (int i=0;i<8;++i) {
        float angle=i*PI/4;
        arc(Z*.041f,.41f,.079f,.071f,alloy,angle,.60f,X,Y);
        arc(Z*.082f,.385f,.017f,.011f,light,angle+.04f,.44f,X,Y);
        auto tip=spoke(angle-time*1.8f);
        auto root=spoke(angle-time*1.8f+.59f);
        beam(tip*.32f+Z*.053f,root*.115f+Z*.096f,.059f,.098f,alloy,.45f);
        beam(tip*.297f+Z*.09f,root*.12f+Z*.117f,.014f,.022f,light,.52f);
        if (powered) {
            float u=hangarPreview::crew::cycle(i*.37f+time*.72f);
            auto mote=spoke(angle+u*2)*(.31f-.246f*u)+Z*.149f;
            DrawSphereEx(mote,.012f,3,5,WHITE);
        }
    }
    arc(Z*.113f,.13f,.033f,.07f,steel,0,2*PI,X,Y);
    DrawSphereEx(Z*.12f,.091f,6,12,light);
    if (powered) flare(Z*.217f,light,.21f+.032f*sinf(time*5));
}
} // namespace detail

inline void draw(int id, float time, bool powered) {
    constexpr Color colours[]={{77,234,255,255},{255,179,43,255},{201,116,255,255}};
    if (id<0 || id>=3) return;
    const auto light=powered?colours[id]:ColorLerp(fusion::rig::black,colours[id],.29f);
    const float clock=powered?time:0;
    if (id==0) detail::relay(clock,powered,light);
    if (id==1) detail::siege(clock,powered,light);
    if (id==2) detail::siphon(clock,powered,light);
}
} // namespace salvageRelics
