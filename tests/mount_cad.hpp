#pragma once
#include "p2/config.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <stdexcept>

namespace mountTest {
// Independent of the procedural builders. New components must resolve to
// one focused file, the body module and the installed parent exactly once.
using Names=std::set<std::string>;
inline std::map<std::string,Names> expected(){
    std::map<std::string,Names> files;
    for(std::string side:{" R"," L"}){
        for(std::string station:{"upper","lower"})
            files["fan-tab-screws.step"].insert("Fan tab screw "+station+side);
        for(std::string axle:{"Front","Rear"}){
            for(std::string name:{"sensor","sensor screw","plug and lead section"})
                files["wheel-speed.step"].insert(axle+" wheel speed "+name+side);
            for(std::string station:{"upper","lower"})
                for(std::string name:{"carrier pilot","pivot retainer","release retainer"})
                    files["pull-fasteners.step"].insert(axle+" door "+station+" "+name+side);
        }
    }
    for(std::string name:{"sleeve","charger plug","switch plug","selector plug","charger lead",
                          "switch lead","selector lead","rear USB tail","rear switch tail",
                          "pocket clip","side clip","storage clip"})
        files["console-loom.step"].insert("Loom "+name);
    return files;
}
inline void check(const p2::Json& reports,const p2::Json& body,const p2::Json& vehicle){
    auto wanted=expected();
    Names all,seen;
    for(auto& [file,names]:wanted)all.insert(names.begin(),names.end());
    if(all.size()!=52)throw std::logic_error("Incomplete hardware fixture");
    for(const auto& file:reports){
        std::string path=file.at("file");
        if(path=="vehicle.step"||path=="body-and-discs.step")continue;
        auto it=wanted.find(path);
        if(it!=wanted.end()){
            const auto& list=file.at("products");
            if(!seen.insert(path).second||file.at("valid")!=true||file.at("solids")!=it->second.size()||
               list.size()!=it->second.size()||list.get<Names>()!=it->second)
                throw std::runtime_error("Mounting hardware module mismatch in "+path);
        }else if(file.contains("products")){
            for(const std::string name:file.at("products"))
                if(all.contains(name))throw std::runtime_error("Duplicate hardware owner for "+name);
        }
    }
    if(seen.size()!=wanted.size())throw std::runtime_error("Missing hardware module");
    for(auto& name:all)
        if(std::count(body.begin(),body.end(),name)!=1||std::count(vehicle.begin(),vehicle.end(),name)!=1)
            throw std::runtime_error("Missing or repeated installed part "+name);
}
} // namespace mountTest
