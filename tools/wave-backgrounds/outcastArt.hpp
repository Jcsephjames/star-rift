#pragma once
#include "flyby.hpp"
#include <initializer_list>

namespace outcastArt {
namespace detail {
using flyby::detail::tone;
constexpr Color iron{53,53,66,255}, graphite{29,27,38,255}, seam{17,16,24,255};
constexpr Color steel{95,94,103,255}, brass{191,116,65,255}, ember{255,161,60,255};
constexpr Color wine{96,31,46,255}, rust{145,43,56,255}, red{204,52,69,255};
constexpr Color coral{242,76,87,255}, bone{236,211,172,255}, tan{169,134,108,255};
constexpr Color glass{45,208,222,255}, mint{197,255,244,255};

struct Point { int x, y; };
struct SalvageYard : flyby::detail::Yard {
    // Polygon coordinates are measured outwards from the keel, like Yard::plate.
    void panel(Color paint, std::initializer_list<Point> shape) {
        // All plates have one continuous span on each scan line.
        int top=art.height, bottom=-art.height;
        Point prior=*(shape.end()-1);
        for (Point p : shape) {
            top=std::min(top,p.y);
            bottom=std::max(bottom,p.y);
            // Join the span ends explicitly at the needle-thin wingtips.
            line(prior.x,prior.y,p.x,p.y,paint);
            prior=p;
        }
        for (int y=top; y<=bottom; ++y) {
            int left=art.width, right=0;
            Point a=*(shape.end()-1);
            for (Point b : shape) {
                if (y>=std::min(a.y,b.y) && y<=std::max(a.y,b.y) && b.y!=a.y) {
                    int x=a.x+(y-a.y)*(b.x-a.x)/(b.y-a.y);
                    left=std::min(left,x);
                    right=std::max(right,x);
                }
                a=b;
            }
            box(left,y,right-left+1,1,paint);
        }
    }
    void line(int x, int y, int u, int v, Color c) {
        ImageDrawLine(&art,x,art.height/2+side*y,u,art.height/2+side*v,c);
    }
    void bearing(int x, int y, int r) {
        disc(x,y,r+2,seam);
        disc(x,y,r+1,steel);
        disc(x,y,r,iron);
        disc(x,y,r-2,graphite);
        disc(x,y,r-3,brass);
        disc(x,y,r-5,seam);
        disc(x,y,2,tan);
        for (int i : {-1,1}) box(x+i*r-1,y,2,1,bone);
    }
    void motor(int x, int y, int r) {
        plate(x-2,y-r-3,40,2*r+7,graphite,4);
        plate(x,y-r-2,37,2*r+5,steel,3);
        box(x,y-r+1,2,2*r-1,ember);
        box(x+1,y-r+3,1,2*r-5,bone);
        for (int i=4; i<34; i+=5) {
            box(x+i,y-r-1,4,2*r+3,graphite);
            box(x+i,y-r,3,2*r+1,iron);
            box(x+i,y-r+2,2,3,steel);
        }
        for (int i : {7,22}) {
            plate(x+i,y-r-3,5,2*r+7,brass,1);
            box(x+i+3,y-r,1,2*r+1,bone);
        }
    }
    void hook() {
        const int light=side<0 ? 5 : -19;
        // The Jackdaw's blades curve in towards the nose. A narrow air gap
        // separates the extended teeth from the twin harpoon guns.
        panel(seam,{{198,26},{272,36},{333,31},{380,18},{413,7},{385,31},
                    {329,52},{234,59},{181,52}});
        panel(tone(iron,light),{{198,29},{259,37},{328,33},{373,22},{409,10},
                                {374,32},{324,50},{231,56},{177,50}});
        panel(tone(wine,light),{{211,44},{294,39},{349,32},{393,17},{360,36},
                                {323,51},{237,56}});
        panel(tone(red,light),{{246,41},{319,36},{346,32},{321,49},{262,53}});
        panel(tone(coral,light),{{260,41},{323,35},{335,34},{301,42},{255,45}});
        panel(tone(tan,light),{{339,32},{407,11},{380,31},{325,49}});
        panel(tone(bone,light),{{344,32},{407,11},{377,26},{333,41}});
        line(345,32,405,11,tone(bone,16+light));
        line(369,28,359,39,rust);
        line(365,31,356,40,rust);
        line(345,33,334,45,tan);
        line(345,34,342,38,iron);
        for (int x : {264,268,272}) stripe(x,43,7,2,wine);
        line(286,40,274,51,wine);
        for (int i=0;i<10;++i) box(279+i*4,49-i/3,2,1,i%4==1 ? glass : wine);
        windows(240,55,32,ember);
        for (int x : {294,301,308}) stripe(x,40,7,3,bone);
    }
    void sail() {
        const int light=side<0 ? 7 : -16;
        Color enamel=side<0 ? tone(bone,-16) : tone(red,light);
        // Swept, overlapping vanes with a broken trailing edge. One was
        // replaced with a salvaged ivory panel, just like the Shrike.
        panel(seam,{{4,81},{65,60},{115,34},{194,23},{268,49},
                    {186,67},{106,78},{73,78}});
        panel(tone(wine,light),{{8,80},{85,54},{135,32},{205,32},{254,50},
                               {180,65},{110,76}});
        panel(tone(rust,light),{{45,74},{112,43},{181,34},{208,46},{154,66}});
        panel(enamel,{{15,79},{100,53},{157,41},{192,54},{142,67},{75,76}});
        panel(tone(iron,light),{{45,73},{100,53},{157,40},{119,54}});
        panel(tone(coral,light),{{5,80},{66,59},{111,39},{140,39},{96,56}});
        line(11,78,72,57,tone(bone,light));
        line(73,57,116,39,tone(bone,light));
        line(84,74,37,77,side<0 ? rust : coral);
        line(77,62,64,75,side<0 ? tan : wine);
        line(124,53,111,71,side<0 ? tan : wine);
        line(74,68,81,65,side<0 ? tan : wine);
        line(60,72,45,76,side<0 ? tan : wine);
        for (int x : {81,85,122,126}) {
            int y=x<100 ? 68 : 60;
            box(x,y,2,2,side<0 ? tan : wine);
            box(x,y,1,1,side<0 ? bone : coral);
        }
        for (int i=0;i<3;++i) {
            int x=99+i*10, y=58-i*2;
            panel(side<0 ? rust : bone,{{x,y},{x+5,y-1},{x-6,y+12},{x-9,y+12}});
        }
        for (int i=0; i<12; ++i) box(127+i*4,67-i,2,1,i%4==0 ? glass : graphite);
        panel(tone(iron,light),{{122,56},{161,34},{241,39},{208,52},{142,65}});
        panel(tone(red,light),{{130,56},{171,36},{218,43},{177,55},{145,61}});
        line(131,56,174,36,coral);
        for (int i=0;i<5;++i) {
            int x=146+6*i, y=54-2*i;
            line(x,y,x+8,y-5,wine);
            line(x,y+1,x+8,y-4,coral);
        }
        for (int i=0; i<6; ++i) box(175+i*5,44-i/3,3,1,side<0 ? tan : wine);
        // Lift bays set diagonally along the outer edge of the wing.
        for (int i=0; i<4; ++i) {
            int x=151+i*19, y=58-i*4;
            panel(seam,{{x,y},{x+16,y-3},{x+8,y+5},{x-8,y+8}});
            line(x-4,y+6,x+8,y+4,steel);
            line(x,y+1,x+8,y,brass);
            box(x,y+3,2,1,glass);
            box(x+4,y+2,2,1,glass);
        }
        bearing(226,44,10);
    }
    void flank() {
        const int light=side<0 ? 6 : -15;
        panel(graphite,{{23,0},{53,29},{92,48},{171,51},{261,42},{314,15},{367,0}});
        hook();
        // Girders, recessed slats and two staggered banks of engines.
        plate(59,12,151,33,tone(iron,light),7);
        for (int i=0; i<16; ++i) {
            int x=72+8*i;
            box(x,25,5,17,graphite);
            box(x,27,1,15,steel);
            box(x+1,30,3,2,brass);
        }
        motor(66,42,6);
        plate(91,31,84,21,tone(rust,light),4);
        plate(97,33,61,17,tone(red,light),4);
        vent(103,36,27,10);
        windows(136,36,22,ember);
        sail();
        motor(35,21,7);
        plate(61,8,105,24,tone(iron,light),5);
        plate(66,10,56,21,tone(red,light),4);
        plate(72,11,40,18,side<0 ? rust : tan,3);
        vent(76,14,23,11);
        for (int i : {101,105}) box(i,15,2,10,side<0 ? bone : rust);
        windows(115,29,30,glass);
        plate(112,12,65,15,tone(rust,light),4);
        for (int i=0;i<3;++i) {
            int x=118+i*18;
            plate(x,14,16,11,tone(red,light+random(19)),2);
            box(x+3,21,6,1,wine);
            box(x+11,16,2,1,tan);
        }
        plate(148,26,75,13,tone(steel,light),4);
        windows(154,32,59,ember);
        for (int x : {152,173,194}) box(x,36,10,1,iron);
        // Twin harpoons sit on free-turning brass pivots.
        plate(184,12,94,23,graphite,5);
        plate(194,14,71,19,tone(iron,light),4);
        vent(200,17,27,13);
        plate(234,18,49,13,tone(steel,light),3);
        box(269,20,57,7,seam);
        box(277,21,48,4,steel);
        box(283,23,41,2,iron);
        for (int x : {281,288,313}) box(x,20,3,7,brass);
        plate(318,20,12,7,iron,1);
        box(322,21,8,1,steel);
        box(328,22,2,3,ember);
        plate(248,15,33,17,tone(rust,light),4);
        plate(257,17,17,12,tone(coral,light),2);
        box(260,19,10,2,wine);
        box(261,20,8,1,steel);
        box(260,26,8,1,wine);
        bearing(247,23,10);
        windows(208,39,22,glass);
    }
    void flagship() {
        for (int s : {-1,1}) { side=s; flank(); }
        side=1;
        motor(11,0,9);
        plate(43,-14,142,29,graphite,6);
        plate(46,-11,94,23,iron,6);
        vent(51,-7,32,15);
        for (int i : {-1,1}) box(53,9*i,54,1,brass);
        plate(86,-8,48,17,rust,3);
        plate(92,-7,34,15,red,3);
        for (int i : {101,109,117}) stripe(i,-5,11,4,bone);
        // Inset glass bridge and the armoured dorsal blade.
        for (int s : {-1,1}) {
            side=s;
            int light=s<0 ? 8 : -21;
            panel(graphite,{{123,0},{141,17},{192,20},{251,13},{277,18},
                            {324,14},{383,0}});
            panel(tone(red,light),{{128,0},{146,14},{185,17},{239,10},{252,0}});
            panel(tone(iron,light),{{149,0},{185,11},{214,13},{287,17},{318,12},{365,0}});
            panel(tone(bone,light),{{207,0},{231,8},{289,13},{322,10},{375,0}});
            panel(tone(tan,light),{{232,0},{286,8},{323,6},{360,0}});
            panel(tone(red,light),{{285,0},{314,6},{329,6},{375,0}});
            line(297,11,314,9,red);
            line(335,5,348,3,coral);
            line(268,11,260,1,graphite);
            line(257,9,249,1,graphite);
            line(275,8,285,9,tone(bone,light));
            for (int i=0;i<4;++i) box(279+6*i,5,4,1,tone(iron,light));
            for (int x : {294,299,304}) box(x,9,2,1,tone(tan,light));
            plate(169,10,26,5,wine,1);
            windows(173,12,20,bone);
        }
        side=1;
        plate(132,-12,52,25,graphite,7);
        plate(138,-9,38,19,iron,6);
        vent(144,-6,19,13);
        panel(seam,{{164,-7},{189,-11},{222,-5},{229,0},{218,5},{181,10},{164,6}});
        panel(glass,{{169,-5},{189,-8},{218,-3},{224,0},{216,3},{184,7},{169,4}});
        panel({25,116,148,255},{{169,1},{214,0},{220,0},{205,4},{180,6}});
        line(174,-5,189,-7,mint);
        line(188,-7,209,-4,mint);
        for (int x : {177,192,206}) box(x,-8+(x-177)/8,2,15-(x-177)/5,graphite);
        for (int x=173;x<=215;x+=5) box(x,-3,1,7,iron);
        plate(164,-1,47,3,graphite,1);
        box(169,0,29,1,steel);
        box(183,-1,8,2,tan);
        box(231,-1,77,3,graphite);
        for (int x=236; x<303; x+=8) box(x,0,3,1,x%3 ? brass : glass);
    }
    void cutter() {
        for (int s : {-1,1}) {
            side=s;
            int light=s<0 ? 6 : -17;
            panel(seam,{{3,24},{31,9},{29,0},{98,0},{75,10},{49,18}});
            panel(tone(rust,light),{{4,24},{44,5},{76,6},{48,16}});
            panel(s<0 ? bone : coral,{{8,23},{42,7},{59,10},{34,19}});
            panel(tone(iron,light),{{13,21},{43,5},{51,7},{30,13}});
            for (int i=0;i<3;++i) line(29+i*4,15-i,24+i*4,20-i,s<0 ? rust : bone);
            panel(graphite,{{43,9},{81,10},{114,2},{94,12},{59,16}});
            panel(tone(red,light),{{52,10},{89,10},{106,5},{85,13},{62,15}});
            panel(tone(bone,light),{{87,10},{113,3},{96,10},{84,13}});
            line(73,11,82,11,ember);
            plate(4,1,34,11,iron,2);
            box(5,4,2,5,ember);
            vent(10,3,11,7);
            box(8,2,2,9,brass);
            plate(22,1,29,10,tone(red,light),2);
            windows(27,6,14,ember);
            box(24,3,10,1,coral);
            box(24,8,5,1,wine);
            for (int x : {44,47}) box(x,8,1,3,tan);
            disc(53,9,4,seam);
            disc(53,9,3,steel);
            disc(53,9,2,brass);
            box(53,9,1,1,seam);
            box(64,5,31,2,iron);
            box(74,5,16,1,steel);
            box(93,5,2,2,ember);
            panel(tone(bone,light),{{32,0},{52,6},{76,4},{106,0}});
            panel(tone(red,light),{{63,0},{79,3},{105,0}});
            line(70,1,73,4,rust);
        }
        side=1;
        plate(15,-2,34,5,graphite,1);
        vent(22,-1,13,3);
        plate(38,-3,17,7,rust,1);
        plate(45,-3,17,7,graphite,2);
        plate(47,-2,12,5,glass,1);
        box(50,-2,5,1,mint);
        box(54,-2,1,5,iron);
    }
};
} // namespace detail

inline Image carrier() {
    detail::SalvageYard yard{{GenImageColor(416,169,BLANK)}};
    yard.flagship();
    return yard.art;
}
inline Image escort() {
    detail::SalvageYard yard{{GenImageColor(116,51,BLANK)}};
    yard.cutter();
    return yard.art;
}
} // namespace outcastArt
