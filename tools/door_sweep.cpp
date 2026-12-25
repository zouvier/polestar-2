// Enclose two independently opening door leaves over their continuous
// angular ranges. All inputs are the actual installed, millimetre STLs.
// The separating-axis search can decline to prove a pair. A failed search
// is not itself a contact witness, so also exercise explicit nearby poses.
#include "p2/clearance.hpp"
#include <iostream>
#include <string>
#include <stdexcept>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <vector>
namespace {
using V=std::array<double,3>;
using Face=std::array<V,3>;
using Matrix=std::array<std::array<double,4>,3>;
V operator-(const V& a,const V& b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
double dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
V cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
V move(const Matrix& h,V p){
    V q;
    for(int k=0;k<3;k++)q[k]=h[k][3]+p[0]*h[k][0]+p[1]*h[k][1]+p[2]*h[k][2];
    return q;
}
struct Box{
    V a={1.e20,1.e20,1.e20},b={-1.e20,-1.e20,-1.e20};
    void include(V p){
        for(int j=0;j<3;j++){a[j]=std::min(a[j],p[j]);b[j]=std::max(b[j],p[j]);}
    }
    void include(const Box& w,const Matrix& h){
        for(int j=0;j<3;j++){
            double L=h[j][3],H=L;
            for(int k=0;k<3;k++){
                double r=h[j][k]*w.a[k],s=h[j][k]*w.b[k];
                L+=std::min(r,s); H+=std::max(r,s);
            }
            a[j]=std::min(a[j],L);b[j]=std::max(b[j],H);
        }
    }
    bool separated(const Box& w,double d)const{
        for(int j=0;j<3;j++)if(a[j]>w.b[j]+d||w.a[j]>b[j]+d)return true;
        return false;
    }
};
struct Node{
    Box local;
    int left=-1,right=-1,lo=0,hi=0;
    double span=0.;
    Box global;
    int key=-1;
};
struct Triangle{Face v; V centre;int index;};
struct Tree{
    std::vector<Node> nodes;
    std::vector<Triangle> tris;
    int split(int lo,int hi){
        int id=int(nodes.size());
        nodes.emplace_back();
        Box b;
        for(int i=lo;i<hi;i++)for(auto v:tris[i].v)b.include(v);
        auto u=b.b-b.a;
        int ax=int(std::max_element(u.begin(),u.end())-u.begin());
        nodes[id].local=b;nodes[id].span=u[ax];nodes[id].lo=lo;nodes[id].hi=hi;
        if(hi-lo>3){
            int k=(lo+hi)/2;
            std::nth_element(tris.begin()+lo,tris.begin()+k,tris.begin()+hi,[ax](const auto& l,const auto& r){
                if(l.centre[ax]!=r.centre[ax])return l.centre[ax]<r.centre[ax];
                return l.index<r.index;
            });
            int left=split(lo,k),right=split(k,hi);
            nodes[id].left=left;nodes[id].right=right;
        }
        return id;
    }
    void build(const p2::Solid& part){
        auto mesh=part.GetMeshGL64();
        if(mesh.triVerts.empty())throw std::invalid_argument("Empty door skin");
        int count=int(mesh.triVerts.size()/3);
        nodes.clear();
        tris.resize(count);
        for(int i=0;i<count;++i){
            Triangle t{};
            t.index=i;
            for(int j=0;j<3;++j){
                size_t q=size_t(mesh.triVerts[i*3+j])*mesh.numProp;
                for(int k=0;k<3;++k){
                    t.v[j][k]=mesh.vertProperties[q+k];
                    t.centre[k]+=t.v[j][k];
                }
            }
            tris[i]=t;
        }
        split(0,count);
    }
};
struct Check{
    Tree rail,obj;
    const Matrix* M=nullptr;
    int key=0,n=0;
    double d=0;
    std::array<int64_t,5> stats{};
    bool separate(Face fixed,Face mobile){
        Face m[8];
        Box b,c;
        for(V f:fixed)c.include(f);
        for(int i=0;i<n;i++)for(int j=0;j<3;j++)b.include(m[i][j]=move(M[i],mobile[j]));
        if(c.separated(b,d))return true;
        ++stats[1];
        auto test=[&](V u){
            double size=dot(u,u);
            if(size<1e-25)return false;
            double l=1.e40,h=-1.e40;
            for(auto p:fixed){l=std::min(l,dot(p,u));h=std::max(h,dot(p,u));}
            double a=1.e40,b=-1.e40;
            for(int i=0;i<n;i++)for(auto p:m[i]){a=std::min(a,dot(p,u));b=std::max(b,dot(p,u));}
            double gap=std::max(a-h,l-b);
            return gap>0 && gap*gap>size*d*d;
        };
        auto edges=[](Face q){return Face{q[1]-q[0],q[2]-q[1],q[0]-q[2]};};
        auto f=edges(fixed);V z=cross(f[0],f[1]);
        if(test(z))return true;
        for(int i=0;i<n;i++){
            auto g=edges(m[i]);V h=cross(g[0],g[1]);
            if(test(h))return true;
            for(auto r:f)for(auto s:g)if(test(cross(r,s)))return true;
            for(auto v:f)if(test(cross(v,z)))return true;
            for(auto v:g)if(test(cross(v,h)))return true;
            for(int j=0;j<i;j++)for(auto a:m[i])for(auto b:m[j]){
                auto u=a-b;
                for(auto x:f)if(test(cross(x,u)))return true;
                for(int k=0;k<=i;k++)for(auto point:m[k])if(test(cross(u,point-b)))return true;
            }
        }
        return false;
    }
    bool walk(int s,int t){
        auto& a=rail.nodes[s];auto& b=obj.nodes[t];
        if(b.key!=key){
            b.global=Box();
            for(int i=0;i<n;i++)b.global.include(b.local,M[i]);
            b.key=key;
        }
        ++stats[0];
        if(a.local.separated(b.global,d))return true;
        if(a.left>=0&&(a.span>b.span||b.left<0))return walk(a.left,t)&&walk(a.right,t);
        if(b.left>=0)return walk(s,b.left)&&walk(s,b.right);
        for(int i=a.lo;i<a.hi;i++)for(int j=b.lo;j<b.hi;j++){
            if(!separate(rail.tris[i].v,obj.tris[j].v)){
                stats[3]=rail.tris[i].index;stats[4]=obj.tris[j].index;
                return false;
            }
        }
        return true;
    }
};


using p2::Json;
using p2::Solid;
using p2::links::transform;
void require(bool pass,const std::string& what){
    if(!pass)throw std::runtime_error(what);
}

Matrix relative(const std::string& a,const std::string& b,double u,double v){
    auto front=transform(a,u),rear=transform(b,v);
    front.q=-front.q; // Inverse of a unit quaternion.
    Matrix m{};
    for(int k=0;k<4;k++){
        p2::V p(0.);
        if(k<3)p[k]=1.;
        auto column=front.rotate(k==3?rear.shift-front.shift:rear.rotate(p));
        for(int i=0;i<3;i++)m[i][k]=column[i];
    }
    return m;
}

struct Range {
    double lo,hi;
    double width()const{return hi-lo;}
    double mid()const{return (lo+hi)*.5;}
};

constexpr double minimum=.02;
struct Traversal {
    Check pair;
    // Keep the moving part in the rear frame and the fixed part in the
    // front frame. It is sufficient to bound their relative transform.
    std::string front,rear;
    double rhoFront=0.,rhoRear=0.;
    int leaves=0,deepest=0;
    double area=0.;
    std::array<Matrix,4> poses{};
    Json failure=nullptr;

    Traversal(const std::string& hand,const Solid& first,const Solid& second):
            front("front-door-"+hand),rear("rear-door-"+hand){
        pair.rail.build(first);
        pair.obj.build(second);
        pair.n=4;
        pair.M=poses.data();
        auto pivot=[&](p2::V q){return hand=="l"?p2::mirrorY(q):q;};
        auto a=pivot(p2::links::frontPin.reference);
        auto b=pivot(p2::links::rearPin.reference);
        // Any rear angle preserves the distance to b. The triangle
        // inequality bounds the distance to a for every rear angle too.
        for(const auto& t:pair.obj.tris)
            for(auto p:t.v)rhoRear=std::max(rhoRear,length(p2::V(p.data())-b));
        rhoFront=length(b-a)+rhoRear;
    }
    bool visit(Range f,Range r,int depth=0){
        // At fixed rear angle, linear interpolation of the inverse front
        // rotation deviates by at most |p''| * angle^2 / 8. Repeat at the
        // two endpoints for the rear rotation. All interpolation weights
        // are nonnegative so the two errors add and bound every point.
        double df=rhoFront*p2::sqr(p2::deg*f.width())/8.;
        double dr=rhoRear*p2::sqr(p2::deg*r.width())/8.;
        pair.d=minimum+.00001+df+dr;
        int i=0;
        for(double u:{f.lo,f.hi})for(double v:{r.lo,r.hi})
            poses[i++]=relative(front,rear,u,v);
        ++pair.key;
        deepest=std::max(deepest,depth);
        if(pair.walk(0,0)){
            ++leaves;
            area+=f.width()*r.width();
            return true;
        }
        if(depth>=32||pair.key>=500000){
            failure={{"front_range_deg",{f.lo,f.hi}},{"rear_range_deg",{r.lo,r.hi}},
                     {"triangles",{pair.stats[3],pair.stats[4]}}};
            return false;
        }
        if(df>=dr)
            return visit({f.lo,f.mid()},r,depth+1)&&visit({f.mid(),f.hi},r,depth+1);
        return visit(f,{r.lo,r.mid()},depth+1)&&visit(f,{r.mid(),r.hi},depth+1);
    }
    Json check(const Solid& first,const Solid& second){
        auto f=p2::links::channels().at(front).maximum;
        auto r=p2::links::channels().at(rear).maximum;
        auto overlap=first^second;
        require(overlap.Status()==Solid::Error::NoError&&overlap.IsEmpty(),"Not disjoint at rest");
        bool ok=visit({0.,f},{0.,r});
        require(!ok||std::abs(area-f*r)<1.e-7,"Missing motion interval");
        return {{"separated",ok},{"unresolved",failure},{"front_max_deg",f},{"rear_max_deg",r},
                {"motion_area_deg2",area},{"cells",pair.key+1},{"separated_cells",leaves},
                {"subdivision_depth",deepest},{"node_pairs",pair.stats[0]},
                {"triangle_supports",pair.stats[1]},{"guard_mm",minimum}};
    }
};

Json examine(const Solid& still,const Solid& blade,const std::string& hand){
    Json rows=Json::array();
    for(int i=188;i<=203;++i){
        const double angle=.1*i;
        auto moving=blade.Transform(transform("rear-door-"+hand,angle).matrix());
        auto overlap=moving^still;
        require(overlap.Status()==Solid::Error::NoError,"Cladding boolean failed");
        double g=moving.MinGap(still,2.);
        rows.push_back({{"rear_deg",angle},{"gap_capped_at_2_mm",g},
                        {"intersection_mm3",overlap.IsEmpty()?0.:overlap.Volume()}});
    }
    return rows;
}

void controls(){
    for(std::string hand:{"l","r"}){
        // The small moving cube crosses the stationary one at 19.5 degrees.
        // Its position at either adjacent integer must miss by several mm.
        auto channel="rear-door-"+hand;
        auto centre=p2::links::rearPin.reference+p2::V{610.,3.,-10.};
        if(hand=="l")centre=p2::mirrorY(centre);
        auto moving=p2::box(centre,p2::V(1.));
        auto target=p2::box(transform(channel,19.5).apply(centre),p2::V(1.));
        for(double a:{19.,19.5,20.}){
            auto hit=target^moving.Transform(transform(channel,a).matrix());
            require(hit.Status()==Solid::Error::NoError&&hit.IsEmpty()==(a!=19.5),"Invalid negative control");
        }
        Traversal proof(hand,target,moving);
        require(!proof.visit({0.,0.},{19.,20.}),"Missed between-key contact");
        auto clear=target.Translate({0.,0.,4.});
        Traversal safe(hand,clear,moving);
        require(safe.visit({0.,0.},{19.,20.}),"Rejected separated pair");
        // Check both rotations, their order and a non-axis aligned point.
        for(double i:{0.,.5,23.7,67.})for(double j:{0.,.5,19.5,65.}){
            auto m=relative("front-door-"+hand,channel,i,j);
            auto p=move(m,{centre.x,centre.y,centre.z});
            require(length(transform("front-door-"+hand,i).apply(p2::V(p.data()))
                           -transform(channel,j).apply(centre))<1.e-8,"Relative pose");
        }
    }
    std::cout<<"Both hands, 32 relative poses and between-key controls passed\n";
}
} // namespace

int main(int argc,char** argv){
    try{
        if(argc==2&&std::string(argv[1])=="--test"){controls();return 0;}
        if(argc!=3)throw std::invalid_argument("Usage: p2_door_sweep BUNDLE REPORT.json");
        auto data=p2::clearance::bundleSelection(argv[1],"all",true);
        Json result={{"fit_verified",false},{"input","Installed component STL in vehicle mm"},
                    {"scope","Only specified rigid door skin and cladding pairs. Independent angular ranges. Surface separation and rest containment, no estimate of real clearance."},
                    {"pairs",Json::array()},{"passes",true}};
        for(std::string hand:{"l","r"}){
            const std::string f="panels-front-door-"+hand,r="panels-rear-door-"+hand;
            const std::string u="cladding-front-door-cladding-"+hand,v="cladding-rear-door-cladding-"+hand;
            auto part=[&](const std::string& id)->const Solid&{return data.members.at(id).solid();};
            auto rows=examine(part(f),part(v),hand);
            result["front_at_rest"][hand]=rows;
            for(auto id:{f,r}){
                auto inner="door-structure-"+id.substr(7,id.size()-9)+"-inner-pressing-"+hand;
                auto common=part(id)^part(inner);
                double d=part(id).MinGap(part(inner),2.);
                require(common.Status()==Solid::Error::NoError&&common.IsEmpty()&&d>minimum,
                        "Folded pressing clearance "+inner);
                result["pressing_gap_mm"][id]=d;
            }
            for(auto a:{f,u})for(auto b:{v,r}){
                const auto& first=part(a);
                const auto& second=part(b);
                Traversal proof(hand,first,second);
                auto record=proof.check(first,second);
                record["front"]=a;record["rear"]=b;
                record["front_crc32"]=data.members.at(a).identity.at("stl_crc32");
                record["rear_crc32"]=data.members.at(b).identity.at("stl_crc32");
                result["pairs"].push_back(record);
                if(!record["separated"].get<bool>())result["passes"]=false;
                std::cout<<a<<" × "<<b<<" "<<record["cells"]<<" cells, separated "
                         <<record["separated"]<<std::endl;
            }
        }
        p2::writeJson(argv[2],result);
        return result["passes"].get<bool>()?0:1;
    }catch(const std::exception& e){
        std::cerr<<"Door sweep: "<<e.what()<<"\n";
        return 2;
    }
}
