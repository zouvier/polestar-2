#include "p2/contact.hpp"
#include "coupon.hpp"
#include "p2/assembly.hpp"
#include <algorithm>
#include <cmath>
#include <bit>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace p2::contact {
Selection select(const Model& model,const Setup& setup,const std::string& id,bool assembly) {
    Selection result;
    Catalogue ids;
    for (const Part& p : model.parts) {
        const auto key=ids.next(p);
        const auto a=classify(p);
        const auto group=fileId(a.title);
        if (assembly ? (id!="all" && id!=group) : id!=key) continue;
        auto solid=exchangeMesh(p);
        Json identity={{"component_id",key},{"assembly_id",group},{"class",p.group},
                       {"component",p.name},{"role",a.role},{"finish",finish(p.mat).name},
                       {"evidence",p.basis}};
        Member item{solid,low(solid),high(solid),std::move(identity)};
        if (!result.members.emplace(key,std::move(item)).second)
            throw std::invalid_argument("Ambiguous component ID "+key);
    }
    if (result.members.empty()) throw std::invalid_argument("Unknown selection "+id+". Check parts/parts.csv");
    result.description={{"kind",assembly?"assembly":"part"},{"id",id},{"components",result.members.size()},
                        {"geometry","Installed model at rest, same exchange meshes as section and extract"},
                        {"finish_basis","Model appearance only. Physical material and grade unknown."},
                        {"wheel",setup.report()},{"wheel_design",setup.design},{"fit_verified",false}};
    return result;
}

Axes axes(const std::string& view) {
    if(view=="left"||view=="right")return {{1,0,0},{0,0,1},{0,view=="left"?-1.:1.,0}};
    if(view=="front"||view=="rear")return {{0,1,0},{0,0,1},{view=="front"?-1.:1.,0,0}};
    if(view=="top"||view=="bottom")return {{1,0,0},{0,1,0},{0,0,view=="top"?1.:-1.}};
    throw std::invalid_argument("View must be front, rear, left, right, top or bottom");
}

Json probe(const Selection& target,V p,V axis,const std::string& label) {
    if (!label.empty()&&!target.members.contains(label))
        throw std::invalid_argument("Component "+label+" is outside the selection");
    struct Hit { std::string key; V point; double depth; };
    std::vector<Hit> hits;
    V base=p-axis*dot(p,axis);
    for (const auto& [key,member] : target.members) {
        bool outside=false;
        for(int k=0;k<3;++k) if (axis[k]==0 && (p[k]<member.low[k]||p[k]>member.high[k])) outside=true;
        if(outside)continue;
        auto crosses=member.solid().RayCast(base+axis*6500.,base-axis*6500.);
        if(crosses.empty())continue;
        auto near=std::min_element(crosses.begin(),crosses.end(),[](const auto& a,const auto& b){
            return a.distance<b.distance;
        });
        hits.push_back({key,near->position,dot(near->position,axis)});
    }
    if (label.empty() && hits.size()>1)
        throw std::invalid_argument("Ray meets "+std::to_string(hits.size())+
            " components including "+hits[0].key+" and "+hits[1].key+
            ". Append component_id to the CSV header and identify the intended component in each row");
    std::string requested=label;
    if(requested.empty()&&target.members.size()==1)requested=target.members.begin()->first;
    Json answer={{"component_id",nullptr},{"outward_axis",{axis.x,axis.y,axis.z}},
                 {"intersected_component_count",hits.size()},{"status","miss"},{"delta_mm",nullptr}};
    if(!requested.empty())answer["component_id"]=requested;
    for(const auto& hit:hits) {
        if(!requested.empty() && hit.key!=requested)continue;
        auto q=hit.point;
        answer["component_id"]=hit.key;
        answer["status"]="hit";
        answer["model_mm"]={q.x,q.y,q.z};
        answer["delta_mm"]=dot(p-q,axis);
        auto others=Json::array();
        for(const auto& other:hits)if(other.key!=hit.key && other.depth>=hit.depth-1e-6)
            others.push_back({{"component_id",other.key},{"depth_difference_mm",other.depth-hit.depth}});
        answer["in_front_or_coincident_in_selection"]=std::move(others);
        break;
    }
    return answer;
}

