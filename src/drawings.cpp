#include "p2/model.hpp"
#include <manifold/cross_section.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace p2 {
namespace {
using SV = std::string_view;

// Projection coordinates are right, up, toward the observer. For example,
// in the front view the driver's left side is on the right of the page.
V project(V p, View v) {
    switch (v) {
        case View::Side: return {p.x, p.z, -p.y};
        case View::Top:  return {p.x, p.y,  p.z};
        case View::Nose: return {-p.y,p.z, -p.x};
        case View::Tail: return {p.y, p.z,  p.x};
    }
    throw std::logic_error("Unknown drawing view");
}

constexpr auto ink = "#192a33", quiet = "#4d626b", rule = "#b7c5ca",
               gold = "#dd8a10", accent = "#96530c", paper = "#ffffff";
constexpr double scale = 1880. / (410 * 20); // 410 mm image width on A3 at 1:20

std::string number(double x, int decimals=2) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(decimals) << x;
    auto s=out.str();
    if (decimals) {
        while (s.ends_with('0')) s.pop_back();
        if (s.ends_with('.')) s.pop_back();
    }
    return s=="-0" ? "0" : s;
}

// The assembly is resolved in depth before extracting vector boundaries.
// Tint is opaque in the drafting convention. A clear optical cover retains
// the lamp internals but hides parts behind the outside of its housing.
enum Swatch : uint8_t {
    Air, Recess, PaintBase, PaintHigh, PaintLow, Window, Sunroof, Moulding,
    Rubber, Dark, Metal, Polished, Caliper, Blade, Signal, Smoke, Beam,
    AmberLens, LightMetal, Lens, MirrorFace, Lettering, Count
};
constexpr std::array<SV,Count> palette = {
    "none", "#26333b", "#eaf0f2", "#fbfcfc", "#cdd9de", "#aec6cf", "#75939f",
    "#40515a", "#33414a", "#18272f", "#84979f", "#f4f7f7", "#e7a525",
    "#fafdfd", "#d65342", "#76363e", "#304451", "#e9a02a", "#96aab2",
    "#627b89", "#c2d6dd", "#40545f"
};

Swatch paintOf(const Part& p) {
    if (p.group=="Badges") return Lettering;
    if (p.group=="Headlights" || p.group=="Tail lamps") {
        switch(p.mat) {
            case Led: return Blade;
            case Red: return Signal;
            case TintedOptic: case DarkRed: return Smoke;
            case Amber: return AmberLens;
            case Alloy: case Chrome: case Reflect: return LightMetal;
            case Lamp: return Lens;
            default: return Beam;
        }
    }
    switch (p.mat) {
        case Paint:
            if (p.group=="Panels" || p.group=="Body" || p.group=="Handles" ||
                p.group=="Mirrors" || p.group=="SmartZone" ||
                p.group=="Front bumper" || p.group=="Rear bumper") return PaintBase;
            return Recess;
        case Glass: return Window;
        case Sky: return Sunroof;
        case Sill: return Moulding;
        case Tyre: return Rubber;
        case Gold: case Amber: return Caliper;
        case Reflect: return MirrorFace;
        case Brake: case Chrome: case Lamp: return Metal;
        case Alloy: case Led: return Polished;
        case DarkRed: case Red: return Smoke;
        case Black: case Seal: case WheelWell: case Sensor: return Dark;
        default: return Recess;
    }
}

Swatch faceOf(const Part& part, Swatch base, View view, V a, V b, V c) {
    if (base!=PaintBase && !part.tone) return base;
    V n=cross(b-a,c-a);
    double magnitude=length(n);
    if (magnitude==0) return base;
    n=n/magnitude;
    if (part.tone) {
        const auto tint=part.tone((a+b+c)/3.,n);
        // Vertex tones modulate each part's own finish. A full-value tyre
        // sample is black rubber, not a machined spoke. Keep the lettering
        // visible and retain the pressed highlights of the door skin.
        if (part.mat==Tyre) return tint==255 ? Rubber : Dark;
        if (base!=PaintBase || tint<112) return tint>112 ? Polished : Dark;
    }
    // Discrete surface directions keep pressed shoulders readable without
    // adding hand-drawn feature lines or changing the panels themselves.
    if (view==View::Top)
        return n.z>.955 ? PaintHigh : n.z<.68 ? PaintLow : PaintBase;
    return n.z>.32 ? PaintHigh : n.z<-.21 ? PaintLow : PaintBase;
}

