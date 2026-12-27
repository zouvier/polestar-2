#include "p2/model.hpp"
#include "tube_rings.hpp"
#include <manifold/polygon.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <sstream>
#include <set>
#include <limits>

namespace p2 {
const Finish& finish(Mat mat) {
    static const std::vector<Finish> palette{
        {"Magnesium","#bdc4cb",.44,.265},{"Textured sill","#282b2f",.05,.54},
        {"Weather seal","#191a1c",0,.55},{"Gloss black","#12161a",.45,.21},
        {"Tinted glass","#18262e",.43,.12},{"Panoramic","#172129",.5,.13},
        {"Satin trim","#929aa0",.78,.29},{"Diamond cut","#e2e4e7",.81,.23},
        {"Forged graphite","#303338",.67,.32},{"Rubber","#202123",.01,.73},
        {"Cast iron","#55575c",.42,.6},{"Swedish gold","#e89717",.49,.34},
        {"Light blade","#ee1230",.18,.2,.52},{"Daytime LED","#f3fbff",.08,.16,.5},
        {"Amber marker","#ff9823",.13,.3,.16},{"Optical housing","#10141b",.27,.19},
        {"Black ash","#312e2d",.08,.41},{"Charcoal textile","#4b4b4b",0,.79},
        {"Display","#18242f",.25,.2},{"Seat belt","#f5ad35",.06,.59},
        {"Reference","#e79234",.1,.35},{"Mirror","#abb7bf",.91,.12},
        {"Smoked lens","#52121e",.33,.19},{"Wheel liner","#090a0b",.0,.95},
        {"Headlamp lens","#39434d",.55,.15},
        {"Clear polycarbonate","#253845",.36,.12},{"Smoke polycarbonate","#430a17",.33,.13},
        {"Washer cap","#367ab9",.03,.49},{"Performance white","#f7f8fb",.06,.33},
        {"Snow","#f5f5f3",.21,.24},{"Thunder","#667683",.46,.29},{"Midnight","#30435e",.48,.245},
        {"Jupiter","#a89b90",.47,.27},{"Space","#1b1d23",.42,.215},
        {"Zinc Nappa","#c6c4c2",0.,.57},{"Slate WeaveTech","#555d63",0.,.77},
        {"Charcoal WeaveTech","#353638",0.,.8},{"Light ash","#bcae98",.025,.48},
        {"Zinc thread","#d7d5d4",0.,.81},{"Neutral moulding","#d5d9dd",.08,.52},
        {"Insulating jacket","#e96e27",.035,.42},{"Zinc shoulder textile","#cbc9c6",0.,.93}};
    return palette.at(size_t(mat));
}
Solid checked(Solid s,const std::string& label) {
    if(s.Status()!=Solid::Error::NoError||s.IsEmpty()||!(s.Volume()>0)||!std::isfinite(s.Volume()))
        throw std::runtime_error(label+" invalid solid (status "+std::to_string(int(s.Status()))+
                                 ", volume "+std::to_string(s.Volume())+")");
    return s;
}
void Model::add(std::string group,std::string name,Mat mat,Solid s,Print op,std::string basis) {
    parts.push_back({group,name,mat,checked(std::move(s),group+" / "+name),op,std::move(basis)});
}
void Model::both(const std::string& group,const std::string& name,Mat mat,const Solid& s,Print op,const std::string& basis){
    add(group,name+" R",mat,s,op,basis); add(group,name+" L",mat,mirror(s),op,basis);
}
void Model::append(const Model& m){parts.insert(parts.end(),m.parts.begin(),m.parts.end());}
std::pair<V,V> Model::bounds() const {
    V a(1.e9),b(-1.e9);
    for(auto& part:parts){
        auto v=low(part.solid),w=high(part.solid);
        for(int i=0;i<3;i++){a[i]=std::min(v[i],a[i]);b[i]=std::max(w[i],b[i]);}
    }
    return {a,b};
}

// Uniform cubic B-splines, knots clamped at both ends. The STEP path uses the
// same poles and multiplicities, not a second independently fitted surface.
template<class F>
static V cubic(int spans,double t,F point) {
    t=std::clamp(t,0.,double(spans));
    int k=std::min(int(t),spans-1);
    V p[]={point(k),point(k+1),point(k+2),point(k+3)};
    for(int r=1;r<=3;++r){
        for(int j=3;j>=r;--j){
            double a=std::max(0,k+j-3), b=std::min(spans,k+j+1-r);
            double u=(t-a)/(b-a);
            p[j]=p[j-1]*(1-u)+p[j]*u;
        }
    }
    return p[3];
}
V Patch::at(double u,double v) const {
    // Only four rows contribute on this span. Preserve the exact local
    // de Boor evaluation without interpolating every row of a long rail.
    return cubic(spansU(),u,[&](int i){
        return cubic(spansV(),v,[&](int j){return poles[i][j];});
    });
}
uint64_t Net::vertex(V p) {
    std::array<long long,3> key{llround(p.x*1e7),llround(p.y*1e7),llround(p.z*1e7)};
    auto [it,inserted]=id.emplace(key,id.size());
    if(inserted)mesh.vertProperties.insert(mesh.vertProperties.end(),{p.x,p.y,p.z});
    return it->second;
}
void Net::quad(V a,V b,V c,V d,bool flip) {
    auto i=vertex(a),j=vertex(b),k=vertex(c),l=vertex(d);
    if(flip) std::swap(j,l);
    if(i!=j&&j!=k&&i!=k)mesh.triVerts.insert(mesh.triVerts.end(),{i,j,k});
    if(i!=k&&k!=l&&i!=l)mesh.triVerts.insert(mesh.triVerts.end(),{i,k,l});
}
Solid Net::solid(const std::string& name) const {
    Solid s(mesh);
    // At a shared clamped spline edge, opposite evaluation directions
    // can straddle the last rounding bit of Net::vertex. Weld only these
    // floating point duplicates, using the same tolerance as the net.
    Mesh welded;
    bool seam=s.Status()==Solid::Error::NotManifold;
    if(seam){welded=mesh.Merge(1e-7);s=Solid(welded);}
    if(s.Volume()<0){
        Mesh fixed=seam?welded:mesh;
        for(size_t i=0;i<fixed.triVerts.size();i+=3)std::swap(fixed.triVerts[i],fixed.triVerts[i+1]);
        s=Solid(fixed);
    }
    return checked(s,name);
}
Solid unite(const std::vector<Solid>& parts){return Solid::BatchBoolean(parts,manifold::OpType::Add);}
Solid box(V center,V spans){return Solid::Cube(spans,true).Translate(center);}
Solid ellipsoid(V c,V r,int n){return Solid::Sphere(1,{n}).Scale(r).Translate(c);}
Solid capsule(V a,V b,double r,int n){
    auto sphere=Solid::Sphere(r,{n}); return Solid::Hull({sphere.Translate(a),sphere.Translate(b)});
}
Solid ovalBox(V c,V size,double r,int n) {
    V v=size*.5;
    r=std::min({r,v.x,v.y,v.z}); v=v-V(r);
    std::vector<Solid> corners;auto ball=Solid::Sphere(r,{n});
    for(double x:{-v.x,v.x})for(double y:{-v.y,v.y})for(double z:{-v.z,v.z})
        corners.push_back(ball.Translate(c+V{x,y,z}));
    return Solid::Hull(corners);
}
Poly rect(double x0,double y0,double x1,double y1,double r,int n) {
    if(r<=0)return {{x0,y0},{x1,y0},{x1,y1},{x0,y1}};
    r=std::min({r,(x1-x0)/2-.0001,(y1-y0)/2-.0001});
    Poly out;
    for(int i=0;i<4;i++){
        P c{i==0||i==3?x1-r:x0+r,i<2?y1-r:y0+r};
        for(int j=0;j<=n;j++)out.push_back(c+polar(r,(i+j/double(n))*pi/2));
    }
    return out;
}
Poly ellipse(P c,P r,int n){
    Poly out;for(int i=0;i<n;i++)out.push_back(c+polar(1,2*pi*i/n)*r);return out;
}
Poly roundCorners(const Poly& p,double radius,int n){
    Poly out;
    for(size_t i=0;i<p.size();++i){
        P a=p[(i+p.size()-1)%p.size()],b=p[i],c=p[(i+1)%p.size()];
        P u=b+normalize(a-b)*std::min(length(a-b)*.44,radius);
        P v=b+normalize(c-b)*std::min(length(c-b)*.44,radius);
        for(int k=0;k<=n;++k){double t=k/double(n);out.push_back(u*sqr(1-t)+b*(2*t*(1-t))+v*sqr(t));}
    }
    return out;
}
Poly stroke(const Poly& p,double width,bool closed){
    Poly q,r;
    for(size_t i=0;i<p.size();++i){
        P a=p[(i+p.size()-1)%p.size()],b=p[i],c=p[(i+1)%p.size()];
        P u=normalize(b-a),v=normalize(c-b);
        if(!closed&&i==0)u=v;
        if(!closed&&i+1==p.size())v=u;
        P tangent=normalize(u+v);
        P offset=P{-tangent.y,tangent.x}*(.5*width/std::max(.4,dot(tangent,u)));
        q.push_back(b+offset);r.push_back(b-offset);
    }
    if(closed){q.push_back(q[0]);r.push_back(r[0]);}
    q.insert(q.end(),r.rbegin(),r.rend());return q;
}
Solid prism(const Poly& p,double base,double depth) {
    auto poly=p; double area=0;
    for(size_t i=0;i<p.size();i++)area+=cross(p[i],p[(i+1)%p.size()]);
    if(area<0)std::reverse(poly.begin(),poly.end());
    return Solid::Extrude({poly},depth).Translate({0,0,base});
}
Solid sectionPrism(const Poly& xz,double yMin,double yMax){
    return prism(xz,-yMax,yMax-yMin).Rotate(90);
}
Solid revolved(const Poly& p,int n) {
    // Revolve radius/axial points about Y, with positive axial values outboard.
    Poly poly=p;double area=0;
    for(size_t i=0;i<p.size();i++)area+=cross(p[i],p[(i+1)%p.size()]);
    if(area<0)std::reverse(poly.begin(),poly.end());
    return Solid::Revolve({poly},{n}).Rotate(-90);
}
Solid cylinderY(double r,double y0,double y1,double x,double z,int n){
    return Solid::Cylinder(y1-y0,r,r,{n}).Rotate(-90).Translate({x,y0,z});
}
namespace {
// A planar cross-section can be concave. A triangle fan is valid only
// if every directed edge sees the same side of its centre. In particular
// the underside of the rear bench rises above the mean at the tunnel.
bool capConcave(Net& net,const std::vector<V>& loop,V mean,bool reverse){
    for(int axis=0;axis<3;++axis){
        if(std::any_of(loop.begin(),loop.end(),[&](V p){return std::abs(p[axis]-mean[axis])>1.e-8;}))continue;
        auto project=[&](V p){return P{p[(axis+1)%3],p[(axis+2)%3]};};
        Poly path;
        for(auto p:loop)path.push_back(project(p-mean));
        double area=0.;
        bool positive=false,negative=false;
        for(size_t i=0;i<path.size();++i){
            auto a=cross(path[i],path[(i+1)%path.size()]);
            positive|=a>0.;negative|=a<0.;
            area+=a;
        }
        if(!(positive&&negative))return false;
        if(area<0.)std::reverse(path.begin(),path.end());
        auto point=[&](int i){return loop[area<0.?loop.size()-1-i:size_t(i)];};
        for(auto f:manifold::Triangulate({path},-1.,false)){
            auto a=point(f.x),b=point(f.y),c=point(f.z);
            net.quad(a,b,c,a,reverse!=(area<0.));
        }
        return true;
    }
    return false;
}
} // namespace
Solid loftRings(const std::vector<std::vector<V>>& rings,bool closed){
    Net out; size_t count=rings.front().size();
    for(size_t j=0;j+1<rings.size();++j)for(size_t i=0;i<count;++i){
        size_t k=(i+1)%count;
        out.quad(rings[j][i],rings[j][k],rings[j+1][k],rings[j+1][i]);
    }
    if(closed){
        for(auto end:{0u,1u}){
            auto& ring=end?rings.back():rings.front();
            V c(0.);for(auto p:ring)c+=p;c=c/double(count);
            if(capConcave(out,ring,c,!end))continue;
            for(size_t i=0;i<count;++i)out.quad(c,ring[i],ring[(i+1)%count],c,!end);
        }
    }else{
        for(size_t i=0;i<count;++i){
            size_t k=(i+1)%count;
            out.quad(rings.back()[i],rings.back()[k],rings.front()[k],rings.front()[i]);
        }
    }
    return out.solid("Ring loft");
}
Bands tubeRings(const Loop& path,double r,int n,bool closed){
    std::vector<std::vector<V>> rings;
    std::vector<V> tangents;
    for(size_t i=0;i<path.size();++i){
        V a=path[(i+path.size()-1)%path.size()],b=path[i],c=path[(i+1)%path.size()];
        V u=normalize(b-a),v=normalize(c-b);
        if(!closed&&i==0)u=v;
        if(!closed&&i+1==path.size())v=u;
        tangents.push_back(normalize(u+v));
    }
    V ref=std::abs(tangents.front().z)<.91?V{0,0,1}:V{0,1,0};
    V norm=normalize(cross(tangents.front(),ref));
    for(size_t i=0;i<path.size();++i){
        auto tangent=tangents[i];
        V across=normalize(cross(tangent,norm));
        norm=normalize(cross(across,tangent));
        auto& ring=rings.emplace_back();
        for(int j=0;j<n;++j){
            double a=j*2*pi/n;
            ring.push_back(path[i]+norm*(r*std::cos(a))+across*(r*std::sin(a)));
        }
    }
    return rings;
}
Solid tube(const std::vector<V>& path,double r,int n,bool closed) {
    return loftRings(tubeRings(path,r,n,closed),!closed);
}
std::vector<Poly> sections(const Solid& s,char axis,double d) {
    if(axis!='x'&&axis!='y'&&axis!='z')
        throw std::invalid_argument("Section axis must be x, y or z");
    // Manifold takes the section on the positive side of the plane.
    // At an upper support face this can omit its entire perimeter. Slice
    // from the material side at exactly that level, keeping X and Y in
    // the section plane unchanged. Do not nudge planes into empty space.
    auto local=axis=='x'?s.Rotate(0,-90):axis=='y'?s.Rotate(90):s;
    if(d==high(local).z)return local.Mirror({0.,0.,1.}).Slice(-d);
    return local.Slice(d);
}
V surfacePoint(const Solid& skin,V start,V end){
    auto hits=skin.RayCast(start,end);
    if(hits.empty()) {
        std::ostringstream msg;msg<<"Projection missed the body from "<<start.x<<", "<<start.y<<", "<<start.z;
        throw std::runtime_error(msg.str());
    }
    return std::min_element(hits.begin(),hits.end(),[](const auto& a,const auto& b){return a.distance<b.distance;})->position;
}
V Project::normal() const {
    switch(view){
        case View::Top:return {0,0,1};
        case View::Side:return {0,1,0};
        case View::Nose:return {-1,0,0};
        default:return {1,0,0};
    }
}
V Project::point(P uv,double off) const {
    V p;
    switch(view){
        case View::Top:p={uv.x,uv.y,0}; break;
        case View::Side:p={uv.x,0,uv.y};break;
        default:p={2303,uv.x,uv.y};
    }
    return surfacePoint(shape,p+normal()*3000.,p)+normal()*off;
}
// Triangulate a single sheet, then give each projected triangle a matching
// back face. Refining all six sides before projecting can leave skinny,
// twisted returns and different triangulations on opposite faces.
Solid drape(const Poly& boundary,double spacing,const std::function<V(P)>& top,V offset) {
    return drapeRegion(prism(boundary,0,1),spacing,top,offset);
}
Solid drapeRegion(Solid flat,double spacing,const std::function<V(P)>& top,V offset) {
    if(spacing>0)flat=flat.RefineToLength(spacing);
    auto mesh=flat.GetMeshGL64();
    std::set<std::pair<uint64_t,uint64_t>> edges;
    Net out;
    std::map<uint64_t,V> points;
    auto coord=[&](uint64_t id){return V(&mesh.vertProperties[id*mesh.numProp]);};
    auto project=[&](uint64_t id){
        auto [it,created]=points.try_emplace(id);
        if(created){
            V p=coord(id);
            it->second=top({p.x,p.y});
        }
        return it->second;
    };
    auto edge=[&](uint64_t a,uint64_t b){
        if(!edges.erase({b,a}))edges.insert({a,b});
    };
    for(size_t i=0;i<mesh.triVerts.size();i+=3){
        auto a=mesh.triVerts[i],b=mesh.triVerts[i+1],c=mesh.triVerts[i+2];
        if(coord(a).z<.999999||coord(b).z<.999999||coord(c).z<.999999)continue;
        auto p=project(a),q=project(b),r=project(c);
        out.quad(p,q,r,p);
        out.quad(p-offset,r-offset,q-offset,p-offset);
        edge(a,b);edge(b,c);edge(c,a);
    }
    for(auto [a,b]:edges){
        auto p=project(a),q=project(b);
        out.quad(q,p,p-offset,q-offset);
    }
    return out.solid("Projected sheet");
}
Solid Project::badge(Poly boundary,double outer,double depth,double spacing) const {
    return drape(boundary,spacing,[&](P uv){return point(uv,outer);},normal()*depth);
}
Solid Project::line(const Poly& p,double r,double off,bool close,double step) const {
    std::vector<V> curve;
    for(size_t i=0;i+(close?0:1)<p.size();++i){
        P a=p[i],b=p[(i+1)%p.size()];int n=std::max(1,int(std::ceil(length(b-a)/step)));
        for(int j=0;j<n;++j)curve.push_back(point(a+(b-a)*(double(j)/n),off));
    }
    if(!close)curve.push_back(point(p.back(),off));
    return tube(curve,r,8,close);
}
Solid Project::web(const Poly& a,const Poly& b,double outer,double depth,int strips) const {
    if(a.size()!=b.size()||a.size()<2)throw std::invalid_argument("Incompatible projected rails");
    Net net;
    std::vector<std::vector<V>> v(a.size());
    V h=normal()*depth;
    for(size_t i=0;i<a.size();i++){
        for(int j=0;j<=strips;++j)v[i].push_back(point(a[i]+(b[i]-a[i])*(double(j)/strips),outer));
    }
    for(size_t i=1;i<a.size();i++)for(int j=1;j<=strips;++j){
        V p=v[i-1][j-1],q=v[i][j-1],r=v[i][j],s=v[i-1][j];
        net.quad(p,q,r,s);net.quad(p-h,s-h,r-h,q-h);
        if(i==1)net.quad(s,p,p-h,s-h,true);
        if(i+1==a.size())net.quad(q,r,r-h,q-h,true);
        if(j==1)net.quad(p,q,q-h,p-h,true);
        if(j==strips)net.quad(r,s,s-h,r-h,true);
    }
    return net.solid("Projected web");
}
} // namespace p2