namespace {
using Polygon=std::vector<V>; // (station, travel, signed outward depth)
using Triangle=std::array<V,3>;
constexpr double slopeLimit=4.;      // same abrupt-change guard as the legacy tool
constexpr double separation=1e-6;   // model depth ties are ambiguous
constexpr double chordLimit=.002;   // numerical profile approximation, mm
constexpr double roundingGuard=.0015;
constexpr double eps=1e-8;

struct Band {
    Axes ax;
    V lo,hi;
    explicit Band(const Gauge& g):ax(axes(g.view)),lo{g.station-g.thickness*.5,g.start,0},
                                  hi{g.station+g.thickness*.5,g.end,0}{}
    V local(V v)const{return {dot(ax.station,v),dot(ax.travel,v),dot(ax.out,v)};}
    bool spans(const Member& part)const{
        V a=local(part.low),b=local(part.high);
        return a.x<=hi.x && b.x>=lo.x && a.y<=hi.y && b.y>=lo.y;
    }
};

double det(V a,V b){return a.x*b.y-a.y*b.x;}

// Retain the affine depth at every crossing. Axis clips fix the coordinate
// exactly at the requested station or travel limit, including both ends.
template<class Distance>
Polygon clip(const Polygon& input,Distance side,int axis=-1,double number=0) {
    Polygon result;
    if(input.empty())return result;
    V a=input.back();
    double sa=side(a);
    for(V b:input) {
        double sb=side(b);
        if((sa<0 && sb>0)||(sa>0 && sb<0)) {
            V p=a+(b-a)*(sa/(sa-sb));
            if(axis>=0)p[axis]=number;
            result.push_back(p);
        }
        if(sb>=0)result.push_back(b);
        a=b;sa=sb;
    }
    return result;
}

Polygon footprint(Triangle tri,const Band& band) {
    Polygon poly(tri.begin(),tri.end());
    for(int j:{0,1}){
        poly=clip(poly,[&](V p){return p[j]-band.lo[j];},j,band.lo[j]);
        poly=clip(poly,[&](V p){return band.hi[j]-p[j];},j,band.hi[j]);
    }
    return poly;
}

// True for an original triangle edge of nonzero length strictly inside the
// requested rectangle. Boundary-only edges need no partner in the crop.
bool inside(V a,V b,const Band& band,V* location=nullptr) {
    double first=0,last=1;
    for(int j:{0,1}){
        double d=b[j]-a[j];
        if(!d) {
            if(a[j]<=band.lo[j]||a[j]>=band.hi[j])return false;
        }else{
            double u=(band.lo[j]-a[j])/d,v=(band.hi[j]-a[j])/d;
            first=std::max(first,std::min(u,v));
            last=std::min(last,std::max(u,v));
        }
    }
    if(location)*location=a+(b-a)*(.5*(first+last));
    return last-first>1e-12;
}

struct Face {
    const Member* part;
    Triangle tri;
    Polygon crop;
    V lo,hi,normal;
    double area;
    bool facing,chosen=false;
    Face(const Member& m,Triangle tri,Polygon poly,bool front)
        :part(&m),tri(tri),crop(std::move(poly)),lo(crop[0]),hi(lo),
         normal(cross(tri[1]-tri[0],tri[2]-tri[0])),area(0.),facing(front) {
        V a=crop.back();
        for(V b:crop) {
            for(int k=0;k<3;++k){lo[k]=std::min(lo[k],b[k]);hi[k]=std::max(hi[k],b[k]);}
            area+=.5*det(a-crop[0],b-crop[0]);
            a=b;
        }
    }
    double depth(V p)const {
        return tri[0].z-((p.x-tri[0].x)*normal.x+(p.y-tri[0].y)*normal.y)/normal.z;
    }
};

struct Sheet {
    std::vector<Face> faces;
    std::vector<size_t> surface;
    size_t triangles=0;
    const Member& owner()const{return *faces[surface.front()].part;}