struct Projection {
    // Even at a four-millimetre shut line there are several samples across
    // the gap. Allocate one view at a time, including a clear tracing border.
    static constexpr double step=.85;
    View view;
    int w,h;
    P origin;
    std::vector<float> depth;
    struct Sample {
        Swatch tint=Air;
        uint16_t region=0;
        bool operator==(const Sample&) const = default;
    };
    std::vector<Sample> color;
    Projection(View v, const std::pair<V,V>& extent) : view(v) {
        V a=project(extent.first,v), b=project(extent.second,v);
        origin={std::min(a.x,b.x)-3*step,std::max(a.y,b.y)+3*step};
        w=7+int(std::ceil(std::abs(a.x-b.x)/step));
        h=7+int(std::ceil(std::abs(a.y-b.y)/step));
        depth.assign(size_t(w)*h,-std::numeric_limits<float>::infinity());
        color.resize(depth.size());
    }
    V screen(V p) const {
        V q=project(p,view);
        return {(q.x-origin.x)/step-.5,(origin.y-q.y)/step-.5,q.z};
    }
    // Half-open scan lines, evaluated at sample centres. Interpolate the
    // actual view depth in each triangle, never a whole-part sort key.
    void triangle(V a,V b,V c,Sample face,bool cover) {
        if (a.y>b.y) std::swap(a,b);
        if (b.y>c.y) std::swap(b,c);
        if (a.y>b.y) std::swap(a,b);
        int start=int(std::ceil(a.y)), end=int(std::ceil(c.y));
        if (start>=end) return;
        V longEdge=(c-a)/(c.y-a.y);
        auto half=[&](V p,V q,int first,int last) {
            if (first>=last) return;
            V shortEdge=(q-p)/(q.y-p.y);
            for (int y=first; y<last; ++y) {
                V l=a+longEdge*(y-a.y), r=p+shortEdge*(y-p.y);
                if (l.x>r.x) std::swap(l,r);
                int i=int(std::ceil(l.x)),j=int(std::ceil(r.x));
                if (i>=j) continue;
                double dz=(r.z-l.z)/(r.x-l.x), z=l.z+dz*(i-l.x);
                size_t k=size_t(y)*w+i;
                for (; i<j; ++i,++k,z+=dz) {
                    if (float(z)<=depth[k]) continue;
                    depth[k]=float(z);
                    if (!cover || color[k].tint<Blade || color[k].tint>Lens) color[k]=face;
                }
            }
        };
        int middle=int(std::ceil(b.y));
        half(a,b,start,middle);
        half(b,c,middle,end);
    }
    void draw(const Part& part,bool cover,uint16_t region) {
        const auto m=part.solid.GetMeshGL64();
        const auto base=paintOf(part);
        if (base!=PaintBase && base!=Window && base!=Sunroof) region=0;
        auto point=[&](uint64_t i){ return V(&m.vertProperties[i*m.numProp]); };
        for (size_t i=0; i<m.triVerts.size(); i+=3) {
            V a=point(m.triVerts[i]),b=point(m.triVerts[i+1]),c=point(m.triVerts[i+2]);
            V p=screen(a),q=screen(b),r=screen(c);
            if ((q.x-p.x)*(r.y-p.y)>=(r.x-p.x)*(q.y-p.y)) continue;
            triangle(p,q,r,{faceOf(part,base,view,a,b,c),region},cover);
        }
    }
    void resolve(const Model& model) {
        for (bool cover : {false,true}) {
            uint16_t region=0;
            for (const auto& part:model.parts) {
                if ((part.mat==Optic || part.mat==TintedOptic)==cover) draw(part,cover,++region);
            }
        }
        // Suppress isolated one-sample flecks before following the edges.
        // The original depth values and the part sheet are independent.
        std::vector<float>().swap(depth);
        std::vector<Sample> prev(w),row(w);
        for (int y=1;y<h-1;++y) {
            std::copy_n(color.begin()+size_t(y)*w,w,row.begin());
            for (int x=1;x<w-1;++x) {
                size_t k=size_t(y)*w+x;
                auto l=row[x-1],r=row[x+1],u=prev[x],d=color[k+w];
                if (l==r && (l==u || l==d)) color[k]=l;
                else if (u==d && (u==l || u==r)) color[k]=u;
            }
            row.swap(prev);
        }
    }
};

