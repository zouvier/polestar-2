#pragma once
#include "p2/config.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <stdexcept>

namespace opticTest {
using Names=std::set<std::string>;
using Files=std::map<std::string,Names>;
// This fixture is independent of the source of the sections. In
// particular the first row is called "Reverse flutes", without a 1.
inline Files expected(){
    Files files;
    auto& cases=files["headlamp-cases.step"];
    auto& front=files["headlamp-internals.step"];
    auto& markers=files["headlamp-marker-prisms.step"];
    auto& reverse=files["reverse-lamp-internals.step"];
    auto& rear=files["tail-lamp-internals.step"];
    auto& hatch=files["liftback-optics.step"];
    for(std::string side:{" R"," L"}){
        for(std::string name:{"Lower lamp housing","Lamp service plate","Lamp access lid",
                              "Lamp harness socket","Lamp socket insert"})cases.insert(name+side);
        for(std::string name:{"Upper marker prisms","Lower marker prisms"})markers.insert(name+side);
        for(std::string name:{"Guide backing","Daytime light guide","LED comb","Amber marker bezel",
               "Upper amber reflector","Lower amber reflector",
               "Marker blade","Low beam aperture","Low beam reflector","Low beam shutter","Projector eye",
               "Lens catchlight","Projector rim","Reflector shoe","Reflector foot","Reflector foot ribs",
               "Upper optic tray"})front.insert(name+side);
        for(int j=1;j<=3;j++){
            auto step="Reflector step "+std::to_string(j);
            front.insert(step+side);front.insert(step+" lip"+side);
        }
        for(int j=1;j<=5;j++){
            auto cell="LED cell "+std::to_string(j);
            front.insert(cell+" lens"+side);front.insert(cell+" reflector"+side);
        }
        for(std::string name:{"Lower outer lamp mask","Upper outer lamp mask","Red side chamber",
               "Side light blade","Marker diffusion grating","Outer guide bezel",
               "Outer light guide","Side guide reflection","Side guide vein","Tail pod edge",
               "Inboard lamp return"})rear.insert(name+side);
        for(std::string name:{"Reversing bezel","Reverse reflector","Reverse inner mask","Reverse prisms"})
            reverse.insert(name+side);
        for(int j=1;j<=4;j++){
            auto row=" "+std::to_string(j);
            reverse.insert("Reverse reflector"+row+side);
            reverse.insert("Reverse edge"+row+side);
            reverse.insert("Reverse flutes"+(j==1?"":row)+side);
        }
        for(int j=1;j<=6;j++){
            rear.insert("Brake cell "+std::to_string(j)+side);
            rear.insert("Brake prism "+std::to_string(j)+side);
        }
        for(std::string name:{"light channel","light guide","lower reflector"})
            hatch.insert("Liftback upper "+name+side);
    }
    for(std::string name:{"lower light channel","lower light guide","high stop hood",
                          "high stop lens","high stop light guide"})hatch.insert("Liftback "+name);
    return files;
}
inline void check(const p2::Json& reports,const p2::Json& body,const p2::Json& vehicle){
    auto wanted=expected();
    Names all,seen;
    for(auto& [file,names]:wanted)all.insert(names.begin(),names.end());
    if(all.size()!=169)throw std::logic_error("Incomplete optical fixture");
    for(auto& module:reports){
        std::string file=module.at("file");
        if(file=="body-and-discs.step"||file=="vehicle.step")continue;
        auto it=wanted.find(file);
        if(it==wanted.end()){
            if(module.contains("products"))for(std::string label:module.at("products"))
                if(all.contains(label))throw std::runtime_error("Competing lamp owner "+label);
            continue;
        }
        const auto& list=module.at("products");
        if(!seen.insert(file).second||module.at("valid")!=true||module.at("solids")!=it->second.size()||
           list.size()!=it->second.size()||list.get<Names>()!=it->second)
            throw std::runtime_error("Incorrect optical products in "+file);
    }
    if(seen.size()!=wanted.size())throw std::runtime_error("Missing lamp module");
    for(std::string prism:{"Marker prism L","Marker prism R"})
        if(std::count(body.begin(),body.end(),prism)||std::count(vehicle.begin(),vehicle.end(),prism))
            throw std::runtime_error("Unresolved side marker prism registered");
    for(auto& name:all)
        if(std::count(body.begin(),body.end(),name)!=1||std::count(vehicle.begin(),vehicle.end(),name)!=1)
            throw std::runtime_error("Missing or repeated lamp occurrence "+name);
}
} // namespace opticTest
