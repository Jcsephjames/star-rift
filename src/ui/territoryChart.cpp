#include "territoryChart.hpp"
#include "campaignStyle.hpp"
#include <array>
#include <cstdint>
#include <cmath>
#include <vector>

namespace campaign {
namespace {
constexpr int width = 856, top = 75, height = 538-top;
constexpr Color sea{7,19,29,255}, shadow{5,14,20,255};
Texture2D chartTexture{};
using Point=ChartPoint;
constexpr auto& centres=regionCentres;
static_assert(std::size(centres)==regionCount);
constexpr Point coast[] = {
    {30,178},{82,154},{95,126},{70,108},{119,91},{103,67},{146,62},
    {160,40},{192,35},{213,15},{249,28},{279,49},{310,30},{300,60},
    {358,65},{371,45},{426,34},{457,53},{499,38},{488,73},{534,65},
    {567,36},{611,35},{637,13},{677,31},{709,71},{761,72},{723,121},
    {778,112},{801,148},{836,161},{807,190},{830,236},{793,270},
    {751,279},{787,306},{731,340},{736,375},{687,410},{649,392},
    {597,427},{562,424},{526,386},{501,399},{483,384},{461,424},
    {388,444},{360,419},{296,424},{328,383},{274,380},{239,406},
    {189,428},{164,398},{123,412},{90,371},{119,328},{90,296},
    {34,317},{60,272},{20,251},{52,217},{21,209}
};

// Deterministic value noise. Coarse displacement bends the frontiers and
// finer scales roughen the coast, without any frame-to-frame motion.
float noise(float x, float y) {
    auto sample=[](unsigned x, unsigned y) {
        unsigned n=x*73856093u ^ y*19349663u;
        n=(n ^ (n>>16))*0x7feb352du;
        n=(n ^ (n>>15))*0x846ca68bu;
        return float(n>>8)/8388608.f-1.f;
    };
    const int i=int(std::floor(x)), j=int(std::floor(y));
    x-=i; y-=j;
    x*=x*(3-2*x); y*=y*(3-2*y);
    return (1-y)*((1-x)*sample(i,j)+x*sample(i+1,j))
              +y*((1-x)*sample(i,j+1)+x*sample(i+1,j+1));
}

float warp(float x,float y) {
    return 27*noise(x/77,y/77)+11*noise(x/30,y/30)+5*noise(x/12,y/12)+2*noise(x/4,y/4);
}

const FactionStyle& identity(const Profile& p, Side side) {
    return styleFor(p.factionFor(side));
}

Color sideColour(const Profile& p, Side side) {
    return side==Side::Neutral ? Color{135,166,189,255} : identity(p,side).accent;
}

Color territoryColour(const Profile& p, Side owner, bool surveyed) {
    // The regional majority is public even outside survey range.
    const Color tint=sideColour(p,owner);
    return surveyed ? tint : ColorLerp({56,71,91,255},tint,owner==Side::Neutral ? 0.f : .55f);
}

struct Cell {
    int8_t region=-1;
    uint8_t edge=255, light=0, area=0, influence=0;
};
using Sites = std::array<Point,areasPerRegion>;
using Patches = std::array<Color,areasPerRegion>;

// Only the rectangle around a capture changes during the sweep. Cache the
// terrain colours at both ends so even a skipped animation settles cleanly.
struct Sweep {
    struct Pixel { int index; float distance; Color before, after; };
    std::vector<Pixel> pixels;
    std::vector<Color> tile;
    Target target;
    Side previousSite=Side::Neutral, previousOwner=Side::Neutral;
    Color accent{};
    int left=width, right=0, first=height, last=0;
    float radius=0;
    void capture(int x, int y, Point origin, Color before, Color after);
    void prepare(const std::vector<Color>& terrain);
    void draw(float progress);
};

struct Chart {
    std::vector<Cell> cells = std::vector<Cell>(width*height);
    std::array<Sites,regionCount> sites{};
    std::array<Color,regionCount> colours{};
    std::array<Patches,regionCount> patches{};
    Sweep sweep;
    int selection=-1;

