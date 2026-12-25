#pragma once
#include "step-read.hpp"
#include <BRepAlgoAPI_Common.hxx>

namespace verification {
inline void commonTest(const Item& a,const Item& b,Json& result){
    BRepAlgoAPI_Common operation;
    TopTools_ListOfShape left,right;
    left.Append(a.shape);
    right.Append(b.shape);
    operation.SetNonDestructive(true);
    operation.SetArguments(left);
    operation.SetTools(right);
    operation.Build();
    if(!operation.IsDone()||operation.HasErrors())throw std::runtime_error("Solid common failed");
    result["warnings"]=bool(operation.HasWarnings());
    double volume=0.;
    int count=0;
    for(TopExp_Explorer it(operation.Shape(),TopAbs_SOLID);it.More();it.Next()){
        GProp_GProps props;
        BRepGProp::VolumeProperties(it.Current(),props,1.e-6,true);
        volume+=props.Mass();
        ++count;
    }
    result["common_solids"]=count;
    result["common_volume_mm3"]=volume;
}
} // namespace verification