// A directed edge walk with the region on the right. At a four-way vertex
// turn into the current component rather than crossing diagonally. Every
// loop (including holes) has a top edge, so one visited byte is sufficient.
template<class Label,class Emit>
void contours(const Projection& img, Label label, Emit emit) {
    int w=img.w;
    const int f[] = {1,w,-1,-w};
    const int dx[] = {0,1,1,0},dy[] = {0,0,1,1};
    std::vector<uint8_t> visited(img.color.size());
    Poly loop;
    auto at=[&](int k){return label(img.color[k]);};
    for (int i=w; i<w*(img.h-1); ++i) {
        auto id=at(i);
        if (id==0 || id==at(i-w) || visited[i]) continue;
        int k=i,d=0;
        loop.clear();
        double area=0;
        do {
            if (d==0) visited[k]=1;
            int x=k%w+dx[d],y=k/w+dy[d];
            loop.push_back({double(x),double(y)});
            if (d==1) area+=x;
            if (d==3) area-=x;
            const int next=k+f[d], left=(d+3)%4;
            if (at(next)!=id) d=(d+1)%4;
            else if (at(next+f[left])==id) {k=next+f[left]; d=left;}
            else k=next;
        } while (k!=i || d!=0);
        if (std::abs(area)>=10) emit(id,loop);
    }
}

// Reduce the staircase at grazing angles, then simplify to a sub-millimetre
// chord tolerance on the sampled image. The contour stays a closed path.
void pathLoop(std::ostream& out,const Poly& poly) {
    const size_t n=poly.size();
    Poly v;
    v.reserve(n+1);
    for (size_t i=0;i<n;++i)
        v.push_back((poly[(i+n-2)%n]+4.*poly[(i+n-1)%n]+6.*poly[i]
                     +4.*poly[(i+1)%n]+poly[(i+2)%n])/16.);
    v.push_back(v.front());
    std::vector<std::pair<size_t,size_t>> pending{{0,n}};
    bool first=true;
    while (!pending.empty()) {
        auto [a,b]=pending.back();
        pending.pop_back();
        auto ab=v[b]-v[a];
        double length2=dot(ab,ab);
        double worst=.85*.85;
        size_t split=a;
        for (size_t i=a+1;i<b;++i) {
            auto rel=v[i]-v[a];
            auto delta=rel-ab*(length2>0 ? clamp(dot(rel,ab)/length2) : 0.);
            double error=dot(delta,delta);
            if (error>worst) {worst=error; split=i;}
        }
        if (split!=a) {
            pending.emplace_back(split,b);
            pending.emplace_back(a,split);
        } else {
            out<<(first?'M':' ')<<v[a].x<<' '<<v[a].y;
            first=false;
        }
    }
    out<<'Z';
}

void vehicle(std::ostream& out,const Model& model,View view,double x,double y) {
    Projection img(view,model.bounds());
    img.resolve(model);
    const double k=scale*Projection::step;
    const char* name=view==View::Side?"left":view==View::Nose?"front":view==View::Top?"plan":"rear";
    out<<"<g id=\"p2-view-"<<name<<"\" transform=\"translate("<<x+img.origin.x*scale<<' '<<y-img.origin.y*scale
       <<") scale("<<number(k,9)<<")\" fill-rule=\"evenodd\">\n";
    auto layer=[&](auto label,bool outline) {
        std::array<std::ostringstream,Count> paths;
        for (auto& s:paths) {s.imbue(std::locale::classic());s<<std::fixed<<std::setprecision(1);}
        contours(img,[&](Projection::Sample p){return label(p.tint);},[&](Swatch id,const Poly& v){pathLoop(paths[id],v);});
        for (size_t i=1;i<paths.size();++i) {
            auto s=paths[i].str();
            if (s.empty()) continue;
            auto border=outline?ink:palette[i];
            double weight=outline?1.65:.29;
            out<<"<path fill=\""<<palette[i]<<"\" stroke=\""<<border<<"\" stroke-width=\""
               <<weight/k<<"\" d=\""<<s<<"\"/>\n";
        }
    };
    layer([](Swatch s){return s==Air?Air:Recess;},true);
    layer([](Swatch s){return s==Recess?Air:s;},false);
    // A separate pen pass preserves the projected seam when adjacent
    // painted parts touch in projection. Shade changes are left uninked.
    out<<"<path fill=\"none\" stroke=\"#394d57\" stroke-width=\""<<.72/k<<"\" d=\"";
    out<<std::setprecision(1);
    contours(img,[](Projection::Sample p){return p.region;},
             [&](uint16_t,const Poly& loop){pathLoop(out,loop);});
    out<<std::setprecision(3)<<"\"/>\n</g>\n";
}

