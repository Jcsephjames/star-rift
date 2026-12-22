#include <cmath>
#include <algorithm>
#include <cstdint>

using std::min; using std::max;
constexpr float S=44100, pi=3.14159265359f, tau=2*pi;
struct Filter {
    float z1=0,z2=0;
    float lp(float x,float hz,float q=.78f) {
        float g=tanf(pi*min(hz,16500.f)/S),k=1/q;
        float a1=1/(1+g*(g+k)), a2=g*a1, a3=g*a2;
        float v3=x-z2,v1=a1*z1+a2*v3,v2=z2+a2*z1+a3*v3;
        z1=2*v1-z1; z2=2*v2-z2;
        return v2;
    }
};
float sat(float x){ return tanhf(x); }
float blep(float p,float inc) {
    if (p<inc){p/=inc;return 2*p-p*p-1;}
    if (p>1-inc){p=(p-1)/inc;return p*p+2*p+1;}
    return 0;
}
struct Osc {
    float p=0;
    void advance(float f){p+=f;p-=floorf(p);}
    float saw(float f) {
        return 2*p-1-blep(p,f);
    }
    float pulse(float f,float duty) {
        float b=p-duty+(p<duty);
        return (p<duty ? 1.f:-1.f)+blep(p,f)-blep(b,f)+1-2*duty;
    }
    float sine() {return sinf(tau*p);}
};
extern "C" void synth(float* dst,int count, int kind,float freq,float gate,float cutoff, float slide,float bend,float attack,float release,int seed){
    uint32_t state=unsigned(seed)*314159u+77u;
    auto rnd=[&](){state=1664525*state+1013904223;return float(state>>8)/16777216;};
    for(int ch=0;ch<2;ch++) {
        const float side=2*ch-1;
        Osc o[9]; Filter f1,f2,f3,dc;
        float phase[9],diff[9];
        for(int k=0;k<9;++k){
            phase[k]=rnd()*tau;
            diff[k]=((k%2?1:-1)*((k+1)/2)*.0013f+(rnd()-.5f)*.0008f);
            o[k].p=rnd();
        }
        if (kind==1||kind==6||kind==9) o[0].p=0;
        if(kind==4||kind==3||kind==7) o[0].p=.5f;
        float drop=kind==3?46.f:kind==4?24.f:kind==1?26.f:kind==7?9.f:kind==6?5.f:3.1f;
        for(int i=0;i<count;i++){
            float t=i/S;
            float fade=std::clamp((t-gate)/release,0.f,1.f);
            float e=std::clamp(t/attack,0.f,1.f);
            float env=e*(1-fade)*(1-fade);
            float filterEnv=expf(-t*drop);
            float w=slide*expf(-t*32.f)+bend*std::clamp(t/(gate+.001f),0.f,1.f);
            if (kind==2||kind==8) w+=.126f*sinf(tau*(5.32f+.08f*side)*t)*std::clamp((t-.12f)*2.5f,0.f,1.f);
            if (kind==3) w+=.27f*expf(-68*t);
            float f=freq*exp2f(w/12.f)/S;
            const float air=rnd()*2-1;
            float v=0;
            if (kind==1||kind==6||kind==9) {
                float a=kind==1?.002f:kind==6?.010f:.005f;
                o[0].advance(f);o[1].advance(f*(1.997f+a*side));o[2].advance(f*(2.001f-a*1.8f*side));
                o[3].advance(f*(3+.002f*side));
                const float mod=kind==6?.5f+.5f*sinf(10.5f*t):filterEnv;
                float saw=o[1].saw(f*2)+o[2].saw(f*2)+.6f*o[3].pulse(f*3,.46f+.09f*sinf(t*8+side));
                float grit=sat((1.35f+2*mod)*saw+.5f*sinf(tau*o[0].p*2+2.8f*mod*o[3].sine()));
                float fc=(kind==6?290+1550*mod:kind==9?190+1500*e+1350*filterEnv:290+1520*filterEnv);
                grit=f1.lp(grit,cutoff*fc,1.15f);
                grit-=f2.lp(grit,110);
                float sub=o[0].sine();
                v=.81f*sub+.16f*sinf(2*tau*o[0].p)+grit*(kind==1?.51f:kind==9?.94f:.86f);
                v=sat(v*1.29f);
            } else if (kind==3) {
                // Hard-panned double-tracked power fifths through a saturating amp and a dark cabinet.
                float guitar=0;
                for(int j=0;j<4;j++) {
                    float ratio=j==0?1:j==1?1.498307f:j==2?2:2.99661f;
                    float inc=f*ratio*(1+side*(j==0?.0015f:.0027f)+diff[j]*.28f);
                    o[j].advance(inc); guitar+=o[j].saw(inc)*(j<2?.82f:.39f);
                }
                guitar=.47f*guitar+.38f*o[0].sine()+.24f*o[1].sine()+air*.28f*expf(-65*t);
                float amp=sat(guitar*(3.7f+1.8f*filterEnv));
                amp-=f1.lp(amp,135,.68f);
                v=f2.lp(amp,(gate>.27f?2950:1050+2400*filterEnv)*cutoff,.86f);
                v=f3.lp(v,4200,.88f);
                v*=gate>.27f?.88f+.12f*filterEnv:.55f+.45f*expf(-13*t);
            } else if(kind==4) {
                o[0].advance(f);o[1].advance(f*1.004f);o[2].advance(f*1.997f);
                float tone=o[0].saw(f)+.69f*o[1].pulse(f,.34f+.07f*side)+.31f*o[2].saw(f*2);
                float fc=cutoff*(480+3700*filterEnv);
                v=f2.lp(f1.lp(tone,fc,1.38f),fc*1.65f,.72f)*(.26f+.74f*expf(-9*t));
                v=sat(v*1.6f);
            } else {
                // Wide string section, a nasal solo saw, staccato brass or a saturated lead.
                float detune=kind==2?.74f:kind==7?.76f:kind==8?1.65f:1.32f;
                int unison=kind==7?4:kind==2?5:8;
                float cloud=0;
                for(int k=0;k<unison;k++) {
                    float drift=.0009f*sinf((2.1f+.41f*k)*t+phase[k]);
                    float inc=f*(1+diff[k]*detune+drift);
                    if(k==unison-1 && (kind==8||kind==2||kind==7)) inc*=2;
                    o[k].advance(inc);
                    cloud+=(k==1 && kind!=5?o[k].pulse(inc,.41f+.08f*sinf(6*t+side)):o[k].saw(inc));
                }
                cloud/=sqrtf(float(unison));
                float fc;
                if(kind==0) {
                    fc=710+660*(.5f+.5f*sinf(2.32f*t+side)) +330*e;
                    cloud*=.92f+.08f*sinf(4.3f*t+side);
                } else if(kind==2) {
                    fc=1570+1150*filterEnv+550*e;
                    cloud=sat(cloud*1.95f+.42f*o[0].sine());
                } else if(kind==5) {
                    fc=2390+820*sinf(2.5f*t+side);
                    cloud+=.043f*air;
                } else if(kind==7) {
                    fc=410+3200*filterEnv*e;
                    cloud=sat(cloud*2.1f)*(.46f+.54f*expf(-6*t));
                } else {
                    fc=2500+1250*filterEnv+430*sinf(7*t);
                    cloud=sat(cloud*1.55f+.35f*o[0].sine());
                }
                v=f1.lp(cloud,fc*cutoff,kind==7?1.05f:.82f);
                v=f2.lp(v,fc*cutoff*1.85f,.8f);
                v-=f3.lp(v,kind==0?148:kind==5?235:106,.68f);
            }
            v-=dc.lp(v,24,.71f);
            dst[2*i+ch]=v*env;
        }
    }
}
