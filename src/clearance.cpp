#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/excursion.hpp"
#include "../tools/project_cli.hpp"
#include <zlib.h>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <sstream>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <tuple>
#include <unordered_map>

namespace p2::clearance {
namespace {
using links::Rigid;
using links::Settings;
using Face=std::array<uint32_t,3>;
constexpr double eps=1.e-6; // Numerical contact classification, mm. No physical tolerance.
Json xyz(V p){return {p.x,p.y,p.z};}
double norm2(V a){return dot(a,a);}
V low3(V a,V b){return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};}
V high3(V a,V b){return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}
struct Box {
    V lo{1.e30},hi{-1.e30};
    void add(V p){lo=low3(lo,p);hi=high3(hi,p);}
    double d2(const Box& b)const{return norm2(high3(high3(b.lo-hi,lo-b.hi),V(0.)));}
    Box move(const Rigid& t)const{
        Box b;
        for(int k=0;k<8;k++)b.add(t.apply({k&1?hi.x:lo.x,k&2?hi.y:lo.y,k&4?hi.z:lo.z}));
        return b;
    }
};
Rigid inverse(Rigid t){
    t.q=-t.q;t.shift=t.rotate(-t.shift);
    return t;
}
Rigid relative(Rigid from,Rigid to){
    auto r=inverse(to);
    return {r.w*from.q+from.w*r.q+cross(r.q,from.q),r.w*from.w-dot(r.q,from.q),r.apply(from.shift)};
}
struct Hit {
    double d2=std::numeric_limits<double>::infinity();
    V a{},b{};
    size_t triangle=0;
    void offer(V x,V y){
        auto d=norm2(x-y);
        if(d<d2){a=x;b=y;d2=d;}
    }
};
struct Triangle{
    V a,b,c;
    V operator[](int i)const{return i==0?a:i==1?b:c;}
    // Unnormalised edge functions on the supporting plane.
    bool covers(V p,V n)const{
        return dot(n,cross(b-a,p-a))>=0.&&dot(n,cross(c-b,p-b))>=0.&&dot(n,cross(a-c,p-c))>=0.;
    }
    // An edge can pierce a triangle with neither endpoint on its face.
    // Project vertices too. All exterior minima are on pairs of edges.
    void against(const Triangle& other,bool reverse,Hit& h)const{
        auto n=cross(b-a,c-a);
        double scale=norm2(n);
        if(scale==0.)return;
        for(int i=0;i<3;i++){
            V p=other[i],q=other[(i+1)%3];
            double x=dot(n,p-a),y=dot(n,q-a);
            if((x<0.&&y>0.)||(x>0.&&y<0.)){
                auto cut=p+(q-p)*(x/(x-y));
                if(covers(cut,n)){h.offer(cut,cut);return;}
            }
            if(x*x>=scale*h.d2)continue;
            auto foot=p-n*(x/scale);
            if(covers(foot,n)){
                if(reverse)h.offer(p,foot);
                else h.offer(foot,p);
            }
        }
    }
};
void segments(V a,V b,V c,V d,Hit& h){
    auto u=b-a,v=d-c,w=c-a;
    double l=norm2(u),r=norm2(v);
    if(l>0.){
        h.offer(a+u*clamp(dot(w,u)/l),c);
        h.offer(a+u*clamp(dot(d-a,u)/l),d);
    }
    if(r>0.){
        h.offer(a,c+v*clamp(dot(a-c,v)/r));
        h.offer(b,c+v*clamp(dot(b-c,v)/r));
    }
    // Solve the two supporting lines via cross products. Endpoint
    // projections above also cover collinear and parallel segments.
    auto n=cross(u,v);
    double den=norm2(n);
    if(den==0.)return;
    double s=dot(cross(w,v),n),t=dot(cross(w,u),n);
    if(s>0.&&s<den&&t>0.&&t<den)h.offer(a+u*(s/den),c+v*(t/den));
}
void compare(Triangle a,Triangle b,Hit& h){
    a.against(b,false,h);b.against(a,true,h);
    for(int i=0;i<3&&h.d2>0.;i++)for(int j=0;j<3;j++)
        segments(a[i],a[(i+1)%3],b[j],b[(j+1)%3],h);
}

struct Tree {
    struct Node {
        Box box;
        size_t first,count,left=0,right=0;
        bool leaf()const{return left==0;}
    };
    std::vector<V> points;
    std::vector<Face> faces;
    std::vector<Node> nodes;
    explicit Tree(const Solid& solid){
        auto mesh=solid.GetMeshGL64();
        points.reserve(mesh.vertProperties.size()/mesh.numProp);
        for(size_t i=0;i<mesh.vertProperties.size();i+=mesh.numProp)
            points.emplace_back(&mesh.vertProperties[i]);
        faces.reserve(mesh.triVerts.size()/3);
        for(size_t j=0;j<mesh.triVerts.size();j+=3)
            faces.push_back({uint32_t(mesh.triVerts[j]),uint32_t(mesh.triVerts[j+1]),uint32_t(mesh.triVerts[j+2])});
        nodes.reserve(faces.size());
        build(0,faces.size());
    }
    // When the translated solid never meets its neighbour, the smallest
    // gap is attained on the boundary of its swept volume. This boundary
    // is a subset of the two end caps and the strips swept by the edges.
    // Internal strips are also points of the moving surface, so including
    // them cannot lower the result below the true minimum. No convex hull
    // is taken across a slot, hole or other concavity.
    Tree(const Tree& start,V delta):points(start.points),faces(start.faces){
        const auto n=uint32_t(points.size());
        if(size_t(n)!=points.size()||n>UINT32_MAX/2)
            throw std::length_error("Too many candidate vertices for a sweep");
        points.reserve(2*size_t(n));
        for(auto p:start.points)points.push_back(p+delta);
        faces.reserve(5*start.faces.size());
        for(auto f:start.faces){
            faces.push_back({f[0]+n,f[1]+n,f[2]+n});
            for(int j=0;j<3;j++){
                auto a=f[j],b=f[(j+1)%3];
                // A welded, consistently wound shell visits each edge in
                // both directions. A strip parallel to its edge collapses.
                if(a>b||norm2(cross(points[b]-points[a],delta))==0.)continue;
                faces.push_back({a,b,b+n});
                faces.push_back({a,b+n,a+n});
            }
        }
        nodes.reserve(faces.size());
        build(0,faces.size());
    }
    double fractionAt(const Hit& hit)const{
        auto f=faces.at(hit.triangle);
        const size_t n=points.size()/2;
        const bool a=f[0]>=n,b=f[1]>=n,c=f[2]>=n;
        if(a==c&&a==b)return double(a);
        // In both halves of a strip, the singleton time is opposite a
        // complete original edge. Its barycentric weight gives the time.
        int j=a==b?2:(a==c?1:0);
        V base=points[f[(j+1)%3]],e=points[f[(j+2)%3]]-base;
        V normal=cross(e,points[f[j]]-base);
        if(!(norm2(normal)>0.))throw std::runtime_error("Collapsed sweep facet");
        double w=clamp(dot(cross(e,hit.a-base),normal)/norm2(normal));
        return f[j]>=n?w:1.-w;
    }
    size_t build(size_t start,size_t count){
        size_t i=nodes.size();
        Box box;
        for(size_t j=start;j<start+count;j++)for(auto v:faces[j])box.add(points[v]);
        nodes.push_back({box,start,count});
        if(count>4){
            auto d=box.hi-box.lo;
            int k=d.x>d.y?0:1;
            if(d.z>d[k])k=2;
            auto key=[&](const Face& f){return points[f[0]][k]+points[f[1]][k]+points[f[2]][k];};
            auto first=faces.begin()+start;
            auto half=count/2;
            std::nth_element(first,first+half,first+count,[&](const Face& a,const Face& b){
                return key(a)<key(b);
            });
            nodes[i].left=build(start,half);
            nodes[i].right=build(start+half,count-half);
        }
        return i;
    }
    Triangle tri(size_t i)const{
        auto f=faces[i];return {points[f[0]],points[f[1]],points[f[2]]};
    }
    // Both trees are in the tested component's frame. Only the candidate
    // changes frame. Visit the nearer child first and prune by a true
    // three-dimensional AABB lower bound on triangle distance.
    void visit(size_t a,const Tree& other,size_t b,Hit& best)const{
        const auto& x=nodes[a];const auto& y=other.nodes[b];
        if(x.box.d2(y.box)>=best.d2)return;
        if(x.leaf()&&y.leaf()){
            for(size_t i=x.first;i<x.first+x.count&&best.d2>0.;i++){
                double prev=best.d2;
                for(size_t j=y.first;j<y.first+y.count;j++)compare(tri(i),other.tri(j),best);
                if(best.d2<prev)best.triangle=i;
            }
        }else if(!x.leaf()&&(y.leaf()||x.count>=y.count)){
            auto l=x.left,r=x.right;
            if(nodes[l].box.d2(y.box)>nodes[r].box.d2(y.box))std::swap(l,r);
            visit(l,other,b,best);visit(r,other,b,best);
        }else{
            auto l=y.left,r=y.right;
            if(x.box.d2(other.nodes[l].box)>x.box.d2(other.nodes[r].box))std::swap(l,r);
            visit(a,other,l,best);visit(a,other,r,best);
        }
    }
    // In a closed mesh adjacent triangles may intersect on their common
    // vertices or edge only. Use the opposite edges for a one-vertex fan.
    bool crossing(size_t i,size_t j)const{
        auto a=faces[i],b=faces[j];
        auto shared=[&](uint32_t v){return std::find(b.begin(),b.end(),v)!=b.end();};
        unsigned count=0;uint32_t pivot=0;
        for(auto v:a)if(shared(v)){pivot=v;++count;}
        if(count==3)return true;
        if(count==2){
            V e{},x{},y{};
            for(auto v:a)if(!shared(v))x=points[v]-points[pivot];else if(v!=pivot)e=points[v]-points[pivot];
            for(auto v:b)if(std::find(a.begin(),a.end(),v)==a.end())y=points[v]-points[pivot];
            auto n=cross(e,x);
            return std::abs(dot(n,y))<=1.e-10*length(n)&&dot(n,cross(e,y))>0.;
        }
        if(count==1){
            auto opposite=[&](Face f,Triangle t){
                auto k=std::find(f.begin(),f.end(),pivot)-f.begin();
                V p=points[f[(k+1)%3]],q=points[f[(k+2)%3]];
                Hit hit;
                t.against({p,q,p},true,hit);
                for(int m=0;m<3;m++)segments(p,q,t[m],t[(m+1)%3],hit);
                return hit.d2<1.e-20;
            };
            return opposite(a,tri(j))||opposite(b,tri(i));
        }
        Hit h;compare(tri(i),tri(j),h);
        return h.d2<1.e-20;
    }
    void validate(size_t a=0,size_t b=0)const{
        auto& x=nodes[a];auto& y=nodes[b];
        if(x.box.d2(y.box)>0.)return;
        if(x.leaf()&&y.leaf()){
            for(size_t i=x.first;i<x.first+x.count;i++)
                for(size_t j=y.first;j<y.first+y.count;j++){
                    if(a==b&&i>=j)continue;
                    if(crossing(i,j))throw std::invalid_argument("Candidate STL includes a self-intersection");
                }
        }else if(a==b){
            validate(x.left,x.left);validate(x.right,x.right);validate(x.left,x.right);
        }else if(!x.leaf()&&(y.leaf()||x.count>=y.count)){
            validate(x.left,b);validate(x.right,b);
        }else{
            validate(a,y.left);validate(a,y.right);
        }
    }
};
// A triangle under translation has fixed separating axes. Intersect the
// time windows in which the two projections overlap, with a small outward
// guard on each interval. Include edge normals in the triangle plane to
// distinguish disjoint coplanar faces. No subdivision of time is needed.
struct Window {
    double first=0.,last=1.;
    bool constrain(double lo,double hi,double speed){
        lo-=eps;
        hi+=eps;
        if(speed==0.)return lo<=0.&&hi>=0.;
        double a=lo/speed,b=hi/speed;
        if(a>b)std::swap(a,b);
        first=std::max(first,a);
        last=std::min(last,b);
        return first<=last;
    }
    bool overlap(const Box& a,const Box& b,V delta){
        for(int k=0;k<3;k++)
            if(!constrain(b.lo[k]-a.hi[k],b.hi[k]-a.lo[k],delta[k]))return false;
        return true;
    }
    bool faces(const Triangle& a,const Triangle& b,V delta){
        auto axis=[&](V n){
            if(norm2(n)<1.e-40)return true;
            n/=length(n);
            const auto p=dot(a.b-a.a,n),q=dot(a.c-a.a,n);
            const auto u=dot(b.a-a.a,n),v=dot(b.b-a.a,n),w=dot(b.c-a.a,n);
            return constrain(std::min({u,v,w})-std::max({0.,p,q}),
                             std::max({u,v,w})-std::min({0.,p,q}),dot(delta,n));
        };
        const V x[3]={a.b-a.a,a.c-a.b,a.a-a.c},y[3]={b.b-b.a,b.c-b.b,b.a-b.c};
        auto n=cross(x[0],x[1]),m=cross(y[0],y[1]);
        if(!axis(n)||!axis(m))return false;
        for(auto i:x)for(auto j:y)if(!axis(cross(i,j)))return false;
        for(auto i:x)if(!axis(cross(n,i)))return false;
        for(auto j:y)if(!axis(cross(m,j)))return false;
        return true;
    }
};

void trace(const Tree& moving,size_t i,const Tree& fixed,size_t j,V delta,PathHit& first){
    const auto& a=moving.nodes[i];const auto& b=fixed.nodes[j];
    Window time{0.,first.fraction};
    if(!time.overlap(a.box,b.box,delta))return;
    if(a.leaf()&&b.leaf()){
        for(size_t ia=a.first;ia<a.first+a.count;ia++){
            auto p=moving.tri(ia);
            for(size_t ib=b.first;ib<b.first+b.count;ib++){
                auto q=fixed.tri(ib);
                ++first.trianglePairs;
                Window t{time.first,std::min(first.fraction,time.last)};
                if(!t.faces(p,q,delta)||t.first>first.fraction)continue;
                first.found=true;
                first.fraction=t.first;
                Hit h;
                auto d=delta*t.first;
                compare({p.a+d,p.b+d,p.c+d},q,h);
                first.moving=h.a;
                first.fixed=h.b;
            }
        }
    }else if(!a.leaf()&&(b.leaf()||a.count>=b.count)){
        trace(moving,a.left,fixed,j,delta,first);
        trace(moving,a.right,fixed,j,delta,first);
    }else{
        trace(moving,i,fixed,b.left,delta,first);
        trace(moving,i,fixed,b.right,delta,first);
    }
}
struct Key {
    float x,y,z;
    bool operator==(const Key&)const=default;
    struct Hash {
        size_t operator()(Key v)const{
            std::hash<float> hash;
            return (hash(v.x)*2654435761u+hash(v.y))*2654435761u+hash(v.z);
        }
    };
};
// Treat an STL strictly as triangles, ignoring the advisory normal field.
// Welding is exact at input precision. No gap closing or scale guessing.
struct Reader{
    std::ifstream in;
    uint32_t count=0;
    uint32_t crc=0;
    explicit Reader(const fs::path& file):in(file,std::ios::binary){
        static_assert(sizeof(float)==4&&std::endian::native==std::endian::little);
        if(!in||fs::file_size(file)<84)throw std::invalid_argument("Missing or truncated binary STL "+file.filename().string());
        in.exceptions(std::ios::badbit|std::ios::failbit);
        std::array<char,80> header;
        read(header.data(),header.size());read(&count,4);
        if(count<4||count>UINT32_MAX/3||fs::file_size(file)!=84+50ull*count)
            throw std::invalid_argument("Expected a closed binary STL in millimetres with matching triangle count");
    }
    void read(void* data,unsigned size){
        in.read(static_cast<char*>(data),size);
        crc=uint32_t(crc32(crc,static_cast<const Bytef*>(data),size));
    }
    Solid load(bool inspect){
        Mesh mesh;
        std::unordered_map<Key,uint32_t,Key::Hash> vertices;
        vertices.reserve(count/2+32);mesh.numProp=3;
        mesh.triVerts.reserve(count*3ull);mesh.vertProperties.reserve(3ull*(count/2+32));
        std::vector<uint64_t> edges;
        if(inspect)edges.reserve(3ull*count);
        for(uint32_t i=0;i<count;++i){
            float facet[12];uint16_t attribute;
            read(facet,sizeof(facet));read(&attribute,2);
            Face f;
            V local[3];
            for(int j=0;j<3;++j){
                const float *v=facet+3+3*j;
                if(!std::isfinite(v[0])||!std::isfinite(v[1])||!std::isfinite(v[2]))
                    throw std::invalid_argument("Non-finite STL coordinate");
                local[j]={v[0],v[1],v[2]};
                auto [it,newPoint]=vertices.emplace(Key{v[0],v[1],v[2]},uint32_t(vertices.size()));
                if(newPoint)mesh.vertProperties.insert(mesh.vertProperties.end(),v,v+3);
                f[j]=it->second;
                mesh.triVerts.push_back(f[j]);
            }
            if(norm2(cross(local[1]-local[0],local[2]-local[0]))==0.)
                throw std::invalid_argument("STL includes a degenerate triangle at index "+std::to_string(i));
            if(inspect)for(int j=0;j<3;++j){
                auto a=f[j],b=f[(j+1)%3];
                edges.push_back((uint64_t(std::min(a,b))<<33)|(uint64_t(std::max(a,b))<<1)|uint64_t(b<a));
            }
        }
        if(inspect){
            std::sort(edges.begin(),edges.end());
            if(edges.size()%2)throw std::invalid_argument("Open STL boundary");
            for(size_t i=0;i<edges.size();i+=2)
                if((edges[i]&1u)||edges[i]+1!=edges[i+1]||(i&&edges[i]<=edges[i-1]))
                    throw std::invalid_argument("Candidate STL needs two oppositely wound triangles per edge");
        }
        Solid s(mesh);
        if(s.Status()!=Solid::Error::NoError||s.IsEmpty()||!(s.Volume()>0.)||!std::isfinite(s.Volume()))
            throw std::invalid_argument("Invalid closed STL or inward winding");
        if(inspect){
            if(s.Decompose().size()!=1||size_t(s.NumVert())!=vertices.size()||uint32_t(s.NumTri())!=count)
                throw std::invalid_argument("Use a single connected, manifold solid without collapsed faces");
            Tree(s).validate();
        }
        return s;
    }
};
} // namespace
Solid candidate(const fs::path& file){return Reader(file).load(true);}
namespace {
struct Item:project::Frame {
    std::string id,group,title,assembly;
    Box box;
    fs::path file;
    uint32_t checksum=0;
    const Part* origin=nullptr;
    Solid mesh;
    std::unique_ptr<Tree> tree;
    void load(){
        if(tree)return;
        if(origin)mesh=exchangeMesh(*origin);
        else{
            Reader r(file);mesh=r.load(false);
            if(r.crc!=checksum)throw std::runtime_error("STL changed during inspection "+id);
        }
        tree=std::make_unique<Tree>(mesh);
    }
};
bool equivalent(const Json& a,const Json& b){
    if(a.is_number()&&b.is_number())return std::abs(a.get<double>()-b.get<double>())<1.e-8;
    if(a.type()!=b.type()||a.size()!=b.size())return false;
    if(a.is_object()){
        for(auto& [k,v]:a.items())if(!b.contains(k)||!equivalent(v,b.at(k)))return false;
        return true;
    }
    if(a.is_array()){
        for(size_t k=0;k<a.size();++k)if(!equivalent(a[k],b[k]))return false;
        return true;
    }
    return a==b;
}
Box verifyStl(const fs::path& path,uint32_t crc,const Json& geometry){
    // Inspect the actual points to build conservative bounds. Never prune
    // an installed part solely on a box copied from a catalogue.
    Reader r(path);
    if(r.count!=geometry.at("triangles").get<size_t>())throw std::invalid_argument("Stale STL count "+path.string());
    Box b;
    std::array<unsigned char,50*1024> block;
    for(uint32_t i=0;i<r.count;){
        unsigned n=std::min(1024u,r.count-i);
        r.read(block.data(),50*n);
        for(unsigned j=0;j<n;++j){
            float pts[9];
            std::memcpy(pts,block.data()+j*50+12,sizeof(pts));
            for(int k:{0,3,6})b.add({pts[k],pts[k+1],pts[k+2]});
        }
        i+=n;
    }
    if(r.crc!=crc)throw std::invalid_argument("STL differs from catalogue "+path.string());
    for(int k=0;k<3;k++){
        auto a=geometry.at("min_mm").at(k).get<double>();
        auto z=geometry.at("max_mm").at(k).get<double>();
        if(!(std::abs(b.lo[k]-a)<.001&&std::abs(b.hi[k]-z)<.001))
            throw std::invalid_argument("STL bounds differ from catalogue "+path.string());
    }
    return b;
}
struct Vehicle{
    bool installed=false;
    std::string wheel;
    std::vector<Item> items;
    // A static inspection can select one installed component or assembly.
    // Clearance always verifies the complete vehicle, including motion.
    Vehicle(const Request& req,const Model& source,contact::Selection* selected=nullptr,
            const std::string& id={},bool assembly=false){
        Catalogue c;
        if(req.bundle.empty()){
            wheel=req.wheel;
            for(auto& p:source.parts){
                auto& item=items.emplace_back();
                item.origin=&p;item.id=c.next(p);item.group=p.group;item.title=p.name;
                item.track=links::track(p);item.assembly=fileId(classify(p).title);
                item.box={low(p.solid),high(p.solid)};
            }
        }else{
            auto root=req.bundle/"reports";
            auto doc=readJson(root/"parts.json");
            installed=doc.contains("installed_solid_count");
            if(installed)project::checkCatalogue(doc);
            if(doc.at("units")!="mm"||doc.at("axes")!="+X rearward, +Y vehicle right, +Z up"||
               (!installed&&doc.at("origin")!="Front plane, car center plane, nominal ground")||
               !doc.at("components").is_array()||doc.value("component_count",0u)!=doc.at("components").size())
                throw std::invalid_argument("Expected a complete current P2 export in vehicle mm");
            if(!equivalent(links::keyframes(),readJson(root/"motion.json")))
                throw std::invalid_argument("The export uses a different motion model. Regenerate with this build.");
            wheel=doc.at("wheel").get<std::string>();
            if(!req.wheel.empty()&&req.wheel!=wheel)throw std::invalid_argument("Wrong wheel set in bundle");
            std::set<std::string> seen;
            for(auto& row:doc.at("components")){
                Part p{row.at("class").get<std::string>(),row.at("component").get<std::string>(),
                       Paint,{},Print::Skip,{}};
                auto& item=items.emplace_back();
                item.id=c.next(p);item.group=p.group;item.title=p.name;
                item.track=links::track(p);item.assembly=fileId(classify(p).title);
                auto local=fs::path("parts")/"stl"/item.assembly/(item.id+".stl");
                if(row.at("component_id")!=item.id||row.at("motion_track")!=item.track||
                   row.at("assembly_id")!=item.assembly||!seen.insert(item.id).second)
                    throw std::invalid_argument("Stale bundle identity for "+item.id);
                if(installed&&!row.at("individual_stl").get<bool>()){
                    if((selected&&!assembly&&id==item.id)||req.attach==item.id)
                        throw std::invalid_argument(item.id+" shares a surface. Use its owner "+
                                                    row.at("shared_owner").get<std::string>());
                    items.pop_back();
                    continue;
                }
                if(installed)item.install(row);
                if(row.at("stl")!=local.generic_string()||
                   !row.at("individual_stl").get<bool>()||!row.contains("stl_crc32"))
                    throw std::invalid_argument("Stale or incomplete bundle record for "+item.id);
                if(selected&&(assembly?(id!="all"&&id!=item.assembly):id!=item.id)){
                    items.pop_back();
                    continue;
                }
                item.file=req.bundle/local;
                if(fs::canonical(item.file)!=fs::canonical(req.bundle)/local)
                    throw std::invalid_argument("STL must be a regular file inside the bundle");
                item.checksum=row.at("stl_crc32").get<uint32_t>();
                item.box=verifyStl(item.file,item.checksum,row.at("geometry"));
                if(selected){
                    Json identity=Json::object();
                    for(auto key:{"component_id","assembly_id","class","component","role","finish","evidence",
                                  "stl","stl_crc32"})identity[key]=row.at(key);
                    auto loader=[file=item.file,crc=item.checksum]{
                        Reader reader(file);
                        auto data=reader.load(false);
                        if(reader.crc!=crc)throw std::runtime_error("Changed STL "+file.string());
                        return data;
                    };
                    selected->members.emplace(item.id,contact::Member{{},item.box.lo,item.box.hi,
                                                                     std::move(identity),std::move(loader)});
                }
            }
        }
        if(items.empty()&&selected)throw std::invalid_argument("Unknown selection "+id+". Check parts/parts.csv");
        if(items.empty())throw std::invalid_argument("No vehicle components");
    }
};

struct Result {
    size_t index;
    int sample;
    double distance,shared,skin;
    V a,b;
    bool interference()const{return shared>0.;}
    const char* state()const{
        if(interference())return "overlap";
        return distance<=eps?"contact":"separate";
    }
    bool precedes(const Result& x)const{
        return std::tuple(-shared,distance,index,sample)<std::tuple(-x.shared,x.distance,x.index,x.sample);
    }
    Json record(const std::vector<Item>& car)const{
        auto& p=car[index];
        return {{"component_id",p.id},{"component",p.title},{"assembly_id",p.assembly},{"motion_track",p.track},
                {"state",state()},{"sample",sample},{"material_gap_mm",distance},{"common_volume_mm3",shared},
                {"surface_gap_mm",skin},{"on_candidate_mm",xyz(a)},{"on_component_mm",xyz(b)}};
    }
};
struct Located {
    Solid tool;
    Tree tree;
    explicit Located(const Solid& candidate,const Rigid& t):tool(candidate.Transform(t.matrix())),tree(tool){}
    Result against(size_t i,int k,Item& item,const Rigid& world)const{
        item.load();
        Hit h;
        tree.visit(0,*item.tree,0,h);
        if(!std::isfinite(h.d2))throw std::runtime_error("No surface distance for "+item.id);
        // Containment has no surface crossing. Check common material even
        // when the closest two surfaces are well apart.
        double volume=0.;
        if(tree.nodes[0].box.d2(item.tree->nodes[0].box)==0.){
            auto both=tool^item.mesh;
            if(both.Status()!=Solid::Error::NoError)throw std::runtime_error("Boolean failed for "+item.id);
            if(!both.IsEmpty()){
                volume=both.Volume();
                if(!std::isfinite(volume)||volume<0.)throw std::runtime_error("Invalid intersection for "+item.id);
            }
        }
        return {i,k,volume>0.?0.:std::sqrt(h.d2),volume,std::sqrt(h.d2),world.apply(h.a),world.apply(h.b)};
    }
};
struct State {
    Settings open;
    Rigid carrier;
    std::vector<Result> hits;
    size_t tested=0;
};
std::vector<State> positions(const Request& req,const std::vector<Item>& items){
    if(!std::isfinite(req.within)||req.within<0.)throw std::invalid_argument("Invalid report distance");
    if(req.sweep.empty()!=(req.intervals==0)||req.intervals<0||
       req.settings.contains(req.sweep)||(!req.sweep.empty()&&!links::channels().contains(req.sweep)))
        throw std::invalid_argument("Specify one known sweep channel, positive intervals, and only other motions in --open");
    project::Frame attachment;
    if(!req.attach.empty()){
        auto i=std::find_if(items.begin(),items.end(),[&](auto& p){return p.id==req.attach;});
        if(i==items.end())throw std::invalid_argument("Unknown component to follow "+req.attach);
        attachment=*i;
    }
    std::vector<State> result;
    for(int k=0;k<=req.intervals;++k){
        auto& state=result.emplace_back();
        state.open=req.settings;
        if(req.intervals)state.open.emplace(req.sweep,links::channels().at(req.sweep).maximum*(double(k)/req.intervals));
        links::validatePose(state.open);
        state.carrier=attachment.pose(state.open);
    }
    return result;
}
void run(State& state,int k,double within,const Solid& tool,std::vector<Item>& items){
    const Box candidateBox=Box{low(tool),high(tool)}.move(state.carrier);
    std::vector<std::pair<double,size_t>> order;
    std::map<project::FrameKey,Rigid> world;
    for(size_t i=0;i<items.size();++i){
        auto& p=items[i];
        auto [it,added]=world.emplace(p.key(),Rigid{});
        if(added)it->second=p.pose(state.open);
        auto box=p.track.empty()?p.box:p.box.move(it->second);
        order.emplace_back(std::sqrt(candidateBox.d2(box)),i);
    }
    std::sort(order.begin(),order.end());
    std::map<project::FrameKey,Located> local;
    double nearest=std::numeric_limits<double>::infinity();
    for(auto [bound,i]:order){
        // Include the nearest part even outside the requested distance.
        // A contact is always inspected even with --within 0.
        if(bound>std::max(within,nearest)+eps)break;
        auto& p=items[i];
        auto& t=world.at(p.key());
        auto it=local.try_emplace(p.key(),tool,relative(state.carrier,t)).first;
        auto test=it->second.against(i,k,p,t);
        nearest=std::min(nearest,test.distance);
        state.hits.push_back(test);
    }
    state.tested=state.hits.size();
    if(!state.tested)throw std::logic_error("No candidate comparisons");
    std::sort(state.hits.begin(),state.hits.end(),[](const Result& a,const Result& b){return a.precedes(b);});
    std::erase_if(state.hits,[&](const Result& r){return r.distance>std::max(within,nearest)+eps;});
}
void review(const Request& req,const State& state,const std::vector<Item>& car,const Solid& tool){
    Model m;
    m.add("Clearance study","Candidate",Gold,tool.Transform(state.carrier.matrix()),Print::Skip,"User test solid");
    for(const auto& r:state.hits){
        auto& p=car[r.index];
        auto t=p.pose(state.open);
        m.add("Clearance study",p.id,r.interference()?Red:r.distance<=eps?Led:Graphite,
              p.mesh.Transform(t.matrix()),Print::Skip,"Reconstructed reference in one sampled pose");
    }
    writeGlb(req.output/"review.glb",m);
    if(!state.hits.front().interference())return;
    auto& p=car[state.hits.front().index];
    auto t=p.pose(state.open);
    auto both=tool.Transform(relative(state.carrier,t).matrix())^p.mesh;
    writeStl(req.output/"peak-overlap.stl",both.Transform(t.matrix()));
}

// A pose sample alone cannot exclude a collision between two angles.
// Evaluate each remaining pair at the interval centre. Material distance
// can fall by at most the sum of the two excursion bounds. Contact, even
// at the part being followed, is never an exemption.
struct SweepGuard {
    const Request& req;
    const Solid& tool;
    std::vector<Item>& car;
    Box toolBox;
    project::Frame attachment;
    std::vector<links::Excursion> bounds;
    size_t intervals=0,tests=0,boxes=0,pruned=0,unresolved=0,unchanged=0;
    double limit,lower=std::numeric_limits<double>::infinity();
    Json example=nullptr;
    std::optional<State> witness;
    static constexpr int levels=16;
    static constexpr size_t maxSteps=32768,maxTests=100000;
    SweepGuard(const Request& r,const Solid& candidate,std::vector<Item>& items):
        req(r),tool(candidate),car(items),toolBox{low(tool),high(tool)},limit(*req.guard){
        bounds.reserve(car.size()+1);
        for(const auto& p:car){
            if(p.id==req.attach)attachment=p;
            // Excursion uses the native pivot frame, before any fixed
            // linkage registration or parked seat displacement.
            bounds.emplace_back(p.track,req.sweep,req.settings,p.box.lo-p.offset,p.box.hi-p.offset);
        }
        bounds.emplace_back(attachment.track,req.sweep,req.settings,
                            toolBox.lo-attachment.offset,toolBox.hi-attachment.offset);
    }
    void unknown(size_t index,double a,double b,const char* reason){
        if(!unresolved)example={{"component_id",car[index].id},{"from",a},{"to",b},{"reason",reason}};
        ++unresolved;
    }
    bool separate(double gap,double motion){
        if(!std::isfinite(motion)||motion<0.)return false;
        const double floor=gap-motion-eps;
        if(floor<=limit)return false;
        lower=std::min(lower,floor);
        return true;
    }
    bool refine(double a,double b,const std::vector<size_t>& candidates,int depth){
        if(candidates.empty())return true;
        if(intervals>=maxSteps||tests>=maxTests){
            unknown(candidates.front(),a,b,"Subdivision budget");
            return false;
        }
        ++intervals;
        const double mid=(a+b)*.5;
        const double half=std::max(mid-a,b-mid);
        Settings pose=req.settings;
        pose[req.sweep]=mid;
        links::validatePose(pose);
        auto frame=attachment.pose(pose);
        auto box=toolBox.move(frame);
        const double travel=bounds.back().bound(mid,half);
        std::map<project::FrameKey,Rigid> world;
        std::map<project::FrameKey,Located> local;
        std::vector<size_t> tight;
        for(size_t i:candidates){
            Item& item=car[i];
            auto [it,added]=world.emplace(item.key(),Rigid{});
            if(added)it->second=item.pose(pose);
            const auto& t=it->second;
            double span=travel+bounds[i].bound(mid,half);
            auto target=item.track.empty()?item.box:item.box.move(t);
            ++boxes;
            if(separate(std::sqrt(box.d2(target)),span)){++pruned;continue;}
            if(tests>=maxTests){
                unknown(i,a,b,"Detailed test budget");
                return false;
            }
            auto& placed=local.try_emplace(item.key(),tool,relative(frame,t)).first->second;
            ++tests;
            auto result=placed.against(i,-1,item,t);
            if(result.distance<=limit+eps){
                witness=State{pose,frame,{result},1};
                return false;
            }
            if(!separate(result.distance,span))tight.push_back(i);
        }
        if(tight.empty())return true;
        if(depth>=levels){
            unknown(tight.front(),a,b,"Movement bound still reaches the requested clearance");
            return false;
        }
        // Do not retain transformed triangle trees through the recursion.
        local.clear();
        const bool left=refine(a,mid,tight,depth+1);
        if(witness)return false;
        const bool right=refine(mid,b,tight,depth+1);
        return left&&right;
    }
    Json check(const std::vector<State>& states,size_t worst){
        auto& sampled=states.at(worst);
        std::vector<size_t> varying;
        for(size_t i=0;i<car.size();++i){
            // Equal drivers with different post-motion translations need
            // separate tests. Their relative motion can vary with rotation.
            if(bounds[i].driver==bounds.back().driver&&
               (bounds[i].driver.empty()||norm2(car[i].offset-attachment.offset)==0.))++unchanged;
            else varying.push_back(i);
        }
        auto& nearest=sampled.hits.front();
        if(nearest.distance<=limit+eps)
            witness=State{sampled.open,sampled.carrier,{nearest},1};
        // This is also a lower bound for pairs with constant relative
        // pose. No closer pair can be missing from the uniform samples.
        lower=nearest.distance-eps;
        for(size_t i=1;i<states.size()&&!witness;++i)
            refine(states[i-1].open.at(req.sweep),states[i].open.at(req.sweep),varying,0);
        const char* result=witness?"within_margin":unresolved?"unresolved":"above_margin";
        Json record={{"status",result},{"requested_gap_mm",limit},{"numerical_guard_mm",eps},
            {"fit_verified",false},{"intervals_examined",intervals},{"extra_detailed_tests",tests},
            {"boxes_tested",boxes},{"boxes_pruned",pruned},{"constant_relative_pairs",unchanged},
            {"max_depth_per_interval",levels},{"midpoint_budget",maxSteps},{"test_budget",maxTests},
            {"unresolved_intervals",unresolved},{"first_unresolved",example},
            {"scope","Single prescribed model motion. Conservative displacement bounds with floating-point distance tests. Stops at a witness. No physical clearance assurance."}};
        if(!witness&&!unresolved)record["minimum_gap_lower_bound_mm"]=lower;
        if(witness){
            auto& v=witness->hits.front();
            auto detail=v.record(car);
            if(v.sample<0)detail["sample"]=nullptr;
            detail["settings"]=witness->open;
            detail["candidate_transform"]=witness->carrier.json();
            detail["origin"]=v.sample<0?"between samples":"uniform sample";
            record["witness"]=detail;
        }
        return record;
    }
    void save(Json& entry){
        if(!witness)return;
        auto extra=req;
        extra.output/="guard";
        fs::create_directories(extra.output);
        review(extra,*witness,car,tool);
        entry["review"]="guard/review.glb";
        if(witness->hits.front().interference())entry["overlap"]="guard/peak-overlap.stl";
    }
};

// A one-mesh review file can be re-opened in the matching offline viewer.
// It carries resolved world transforms rather than rounded slider angles.
// CRC is a stale-data check for an ordered collection of STL files only.
Json inspection(const Request& req,const Solid& tool,const Vehicle& vehicle,
                const std::vector<State>& states,const State& selected,const Json& guard){
    const auto& items=vehicle.items;
    uint32_t crc=0;
    std::set<std::string> tracks;
    for(const auto& item:items){
        auto row=item.id+"="+std::to_string(item.checksum)+"\n";
        crc=uint32_t(crc32(crc,reinterpret_cast<const Bytef*>(row.data()),unsigned(row.size())));
        if(!item.track.empty())tracks.insert(item.track);
    }
    auto frame=[&](const State& state){
        Json entries=Json::object();
        // Inspection overlays are replayed on native viewer tracks. Only
        // the candidate and the checked STLs start in installed coordinates.
        for(const auto& id:tracks)entries[id]=links::resolve(id,state.open).json();
        return Json{{"transforms",entries},{"candidate",state.carrier.json()},
            {"settings",state.open.empty()?Json::object():Json(state.open)}};
    };
    auto critical=selected.hits.front().record(items);
    if(selected.hits.front().sample<0)critical["sample"]=nullptr;
    Json data={{"version",1},{"fit_verified",false},{"units","mm"},
               {"axes","+X rearward, +Y vehicle right, +Z up"},
               {"catalogue_crc32",crc},{"component_count",items.size()},{"wheel",vehicle.wheel},
               {"follows",req.attach},{"file",req.file.filename().string()},
               {"sweep",req.sweep},{"samples",states.size()},{"guard",guard},
               {"critical",critical},{"review",frame(selected)}};
    if(!req.sweep.empty()){
        data["start"]=frame(states.front());data["end"]=frame(states.back());
    }
    // The two planes coincide only at this exact review pose. Preserve
    // both surface witnesses. Do not move the plane to force a section.
    const auto& hit=selected.hits.front();
    const auto& part=items.at(hit.index);
    const auto pose=part.pose(selected.open);
    auto cut=contact::pairSection(req.output/"inspection.dxf",part.id,tool.Transform(selected.carrier.matrix()),
                                  part.mesh.Transform(pose.matrix()),hit.a,hit.b,9000);
    if(!cut.is_null())data["section"]=cut;
    Model overlay;
    overlay.add("Clearance study","Candidate",Gold,tool,Print::Skip,"Original position in the nominal model");
    writeGlb(req.output/"inspection.glb",overlay,data);
    return cut;
}

// Rigid translation past a stationary assembly. Each candidate BVH is
// shared across components that have the same fixed pose. Travel is always
// specified in vehicle axes, even when the candidate follows a door.
struct Passage {
    size_t index;
    double fraction,gap,initialVolume;
    V moving,fixed;
    bool encountered;
    const char* outcome()const{
        if(initialVolume>0.)return "initial_overlap";
        if(!encountered)return "separate";
        return fraction==0.?"initial_contact":"encounter";
    }
    bool before(const Passage& b)const{
        if(encountered!=b.encountered)return encountered;
        if(encountered)return std::tuple(fraction,-initialVolume,index)<std::tuple(b.fraction,-b.initialVolume,b.index);
        return std::tie(gap,fraction,index)<std::tie(b.gap,b.fraction,b.index);
    }
    Json record(const Item& p,double distance)const{
        return {{"component_id",p.id},{"component",p.title},{"assembly_id",p.assembly},{"motion_track",p.track},
                {"state",outcome()},{"fraction",fraction},{"distance_along_path_mm",fraction*distance},
                {"minimum_material_gap_mm",gap},{"initial_common_volume_mm3",initialVolume},
                {"witness_separation_mm",length(moving-fixed)},{"on_candidate_mm",xyz(moving)},
                {"on_component_mm",xyz(fixed)}};
    }
};
struct Translating {
    Located start;
    V delta;
    std::unique_ptr<Tree> strips;
    Translating(const Solid& candidate,const Rigid& t,V shift):start(candidate,t),delta(shift){}
    Passage inspect(size_t i,Item& item,const Rigid& world,size_t& count){
        item.load();
        if(start.tree.nodes[0].box.d2(item.box)<=eps*eps){
            auto r=start.against(i,0,item,world);
            if(r.interference()||r.distance<=eps)return {i,0.,0.,r.shared,r.a,r.b,true};
        }
        PathHit first;
        trace(start.tree,0,*item.tree,0,delta,first);
        count+=first.trianglePairs;
        if(first.found)return {i,first.fraction,0.,0.,world.apply(first.moving),world.apply(first.fixed),true};
        if(!strips)strips=std::make_unique<Tree>(start.tree,delta);
        Hit h;
        strips->visit(0,*item.tree,0,h);
        if(!std::isfinite(h.d2))throw std::runtime_error("No swept distance for "+item.id);
        const double t=strips->fractionAt(h);
        const double d=std::sqrt(h.d2);
        return {i,t,d>eps?d:0.,0.,world.apply(h.a),world.apply(h.b),d<=eps};
    }
};

Json travelStudy(const Request& req,const Solid& tool,Vehicle& car,const State& start){
    const V delta=*req.travel;
    const auto distance=length(delta);
    if(!std::isfinite(distance)||distance<=0.||!req.sweep.empty()||req.intervals)
        throw std::invalid_argument("Travel requires a nonzero finite vector at one fixed pose");
    auto& items=car.items;
    auto candidateBox=Box{low(tool),high(tool)}.move(start.carrier);
    const Box sweptBox{low3(candidateBox.lo,candidateBox.lo+delta),high3(candidateBox.hi,candidateBox.hi+delta)};
    std::vector<std::pair<double,size_t>> order;
    std::map<project::FrameKey,Rigid> world;
    for(size_t i=0;i<items.size();++i){
        auto& p=items[i];
        auto [it,newTrack]=world.try_emplace(p.key());
        if(newTrack)it->second=p.pose(start.open);
        auto box=p.track.empty()?p.box:p.box.move(it->second);
        order.emplace_back(std::sqrt(sweptBox.d2(box)),i);
    }
    std::sort(order.begin(),order.end());
    std::map<project::FrameKey,Translating> local;
    double nearest=std::numeric_limits<double>::infinity();
    std::vector<Passage> paths;
    size_t triangles=0,encounters=0,overlaps=0;
    for(auto [bound,i]:order){
        if(bound>std::max(nearest,req.within)+eps)break;
        auto& p=items[i];
        auto& pose=world.at(p.key());
        auto it=local.try_emplace(p.key(),tool,relative(start.carrier,pose),inverse(pose).rotate(delta)).first;
        auto trial=it->second.inspect(i,p,pose,triangles);
        if(trial.encountered)encounters++;
        if(trial.initialVolume>0.)overlaps++;
        nearest=std::min(nearest,trial.gap);
        paths.push_back(trial);
    }
    if(paths.empty())throw std::logic_error("Missing travel results");
    const auto tested=paths.size();
    std::erase_if(paths,[&](const Passage& r){return r.gap>std::max(nearest,req.within)+eps;});
    std::sort(paths.begin(),paths.end(),[](const Passage& a,const Passage& b){return a.before(b);});
    const auto& first=paths.front();
    auto end=start.carrier,reviewPose=start.carrier;
    end.shift+=delta;
    reviewPose.shift+=delta*first.fraction;
    Json byPart=Json::array();
    std::ostringstream csv;
    csv<<std::setprecision(15)<<"component_id,assembly_id,state,fraction,distance_along_path_mm,"
        "minimum_material_gap_mm,initial_common_volume_mm3,witness_separation_mm,"
        "candidate_x_mm,candidate_y_mm,candidate_z_mm,part_x_mm,part_y_mm,part_z_mm\n";
    for(const auto& path:paths){
        auto& p=items[path.index];
        byPart.push_back(path.record(p,distance));
        csv<<p.id<<','<<p.assembly<<','<<path.outcome()<<','<<path.fraction<<','<<distance*path.fraction
           <<','<<path.gap<<','<<path.initialVolume<<','<<length(path.moving-path.fixed);
        for(auto pt:{path.moving,path.fixed})csv<<','<<pt.x<<','<<pt.y<<','<<pt.z;
        csv<<'\n';
    }
    Json doc={{"units","mm"},{"axes","+X rearward, +Y vehicle right, +Z up"},
              {"fit_verified",false},{"continuous_sweep",true},{"motion","fixed-pose straight translation"},
              {"limits","Reconstructed triangles. No deformation, rotation, tolerances or unmodelled features. A guarded encounter includes tangency. Only initial overlaps have a volume measurement."},
              {"source",req.bundle.empty()?"C++ exchange surfaces":"Catalogue and checked component STLs"},
              {"wheel",car.wheel},{"component_count",items.size()},{"within_mm",req.within},
              {"projection_guard_mm",eps},{"reported_scope","All encounters, all gaps within the search distance and a closest pair. No exclusions."},
              {"ranking","First guarded encounter, else closest surface approach. Fraction refers to that event. Ties may have multiple valid witnesses."},
              {"candidate",{{"file",req.file.filename().string()},{"triangles",tool.NumTri()},
                            {"volume_mm3",tool.Volume()},{"installed_min_mm",xyz(low(tool))},{"installed_max_mm",xyz(high(tool))},
                            {"follows_component",req.attach}}},
              {"settings",start.open.empty()?Json::object():Json(start.open)},
              {"travel_mm",xyz(delta)},{"travel_length_mm",distance},{"start_transform",start.carrier.json()},
              {"end_transform",end.json()},{"review_transform",reviewPose.json()},
              {"broad_phase_pairs",items.size()},{"detailed_tests",tested},{"contact_triangle_tests",triangles},
              {"encountered_components",encounters},{"initial_overlaps",overlaps},
              {"critical_pair",first.record(items[first.index],distance)},{"by_component",std::move(byPart)}};
    if(!req.output.empty()){
        fs::create_directories(req.output);
        Model m;
        m.add("Clearance study","Candidate",Gold,tool.Transform(reviewPose.matrix()),Print::Skip,"First encounter or nearest position");
        for(auto& path:paths){
            auto& p=items[path.index];
            m.add("Clearance study",p.id,first.index==path.index?Red:(path.encountered?Led:Graphite),
                  p.mesh.Transform(world.at(p.key()).matrix()),Print::Skip,"Fixed reference");
        }
        writeGlb(req.output/"review.glb",m);
        std::ofstream out(req.output/"pairs.csv");
        out.exceptions(std::ios::badbit|std::ios::failbit);
        out<<csv.str();out.close();
        doc["files"]={{"pairs","pairs.csv"},{"review","review.glb"}};
        writeJson(req.output/"clearance.json",doc);
    }
    return doc;
}
} // namespace