struct Sheet {
    std::ofstream f;
    explicit Sheet(const fs::path& file, int w,int h,SV title,bool atSize=false):f(file) {
        f.exceptions(std::ios::badbit|std::ios::failbit);
        f.imbue(std::locale::classic());
        const char* unit=atSize?"mm":"";
        f<<std::fixed<<std::setprecision(3)
         <<"<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 "<<w<<' '<<h
         <<"\" width=\""<<w<<unit<<"\" height=\""<<h<<unit<<"\">\n<title>"<<title
         <<"</title>\n<rect width=\"100%\" height=\"100%\" fill=\""<<paper
         <<"\"/>\n<g font-family=\"Helvetica Neue,Arial,sans-serif\" stroke-linecap=\"round\" stroke-linejoin=\"round\">\n";
    }
    void finish() { f<<"</g>\n</svg>\n"; f.close(); }
    void text(double x,double y,SV t,double sz,SV color=ink,SV anchor="start",
              int weight=400,double track=0,bool turn=false,bool halo=false) {
        f<<"<text transform=\"translate("<<x<<' '<<y<<')'<<(turn?" rotate(-90)":"")
         <<"\" font-size=\""<<sz<<"\" font-weight=\""<<weight<<"\" fill=\""<<color
         <<"\" text-anchor=\""<<anchor<<"\" letter-spacing=\""<<track<<"\"";
        if(halo) f<<" paint-order=\"stroke\" stroke=\""<<paper<<"\" stroke-width=\""<<sz*.42<<"\"";
        f<<">";
        for (char c:t) {
            if (c=='&') f<<"&amp;";
            else if (c=='<') f<<"&lt;";
            else if (c=='>') f<<"&gt;";
            else f<<c;
        }
        f<<"</text>\n";
    }
    void line(double x,double y,double u,double v,SV color=rule,double sw=1,SV dash={}) {
        f<<"<path d=\"M"<<x<<' '<<y<<'L'<<u<<' '<<v<<"\" fill=\"none\" stroke=\""<<color
         <<"\" stroke-width=\""<<sw<<"\"";
        if (!dash.empty()) f<<" stroke-dasharray=\""<<dash<<"\"";
        f<<"/>\n";
    }
    void dot(double x,double y,double r,SV fill,SV stroke="none",double sw=1) {
        f<<"<circle cx=\""<<x<<"\" cy=\""<<y<<"\" r=\""<<r<<"\" fill=\""<<fill
         <<"\" stroke=\""<<stroke<<"\" stroke-width=\""<<sw<<"\"/>\n";
    }
    // Witness starts sit clear of the measured edges. Values get a paper
    // halo so the crossing span cannot run through a digit on zoom or print.
    void dimension(bool vertical,double a,double b,double rail,double fromA,double fromB,
                   SV label,double size=19) {
        double s=size/19;
        auto stroke=[&](double l,double m,double r,double n,SV c,double width){
            if (vertical) line(m,l,n,r,c,width*s);
            else line(l,m,r,n,c,width*s);
        };
        for (auto [x,y]:{std::pair(a,fromA),std::pair(b,fromB)}) {
            double dir=rail>y?1:-1;
            if (std::abs(y-rail)>s*3) stroke(x,y+dir*3*s,x,rail+dir*6*s,"#869ba3",.95);
            stroke(x-3.5*s,rail+5*s,x+3.5*s,rail-5*s,accent,1.85);
        }
        double mid=.5*(a+b);
        double gap=size*(.31*label.size()+.35);
        if (gap+5*s<.5*(b-a)) {
            stroke(a,rail,mid-gap,rail,accent,1.22);
            stroke(mid+gap,rail,b,rail,accent,1.22);
        }
        text(vertical?rail+size*.34:mid,vertical?mid:rail+size*.34,label,size,accent,
             "middle",500,.2,vertical,true);
    }
    void tag(double x,double y,SV code,SV name) {
        text(x,y,code,15,accent,"start",700,1);
        line(x+31,y-5,x+52,y-5,gold,2.4);
        text(x+65,y,name,15,quiet,"start",600,1.5);
    }
    void pivot(double x,double y) {
        dot(x,y,5.4,paper,ink,.9);
        dot(x,y,3.4,gold);
        line(x-8,y,x+8,y,ink,.8);
        line(x,y-8,x,y+8,ink,.8);
    }
};


// Locate the ends of witness lines on the actual extremal vertices. The
// numerical dimensions themselves still come from Car, never this search.
double support(const Model& model, int axis, double target, int other,
               bool maximum, bool mirrors=false) {
    double best=maximum?-1e9:1e9;
    for (const Part& p:model.parts) {
        // Match the body-only limits in measure(), including trim and flares.
        if (p.op==Print::Wheel || p.group=="Brakes" || (p.group=="Mirrors")!=mirrors) continue;
        if (std::abs(low(p.solid)[axis]-target)>.02 &&
            std::abs(high(p.solid)[axis]-target)>.02) continue;
        auto m=p.solid.GetMeshGL64();
        for (size_t i=0;i<m.vertProperties.size();i+=m.numProp) {
            if (std::abs(m.vertProperties[i+axis]-target)>.02) continue;
            double q=m.vertProperties[i+other];
            best=maximum?std::max(best,q):std::min(best,q);
        }
    }
    if (std::abs(best)>1e8) throw std::runtime_error("No drawing reference at "+number(target)+" mm");
    return best;
}

