#pragma once
#include "p2/restraints.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

namespace beltTest {
// Compare the imported post set with the independent portable output.
// Cylinders are smooth in STEP and chordal in the display mesh.
inline void geometry(const p2::Json& step,bool post){
    p2::V lo,hi;
    double volume=0.;
    if(post){
        p2::Model model,hardware;
        p2::restraints::install(model);
        for(auto& p:model.parts)if(p.name.starts_with("Post belt ")){
            volume+=p.solid.Volume();
            hardware.parts.push_back(p);
        }
        if(hardware.parts.size()!=66)throw std::runtime_error("Missing parked hardware");
        auto bounds=hardware.bounds();
        lo=bounds.first;hi=bounds.second;
    }else{
        // Four pierced plates. The X shear preserves gauge and volume.
        auto x=[](double z){return 2274.+(z-411.)*.219-24.5;};
        lo={x(933.5)-9.25,-443.,933.5};
        hi={x(961.5)+9.25,443.,961.5};
        volume=4.*3.*(18.5*128.-2.*p2::pi*8.3*8.3);
    }
    double ratio=step.at("sum_solid_volumes_mm3").get<double>()/volume;
    if(!std::isfinite(ratio)||std::abs(ratio-1.)>=(post?.005:.00001))
        throw std::runtime_error("Belt CAD volume mismatch");
    for(int i=0;i<3;i++)
        if(!(std::abs(step.at("min_mm").at(i).get<double>()-lo[i])<.08&&
             std::abs(step.at("max_mm").at(i).get<double>()-hi[i])<.08))
            throw std::runtime_error("Belt CAD placement mismatch");
}

// Independent occurrence list, including hand and order. The pierced
// head restraint plates move with the seats, outside the stationary set.
inline void check(const p2::Json& reports,const p2::Json& body,const p2::Json& vehicle){
    std::map<std::string,p2::Json> expected;
    for(std::string name:{"spindle","winding","reel carrier","exit spindle","reel cap",
                          "reel flank","reel shield","upper reel bolt","lower reel bolt",
                          "upper runner","upper carriage","guide yoke","guide roller",
                          "guide pivot","runner bolt","middle guide front bolt",
                          "middle guide aft bolt","middle guide","lower eye","end cross pin",
                          "heel spacer","heel bolt","reel upper land","reel upper bush",
                          "reel lower bush","heel bush","middle front bush","middle aft bush",
                          "runner support","runner bush","runner washer","lower track boss","guide collar"})
        for(auto side:{" R"," L"})expected["post-belt.step"].push_back("Post belt "+name+side);
    for(std::string name:{"Restraint lower bridge","Restraint upper bridge"})
        for(auto side:{" R"," L"})expected["belt-bridges.step"].push_back(name+side);
    std::set<std::string> labels,seen;
    for(auto& [file,names]:expected)labels.insert(names.begin(),names.end());
    if(labels.size()!=70)throw std::logic_error("Incomplete parked belt fixture");
    for(auto& file:reports){
        std::string path=file.at("file");
        if(path=="vehicle.step"||path=="body-and-discs.step")continue;
        if(auto it=expected.find(path);it!=expected.end()){
            if(!seen.insert(path).second||file.at("valid")!=true||
               file.at("solids")!=it->second.size()||file.at("products")!=it->second)
                throw std::runtime_error("Belt CAD product mismatch in "+path);
            geometry(file,path=="post-belt.step");
        }else if(file.contains("products")){
            for(std::string name:file.at("products"))
                if(labels.contains(name))throw std::runtime_error("Duplicate belt owner for "+name);
        }
    }
    if(seen.size()!=expected.size())throw std::runtime_error("Missing belt CAD module");
    for(auto& name:labels)
        if(std::count(body.begin(),body.end(),name)!=1||std::count(vehicle.begin(),vehicle.end(),name)!=1)
            throw std::runtime_error("Missing or repeated installed belt product "+name);
}
} // namespace beltTest
