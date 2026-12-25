#pragma once
#include "p2/model.hpp"
#include <set>
namespace p2 {
// Moving groups are an inspection aid only. No pivot or exploded
// translation purports to be a real service motion or clearance.
struct Assignment{
    std::string title,role;
    V apart,stack;
    bool bodyPart=false;
};
Solid exchangeMesh(const Part&);
std::string fileId(std::string title);
void checkLabels(const Model&);
Assignment classify(const Part&);
struct Catalogue {
    std::map<std::string,int> counts;
    std::string next(const Part&);
};
Json component(const Part&,const std::string& id);
uint32_t writeStlChecked(const fs::path&,const Solid&,double scale=1.);
void writeComponents(const fs::path& root,const Model& full,bool exportMeshes=true,
                     const Json& cad=Json::array(),const std::string& selected="",
                     const std::map<std::string,Model>& otherWheels={});
void writeWheelSections(const fs::path& directory,const Model& wheelLayer,const Setup&);
void writeSectionSet(const fs::path& out,const Model& full,char axis,double station);
void extract(const fs::path& out,const Model& full,const std::string& id,bool assembly,double scale);
Json wheelStudy(const Model& wheelLayer,const Setup& option,const Model& body);
void writeAssembly3mf(const fs::path&,const Model&,double scale=1.);
} // namespace p2