void scaleBar(Sheet& page,double x,double y,double width,double label) {
    for (int i=0;i<4;++i) {
        double a=x+i*width*.25,b=a+width*.25;
        page.f<<"<rect x=\""<<a<<"\" y=\""<<y<<"\" width=\""<<b-a
              <<"\" height=\""<<.55*label<<"\" fill=\""<<(i%2?paper:ink)
              <<"\" stroke=\""<<ink<<"\" stroke-width=\""<<label/19<<"\"/>\n";
    }
    page.text(x,y-.68*label,"0",label,quiet,"middle",500);
    page.text(x+width*.5,y-.68*label,"500",label,quiet,"middle",500);
    page.text(x+width,y-.68*label,"1000 mm",label,quiet,"end",500);
}

void wheelData(Sheet& page,const Setup& setup) {
    const std::array<double,9> x={62,264,476,647,820,1006,1222,1440,1626};
    const std::array<SV,9> titles={"AXLE","RIM  /  IN","TYRE","ET","TRACK","DISC REF  /  Ø × T",
                                    "X STATION","|Y| FACE †","CLEARANCE *"};
    page.line(62,1096,1818,1096,ink,1.25);
    for(size_t i=0;i<titles.size();++i) page.text(x[i],1124,titles[i],14,quiet,"start",600,1.25);
    for(auto a:{setup.front,setup.rear}) {
        auto w=a.wheel;
        const std::array<std::string,9> row={
            a.isFront?"Front":"Rear",
            number(w.inches)+" × "+number(w.widthInches),
            number(w.section)+"/"+number(w.aspect)+" R"+number(w.inches),
            number(w.et), number(2*a.center()), number(a.disc())+" × "+number(a.thick()),
            number(a.x()),number(a.face()),number(a.isFront?Car::clearanceF:Car::clearanceR)
        };
        for (size_t i=0;i<x.size();++i) {
            double font=(i==2 && row[i].size()>15)?15:19;
            page.text(x[i],a.isFront?1157:1191,row[i],font,ink,"start",i?400:600);
        }
    }
    page.line(62,1170,1818,1170,"#dbe3e5");
    page.line(62,1206,1818,1206,ink,1.25);
    page.text(62,1234,"*  Performance at curb weight plus one occupant. Height includes antenna.  †  Mounting planes inferred. Hub Z "+number(Car::centerZ)+" estimated.",16,quiet);
    page.text(62,1260,setup.isStock()?"Factory wheel dimensions. Body surfaces, wheel faces and brake shapes are reconstructed. Verify all local interfaces on the car.":
              "Wheel study only. Track uses the selected ET at fixed hub planes. Body dimensions and clearances remain factory references. Fit unverified.",16,quiet);
    page.text(1818,1234,setup.isStock()?"US  ·  LHD  /  STOCK":"US  ·  LHD  /  STUDY",14,accent,"end",600,1.55);
    page.text(1818,1260,setup.id,17,ink,"end",500);
}