    Chart();
    void placeSites(int region);
    void paint(const Profile& profile, int selected, const TurnResult* turn, float progress);
};

Chart::Chart() {
    // Scan the outline once. A single displaced coordinate then decides
    // both which side of the coast a pixel lies on and who borders it.
    std::vector<bool> land(width*height);
    for (int y=0; y<height; ++y) {
        std::vector<int> intersections;
        Point a=coast[std::size(coast)-1];
        for (Point b : coast) {
            if ((a.y>y)!=(b.y>y)) intersections.push_back(a.x+(y-a.y)*(b.x-a.x)/(b.y-a.y));
            a=b;
        }
        std::sort(intersections.begin(),intersections.end());
        for (int k=1;k<int(intersections.size());k+=2)
            std::fill(land.begin()+y*width+intersections[k-1],land.begin()+y*width+intersections[k],true);
    }
    for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
        auto& cell=cells[y*width+x];
        // Taper the displacement at the margins so headlands never get
        // squared off by the frame.
        const float u=x+warp(x,y)*std::min(1.f,std::min(x,width-1-x)/80.f);
        const float v=y+warp(y+431,x+71)*std::min(1.f,std::min(y,height-1-y)/80.f);
        if (!land[int(v)*width+int(u)]) continue;
        float best=1e6f;
        for (int r=0;r<regionCount;++r) {
            const float dx=u-centres[r].x, dy=v-centres[r].y;
            const float d=dx*dx+dy*dy*1.25f;
            if (d<best) { cell.region=r; best=d; }
        }
        // Fine grain, shaded ridges and engraved elevation contours.
        const float h=2.3f*noise(u/64,v/57)+noise(u/25,v/22)+.4f*noise(u/11,v/9);
        const float relief=std::abs(h-std::round(h));
        const float line=relief<.045f ? 20.f : 0.f;
        const float grain=12*noise(x,y);
        cell.light=uint8_t(101+12*h+grain+line);
    }
    // Distance to the nearest border, on both land and sea. Use the same
    // field for coastal depth, border highlights and keeping sites inland.
    for (int direction : {1,-1}) {
        for (int i=direction>0 ? 0 : width*height-1; i>=0 && i<width*height; i+=direction) {
            auto& here=cells[i];
            for (int step : {1,width}) {
                const int j=i-direction*step;
                if (j<0 || j>=width*height) continue;
                const auto& other=cells[j];
                here.edge=here.region!=other.region ? 0 : std::min<int>(here.edge,other.edge+1);
            }
        }
    }
    for (int i=0;i<regionCount;++i) placeSites(i);
    // Each point on land belongs to the nearest site. Taper the permanent
    // wash towards neighbouring sites, keeping text and borders legible.
    for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
        auto& cell=cells[y*width+x];
        if (cell.region<0) continue;
        int nearest=width*width, second=nearest;
        for (int a=0;a<areasPerRegion;++a) {
            const auto point=sites[cell.region][a];
            const int dx=x-point.x, dy=y-point.y, d=dx*dx+dy*dy;
            if (d<nearest) { second=nearest; nearest=d; cell.area=a; }
            else second=std::min(second,d);
        }
        const float d=std::sqrt(float(nearest));
        const float gap=std::sqrt(float(second))-d;
        cell.influence=uint8_t(255*std::clamp(std::min(1-d/44,gap/15),0.f,1.f));
    }
}

void Chart::placeSites(int region) {
    // Disperse the ten sites through the available land, leaving space
    // in the middle for the name and the current controlling faction.
    const auto c=centres[region];
    auto& marks=sites[region];
    for (int a=0;a<areasPerRegion;++a) {
        int best=-1;
        for (int y=2;y<height;y+=4) for (int x=2;x<width;x+=4) {
            const auto cell=cells[y*width+x];
            if (cell.region!=region || cell.edge<13) continue;
            const int dx=std::max(0,std::abs(x-c.x)-61);
            const int dy=std::max(0,std::abs(y-c.y)-36);
            int score=std::min(4*cell.edge*cell.edge, 3*(dx*dx+dy*dy));
            for (int j=0;j<a;++j) {
                const int u=x-marks[j].x, v=y-marks[j].y;
                score=std::min(score,u*u+v*v);
            }
            if (score>best) { best=score; marks[a]={x,y}; }
        }
    }
    std::sort(marks.begin(),marks.end(),[](Point a, Point b) {
        return a.y/30==b.y/30 ? a.x<b.x : a.y<b.y;
    });
}

