#pragma once
#include "step-common.hpp"
#include "step-bounds.hpp"
#include <BRepClass3d_SolidClassifier.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopoDS_Solid.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>

namespace verification {
constexpr double clearance=.015; // numerical guard only, mm

struct Surface {
    bounds::Tree tree;
    std::vector<std::vector<gp_Pnt>> points;
    double tolerance=0.;
    explicit Surface(const Item& a):tree(a.shape){
        for(TopExp_Explorer it(a.shape,TopAbs_SHELL);it.More();it.Next()){
            auto shell=it.Current();
            for(TopExp_Explorer jt(shell,TopAbs_FACE);jt.More();jt.Next())
                tolerance=std::max(tolerance,BRep_Tool::Tolerance(TopoDS::Face(jt.Current())));
            TopTools_IndexedMapOfShape vertices;
            TopExp::MapShapes(shell,TopAbs_VERTEX,vertices);
            if(!vertices.Extent())throw std::runtime_error("No boundary witness on "+a.id);
            auto& witness=points.emplace_back();
            for(int j=1;j<=vertices.Extent();j++){
                auto v=TopoDS::Vertex(vertices(j));
                tolerance=std::max(tolerance,BRep_Tool::Tolerance(v));
                witness.push_back(BRep_Tool::Pnt(v));
            }
        }
        if(points.empty())throw std::runtime_error("No shells in "+a.id);
        for(TopExp_Explorer it(a.shape,TopAbs_EDGE);it.More();it.Next())
            tolerance=std::max(tolerance,BRep_Tool::Tolerance(TopoDS::Edge(it.Current())));
    }
    // Once boundaries have been proved disjoint, every connected shell
    // is either wholly inside or wholly outside the opposite material.
    // Test in both directions, including any internal shell.
    bool outside(const Item& other,double guard,int& tested)const{
        Bnd_Box box=other.bounds;box.Enlarge(guard);
        TopExp_Explorer solids(other.shape,TopAbs_SOLID);
        if(!solids.More())throw std::runtime_error("No material in "+other.id);
        auto solid=TopoDS::Solid(solids.Current());
        solids.Next();
        if(solids.More())throw std::runtime_error("Multiple solids in "+other.id);
        for(auto& shell:points){
            if(std::any_of(shell.begin(),shell.end(),[&](auto& p){return box.IsOut(p);}))continue;
            ++tested;
            BRepClass3d_SolidClassifier classify(solid,shell.front(),Precision::Confusion());
            if(classify.State()!=TopAbs_OUT)return false;
        }
        return true;
    }
};


inline bool separate(const Item& a,const Item& b,const Surface& x,const Surface& y,
                     double h,int& classes,bool& apart){
    apart=x.tree.clearOf(y.tree,h);
    return apart&&x.outside(b,h,classes)&&y.outside(a,h,classes);
}
} // namespace verification