    Member scanPart{{},{},{},{{"component_id","registered-scan"},{"fit_verified",false}}};
    Sheet(const Selection& target,const Band& band,const fs::path& scan={}){
        const double flip=dot(cross(band.ax.station,band.ax.travel),band.ax.out);
        double best=-std::numeric_limits<double>::infinity();
        auto consider=[&](const Member& part,Triangle t){
            ++triangles;
            if(std::max({t[0].x,t[1].x,t[2].x})<band.lo.x||std::min({t[0].x,t[1].x,t[2].x})>band.hi.x||
               std::max({t[0].y,t[1].y,t[2].y})<band.lo.y||std::min({t[0].y,t[1].y,t[2].y})>band.hi.y)return;
            double area=det(t[1]-t[0],t[2]-t[0]);
            if(area<0)std::swap(t[1],t[2]);
            auto poly=footprint(t,band);
            if(poly.empty())return;
            faces.emplace_back(part,t,std::move(poly),scan.empty()?area*flip>0:area!=0.);
            auto& f=faces.back();
            if(f.facing && f.area>0 && f.hi.z>best){
                best=f.hi.z;
                surface={faces.size()-1};
            }
        };
        if(!scan.empty()){
            if(!target.members.empty())throw std::logic_error("Choose one contact source");
            static_assert(std::endian::native==std::endian::little&&sizeof(float)==4);
            std::ifstream f(scan,std::ios::binary);
            if(!f)throw std::runtime_error("Cannot open registered STL scan");
            f.exceptions(std::ios::badbit|std::ios::failbit);
            f.seekg(80);
            uint32_t count=0;
            f.read(reinterpret_cast<char*>(&count),4);
            if(!count||fs::file_size(scan)!=84+50ull*count)
                throw std::invalid_argument("Use a binary STL in car coordinates, millimetres");
            for(uint32_t i=0;i<count;i++){
                std::array<float,12> row{};
                uint16_t tag;
                f.read(reinterpret_cast<char*>(row.data()),48);
                f.read(reinterpret_cast<char*>(&tag),2);
                Triangle tri;
                for(int j=0;j<3;j++){
                    V p{row[3+3*j],row[4+3*j],row[5+3*j]};
                    if(!(length(p-V{2303,0,735})<5000))
                        throw std::invalid_argument("Invalid scan coordinates. Register the STL first");
                    tri[j]=band.local(p);
                }
                consider(scanPart,tri);
            }
        }else for(const auto& [id,part]:target.members){
            if(!band.spans(part))continue;
            auto mesh=part.solid().GetMeshGL64();
            auto v=[&](size_t i){return band.local(V(&mesh.vertProperties[mesh.numProp*mesh.triVerts[i]]));};
            for(size_t i=0;i<mesh.triVerts.size();i+=3)consider(part,{v(i),v(i+1),v(i+2)});
        }
        if(surface.empty())throw std::invalid_argument("No projected surface in the selected gauge band");
        connect(band);
        checkLayers();
    }