void Sweep::capture(int x, int y, Point origin, Color before, Color after) {
    left=std::min(left,x); right=std::max(right,x);
    first=std::min(first,y); last=std::max(last,y);
    const float d=std::hypot(float(x-origin.x),float(y-origin.y));
    pixels.push_back({y*width+x,d,before,after});
    radius=std::max(radius,d);
}

void Sweep::prepare(const std::vector<Color>& terrain) {
    const int stride=right-left+1;
    tile.resize(stride*(last-first+1));
    for (int y=first;y<=last;++y)
        std::copy_n(terrain.begin()+y*width+left,stride,tile.begin()+(y-first)*stride);
    for (auto& pixel : pixels)
        pixel.index=(pixel.index/width-first)*stride+pixel.index%width-left;
}

void Sweep::draw(float progress) {
    const float band=std::clamp(radius*.085f,5.f,16.f);
    const float front=std::clamp(progress,0.f,1.f)*(radius+3*band)-band;
    const Color crest=ColorLerp(accent,paper,.35f);
    for (const auto& pixel : pixels) {
        const float delta=(front-pixel.distance)/band;
        auto& c=tile[pixel.index];
        if (delta<=-1) c=pixel.before;
        else if (progress>=1 || delta>=2) c=pixel.after;
        else {
            // A narrow luminous front trails off into the normal terrain.
            const float t=std::min(1.f,(delta+1)*.5f);
            const float wake=1-std::abs(delta-.5f)/1.5f;
            const float rim=std::max(0.f,1-std::abs(delta)*3);
            c=ColorLerp(pixel.before,pixel.after,t*t*(3-2*t));
            c=ColorLerp(c,accent,.24f*wake);
            c=ColorLerp(c,crest,.51f*rim);
        }
    }
    UpdateTextureRec(chartTexture,{float(left),float(first),float(right-left+1),float(last-first+1)},tile.data());
}