void elevations(const fs::path& file,const Model& model,const Setup& setup) {
    Sheet page(file,1880,1280,"Polestar 2 · MY24 · Nominal dimensions and reconstructed orthographic views");
    page.line(63,32,101,32,gold,4);
    page.text(119,37,"VEHICLE REFERENCE    /    MY 2024",15,quiet,"start",600,1.9);
    page.text(60,91,"Polestar 2",50,ink,"start",500,-1.9);
    page.text(327,88,"Long range Dual motor",25,ink,"start",500);
    page.text(614,88,"Pilot   +   Plus   +   Performance",22,quiet);
    page.text(1818,37,"P2     /     01",16,quiet,"end",600,1.5);
    page.text(1110,37,"1:20 at 410 mm image width",15,quiet,"start",500,.25);
    scaleBar(page,1110,78,1000*scale,15);
    page.text(1818,88,"Nominal dimensions    /    mm",21,accent,"end",500);
    page.line(62,113,1818,113,ink,1.4);
    const double left=87, end=left+scale*Car::length, ground=508,
                 front=left+scale*Car::front,rear=left+scale*Car::rear,
                 height=ground-scale*Car::height, width=Car::width*scale*.5,
                 center=1560,mid=853,tailGround=1012,mirrors=Car::span*scale*.5;
    page.tag(62,153,"A","LEFT ELEVATION");
    page.tag(1304,153,"B","FRONT ELEVATION");
    page.tag(62,625,"C","PLAN");
    page.text(642,625,"+X  aft     /     +Y  right     /     +Z  up",16,quiet,"start",500,.4);
    page.tag(1304,625,"D","REAR ELEVATION");
    page.line(62,602,1818,602);
    vehicle(page.f,model,View::Side,left,ground);
    page.line(left-16,ground,end+69,ground,quiet,1.15);
    for (double x:{front,rear}) {
        double z=ground-scale*Car::centerZ;
        page.line(x,z-15,x,ground+5,paper,2.6,"8 3 2 3");
        page.line(x,z-15,x,ground+5,accent,1,"8 3 2 3");
        page.pivot(x,z);
    }
    const double noseZ=support(model,0,0,2,false);
    const double tailZ=support(model,0,Car::length,2,false);
    const double antennaX=support(model,2,Car::height,0,true);
    double first=support(model,1,Car::span*.5,2,false,true);
    double second=support(model,1,-Car::span*.5,2,false,true);
    page.dimension(false,left,front,542,ground-scale*noseZ,ground,number(Car::front));
    page.dimension(false,front,rear,542,ground,ground,number(Car::base));
    page.dimension(false,rear,end,542,ground,ground-scale*tailZ,number(Car::tail));
    page.dimension(false,left,end,579,545,545,number(Car::length));
    page.dimension(true,height,ground,1212,left+antennaX*scale,end+40,number(Car::height)+" *");
    auto endView=[&](View view,double g,Axle a){
        vehicle(page.f,model,view,center,g);
        page.line(center-249,g,center+249,g,quiet,1.15);
        double t=scale*a.center();
        page.dimension(false,center-t,center+t,g+34,g-21,g-21,"Track  "+number(2*a.center()));
    };
    endView(View::Nose,ground,setup.front);
    endView(View::Tail,tailGround,setup.rear);
    page.dimension(false,center-mirrors,center+mirrors,579,ground-first*scale,ground-second*scale,
                   "Mirrors  "+number(Car::span));
    vehicle(page.f,model,View::Top,left,mid);
    page.line(left-15,mid,end+14,mid,quiet,.95,"16 5 3 5");
    for(auto a:{setup.front,setup.rear}){
        double x=left+scale*a.x(), off=scale*a.center();
        page.line(x,mid-off,x,mid+off,paper,2.3,"10 4 2 4");
        page.line(x,mid-off,x,mid+off,accent,1.2,"10 4 2 4");
        for(double s:{-1.,1.}) page.pivot(x,mid+s*off);
    }
    double r=support(model,1,Car::width*.5,0,true);
    double l=support(model,1,-Car::width*.5,0,true);
    page.dimension(true,mid-width,mid+width,1212,left+scale*r,left+scale*l,"Body  "+number(Car::width));
    wheelData(page,setup);
    page.finish();
}

// Full-size closure study. The detached outlines and section paths below
// come directly from the solids, independently of the small-view sampler.
// All groups use translation alone. One SVG unit here is one model mm.
struct Extents {
    P lo{1e9},hi{-1e9};
    P left{},right{},top{},bottom{};
    explicit Extents(const std::vector<Poly>& loops) {
        for (auto& ring:loops) for (P q:ring) {
            if (q.x<lo.x) {lo.x=q.x; left=q;}
            if (q.x>hi.x) {hi.x=q.x; right=q;}
            if (q.y<lo.y) {lo.y=q.y; top=q;}
            if (q.y>hi.y) {hi.y=q.y; bottom=q;}
        }
        if (hi.x<=lo.x || hi.y<=lo.y) throw std::runtime_error("Missing panel outline or cut");
    }
};

void outline(Sheet& page,SV id,const std::vector<Poly>& rings, P origin,bool cut) {
    auto& f=page.f;
    f<<"<g transform=\"translate("<<origin.x<<" "<<origin.y<<")\">\n"
     <<"<path id=\""<<id<<"\" stroke=\""<<ink<<"\" stroke-width=\""<<(cut?1.2:2.3)
     <<"\" fill=\""<<(cut?gold:"#eff4f6")<<"\" fill-rule=\"evenodd\" d=\"";
    for(auto& ring:rings) {
        bool start=true;
        for(auto p:ring) {
            f<<(start?'M':' ')<<p.x<<' '<<p.y;
            start=false;
        }
        f<<'Z';
    }
    f<<"\"/>\n</g>\n";
}