    // Starting at the outward extremum, grow ONE front-facing sheet through
    // original, shared 3-D edges. A hidden return behind a hole is never an
    // acceptable substitute for a missing face. A fold, step or component
    // break leaves an unmatched edge. Paired oriented edges and unit area
    // imply one covering layer throughout the open rectangle.
    void connect(const Band& band){
        using Key=std::array<double,6>;
        std::map<Key,std::array<size_t,2>> edges;
        std::vector<std::vector<size_t>> graph(faces.size());
        for(size_t i=0;i<faces.size();++i){
            const auto& f=faces[i];
            if(!f.facing || f.part!=&owner() || f.area<=0)continue;
            V a=f.tri[2];
            for(V b:f.tri){
                if(inside(a,b,band)) {
                    Key p{a.x,a.y,a.z,b.x,b.y,b.z},q{b.x,b.y,b.z,a.x,a.y,a.z};
                    auto& pair=edges[std::min(p,q)];
                    auto& ref=pair[p>q];
                    if(ref)throw std::invalid_argument("Duplicate projected edge in the selected component");
                    ref=i+1;
                }
                a=b;
            }
        }
        for(const auto& [k,pair]:edges)if(pair[0]&&pair[1]){
            graph[pair[0]-1].push_back(pair[1]-1);
            graph[pair[1]-1].push_back(pair[0]-1);
        }
        faces[surface.front()].chosen=true;
        const auto id=owner().identity.at("component_id").get<std::string>();
        auto where=[&](V q){return id+" near station "+std::to_string(q.x)+", travel "+std::to_string(q.y);};
        double sum=0;
        for(size_t i=0;i<surface.size();++i){
            auto index=surface[i];
            auto& f=faces[index];
            sum+=f.area;
            if(std::max(std::abs(f.normal.x),std::abs(f.normal.y))>slopeLimit*f.normal.z)
                throw std::invalid_argument("Steep or near-edge-on face of "+where((f.lo+f.hi)*.5)+". Choose a continuous surface or change view");
            for(auto next:graph[index])if(!faces[next].chosen){
                faces[next].chosen=true;
                surface.push_back(next);
            }
        }
        for(const auto& [k,pair]:edges)if(!(pair[0]&&pair[1])&&faces[std::max(pair[0],pair[1])-1].chosen) {
            V p{};
            inside({k[0],k[1],k[2]},{k[3],k[4],k[5]},band,&p);
            throw std::invalid_argument("Unresolved seam, step or edge of "+where(p)+". Shorten the band or change view");
        }
        const double expected=(band.hi.x-band.lo.x)*(band.hi.y-band.lo.y);
        if(std::abs(sum-expected)>1e-8*expected)
            throw std::invalid_argument("Incomplete or overlapping projected surface coverage");
    }

