#pragma once
#include <ostream>
#include <string>
#include <vector>

namespace p2::dxf {
// Called directly after the file comment. Declare all the layers used
// by the entities, including those of single component and gauge cuts.
inline void layers(std::ostream& f,const std::vector<std::string>& names){
    f<<"\n0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n9\n$INSUNITS\n70\n4\n0\nENDSEC\n"
       "0\nSECTION\n2\nTABLES\n0\nTABLE\n2\nLAYER\n5\n2\n330\n0\n100\nAcDbSymbolTable\n70\n"<<names.size()+1<<"\n";
    auto layer=[&](const std::string& tag,int index){
        f<<"0\nLAYER\n100\nAcDbSymbolTableRecord\n100\nAcDbLayerTableRecord\n2\n"<<tag
         <<"\n70\n0\n62\n"<<index<<"\n6\nCONTINUOUS\n";
    };
    layer("0",7);
    int index=0;
    for(const auto& name:names)layer(name,name=="REFERENCE_ONLY"?7:1+index++%6);
    f<<"0\nENDTAB\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n";
}
} // namespace p2::dxf