Json evaluate(const Request& request,const Solid& tool,const Model& source){
    Request req=request;
    auto directory=req.output;
    if(!directory.empty()&&fs::exists(directory)&&(!fs::is_directory(directory)||!fs::is_empty(directory)))
        throw std::invalid_argument("Use a new or empty directory for the clearance study");
    if(req.guard&&(req.sweep.empty()||req.travel||!std::isfinite(*req.guard)||*req.guard<0.))
        throw std::invalid_argument("A nonnegative gap guard requires a single sweep");
    Vehicle vehicle(req,source);
    if(vehicle.installed)project::parked(req.settings,req.sweep);
    auto& items=vehicle.items;
    auto states=positions(req,items);
    if(req.travel)return travelStudy(req,tool,vehicle,states.front());
    Json samples=Json::array();
    size_t tests=0,interferences=0,contacts=0;
    std::set<size_t> clashes;
    std::map<size_t,Result> closest;
    size_t worst=0;
    std::ostringstream csv;
    csv<<std::setprecision(12)<<"sample,sweep_value,component_id,assembly_id,state,material_gap_mm,common_volume_mm3,"
           "surface_gap_mm,candidate_x_mm,candidate_y_mm,candidate_z_mm,part_x_mm,part_y_mm,part_z_mm\n";
    for(size_t k=0;k<states.size();++k){
        auto& state=states[k];
        run(state,int(k),req.within,tool,items);
        tests+=state.tested;
        if(state.hits.front().precedes(states[worst].hits.front()))worst=k;
        Json list=Json::array();
        for(auto& v:state.hits){
            if(v.interference()){interferences++;clashes.insert(v.index);}
            else if(v.distance<=eps)contacts++;
            auto [it,added]=closest.emplace(v.index,v);
            if(!added&&v.precedes(it->second))it->second=v;
            auto& item=items[v.index];
            csv<<k<<',';
            if(!req.sweep.empty())csv<<state.open.at(req.sweep);
            csv<<','<<item.id<<','<<item.assembly<<','<<v.state()<<','<<v.distance<<','<<v.shared<<','<<v.skin;
            for(V pt:{v.a,v.b})csv<<','<<pt.x<<','<<pt.y<<','<<pt.z;
            csv<<'\n';
            list.push_back(v.record(items));
        }
        samples.push_back({{"sample",k},{"settings",state.open.empty()?Json::object():Json(state.open)},
                           {"candidate_transform",state.carrier.json()},{"detailed_tests",state.tested},
                           {"reported",std::move(list)}});
    }
    Json byPart=Json::array();
    for(auto& [id,r]:closest)byPart.push_back(r.record(items));
    auto& peak=states[worst].hits.front();
    Json doc={{"units","mm"},{"axes","+X rearward, +Y vehicle right, +Z up"},
              {"fit_verified",false},{"continuous_sweep",false},
              {"limits","Sampled model geometry only. The model, attachments, motion, loading and physical clearances need measurement. No test between samples."},
              {"source",req.bundle.empty()?"C++ exchange surfaces":"Catalogue and checked component STLs"},
              {"wheel",vehicle.wheel},{"component_count",items.size()},{"within_mm",req.within},
              {"contact_epsilon_mm",eps},{"reported_scope","All material gaps through the requested distance plus numerical contact tolerance, and the closest result at each sample. No exclusions."},
              {"ranking","Largest common volume, then smallest material gap. Witness points measure surface distance, which can be positive for containment."},
              {"candidate",{{"file",req.file.filename().string()},{"triangles",tool.NumTri()},
                            {"volume_mm3",tool.Volume()},{"installed_min_mm",xyz(low(tool))},{"installed_max_mm",xyz(high(tool))},
                            {"follows_component",req.attach}}},
              {"sweep",req.sweep},{"intervals",req.intervals},
              {"sweep_unit",req.sweep.empty()?"":links::channels().at(req.sweep).unit},
              {"sample_count",states.size()},{"broad_phase_pairs",states.size()*items.size()},{"detailed_tests",tests},
              {"overlap_pairs",interferences},{"overlapping_components",clashes.size()},{"contact_pairs",contacts},
              {"review_sample",worst},{"critical_pair",peak.record(items)},{"by_component",std::move(byPart)},{"samples",std::move(samples)}};
    std::optional<State> additional;
    if(req.guard){
        SweepGuard guard(req,tool,items);
        doc["guard"]=guard.check(states,worst);
        doc["limits"]="The regular samples and root review report discrete positions. See guard for interval bounds and any separate witness. The mechanism and gaps remain unverified.";
        if(!directory.empty())guard.save(doc["guard"]);
        additional=std::move(guard.witness);
    }
    if(!directory.empty()){
        fs::create_directories(directory);
        review(req,states[worst],items,tool);
        std::ofstream out(directory/"pairs.csv");out.exceptions(std::ios::badbit|std::ios::failbit);
        out<<csv.str();out.close();
        doc["files"]={{"pairs","pairs.csv"},{"review","review.glb"}};
        if(!req.bundle.empty()){
            auto cut=inspection(req,tool,vehicle,states,additional?*additional:states[worst],req.guard?doc["guard"]:Json(nullptr));
            if(!cut.is_null()){
                doc["files"]["inspection_section"]=cut.at("file");
                doc["inspection_section"]=std::move(cut);
            }
            doc["files"]["inspector"]="inspection.glb";
        }
        if(peak.interference())doc["files"]["critical_intersection"]="peak-overlap.stl";
        writeJson(directory/"clearance.json",doc);
    }
    return doc;
}
PathHit linearContact(const Solid& a,const Solid& b,V travel){
    if(a.IsEmpty()||b.IsEmpty()||!std::isfinite(norm2(travel)))
        throw std::invalid_argument("Expected two nonempty solids and finite travel");
    PathHit result;
    trace(Tree(a),0,Tree(b),0,travel,result);
    return result;
}