    // Also test other layers even when they fall between two sample rays.
    // Signed depth difference is affine on each overlap polygon. Its extrema
    // occur at vertices, including intersections of two projected edges.
    void checkLayers()const{
        double minimum=std::numeric_limits<double>::infinity();
        for(size_t i:surface)minimum=std::min(minimum,faces[i].lo.z);
        for(const auto& other:faces) {
            if(other.chosen||other.hi.z<minimum-separation)continue;
            // A raw triangle may be exactly edge-on. Its projected area
            // vanishes but it can still project through the selected band.
            bool upright=other.part==&scanPart&&other.normal.z==0;
            if(other.part==&owner()&&other.area<=0&&!upright)continue;
            for(size_t i:surface){
                const auto& f=faces[i];
                if(f.lo.x>other.hi.x||f.hi.x<other.lo.x||f.lo.y>other.hi.y||f.hi.y<other.lo.y||
                   other.hi.z<f.lo.z-separation)continue;
                auto overlap=other.crop;
                V a=f.tri[2];
                for(V b:f.tri) {
                    overlap=clip(overlap,[&](V q){return det(b-a,q-a);});
                    a=b;
                }
                for(V p:overlap)if(p.z>=f.depth(p)+(upright?separation:-separation))
                    throw std::invalid_argument("Overlapping, coincident or obstructing geometry from "+
                        other.part->identity.at("component_id").get<std::string>()+" at station "+
                        std::to_string(p.x)+", travel "+std::to_string(p.y)+". Isolate one visible surface");
            }
        }
    }
};

// The projected upper envelope in (travel, depth) is piecewise linear.
// Keep crossing events as well as triangle vertices so ridges and valleys
// between requested travel samples survive the error check.
struct Line {
    P a,b;
    double value(double x)const{return mix(a.y,b.y,clamp((x-a.x)/(b.x-a.x)));}
};
using Lines=std::vector<Line>;
void add(Lines& lines,P a,P b) {
    if(a.x>b.x)std::swap(a,b);
    if(a.x<b.x)lines.push_back({a,b});
}
Lines upper(const Lines& source,size_t first,size_t end) {
    if(end-first==1)return {source[first]};
    size_t mid=(first+end)/2;
    auto a=upper(source,first,mid),b=upper(source,mid,end);
    std::vector<double> events;
    for(const auto* set:{&a,&b})for(auto& s:*set){
        events.push_back(s.a.x);events.push_back(s.b.x);
    }
    std::sort(events.begin(),events.end());
    events.erase(std::unique(events.begin(),events.end()),events.end());
    Lines merged;
    size_t i=0,j=0;
    for(size_t k=1;k<events.size();++k){
        double x=events[k-1],y=events[k];
        while(i<a.size()&&a[i].b.x<=x)++i;
        while(j<b.size()&&b[j].b.x<=x)++j;
        const Line *u=i<a.size()&&a[i].a.x<=x?&a[i]:nullptr;
        const Line *v=j<b.size()&&b[j].a.x<=x?&b[j]:nullptr;
        if(!u)std::swap(u,v);
        if(!u)continue;
        P p{x,u->value(x)},q{y,u->value(y)};
        if(v){
            double r=v->value(x),s=v->value(y),left=p.y-r,right=q.y-s;
            if((left<0&&right>0)||(left>0&&right<0)) {
                double t=left/(left-right);
                P crossover{mix(x,y,t),mix(p.y,q.y,t)};
                add(merged,{x,std::max(p.y,r)},crossover);
                add(merged,crossover,{y,std::max(q.y,s)});
                continue;
            }
            p.y=std::max(p.y,r);q.y=std::max(q.y,s);
        }
        add(merged,p,q);
    }
    return merged;
}
Poly continuous(const Lines& lines,double a,double b) {
    if(lines.empty())throw std::invalid_argument("Missing depth along the gauge edge");
    auto curve=upper(lines,0,lines.size());
    if(std::abs(curve.front().a.x-a)>eps||std::abs(curve.back().b.x-b)>eps)
        throw std::invalid_argument("No section at a gauge endpoint");
    Poly result{{a,curve.front().a.y}};
    for(auto& segment:curve){
        if(std::abs(result.back().x-segment.a.x)>eps||std::abs(result.back().y-segment.a.y)>eps)
            throw std::invalid_argument("Unresolved break in projected depth");
        if(segment.b.x>result.back().x)result.push_back(segment.b);
    }
    result.back().x=b;
    return result;
}
double at(const Poly& p,double t) {
    auto j=std::upper_bound(p.begin(),p.end(),t,[](double x,P q){return x<q.x;});
    if(j==p.end())return p.back().y;
    if(j==p.begin())return p.front().y;
    return Line{j[-1],j[0]}.value(t);
}

struct Range {
    double min=std::numeric_limits<double>::infinity(),max=-std::numeric_limits<double>::infinity();
    double tMin=0,tMax=0;
    Range(const Poly& a,const Poly& b) {
        for(const Poly* p:{&a,&b})for(P q:*p) {
            double d=at(a,q.x)-at(b,q.x);
            if(d<min){min=d;tMin=q.x;}
            if(d>max){max=d;tMax=q.x;}
        }
    }
};

void slice(Lines& lines,const Polygon& poly,double s) {
    P lo{1e9,0},hi{-1e9,0};
    auto take=[&](V p){
        if(p.y<lo.x)lo={p.y,p.z};
        if(p.y>hi.x)hi={p.y,p.z};
    };
    V a=poly.back();
    for(V b:poly) {
        if(a.x==s)take(a);
        if((a.x<s && b.x>s)||(a.x>s && b.x<s))take(a+(b-a)*((s-a.x)/(b.x-a.x)));
        a=b;
    }
    if(lo.x<hi.x)add(lines,lo,hi);
}

// Requested spacing is an upper bound. Split a chord at its largest true
// deviation until the piecewise-linear envelope is resolved to chordLimit.
Poly refine(const Poly& reference,const Gauge& g,int count) {
    Poly result{reference.front()};
    double step=(g.end-g.start)/count;
    for(int i=1;i<=count;++i){
        double x=i==count?g.end:g.start+i*step;
        Poly stack{{x,at(reference,x)}};
        while(!stack.empty()){
            Line chord{result.back(),stack.back()};
            double worst=chordLimit;
            P split{};
            auto p=std::upper_bound(reference.begin(),reference.end(),chord.a.x,[](double t,P q){return t<q.x;});
            for(;p!=reference.end()&&p->x<chord.b.x;++p) {
                double err=std::abs(chord.value(p->x)-p->y);
                if(err>worst){worst=err;split=*p;}
            }
            if(worst>chordLimit) {
                if(std::min(split.x-chord.a.x,chord.b.x-split.x)<.0005)
                    throw std::invalid_argument("Unresolved narrow feature at export precision. Change the band or spacing");
                stack.push_back(split);
            }else{
                result.push_back(stack.back());stack.pop_back();
            }
            if(result.size()+stack.size()>20001)
                throw std::invalid_argument("Too many contour breaks. Choose a smaller band");
        }
    }
    return result;
}
} // namespace
Crop surface(const Selection& target,const fs::path& scan,const std::string& view,const Region& r){
    auto ax=axes(view);
    if(!ax.out[r.w])throw std::invalid_argument("View must be normal to the specified plane");
    if(scan.empty()&&(target.members.size()!=1||target.description.at("kind")!="part"))
        throw std::invalid_argument("Choose one installed part or a registered scan");
    Band band({view,(r.lo.x+r.hi.x)*.5,r.lo.y,r.hi.y,r.hi.x-r.lo.x});
    band.lo.x=r.lo.x;band.hi.x=r.hi.x;
    Sheet sheet(target,band,scan);
    // A catalogue part has oriented faces. A second outward sheet inside
    // the selected box is ambiguous even if the foremost one hides it.
    // For an unoriented scan we can only identify the visible envelope.
    double sign=ax.out[r.w];
    auto lo=std::min(sign*r.lo.z,sign*r.hi.z),hi=std::max(sign*r.lo.z,sign*r.hi.z);
    if(scan.empty())for(const auto& f:sheet.faces)
        if(f.facing&&!f.chosen&&f.area>0&&f.hi.z>=lo-eps&&f.lo.z<=hi+eps)
            throw std::invalid_argument("More than one outward surface in the coupon region");
    Crop crop{{},1e9,-1e9,{{"kind",scan.empty()?"part":"scan"},
        {"sheet",sheet.owner().identity},{"input_triangles",sheet.triangles},
        {"faces_in_band",sheet.faces.size()},{"surface_polygons",sheet.surface.size()}}};
    for(auto index:sheet.surface){
        auto& f=sheet.faces[index];
        crop.bottom=std::min(crop.bottom,f.lo.z);
        crop.top=std::max(crop.top,f.hi.z);
        crop.polygons.push_back(std::move(f.crop));
    }
    if(crop.bottom<lo-eps||crop.top>hi+eps)
        throw std::invalid_argument("The outward face is outside the specified depth window");
    return crop;
}
Trace trace(const Selection& target,const Gauge& g,int intervals,const fs::path& scan) {
    if(!std::isfinite(g.standOff)||g.standOff<0.)throw std::invalid_argument("Invalid gauge stand-off");
    if(intervals<1||intervals>10000)throw std::invalid_argument("Invalid gauge interval count");
    const Band band(g);
    Sheet sheet(target,band,scan);
    std::array<Lines,3> cuts;
    Lines high,low;
    for(auto i:sheet.surface) {
        const auto& poly=sheet.faces[i].crop;
        V a=poly.back();
        for(V b:poly) {
            add(high,{a.y,a.z},{b.y,b.z});
            add(low,{a.y,-a.z},{b.y,-b.z});
            a=b;
        }
        slice(cuts[0],poly,band.lo.x);
        slice(cuts[1],poly,g.station);
        slice(cuts[2],poly,band.hi.x);
    }
    Trace result;
    result.outer=continuous(high,g.start,g.end);
    result.inner=continuous(low,g.start,g.end);
    for(auto& p:result.inner)p.y=-p.y;
    auto variation=Range(result.outer,result.inner);
    result.variation=variation.max;
    result.edge=refine(result.outer,g,intervals);
    Range residual(result.edge,result.outer);
    if(std::max(-residual.min,residual.max)>chordLimit+eps)
        throw std::logic_error("Profile refinement failed");
    // A single numerical translation keeps the flat export and measured
    // contour identical. It is included in the local-to-vehicle transform.
    result.standOff=g.standOff;
    result.lift=std::max(0.,-residual.min)+roundingGuard+result.standOff;
    result.planes.resize(result.edge.size());
    for(int j=0;j<3;++j) {
        auto curve=continuous(cuts[j],g.start,g.end);
        for(size_t i=0;i<result.edge.size();++i)result.planes[i][j]=at(curve,result.edge[i].x);
    }
    result.details={
        {"source","Reconstructed installed component selection"},
        {"selection",target.description},{"contact_surface",sheet.owner().identity},
        {"construction","Continuous projected triangle sheet across the whole band. The three plane depths are diagnostics. Additional travel knots resolve envelope breaks. The bevel marks increasing travel."},
        {"limits","Only selected model solids at rest. Numerical offsets describe this exported edge. No measurement uncertainty, material allowance, engineering limit or physical fit determination."},
        {"band",{{"station_limits_mm",{band.lo.x,band.hi.x}},{"depths_at_stations_mm",{band.lo.x,g.station,band.hi.x}},
                 {"source_triangles_considered",sheet.triangles},
                 {"triangles_in_band",sheet.faces.size()},{"sheet_triangles",sheet.surface.size()},
                 {"max_abs_directional_slope_allowed",slopeLimit},{"coincidence_threshold_mm",separation},
                 {"projected_area_relative_tolerance",1e-8},{"depth_continuity_tolerance_mm",eps},
                 {"max_thickness_variation_at_travel_mm",variation.tMax}}},
        {"edge",{{"requested_spacing_mm",g.spacing},{"sample_step_is_maximum",true},
                 {"regular_intervals",intervals},{"additional_knots",result.edge.size()-1-intervals},
                 {"chord_limit_mm",chordLimit},{"min_chord_minus_envelope_mm",residual.min},
                 {"max_chord_minus_envelope_mm",residual.max},{"numeric_guard_mm",roundingGuard},
                 {"added_stand_off_mm",result.standOff},{"outward_shift_in_transform_mm",result.lift},
                 {"depth_convention","Signed in the outward direction. outermost_mm is the full-width model maximum. edge_mm is the installed strip depth."}}}};
    if(!scan.empty()){
        result.details["source"]="Input registered STL in mm";
        result.details["selection"]={{"kind","scan"},{"fit_verified",false},{"orientation","STL winding ignored"}};
        result.details["limits"]="Only the reconstructed scan sheet inside the band. No solid back or material allowance assumed. Unknown scan uncertainty and physical fit.";
    }
    return result;
}

