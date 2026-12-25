#pragma once
// Bounds for a *negative* boundary-contact test on the reimported STEP.
// A positive result here means "needs a solid common", never "intersects".
// Closed B-spline spans are bounded by positive-weight Bezier control nets.
// Trimming can remove points and so can only make this screen more conservative.
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <Geom_ElementarySurface.hxx>
#include <stdexcept>
#include <BRepTools.hxx>
#include <Geom_BSplineSurface.hxx>
#include <Geom_BezierSurface.hxx>
#include <Geom_Plane.hxx>
#include <Geom_CylindricalSurface.hxx>
#include <Geom_ConicalSurface.hxx>
#include <Geom_ToroidalSurface.hxx>
#include <Geom_SphericalSurface.hxx>
#include <numbers>
#include <GeomConvert_BSplineSurfaceToBezierSurface.hxx>
#include <Precision.hxx>
#include <TopoDS.hxx>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

namespace verification::bounds {
struct V {
    double x,y,z;
    double operator[](int a)const{return a==0?x:a==1?y:z;}
    V operator+(V a)const{return {x+a.x,y+a.y,z+a.z};}
    V operator-(V a)const{return {x-a.x,y-a.y,z-a.z};}
    V operator*(double a)const{return {x*a,y*a,z*a};}
};
inline V position(gp_Pnt p){return {p.X(),p.Y(),p.Z()};}
inline double dot(V p,V q){return p.x*q.x+p.y*q.y+p.z*q.z;}
inline V cross(V p,V q){return {p.y*q.z-p.z*q.y,p.z*q.x-p.x*q.z,p.x*q.y-p.y*q.x};}
struct Box{
    V a{1.e99,1.e99,1.e99},b{-1.e99,-1.e99,-1.e99};
    void add(V p){
        a={std::min(p.x,a.x),std::min(p.y,a.y),std::min(p.z,a.z)};
        b={std::max(p.x,b.x),std::max(p.y,b.y),std::max(p.z,b.z)};
    }
    Box()=default;
    explicit Box(const Bnd_Box& b){add(position(b.CornerMin()));add(position(b.CornerMax()));}
    bool clear(const Box& q,double h)const{
        return a.x>q.b.x+h||b.x+h<q.a.x||a.y>q.b.y+h||b.y+h<q.a.y||a.z>q.b.z+h||b.z+h<q.a.z;
    }
    int axis()const{
        V d=b-a;
        return d.x>d.y?(d.x>d.z?0:2):(d.y>d.z?1:2);
    }
    double span()const{V d=b-a;return dot(d,d);}
};
struct Pole{V p;double w;};
struct Cell{
    Box box;
    std::vector<Pole> net;
    int u{},v{};
    Cell()=default;
    Cell(int nu,int nv):u(nu),v(nv){net.reserve(nu*nv);}
    void add(V p,double w){
        if(!std::isfinite(dot(p,p))||!std::isfinite(w)||w<=0.)throw std::runtime_error("Invalid Bezier control");
        net.push_back({p,w});box.add(p);
    }
    template<class Surface>
    static Cell read(const Surface& s){
        Cell cell(s->NbUPoles(),s->NbVPoles());
        for(int i=1;i<=cell.u;i++)
            for(int j=1;j<=cell.v;j++)cell.add(position(s->Pole(i,j)),s->Weight(i,j));
        return cell;
    }
    // Any direction proving separation suffices. Try tangents, four corner
    // normals and edge cross products before spending time on subdivision.
    bool apart(const Cell& q,double guard)const{
        if(box.clear(q.box,guard))return true;
        auto plane=[&](V axis){
            double len=dot(axis,axis);
            if(!(len>1.e-23))return false;
            double lo=1.e100,hi=-1.e100,low=lo,high=hi;
            V start=net.front().p;
            for(auto& a:net){
                double d=dot(a.p-start,axis);
                lo=std::min(lo,d);hi=std::max(hi,d);
            }
            for(auto& a:q.net){
                double d=dot(a.p-start,axis);
                low=std::min(low,d);high=std::max(high,d);
                if(high>=lo&&hi>=low)return false;
            }
            double gap=std::max(lo-high,low-hi);
            return gap>0.&&gap*gap>guard*guard*len;
        };
        auto edges=[](const Cell& b){
            V a=b.net[0].p,c=b.net.back().p,d=b.net[b.v-1].p,e=b.net[b.v*(b.u-1)].p;
            return std::array<V,4>{d-a,c-d,e-c,a-e};
        };
        auto a=edges(*this),b=edges(q);
        for(int i=0;i<4;i++){
            int j=(i+1)%4;
            if(plane(cross(a[i],a[j]))||plane(cross(b[i],b[j])))return true;
        }
        // Two coplanar strips can have overlapping global boxes and
        // parallel normals. Try the in-plane edge normals too.
        for(int i=0;i<4;i++){
            int j=(i+1)%4;
            if(plane(cross(a[i],cross(a[i],a[j])))||
               plane(cross(b[i],cross(b[i],b[j]))))return true;
        }
        for(V x:a)for(V y:b)if(plane(cross(x,y)))return true;
        return false;
    }
    // Homogeneous de Casteljau at one half. Check every pole on both
    // children, including the one at the shared parameter.
    std::array<Cell,2> split()const{
        auto span=[&](int lines,int n,int stride,int shift){
            double d=0.;
            for(int l=0;l<lines;l++){
                double arc=0.;
                for(int j=1;j<n;j++){
                    int k=l*shift+j*stride;
                    auto p=net[k].p-net[k-stride].p;
                    arc+=std::sqrt(dot(p,p));
                }
                d=std::max(d,arc);
            }
            return d;
        };
        bool first=span(v,u,v,1)>span(u,v,1,v);
        int rows=first?v:u,n=first?u:v,stride=first?v:1,shift=first?1:v;
        Cell a=*this,b=*this;
        a.box=Box{};b.box=Box{};
        std::vector<Pole> line(n);
        for(int i=0;i<rows;i++){
            auto at=[&](int j){return i*shift+j*stride;};
            for(int j=0;j<n;j++)line[j]=net[at(j)];
            for(int k=0;k<n;k++){
                a.net[at(k)]=line[0];a.box.add(line[0].p);
                b.net[at(n-k-1)]=line[n-k-1];b.box.add(line[n-k-1].p);
                for(int j=0;j<n-k-1;j++){
                    auto [x,w]=line[j];auto [y,h]=line[j+1];
                    line[j]={(x*w+y*h)*(1./(w+h)),(w+h)*.5};
                }
            }
        }
        return {std::move(a),std::move(b)};
    }
};
inline bool clear(const Cell& a,const Cell& b,double guard,int remaining){
    if(a.apart(b,guard))return true;
    if(!remaining)return false;
    if(a.box.span()<b.box.span())return clear(b,a,guard,remaining);
    auto q=a.split();
    return clear(q[0],b,guard,remaining-1)&&clear(q[1],b,guard,remaining-1);
}

struct Tree{
    struct Node{Box box;int left=-1,right=-1,index=-1;};
    std::vector<Node> nodes;
    std::vector<Cell> cells;
    int build(int first,int end){
        int here=int(nodes.size());
        Node node;
        for(int i=first;i<end;i++){node.box.add(cells[i].box.a);node.box.add(cells[i].box.b);}
        nodes.emplace_back();
        if(end-first==1)node.index=first;
        else{
            int axis=node.box.axis(),mid=(first+end)/2;
            std::nth_element(cells.begin()+first,cells.begin()+mid,cells.begin()+end,[=](auto& a,auto& b){
                return a.box.a[axis]+a.box.b[axis]<b.box.a[axis]+b.box.b[axis];
            });
            node.left=build(first,mid);node.right=build(mid,end);
        }
        nodes[here]=node;return here;
    }
    void append(const TopoDS_Face& face){
        // The no-location overload supplies the surface in assembly coordinates.
        auto s=BRep_Tool::Surface(face);
        Handle(Geom_BSplineSurface) bs=Handle(Geom_BSplineSurface)::DownCast(s);
        if(bs.IsNull()){
            double u,v,w,x;
            BRepTools::UVBounds(face,u,v,w,x);
            if(!(u<v&&w<x)||Precision::IsInfinite(u)||Precision::IsInfinite(v)||
               Precision::IsInfinite(w)||Precision::IsInfinite(x))throw std::runtime_error("Unsupported face bounds");
            if(!Handle(Geom_Plane)::DownCast(s).IsNull()){
                Cell q(2,2);
                for(double a:{u,v})for(double b:{w,x})q.add(position(s->Value(a,b)),1.);
                cells.push_back(std::move(q));return;
            }
            // Form control nets directly on the support. Splitting a
            // periodic conic through a trimmed-spline conversion can lose
            // the seam, in particular for almost-full circular trims.
            auto elementary=Handle(Geom_ElementarySurface)::DownCast(s);
            if(elementary.IsNull())throw std::runtime_error("Other surface");
            auto frame=elementary->Position();
            auto vec=[](gp_Dir d){return V{d.X(),d.Y(),d.Z()};};
            auto ex=vec(frame.XDirection()),ey=vec(frame.YDirection()),ez=vec(frame.Direction());
            V o=position(frame.Location());
            double major=0.,minor=0.,angle=0.;
            if(auto cyl=Handle(Geom_CylindricalSurface)::DownCast(s))major=cyl->Radius();
            else if(auto cone=Handle(Geom_ConicalSurface)::DownCast(s)){
                major=cone->RefRadius();angle=cone->SemiAngle();
            }else if(auto ball=Handle(Geom_SphericalSurface)::DownCast(s))minor=ball->Radius();
            else if(auto tor=Handle(Geom_ToroidalSurface)::DownCast(s)){
                major=tor->MajorRadius();minor=tor->MinorRadius();
            }else throw std::runtime_error("Unsupported elementary surface");
            // Each arc uses endpoints plus intersecting endpoint tangents.
            // The middle weight is cos(half-angle). Rotation and the
            // circular meridian give their tensor product for a torus.
            struct Arc{double c,s,w;};
            auto circle=[](double lo,double hi){
                if(!std::isfinite(lo)||!std::isfinite(hi)||hi-lo>10.)
                    throw std::runtime_error("Unbounded circular span");
                int n=std::max(1,int(std::ceil((hi-lo)/(std::numbers::pi*.5))));
                std::vector<std::array<Arc,3>> result(n);
                for(int i=0;i<n;i++){
                    double a=lo+(hi-lo)*i/n,b=lo+(hi-lo)*(i+1)/n;
                    for(int j=0;j<3;j++){
                        double theta=std::lerp(a,b,j*.5);
                        double weight=j==1?std::cos((b-a)*.5):1.;
                        result[i][j]={std::cos(theta)/weight,std::sin(theta)/weight,weight};
                    }
                }
                return result;
            };
            std::vector<std::vector<Arc>> section;
            if(minor>0.){
                for(auto arc:circle(w,x)){
                    auto& row=section.emplace_back();
                    for(auto a:arc)row.push_back({major+minor*a.c,minor*a.s,a.w});
                }
            }else{
                auto& line=section.emplace_back();
                for(auto t:{w,x})line.push_back({major+t*std::sin(angle),t*std::cos(angle),1.});
            }
            for(auto ring:circle(u,v))for(auto& row:section){
                Cell q(3,int(row.size()));
                for(auto p:ring)for(auto r:row)
                    q.add(o+(ex*p.c+ey*p.s)*r.c+ez*r.s,p.w*r.w);
                cells.push_back(std::move(q));
            }
            return;
        }
        if(bs->UDegree()==1&&bs->VDegree()==1&&!bs->IsUPeriodic()&&!bs->IsVPeriodic()){
            // Each span of these ruled transition sheets has four poles.
            for(int i=1;i<bs->NbUPoles();i++)for(int j=1;j<bs->NbVPoles();j++){
                Cell q(2,2);
                for(int a:{i,i+1})for(int b:{j,j+1})q.add(position(bs->Pole(a,b)),bs->Weight(a,b));
                cells.push_back(std::move(q));
            }
            return;
        }
        GeomConvert_BSplineSurfaceToBezierSurface patches(bs);
        for(int i=1;i<=patches.NbUPatches();i++)for(int j=1;j<=patches.NbVPatches();j++)
            cells.push_back(Cell::read(patches.Patch(i,j)));
    }
    explicit Tree(const TopoDS_Shape& shape){
        try{
            for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next())append(TopoDS::Face(it.Current()));
            if(!cells.empty()){
                nodes.reserve(cells.size()*2);
                build(0,int(cells.size()));
            }
        }catch(const Standard_Failure&){cells.clear();nodes.clear();}
         catch(const std::runtime_error&){cells.clear();nodes.clear();}
    }
    bool clearOf(const Tree& other,double guard,int a=0,int b=0)const{
        if(nodes.empty()||other.nodes.empty())return false;
        auto& x=nodes[a];auto& y=other.nodes[b];
        if(x.box.clear(y.box,guard))return true;
        if(x.index>=0&&y.index>=0)return clear(cells[x.index],other.cells[y.index],guard,21);
        if(y.index>=0||(x.index<0&&x.box.span()>y.box.span()))
            return clearOf(other,guard,x.left,b)&&clearOf(other,guard,x.right,b);
        return clearOf(other,guard,a,y.left)&&clearOf(other,guard,a,y.right);
    }
};
} // namespace verification::bounds