Json checkStack(const Model& group){
    // Relative motion cancels common motion. For an installed assembly
    // already free from intersections, only a boundary encounter can
    // introduce an overlap during an exploded-view translation.
    auto n=group.parts.size();
    std::vector<Tree> trees;
    std::vector<V> vectors;
    for(auto& p:group.parts){
        trees.emplace_back(exchangeMesh(p));
        vectors.push_back(classify(p).stack);
    }
    size_t rigid=0,boxes=0,tests=0;
    Json hits=Json::array();
    for(size_t i=0;i<n;i++)for(size_t j=i+1;j<n;j++){
        V delta=vectors[i]-vectors[j];
        if(norm2(delta)==0.){rigid++;continue;}
        PathHit h;
        trace(trees[i],0,trees[j],0,delta,h);
        if(!h.trianglePairs)boxes++;
        tests+=h.trianglePairs;
        if(h.found)hits.push_back({{"part",group.parts[i].name},{"other",group.parts[j].name},
            {"fraction",h.fraction},{"near_mm",xyz(h.fixed+vectors[j]*h.fraction)}});
    }
    return {{"parts",n},{"pairs",n*(n-1)/2},{"shared_motion",rigid},{"box_exclusions",boxes},
            {"triangle_tests",tests},{"hits",hits},{"projection_guard_mm",eps},{"fit_verified",false}};
}
double surfaceSeparation(const Solid& a,const Solid& b){
    if(a.IsEmpty()||b.IsEmpty())throw std::invalid_argument("Distance requires two nonempty solids");
    Tree first(a),second(b);
    Hit h;
    first.visit(0,second,0,h);
    if(!std::isfinite(h.d2))throw std::runtime_error("No surface distance");
    return std::sqrt(h.d2);
}
contact::Selection bundleSelection(const fs::path& folder,const std::string& id,bool assembly){
    if(folder.empty())throw std::invalid_argument("Expected exported bundle folder");
    contact::Selection result;
    Request request;
    request.bundle=folder;
    Vehicle loaded(request,{},&result,id,assembly);
    auto wheels=readJson(folder/"reports"/"wheels.json");
    Json wheel;
    for(auto& setup:wheels)if(setup.at("id")==loaded.wheel){
        if(!wheel.is_null())throw std::invalid_argument("Ambiguous wheel record");
        wheel=setup;
    }
    if(wheel.is_null())throw std::invalid_argument("Missing installed wheel record");
    wheel.erase("model_check");
    result.description={{"kind",assembly?"assembly":"part"},{"id",id},{"components",result.members.size()},
                        {"geometry","Installed STL files in vehicle mm. Bounds and CRC checked for the selection."},
                        {"finish_basis","Model appearance only. Physical material and grade unknown."},
                        {"wheel",wheel},{"fit_verified",false}};
    return result;
}
} // namespace p2::clearance