// A generic polygon cap can make very thin ears between three nearly
// collinear samples. They can collapse when coordinates are rounded for
// STL. Span the web in strips instead. Each station has a corresponding
// vertex on the straight or bevelled back of the gauge.
Solid strip(const Poly& profile,double thickness) {
    Net net;
    const size_t n=profile.size()-3;
    const P bevel=profile[n+1];
    auto back=[&](P p) {
        if(std::abs(p.x-bevel.x)<.0005)return bevel;
        return P{p.x,bevel.y-std::max(0.,p.x-bevel.x)};
    };
    auto vertex=[](P p,double z){return V{p.x,p.y,z};};
    auto side=[&](P a,P b){
        net.quad(vertex(a,0),vertex(b,0),vertex(b,thickness),vertex(a,thickness));
    };
    auto cap=[&](P a,P b,P c,P d) {
        for(double z:{0.,thickness})
            net.quad(vertex(a,z),vertex(b,z),vertex(c,z),vertex(d,z),z==0);
    };
    for(size_t i=1;i<n;++i) {
        P a=profile[i-1],b=profile[i],c=back(b),d=back(a);
        side(a,b);
        if(d.x<bevel.x&&c.x>bevel.x) {
            cap(a,b,bevel,bevel);
            cap(b,c,bevel,bevel);
            cap(a,bevel,d,d);
            side(c,bevel);side(bevel,d);
        }else{
            cap(a,b,c,d);side(c,d);
        }
    }
    side(back(profile.front()),profile.front());
    side(profile[n-1],back(profile[n-1]));
    return net.solid("Contour gauge strips");
}