// Half-open crossings in page coordinates. The same section loops used for
// the pen plot locate the outermost point at the marked transverse station.
std::vector<double> intercepts(const std::vector<Poly>& rings,int axis,double at) {
    std::vector<double> hits;
    for (const auto& ring:rings) {
        if (ring.empty()) continue;
        P p=ring.back();
        for (P q:ring) {
            if ((p[axis]>at)!=(q[axis]>at)) {
                double t=(at-p[axis])/(q[axis]-p[axis]);
                hits.push_back(mix(p[1-axis],q[1-axis],t));
            }
            p=q;
        }
    }
    std::sort(hits.begin(),hits.end());
    return hits;
}

void panelGrid(Sheet& page,const std::vector<Poly>& skin,const Extents& box,P offset,
               bool door,double xCut) {
    auto& f=page.f;
    f<<"<path stroke=\"#a4b8c1\" fill=\"none\" stroke-width=\"1.8\" d=\"";
    for(int y=int(std::ceil(box.lo.y/100))*100; y<box.hi.y; y+=100) {
        auto hits=intercepts(skin,1,y);
        for(size_t i=1;i<hits.size();i+=2) {
            for(int x=int(std::ceil((hits[i-1]+10)/100))*100; x<hits[i]-10; x+=100) {
                if(std::abs((door?x:y)-xCut)<17) continue;
                P p=offset+P{double(x),double(y)};
                double r=(x%500==0 && y%500==0)?12:5;
                f<<'M'<<p.x-r<<' '<<p.y<<'h'<<2*r<<'M'<<p.x<<' '<<p.y-r<<'v'<<2*r;
            }
        }
    }
    f<<"\"/>\n";
}

void matchSection(Sheet& s,const std::vector<Poly>& section,bool door,
                  double xCut,P offset,P cutShift) {
    constexpr double doorZ=725;
    auto hits=intercepts(section,door?1:0,door?-doorZ:0.);
    if(hits.empty()) throw std::runtime_error("Closure section misses the check point");
    // Exterior is smallest Y for the left doors and highest Z for the lids.
    double value=hits.front();
    P face=offset+(door?P{xCut,-doorZ}:P{0.,xCut});
    P trace=cutShift+(door?P{value,-doorZ}:P{0.,value});
    for (P p:{face,trace}) {
        s.dot(p.x,p.y,13,paper,ink,2);
        s.dot(p.x,p.y,6.5,gold);
    }
    std::string label=door?"Z "+number(doorZ)+"  /  Y "+number(value,1)
                          :"Y 0  /  Z "+number(-value,1);
    s.text(face.x+34,face.y+(door?10:-30),label,32,ink,"start",500,0,false,true);
}

void station(Sheet& s, bool vertical,double where,double start,double end,SV code) {
    auto line=[&](double a,double b,double c,double d,SV dash={}) {
        if(vertical) s.line(b,a,d,c,accent,2.5,dash);
        else s.line(a,b,c,d,accent,2.5,dash);
    };
    line(start,where,end,where,"36 10 5 10");
    for(auto a:{start,end}) {
        // Arrows indicate the viewing direction from aft to forward.
        line(a,where+38,a,where-14);
        line(a-8,where+1,a,where-14);
        line(a+8,where+1,a,where-14);
        s.text(vertical?where+52:a,vertical?a+10:where+78,code,32,accent,vertical?"start":"middle",600);
    }
}