void Chart::paint(const Profile& p, int selected, const TurnResult* turn, float progress) {
    bool dirty=!chartTexture.id || selected!=selection;
    for (int i=0;i<regionCount;++i) {
        const auto& region=p.map.regions[i];
        const bool surveyed=p.charted(i);
        const Color fill=territoryColour(p,region.owner(),surveyed);
        if (ColorToInt(fill)!=ColorToInt(colours[i])) dirty=true;
        colours[i]=fill;
        for (int a=0;a<areasPerRegion;++a) {
            const Side side=region.areas[a];
            const Color patch=surveyed && side!=Side::Neutral ? sideColour(p,side) : BLANK;
            if (ColorToInt(patch)!=ColorToInt(patches[i][a])) dirty=true;
            patches[i][a]=patch;
        }
    }

    Target target{};
    bool takeover=false;
    if (turn && turn->target.valid() && progress<1) {
        const auto site=turn->target;
        const auto& region=p.map.regions[site.region];
        takeover=turn->previousOwner!=region.owner();
        if (turn->previousSite!=region.areas[site.area] && (takeover || p.charted(site.region)))
            target=site;
    }
    if (!dirty && !target.valid()) {
        if (sweep.target.valid()) { sweep.draw(1); sweep={}; }
        return;
    }
    if (!dirty && sweep.target.matches(target.region,target.area) &&
        sweep.previousOwner==turn->previousOwner && sweep.previousSite==turn->previousSite) {
        sweep.draw(progress);
        return;
    }

    sweep={};
    Point origin{};
    Color oldFill{}, oldPatch{};
    if (target.valid()) {
        const bool surveyed=p.charted(target.region);
        const auto& region=p.map.regions[target.region];
        sweep.target=target;
        sweep.previousOwner=turn->previousOwner;
        sweep.previousSite=turn->previousSite;
        // Never reveal a locked site's position, even when the majority
        // changes. Its public tint spreads from the region's centre.
        origin=surveyed ? sites[target.region][target.area] : centres[target.region];
        sweep.accent=surveyed ? sideColour(p,region.areas[target.area]) : colours[target.region];
        oldFill=territoryColour(p,turn->previousOwner,surveyed);
        if (surveyed && turn->previousSite!=Side::Neutral) oldPatch=sideColour(p,turn->previousSite);
    }
    selection=selected;
    std::vector<Color> pixels(width*height);
    for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
        const auto cell=cells[y*width+x];
        const int r=cell.region, edge=cell.edge;
        auto& colour=pixels[y*width+x];
        if (r<0) {
            const float tide=std::max(0,21-edge)/90.f;
            const bool contour=edge==5 || edge==13;
            const bool grid=(x-16)%52==0 || (y-23)%52==0;
            colour=ColorLerp(sea,{66,113,134,255},tide+(contour?.18f:0)+(grid?.13f:0));
            if (!edge) colour={109,159,177,255};
            continue;
        }
        const bool active=r==selected;
        const auto c=centres[r];
        const float dx=(x-c.x)/70.f, dy=(y-c.y)/26.f;
        const float fade=std::min(1.f,dx*dx+dy*dy);
        const float light=cell.light/430.f+(active?.065f:0)+.012f*(r%3);
        const float rim=std::max(0,13-edge)*(active?.016f:.006f);
        auto shade=[&](Color tint, Color patch) {
            if (active && edge<3) return ColorLerp(tint,paper,.58f);
            if (!edge) return shadow;
            if (edge==1) return ColorLerp(shadow,tint,.56f);
            const Color base=ColorLerp(shadow,tint,light*(.42f+.58f*fade)+rim);
            if (!patch.a) return base;
            return ColorLerp(base,patch,cell.influence/1100.f*(.36f+.64f*fade));
        };
        const Color patch=patches[r][cell.area];
        colour=shade(colours[r],patch);
        if (target.region==r && (takeover || target.area==cell.area)) {
            const Color before=shade(oldFill,target.area==cell.area ? oldPatch : patch);
            sweep.capture(x,y,origin,before,colour);
        }
    }
    if (!chartTexture.id) {
        Image image{pixels.data(),width,height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
        chartTexture=LoadTextureFromImage(image);
        SetTextureFilter(chartTexture,TEXTURE_FILTER_BILINEAR);
    } else UpdateTexture(chartTexture,pixels.data());
    if (target.valid()) {
        sweep.prepare(pixels);
        sweep.draw(progress);
    }
}

Chart& chart() {
    static Chart data;
    return data;
}

void siteMark(Point site, Color colour, bool unclaimed, bool selected) {
    const Vector2 p{float(site.x),float(site.y+top)};
    if (selected) {
        const float pulse=.5f+.5f*std::sin(float(GetTime())*4);
        DrawCircleGradient(site.x,site.y+top,19,Fade(paper,.42f),BLANK);
        DrawPoly(p,4,14+2*pulse,0,shadow);
        DrawPoly(p,4,12+2*pulse,0,paper);
        DrawPoly(p,4,9+2*pulse,0,shadow);
    }
    DrawPoly(p,4,7,0,shadow);
    DrawPoly(p,4,5,0,unclaimed ? Color{171,194,203,255} : colour);
    if (unclaimed) DrawPoly(p,4,2.8f,0,shadow);
}

void compass() {
    constexpr Vector2 origin{797,477};
    constexpr Color silver{106,144,159,255}, shade{46,80,98,255};
    for (int i=0;i<8;++i) {
        const float angle=i*PI/4;
        const Vector2 axis{std::sin(angle),-std::cos(angle)};
        auto point=[&](float radius,float side=0.f) {
            return Vector2{origin.x+axis.x*radius-axis.y*side,origin.y+axis.y*radius+axis.x*side};
        };
        if (i%2) {
            DrawLineEx(point(7),point(16),1.5f,shade);
            continue;
        }
        const auto tip=point(i==0 ? 27 : 21);
        DrawTriangle(origin,tip,point(4,-4),silver);
        DrawTriangle(origin,point(4,4),tip,shade);
    }
    centre("N",797,433,12,silver);
}
}

Vector2 chartPoint(Target site) {
    if (!site.valid()) return {-1,-1};
    const auto p=chart().sites[site.region][site.area];
    return {float(p.x),float(p.y+top)};
}