Json checkStrip(const Selection& target,const Solid& flat,V origin,Axes ax,const Trace& trace) {
    // Recheck the contact contour after Manifold has triangulated and
    // simplified the prism. Reducing all projected triangle edges finds the
    // actual inward boundary, including any extra triangulation vertices.
    Lines negated;
    auto mesh=flat.GetMeshGL64();
    V normal=cross(ax.travel,ax.out);
    auto point=[&](size_t i) {
        V q(&mesh.vertProperties[mesh.triVerts[i]*mesh.numProp]);
        return P{dot(origin,ax.travel)+q.x,-dot(origin,ax.out)-q.y};
    };
    for(size_t i=0;i<mesh.triVerts.size();i+=3)
        for(int j=0;j<3;++j)add(negated,point(i+j),point(i+(j+1)%3));
    auto built=continuous(negated,trace.outer.front().x,trace.outer.back().x);
    for(auto& p:built)p.y=-p.y;
    Range gap(built,trace.outer),whole(built,trace.inner);
    if(gap.min<trace.standOff+roundingGuard-eps ||
       gap.max>trace.standOff+2*chordLimit+roundingGuard+1e-6)
        throw std::runtime_error("Constructed strip differs from the checked model contour");

    // Check all selected components, including hidden material. The two
    // mesh writers serialize binary32 vertices, in different local frames.
    auto binary32=[](V p){return V{double(float(p.x)),double(float(p.y)),double(float(p.z))};};
    size_t pairs=0;
    for(int mode:{0,1,2}){
        auto installed=checked(flat.Warp([&](V& p){
            if(mode==1)p=binary32(p);
            p=origin+ax.travel*p.x+ax.out*p.y+normal*p.z;
            if(mode==2)p=binary32(p);
        }),"Positioned contour gauge");
        if(installed.Genus()!=0 || installed.NumDegenerateTris()!=0)
            throw std::runtime_error(std::string("Gauge topology lost in ")+(mode==0?"model":mode==1?"flat binary32":"positioned binary32"));
        auto a=low(installed),b=high(installed);
        for(const auto& [id,member]:target.members){
            bool outside=false;
            for(int k=0;k<3;++k)if(a[k]>member.high[k]||b[k]<member.low[k])outside=true;
            if(outside)continue;
            ++pairs;
            auto collision=installed^member.solid();
            if(collision.Status()!=Solid::Error::NoError||!collision.IsEmpty())
                throw std::invalid_argument("Gauge intersects selected component "+id+" or contact could not be resolved");
        }
    }
    return {{"min_edge_minus_outermost_mm",gap.min},{"max_edge_minus_outermost_mm",gap.max},
            {"max_edge_minus_outermost_at_travel_mm",gap.tMax},{"max_edge_minus_sheet_mm",whole.max},
            {"boolean_pairs_after_bounds",pairs},
            {"overlap_check",target.members.empty()?"Registered scan surface. Projected profile comparison only. No volume test.":"Empty intersection against selection for the model strip and the local and positioned binary32 meshes. Bounds exclude disjoint pairs."}};
}
} // namespace p2::contact