void panel(Sheet& page,const Model& model,SV name,SV label,SV code,
           double x0,bool door,double xCut) {
    auto it=std::find_if(model.parts.begin(),model.parts.end(),[&](const Part& p){
        return p.group=="Panels" && p.name==name;
    });
    if (it==model.parts.end()) throw std::runtime_error("Missing drawing panel "+std::string(name));
    auto& solid=it->solid;
    auto contour=manifold::CrossSection::NonZero((door?solid.Rotate(-90):solid).Project()).ToPolygons();
    // Page Y points down. On the two plans the nose is toward the top.
    for(auto& ring:contour)
        for(auto& p:ring) p=door?P{p.x,-p.y}:P{p.y,p.x};
    auto cut=sections(solid,'x',xCut); // shared convention (-Z, Y)
    for(auto& ring:cut) for(auto& p:ring) p=P{p.y,p.x};
    Extents bounds(contour),section(cut);
    V lo=low(solid),hi=high(solid);
    auto span=hi-lo;
    P center=(bounds.hi+bounds.lo)*.5;
    P offset=P{door?x0+695:x0+940,door?900.:2370.}-center;
    P cutShift=door?P{x0+1710-(section.lo.x+section.hi.x)*.5,offset.y}
                    :P{offset.x,3270-(section.lo.y+section.hi.y)*.5};
    double top=door?344:1610;
    page.text(x0,top,code,44,accent,"start",600);
    page.line(x0+62,top-15,x0+116,top-15,gold,5);
    page.text(x0+145,top,label,44,ink,"start",500);
    page.text(x0+1970,top,door?"LEFT ELEVATION":"PLAN   /   NOSE UP",30,quiet,"end",600,2.4);
    auto interval=[&](int axis){return number(lo[axis],1)+" to "+number(hi[axis],1);};
    page.text(x0,top+57,"X  "+interval(0)+"      /      Y  "+interval(1)+"      /      Z  "+interval(2),
              32,quiet);
    page.text(x0+1970,top+57,"Cut at X "+number(xCut),32,accent,"end",500);
    std::string key="p2-skin-"+std::string(code);
    outline(page,key,contour,offset,false);
    panelGrid(page,contour,bounds,offset,door,xCut);

    auto a=bounds.lo+offset,b=bounds.hi+offset;
    double rail=door?1420:3075;
    page.dimension(false,a.x,b.x,rail,bounds.left.y+offset.y,bounds.right.y+offset.y,
                   std::string(door?"X  ":"Y  ")+number(door?span.x:span.y,1),39);
    page.dimension(true,a.y,b.y,x0+(door?1390:1928),bounds.top.x+offset.x,bounds.bottom.x+offset.x,
                   std::string(door?"Z  ":"X  ")+number(door?span.z:span.x,1),39);

    auto origin=section.lo+cutShift, limit=section.hi+cutShift;
    auto mark=std::string(code)+"–"+std::string(code);
    if (door) {
        station(page,true,offset.x+xCut,a.y-34,b.y+34,code);
        for(auto p:{section.top,section.bottom})
            page.line(b.x+45,cutShift.y+p.y,p.x+cutShift.x+100,cutShift.y+p.y,rule,1.8,"15 10");
        page.text(x0+1710,486,mark,36,accent,"middle",600);
        page.text(x0+1710,1432,"Y span  "+number(limit.x-origin.x,1),36,ink,"middle");
    } else {
        station(page,false,offset.y+xCut,a.x-35,b.x+35,code);
        for(auto p:{section.left,section.right})
            page.line(p.x+cutShift.x,rail+42,p.x+cutShift.x,p.y+cutShift.y+42,rule,1.8,"15 10");
        page.text(x0,3193,mark,36,accent,"start",600);
        page.text(x0+1970,3193,"Z span  "+number(limit.y-origin.y,1),36,ink,"end");
    }
    outline(page,key+"-section",cut,cutShift,true);
    matchSection(page,cut,door,xCut,offset,cutShift);
}

void panelSheet(const fs::path& out,const Model& model) {
    fs::create_directories(out);
    Sheet page(out/"closures.svg",4400,3640,"Polestar 2 · MY24 · Closed outer panel solids and transverse cuts, model mm",true);
    page.line(120,73,220,73,gold,8);
    page.text(254,83,"MODEL GEOMETRY    /    MY 2024",34,quiet,"start",600,3.8);
    page.text(115,192,"Polestar 2",104,ink,"start",500,-3.2);
    page.text(725,187,"Outer panels",63,ink,"start",500,-1.3);
    scaleBar(page,2100,145,1000,34);
    page.text(4280,83,"P2     /     02",36,quiet,"end",600,3);
    page.text(4280,187,"Full size    /    model mm",47,accent,"end",500);
    page.line(120,240,4280,240,ink,3);
    page.line(2200,296,2200,3400,rule,2);
    page.line(120,1510,4280,1510,rule,2);
    panel(page,model,"Front door L","Front door  ·  left","A",120,true,1810);
    panel(page,model,"Rear door L","Rear door  ·  left","B",2310,true,2860);
    panel(page,model,"Hood","Hood","C",120,false,Car::front);
    panel(page,model,"Liftback","Liftback","D",2310,false,4400);
    page.line(120,3450,4280,3450,ink,3);
    page.text(120,3524,"Outer skins only. X aft from nose, Y right of centre, Z above ground. Cuts look forward. Crosses every 100 mm.",36);
    page.text(120,3590,"Gold points match each face to its cut. Values rounded to 0.1 mm describe the model. Verify all surfaces on the car.",35,quiet);
    page.text(4280,3524,"1 SVG unit = 1 mm",36,ink,"end",500);
    page.text(4280,3590,"Check the scale bar after import.",35,quiet,"end");
    page.finish();
}

} // namespace

void writeDrawings(const fs::path& out,const Skin&,const Model& model,const Setup& setup) {
    elevations(out/"dimensions.svg",model,setup);
    panelSheet(out/"sections",model);
}
} // namespace p2
