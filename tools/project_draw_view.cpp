// Orthographic drafting kernel for tools/project_draw.py.
// Derived from src/drawings.cpp. The input is the resolved glTF primitive
// stream in source millimetres. No procedural envelope or bitmap is read.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string_view>
#include <vector>

namespace {
struct P {
    double x, y;
    P operator+(P b) const { return {x+b.x,y+b.y}; }
    P operator-(P b) const { return {x-b.x,y-b.y}; }
    P operator*(double s) const { return {x*s,y*s}; }
    P operator/(double s) const { return {x/s,y/s}; }
};
P operator*(double s,P a) { return a*s; }
double dot(P a,P b) { return a.x*b.x+a.y*b.y; }
using Poly=std::vector<P>;
struct V {
    double x, y, z;
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(double s) const { return {x*s,y*s,z*s}; }
    V operator/(double s) const { return {x/s,y/s,z/s}; }
};
enum class View { Side, Nose, Top, Tail };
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

constexpr auto ink="#192a33";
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

struct Projection {
    // Even at a four-millimetre shut line there are several samples across
    // the gap. Allocate one view at a time, including a clear tracing border.
    static constexpr double step=.65;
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
    struct Field {
        const uint8_t* plate;
        int width,height;
        V u{},v{};
        bool paint;
        // Affine interpolation in orthographic screen space.
        static V plane(V p,V q,V r,double a,double b,double c,double area) {
            double dx=((b-a)*(r.y-p.y)-(c-a)*(q.y-p.y))/area;
            double dy=((c-a)*(q.x-p.x)-(b-a)*(r.x-p.x))/area;
            return {dx,dy,a-p.x*dx-p.y*dy};
        }
        Swatch resolve(int i,int j,View view,Swatch base) const {
            if (!plate && !paint) return base;
            double a=u.x*i+u.y*j+u.z;
            if (plate) {
                double b=v.x*i+v.y*j+v.z;
                int x=int(std::clamp(a,0.,1.)*(width-1));
                int y=int(std::clamp(b,0.,1.)*(height-1));
                return plate[width*y+x]>145 ? Polished : Dark;
            }
            if (view==View::Top) return a>.955?PaintHigh:a<.68?PaintLow:PaintBase;
            return a>.32?PaintHigh:a<-.21?PaintLow:PaintBase;
        }
    };
    void triangle(V a,V b,V c,Sample face,bool cover,const Field& field) {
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
                    if (!cover || color[k].tint<Blade || color[k].tint>Lens)
                        color[k]={field.resolve(i,y,view,face.tint),face.region};
                }
            }
        };
        int middle=int(std::ceil(b.y));
        half(a,b,start,middle);
        half(b,c,middle,end);
    }
    void draw(const double* points,const uint32_t* indices,const uint8_t* tones,
              size_t count,Swatch base,bool cover,uint16_t region,const float* values,
              const uint8_t* plate,int width,int height) {
        if (base!=PaintBase && base!=Window && base!=Sunroof) region=0;
        auto at=[&](size_t i) {
            const double* p=points+size_t(indices[i])*3;
            return V{p[0],p[1],p[2]};
        };
        for (size_t i=0;i<count;i+=3) {
            V a=at(i),b=at(i+1),c=at(i+2);
            V p=screen(a),q=screen(b),r=screen(c);
            double area=(q.x-p.x)*(r.y-p.y)-(r.x-p.x)*(q.y-p.y);
            if (area==0) continue;
            auto tint=base;
            if (tones) {
                int tone=(tones[4*indices[i]]+tones[4*indices[i+1]]+tones[4*indices[i+2]])/3;
                if (base==Rubber) tint=tone<220?Dark:Rubber;
                else if (base==Polished) tint=tone<115?Dark:Polished;
                else if (tone<100) tint=Dark;
            }
            Field field{plate,width,height,{},{},values && !plate};
            if (values) {
                auto attribute=[&](int j) {
                    const int stride=plate?2:1;
                    auto value=[&](int n) {return values[stride*indices[i+n]+j];};
                    return Field::plane(p,q,r,value(0),value(1),value(2),area);
                };
                field.u=attribute(0);
                if (plate) field.v=attribute(1);
            }
            triangle(p,q,r,{tint,region},cover,field);
        }
    }
    void finish() {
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
        if (std::abs(area)>=14) emit(id,loop);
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
        double worst=1.1*1.1;
        size_t split=a;
        for (size_t i=a+1;i<b;++i) {
            auto rel=v[i]-v[a];
            auto delta=rel-ab*(length2>0 ? std::clamp(dot(rel,ab)/length2,0.,1.) : 0.);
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

void write(std::ostream& out,Projection& img,double x,double y) {
    auto view=img.view;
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
} // namespace

// Each call owns one projection. The Python reader validates counts,
// bounds and indices before passing contiguous arrays to this interface.
extern "C" void* begin_view(int view,const double* box) {
    if (view<0 || view>3) return nullptr;
    try {
        return new Projection(View(view),{{box[0],box[1],box[2]},{box[3],box[4],box[5]}});
    } catch (...) { return nullptr; }
}
extern "C" void add_mesh(void* p,const double* points,const uint32_t* indices,const uint8_t* tones,
                         size_t count,int tint,bool cover,uint16_t region,const float* values,
                         const uint8_t* plate,int width,int height) {
    static_cast<Projection*>(p)->draw(points,indices,tones,count,Swatch(tint),cover,region,values,plate,width,height);
}
extern "C" bool save_view(void* p,const char* file,double x,double y) {
    try {
        auto& img=*static_cast<Projection*>(p);
        img.finish();
        std::ofstream out(file);
        out.imbue(std::locale::classic());
        out<<std::fixed<<std::setprecision(8);
        write(out,img,x,y);
        out.close();
        return bool(out);
    } catch (...) { return false; }
}
extern "C" void end_view(void* p) { delete static_cast<Projection*>(p); }