Vector2 mothershipPoint(const Profile& p, Side side) {
    const int r=p.map.mothership(side);
    if (r<0 || r>=regionCount) return {-1,-1};
    int index=0, count=0;
    for (Side other : {Side::Friendly,Side::Enemy,Side::Outcasts}) {
        if (other==p.map.destroyed || p.map.mothership(other)!=r) continue;
        if (other==side) index=count;
        ++count;
    }
    return {centres[r].x+(index-(count-1)*.5f)*30.f,float(centres[r].y+top+30)};
}

int regionAt(Vector2 mouse) {
    if (mouse.x<0 || mouse.x>=width || mouse.y<top || mouse.y>=top+height) return -1;
    return chart().cells[(int(mouse.y)-top)*width+int(mouse.x)].region;
}

int chartAreaAt(Vector2 mouse, int region) {
    if (region<0 || region>=regionCount || regionAt(mouse)!=region) return -1;
    const auto& marks=chart().sites[region];
    for (int a=0;a<areasPerRegion;++a) {
        const float dx=mouse.x-marks[a].x, dy=mouse.y-top-marks[a].y;
        // Match the diamond, with a few extra pixels for the pointer.
        if (std::abs(dx)+std::abs(dy)<=12) return a;
    }
    return -1;
}

void drawTerritoryChart(const Profile& p, int selected, int area, const TurnResult* reveal, float progress, bool compact) {
    auto& data=chart();
    data.paint(p,selected,reveal,progress);
    DrawTexture(chartTexture,0,top,WHITE);
    compass();
    for (int i=0;i<regionCount;++i) {
        const auto& region=p.map.regions[i];
        const Side owner=region.owner();
        const auto tint=data.colours[i];
        const int x=centres[i].x, y=centres[i].y+top;
        if (!p.charted(i)) {
            const Color c=i==selected ? paper : Color{121,147,167,255};
            DrawRing({float(x),float(y-7)},5,7,180,360,12,c);
            DrawRectangle(x-9,y-8,18,13,c);
            DrawRectangle(x-1,y-5,3,7,shadow);
            if (!compact || i==selected) centre(TextFormat("TIER  %d",p.chartTier(i)),x,y+7,13,c);
            if (owner!=Side::Neutral) centre(identity(p,owner).shortName,x,y-36,14,sideColour(p,owner));
            continue;
        }
        for (int a=0;a<areasPerRegion;++a) {
            const Side side=region.areas[a];
            siteMark(data.sites[i][a],sideColour(p,side),side==Side::Neutral,i==selected && a==area);
        }
        centre(regionNames[i],x+1,y-18,18,shadow);
        centre(regionNames[i],x,y-20,18,paper);
        if (compact && owner==Side::Neutral) continue;
        const char* status=owner==Side::Neutral ?
            (region.count(Side::Neutral)==areasPerRegion ? "UNCLAIMED" : "CONTESTED") :
            TextFormat("%s  %d/10",identity(p,owner).shortName,region.count(owner));
        centre(status,x+1,y+5,13,shadow);
        centre(status,x,y+4,13,owner==Side::Neutral ? Color{165,194,209,255} : tint);
    }
    // Keep flagships visible even when individual sites are outside survey range.
    for (Side side : {Side::Friendly,Side::Enemy,Side::Outcasts}) {
        if (side==p.map.destroyed) continue;
        const auto m=mothershipPoint(p,side);
        const auto tint=sideColour(p,side);
        DrawCircleV(m,12,shadow);
        DrawRing(m,10,11,0,360,24,side==Side::Friendly ? paper : tint);
        const int x=int(m.x), y=int(m.y);
        DrawRectangle(x-2,y-7,4,14,tint);
        for (int d : {-1,1}) {
            DrawRectangle(x+4*d-1,y-3,3,8,tint);
            DrawLineEx({m.x,m.y-4},{m.x+6*d,m.y+3},2,tint);
        }
        DrawRectangle(x-1,y-3,2,5,shadow);
    }
}

void unloadTerritoryChart() {
    if (chartTexture.id) {
        UnloadTexture(chartTexture);
        chartTexture={};
        chart().sweep={};
    }
}
}
