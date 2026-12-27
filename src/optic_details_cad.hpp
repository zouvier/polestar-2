#pragma once
#include "optic_details.hpp"
#include <manifold/cross_section.h>
#include <set>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepFill.hxx>
#include <BRep_Tool.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepLib.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <limits>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shell.hxx>
#include <Geom_BSplineSurface.hxx>
#include <Geom2d_Line.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Solid.hxx>
#include <TopoDS_Wire.hxx>

namespace p2::optic::cad {
using Shape=TopoDS_Shape;
using Surface=Handle(Geom_BSplineSurface);
using Region=manifold::CrossSection;
inline gp_Pnt point(V v){return {v.x,v.y,v.z};}
inline gp_Vec vector(V v){return {v.x,v.y,v.z};}

inline Shape single(const Shape& shape){
    TopExp_Explorer solids(shape,TopAbs_SOLID);
    if(!solids.More())throw std::runtime_error("Empty lamp detail");
    auto result=TopoDS::Solid(solids.Current());
    solids.Next();
    for(auto kind:{TopAbs_SHELL,TopAbs_FACE,TopAbs_EDGE,TopAbs_VERTEX})
        if(TopExp_Explorer(shape,kind,TopAbs_SOLID).More())throw std::runtime_error("Loose lamp topology");
    TopExp_Explorer shells(result,TopAbs_SHELL);
    if(!shells.More()||!BRep_Tool::IsClosed(shells.Current()))throw std::runtime_error("Open lamp shell");
    shells.Next();
    if(solids.More()||shells.More()||!BRepLib::OrientClosedSolid(result)||!BRepCheck_Analyzer(result).IsValid())
        throw std::runtime_error("Disconnected or invalid lamp detail");
    return result;
}

// Work directly in the lens drawing coordinates. Both surfaces of a
// strip share a control net, with thickness along its own draw vector.
// Use uniform parameter distances so the original outline trims the
// chart in millimetres, even on the raised lower headlight seat.
struct Chart {
    Surface surface;
    V normal;
    P lo,hi;
    template<class Map>
    Chart(const Poly& limits,V n,double spacing,const Map& map):normal(n),lo(limits.at(0)),hi(lo){
        for(auto p:limits)for(int k=0;k<2;k++){
            lo[k]=std::min(lo[k],p[k]);hi[k]=std::max(hi[k],p[k]);
        }
        int nx=std::max(3,int(std::ceil((hi.x-lo.x)/spacing)));
        int ny=std::max(3,int(std::ceil((hi.y-lo.y)/spacing)));
        Bands columns(nx+3);
        for(int j=0;j<=ny;j++){
            Loop row;
            for(int i=0;i<=nx;i++)row.push_back(map({mix(lo.x,hi.x,double(i)/nx),mix(lo.y,hi.y,double(j)/ny)}));
            auto poles=interpolate(row);
            for(int i=0;i<=nx+2;i++)columns[i].push_back(poles[i]);
        }
        TColgp_Array2OfPnt grid(1,nx+3,1,ny+3);
        for(int i=0;i<nx+3;i++){
            auto poles=interpolate(columns[i]);
            for(int j=0;j<ny+3;j++)grid.SetValue(i+1,j+1,point(poles[j]));
        }
        TColStd_Array1OfReal u(1,nx+1),v(1,ny+1);
        TColStd_Array1OfInteger mu(1,nx+1),mv(1,ny+1);
        for(int i=0;i<=nx;i++){u(i+1)=double(i)/nx;mu(i+1)=i==0||i==nx?4:1;}
        for(int i=0;i<=ny;i++){v(i+1)=double(i)/ny;mv(i+1)=i==0||i==ny?4:1;}
        surface=new Geom_BSplineSurface(grid,u,v,mu,mv,3,3);
    }
    // Open uniform cubic interpolant. Prescribe the endpoint tangents
    // by one-sided differences, then solve the tridiagonal knot equations.
    static Loop interpolate(const Loop& points){
        int n=int(points.size())-1;
        auto start=[&](int a,int d){
            return points[a]+(-11.*points[a]+18.*points[a+d]-9.*points[a+2*d]+2.*points[a+3*d])/18.;
        };
        Loop poles(n+3);
        poles[0]=points.front();poles[1]=start(0,1);
        poles[n+2]=points.back();poles[n+1]=start(n,-1);
        std::vector<double> upper(n);
        for(int i=1;i<n;i++){
            double left=i==1?1.5:1.,right=i==n-1?1.5:1.;
            double diag=6.-left-right-left*upper[i-1];
            poles[i+1]=(6.*points[i]-left*poles[i])/diag;
            upper[i]=right/diag;
        }
        for(int i=n-1;i>=1;i--)poles[i+1]-=upper[i]*poles[i+2];
        return poles;
    }
    TopoDS_Wire border(const Surface& s,const Poly& path)const{
        BRepBuilderAPI_MakeWire wire;
        auto uv=[&](P p){p=(p-lo)/(hi-lo);return gp_Pnt2d(p.x,p.y);};
        auto prev=path.back();
        for(auto corner:path){
            int count=std::max(1,int(std::ceil(length(corner-prev)/24.)));
            auto a=uv(prev);
            for(int i=1;i<=count;i++){
                auto b=uv(prev+(corner-prev)*(double(i)/count));
                Handle(Geom2d_Line) line=new Geom2d_Line(a,gp_Dir2d(gp_Vec2d(a,b)));
                wire.Add(BRepBuilderAPI_MakeEdge(line,s,0.,a.Distance(b)).Edge());
                a=b;
            }
            prev=corner;
        }
        return wire.Wire();
    }
    TopoDS_Face patch(const Surface& s,const manifold::Polygons& wires)const{
        // STEP writes the basis surface for every island. Crop to the
        // outside wire's UV range before adding holes. This operation
        // inserts knots without changing any point of the retained net.
        P first=hi,last=lo;
        for(auto p:wires.at(0))for(int k=0;k<2;k++){
            first[k]=std::min(first[k],p[k]);last[k]=std::max(last[k],p[k]);
        }
        first=(first-lo)/(hi-lo);
        last=(last-lo)/(hi-lo);
        Surface local=Surface::DownCast(s->Copy());
        local->Segment(first.x,last.x,first.y,last.y);
        BRepBuilderAPI_MakeFace face(local,border(local,wires.at(0)),true);
        for(size_t j=1;j<wires.size();j++)face.Add(border(local,wires[j]));
        auto f=face.Face();
        if(!BRepLib::BuildCurves3d(f,1.e-7,GeomAbs_C1,14,1000))
            throw std::runtime_error("Lamp trim curve");
        return f;
    }
    Shape plaque(const Poly& path,double depth)const{
        auto face=patch(surface,{path});
        return single(BRepPrimAPI_MakePrism(face,vector(-depth*normal)).Shape());
    }
};

inline Poly outline(const Layer& layer){
    if(layer.rails.empty())return layer.edge;
    Poly edge;
    for(auto r:layer.rails)edge.emplace_back(r.x,r.y);
    for(auto i=layer.rails.rbegin();i!=layer.rails.rend();++i)edge.emplace_back(i->x,i->z);
    return edge;
}
using MakePatch=Shape(*)(const Bands&);
// Keep the station count of each lens strip on its original seat.
// The two boundary curves and every interior station lie on the
// bilinear surface. Its cells need no arbitrary diagonal.
inline Bands stationsOf(const Layer& layer){
    const auto& stations=layer.rails;
    // Same independent U/V pitches and per-span ceiling as Face::ribbon.
    int nv=1;
    for(auto p:stations)nv=std::max(nv,int(std::ceil((p.z-p.y)/layer.pitch)));
    Bands net;
    for(size_t i=1;i<stations.size();++i){
        V p=stations[i-1],d=stations[i]-p;
        int nu=std::max(1,int(std::ceil(length(d)/layer.pitch)));
        for(int j=i==1?0:1;j<=nu;j++){
            V r=p+d*(double(j)/nu);
            auto& row=net.emplace_back();
            for(int k=0;k<=nv;k++)row.push_back(layer.at({r.x,mix(r.y,r.z,double(k)/nv)}));
        }
    }
    return net;
}
inline Shape closed(BRepBuilderAPI_Sewing& sew){
    sew.Perform();
    if(sew.SewedShape().ShapeType()!=TopAbs_SHELL||sew.NbFreeEdges()||sew.NbMultipleEdges())
        throw std::runtime_error("Open lamp section "+std::to_string(sew.NbFreeEdges())+" / "+std::to_string(sew.NbMultipleEdges()));
    return single(BRepBuilderAPI_MakeSolid(TopoDS::Shell(sew.SewedShape())).Solid());
}
inline void surround(BRepBuilderAPI_Sewing& sew,const Bands& net,V draw,MakePatch patch){
    Bands bottom,top;
    for(auto& row:net){
        bottom.push_back({row.front(),row.front()-draw});
        top.push_back({row.back(),row.back()-draw});
    }
    sew.Add(patch(bottom));sew.Add(patch(top));
    auto back=net;
    for(auto& row:back)for(auto& p:row)p-=draw;
    sew.Add(patch(back));
    sew.Add(patch({net.front(),back.front()}));
    sew.Add(patch({net.back(),back.back()}));
}
inline Shape ribbon(const Layer& layer,MakePatch patch){
    auto net=stationsOf(layer);
    BRepBuilderAPI_Sewing sew(1.e-6);
    sew.Add(patch(net));
    surround(sew,net,layer.depth*layer.face.n,patch);
    return closed(sew);
}
// Raked reverse bars. Cut the root outlines into the front of the
// ruled backing, then connect each original crest to its own aperture.
inline Shape fluted(const Layers& layers,MakePatch patch){
    auto& base=layers.front();
    if(base.rails.size()!=2)throw std::runtime_error("Expected a two-station reversing chamber");
    auto net=stationsOf(base);
    V a=base.rails.front(),b=base.rails.back();
    if(std::abs((a.z-a.y)-(b.z-b.y))>1.e-7)throw std::runtime_error("Tapered flute backer");
    auto surface=BRep_Tool::Surface(TopoDS::Face(patch(net)));
    BRepBuilderAPI_Sewing sew(1.e-6);
    BRepBuilderAPI_MakeFace upper(surface,1.e-7);
    surround(sew,net,base.face.n*base.depth,patch);
    auto uv=[&](P p){
        double u=(p.x-a.x)/(b.x-a.x);
        double v=(p.y-mix(a.y,b.y,u))/(a.z-a.y);
        if(u<=0.||u>=1.||v<=0.||v>=1.)throw std::runtime_error("Flute beyond backer");
        return gp_Pnt2d(u*(net.size()-1),v*(net.front().size()-1));
    };
    for(size_t i=1;i<layers.size();i++){
        auto& ridge=layers[i];
        auto top=stationsOf(ridge);
        auto cap=TopoDS::Face(patch(top));
        auto crest=BRep_Tool::Surface(cap);
        auto path=outline(ridge);
        if(path.size()!=4||ridge.level<=base.level||ridge.level-ridge.depth>=base.level||
           ridge.level-ridge.depth<=base.level-base.depth)throw std::runtime_error("Flute seat changed");
        sew.Add(cap);
        double u=top.size()-1,v=top.front().size()-1;
        gp_Pnt2d corners[4]={{0,0},{u,0},{u,v},{0,v}};
        auto curve=[](const Handle(Geom_Surface)& s,gp_Pnt2d p,gp_Pnt2d q){
            Handle(Geom2d_Line) line=new Geom2d_Line(p,gp_Dir2d(gp_Vec2d(p,q)));
            auto e=BRepBuilderAPI_MakeEdge(line,s,0.,p.Distance(q)).Edge();
            if(!BRepLib::BuildCurves3d(e,1.e-7,GeomAbs_C0,14,100))
                throw std::runtime_error("Flute root");
            return e;
        };
        BRepBuilderAPI_MakeWire root;
        for(int j=0;j<4;j++){
            int k=(j+1)%4;
            auto e=curve(surface,uv(path[j]),uv(path[k]));
            root.Add(e);
            sew.Add(BRepFill::Face(e,curve(crest,corners[j],corners[k])));
        }
        upper.Add(TopoDS::Wire(root.Wire().Reversed()));
    }
    sew.Add(upper.Face());
    return closed(sew);
}
inline Shape mask(const std::vector<Patch>& faces,MakePatch patch){
    BRepBuilderAPI_Sewing sew(1.e-6);
    for(auto& face:faces){
        Bands net;
        for(int i=0;i<=face.spansU()*maskSteps;i++){
            auto& r=net.emplace_back();
            for(int j=0;j<=face.spansV()*maskSteps;j++)
                r.push_back(face.at(double(i)/maskSteps,double(j)/maskSteps));
        }
        sew.Add(patch(net));
    }
    return closed(sew);
}
inline Shape plate(const Layer& layer,MakePatch patch){
    if(!layer.rails.empty())return ribbon(layer,patch);
    auto path=outline(layer);
    Chart chart(path,layer.face.n,layer.relief?2.:5.,[&](P p){return layer.at(p);});
    return chart.plaque(path,layer.depth);
}
// The upper return on the narrow, tapered wing carries two longitudinal
// pitches across a drape diagonal. At any station take the middle of the
// surface and a two-pitch chord. Move only along the actual draw, and
// fade the correction to zero on the lower edge and both tips.
inline Shape upperReflector(const Layer& layer){
    const auto& path=layer.edge;
    const auto a=path.at(0),b=path.at(1),c=path.at(2),d=path.at(3);
    if(path.size()!=5||a.x>=d.x||d.x>=c.x||b.x!=c.x||c.y<=b.y)
        throw std::runtime_error("Liftback reflector stations changed");
    P pitch=(c-d)/std::ceil(length(c-d)/layer.pitch);
    auto surface=[&](P p){
        V center=layer.at(p);
        if(p.x<=d.x||p.x>=c.x)return center;
        double low=mix(a.y,b.y,(p.x-a.x)/(b.x-a.x));
        double high=mix(d.y,c.y,(p.x-d.x)/(c.x-d.x));
        double arm=std::min({1.,(p.x-d.x)/pitch.x,(c.x-p.x)/pitch.x});
        V chord=.5*(layer.at(p-pitch*arm)+layer.at(p+pitch*arm));
        double h=ease((p.y-low)/(high-low));
        V n=layer.face.n;
        return center+n*(.5*h*dot(chord-center,n));
    };
    Chart chart(path,layer.face.n,layer.pitch/4.,surface);
    return chart.plaque(path,layer.depth);
}
inline Shape fuse(const Shape& base,const std::vector<Shape>& parts){
    BRepAlgoAPI_Fuse op;
    TopTools_ListOfShape args,tools;
    args.Append(base);
    for(auto& part:parts)tools.Append(part);
    op.SetArguments(args);op.SetTools(tools);op.SetNonDestructive(true);
    op.Build();
    if(!op.IsDone()||op.HasErrors())throw std::runtime_error("Failed lamp union");
    return single(op.Shape());
}
// Split the unrolled drawing at each actual change of section. Cutting
// only in the chart preserves the rib intersections and both stepped
// depths. The exposed caps share a net, translated by the local draw.
struct Section {double low,high;Region region;};
inline Shape stack(const Chart& chart,const std::vector<Section>& material,const Slab* recess=nullptr){
    std::set<double> levels;
    auto add=[&](const Section& s){levels.insert(s.low);levels.insert(s.high);};
    for(auto& s:material)add(s);
    if(recess){
        levels.insert(recess->base);
        levels.insert(recess->base+recess->depth);
    }
    std::vector<Section> spans;
    Region previous;
    for(auto it=levels.begin();it!=levels.end();++it){
        std::vector<Region> active;
        for(auto& s:material)if(*it>=s.low&&*it<s.high)active.push_back(s.region);
        Region next=Region::BatchBoolean(active,manifold::OpType::Add);
        if(recess&&*it>=recess->base&&*it<recess->base+recess->depth)next-=Region(recess->path);
        if(std::next(it)!=levels.end()&&!next.IsEmpty()){
            if(!spans.empty()&&spans.back().high==*it&&(next-previous).IsEmpty()&&(previous-next).IsEmpty())
                spans.back().high=*std::next(it);
            else spans.push_back({*it,*std::next(it),next});
        }
        previous=next;
    }
    BRepBuilderAPI_Sewing sew(2.e-6);
    for(size_t i=0;i<spans.size();++i){
        auto& s=spans[i];
        auto net=[&](double x){return Surface::DownCast(chart.surface->Translated(vector(chart.normal*x)));};
        auto front=net(s.low),back=net(s.high);
        auto cap=[&](Surface skin,const Region& visible){
            for(auto& island:visible.Decompose())sew.Add(chart.patch(skin,island.ToPolygons()));
        };
        cap(front,i?s.region-spans[i-1].region:s.region);
        cap(back,i+1<spans.size()?s.region-spans[i+1].region:s.region);
        for(auto& loop:s.region.ToPolygons()){
            auto wire=chart.border(front,loop);
            if(!BRepLib::BuildCurves3d(wire,1.e-7,GeomAbs_C1,14,1000))
                throw std::runtime_error("Lamp section boundary");
            sew.Add(BRepPrimAPI_MakePrism(wire,vector(chart.normal*(s.high-s.low))).Shape());
        }
    }
    return closed(sew);
}
inline Shape casingBody(const Slab& outside,const Slab* recess,const Housing* shell){
    auto slab=[](const Slab& s){return Section{s.base,s.base+s.depth,Region(s.path)};};
    std::vector<Section> material{slab(outside)};
    if(shell){
        for(auto& rib:shell->ribs){
            V a=rib.center-.5*rib.size,b=rib.center+.5*rib.size;
            material.push_back({std::max(a.z,shell->web.base),std::min(b.z,shell->web.base+shell->web.depth),
                                Region(rect(a.x,a.y,b.x,b.y))^Region(shell->web.path)});
        }
    }
    // Target 48 chart spans across the blank. Bound the knot spacing
    // between the mould's vertical pitch and 5 mm for the full casing.
    auto [a,b]=std::minmax_element(outside.path.begin(),outside.path.end(),[](P p,P q){return p.x<q.x;});
    double step=std::clamp((b->x-a->x)/48.,pitchZ,5.);
    Chart chart(outside.path,{1.,0.,0.},step,[](P p){return V{casingDraw(p),p.x,p.y};});
    return stack(chart,material,recess);
}
inline Shape strips(const Layers& layers,MakePatch patch){
    if(layers.size()==1)return plate(layers.front(),patch);
    // The reverse flutes have a raked backer and independently
    // stationed narrow fronts. Preserve their distinct root surfaces.
    const auto& rails=layers.front().rails;
    if(!rails.empty()){
        if(rails.front().y!=rails.back().y)return fluted(layers,patch);
        auto& face=layers.front().face;
        std::vector<Section> parts;
        Poly domain;
        for(auto& layer:layers){
            auto path=outline(layer);
            domain.insert(domain.end(),path.begin(),path.end());
            parts.push_back({layer.level-layer.depth,layer.level,Region(path)});
        }
        Chart chart(domain,face.n,3.,[&](P p){return face.point(p);});
        return stack(chart,parts);
    }
    std::vector<Shape> tools;
    auto base=std::max_element(layers.begin(),layers.end(),[](const Layer& a,const Layer& b){
        return Region(outline(a)).Area()<Region(outline(b)).Area();
    });
    for(auto& layer:layers)if(&layer!=&*base)tools.push_back(plate(layer,patch));
    return fuse(plate(*base,patch),tools);
}
template<class Emit> struct EndParts {
    Emit& emit;
    MakePatch loft;
    void plate(std::string name,Mat mat,const Slab& s){
        emit(name,mat,true,[&]{return casingBody(s,nullptr,nullptr);});
    }
    void socket(std::string name,Mat mat,const Slab& s,const Slab& hole){
        emit(name,mat,true,[&]{
            auto body=casingBody(s,&hole,nullptr);
            BRepClass3d_SolidClassifier test(body);
            auto check=[&](double y,double z,double x,TopAbs_State expected){
                test.Perform({casingDraw({y,z})+x,y,z},1.e-6);
                if(test.State()!=expected)throw std::runtime_error("Incorrect lamp socket section");
            };
            check(655.,640.,64.,TopAbs_IN);   // blind floor
            check(655.,640.,75.,TopAbs_OUT);  // insert opening
            for(double y:{629.,684.})check(y,640.,86.,TopAbs_IN);
            return body;
        });
    }
    void housing(std::string name,Mat mat,const Housing& shell){
        emit(name,mat,true,[&]{return casingBody(shell.rim,&shell.pocket,&shell);});
    }
    void hood(std::string name,Mat mat,const Poly& shade,V depth,const Bands& base){
        emit("Liftback high stop "+name,mat,false,[&]{
            // A quadratic height law needs only the minimum cubic grid.
            Chart lip(shade,normalize(depth),std::numeric_limits<double>::max(),hoodTop);
            return fuse(loft(base),{lip.plaque(shade,length(depth))});
        });
    }
    void bar(std::string name,Mat mat,const Bands& sections){
        emit("Liftback high stop "+name,mat,false,[&]{return loft(sections);});
    }
};

// Keep one installed product per catalogue leaf. The covers, pierced
// carriers and support hardware stay in the existing optics module.
template<class Items,class Pair,class AddSet>
void modules(const Skin& skin,MakePatch patch,MakePatch loft,Pair pair,const AddSet& addSet){
    Items cases,front,prisms,rear,reverse,lid;
    auto ends=[&](std::string name,Mat mat,bool handed,const auto& make){
        if(handed)pair(cases,name,make(),mat);
        else lid.push_back({name,make(),mat});
    };
    EndParts<decltype(ends)> builder{ends,loft};
    casing(builder);
    addSet("headlamp-cases.step","P2 | estimated headlamp casings",cases);
    highStop(builder);
    details(skin,{
        [&](std::string group,std::string name,Mat mat,const Layers& layers,bool handed){
            // At the lower bend the authored face differs by 0.267 mm
            // from the installed drape. Keep both side prisms mesh-only.
            if(group=="Tail lamps"&&name=="Marker prism")return;
            auto part=name=="Liftback upper lower reflector"?
                upperReflector(layers.at(0)):strips(layers,patch);
            bool reversing=name.starts_with("Reverse ")||name=="Reversing bezel";
            auto& family=group=="Headlights"?(name.ends_with(" marker prisms")?prisms:front):
                         name.starts_with("Liftback ")?lid:reversing?reverse:rear;
            if(handed)pair(family,name,part,mat);
            else family.push_back({name,part,mat});
        },
        [&](std::string name,Mat mat,const std::vector<Patch>& panels){
            pair(rear,name,mask(panels,patch),mat);
        }
    });
    addSet("headlamp-internals.step","P2 | estimated headlamp internals",front);
    addSet("headlamp-marker-prisms.step","P2 | estimated headlamp marker prisms",prisms);
    addSet("reverse-lamp-internals.step","P2 | estimated reverse lamp internals",reverse);
    addSet("tail-lamp-internals.step","P2 | estimated outer lamp internals",rear);
    addSet("liftback-optics.step","P2 | estimated liftback lamp internals",lid);
}
} // namespace p2::optic::cad
