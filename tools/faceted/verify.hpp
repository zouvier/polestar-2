#pragma once
// The same directed-face check is applied after single and grouped STEP transfer.
#include "mesh.hpp"
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Shape.hxx>
#include <set>

namespace facet {
inline std::size_t count(const TopoDS_Shape& s,TopAbs_ShapeEnum type) {
    TopTools_IndexedMapOfShape map;
    TopExp::MapShapes(s,type,map);
    return map.Extent();
}

inline Tri cyclic(Tri t) {
    auto at=std::min_element(t.begin(),t.end());
    std::rotate(t.begin(),at,t.end());
    return t;
}

struct Comparison {
    std::size_t faces,edges,vertices;
    double inputVolume,volume,maxDelta,boxDelta;
    Vec lo,hi;
};

inline Comparison compare(const Mesh& m,const TopoDS_Shape& s) {
    require(!s.IsNull(),"no STEP shape");
    auto nf=count(s,TopAbs_FACE),ne=count(s,TopAbs_EDGE),nv=count(s,TopAbs_VERTEX);
    const auto ns=count(s,TopAbs_SOLID),nh=count(s,TopAbs_SHELL);
    require(s.ShapeType()==TopAbs_SOLID && ns==1 && nh==1,"expected one solid with one shell");
    require(nf==m.triangles.size() && ne*2==nf*3 && nv==m.points.size(),"topology counts changed");
    TopExp_Explorer shell(s,TopAbs_SHELL);
    require(BRep_Tool::IsClosed(shell.Current()),"open shell");
    require(BRepCheck_Analyzer(s,true,false).IsValid(),"BRepCheck rejected solid");
    std::set<Tri> source;
    for (auto t:m.triangles) source.insert(cyclic(t));
    double max_delta=0;
    for (TopExp_Explorer f(s,TopAbs_FACE); f.More(); f.Next()) {
        const auto face=TopoDS::Face(f.Current());
        require(BRepAdaptor_Surface(face,false).GetType()==GeomAbs_Plane,"nonplanar face");
        std::map<unsigned,unsigned> edges;
        auto id=[&](const TopoDS_Vertex& v) {
            const gp_Pnt p=BRep_Tool::Pnt(v);
            Vec key{};
            for (int k=0;k<3;k++) {
                key[k]=static_cast<float>(p.Coord(k+1));
                max_delta=std::max(max_delta,std::abs(key[k]-p.Coord(k+1)));
            }
            auto it=m.index.find(key);
            require(it!=m.index.end(),"vertex changed at source precision");
            return it->second;
        };
        for (TopExp_Explorer e(face,TopAbs_EDGE); e.More(); e.Next()) {
            const auto edge=TopoDS::Edge(e.Current());
            require(BRepAdaptor_Curve(edge).GetType()==GeomAbs_Line,"nonlinear edge");
            const auto start=id(TopExp::FirstVertex(edge,true)),end=id(TopExp::LastVertex(edge,true));
            require(edges.emplace(start,end).second,"invalid edge orientation");
        }
        require(edges.size()==3,"expected triangular face");
        const auto [a,b]=*edges.begin();
        const unsigned c=edges.at(b);
        require(edges.at(c)==a && source.erase({a,b,c})==1,"missing or reversed triangle");
    }
    require(source.empty() && max_delta<=1e-8,"changed triangles or excessive displacement");
    Bnd_Box box;
    BRepBndLib::AddOptimal(s,box,false,false);
    Vec lo,hi;
    box.Get(lo[0],lo[1],lo[2],hi[0],hi[1],hi[2]);
    double box_delta=0;
    for (int j=0;j<3;++j)
        box_delta=std::max({box_delta,std::abs(lo[j]-m.lo[j]),std::abs(hi[j]-m.hi[j])});
    GProp_GProps props;
    BRepGProp::VolumeProperties(s,props,true,false,false);
    const double volume=props.Mass();
    require(box_delta<=1e-6,"bounds mismatch");
    require(volume>0 && std::abs(volume-m.volume)<=std::max(1e-6,m.volume*1e-8),"volume mismatch");
    return {nf,ne,nv,m.volume,volume,max_delta,box_delta,lo,hi};
}
} // namespace facet
