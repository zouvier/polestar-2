#pragma once
#include "p2/config.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <stdexcept>

namespace brakeCadTest {
using Names=std::set<std::string>;
// Independent, installed component labels. Include neither the existing
// rotor owners nor any mesh-only host without a matching native solid.
inline std::map<std::string,Names> expected(){
    std::map<std::string,Names> out;
    for(std::string hand:{"R","L"}){
        std::string suffix=hand=="R"?"-r.step":"-l.step";
        for(std::string part:{"caliper proxy","caliper inboard casting"})
            out["brake-housings-front"+suffix].insert("Front "+part+" "+hand);
        for(std::string part:{"caliper proxy","slider bracket",
                              "parking brake actuator","parking brake actuator lid"})
            out["brake-housings-rear"+suffix].insert("Rear "+part+" "+hand);
        for(std::string part:{
            "caliper balance tube", "caliper bleeder cap", "caliper bleeder screw",
            "caliper inboard bleeder cap", "caliper inboard bleeder screw", "caliper inboard feed eye",
            "caliper inboard feed screw", "caliper inboard hose end",
            "caliper inboard lower mount sleeve", "caliper inboard lower piston",
            "caliper inboard lower piston boot", "caliper inboard transfer ferrule",
            "caliper inboard upper mount sleeve", "caliper inboard upper piston",
            "caliper inboard upper piston boot", "caliper lower bridge screw",
            "caliper lower end screw", "caliper lower insert", "caliper outboard lower piston",
            "caliper outboard lower piston boot", "caliper outboard upper piston",
            "caliper outboard upper piston boot", "caliper transfer ferrule",
            "caliper upper bridge screw", "caliper upper end screw", "caliper upper insert",
            "inboard hose band 1", "inboard hose band 2", "inboard hose band 3", "inboard hose clip",
            "inboard hose clip collar", "inboard hose clip pin", "inboard hose grommet",
            "inboard hose socket", "inner pad", "inner pad lower clip", "inner pad plate",
            "inner pad shim", "inner pad upper clip", "outer pad", "outer pad lower clip",
            "outer pad plate", "outer pad shim", "outer pad upper clip", "pad cross spring",
            "splash aft screw", "splash high screw", "splash low screw"})
            out["brakes-front"+suffix].insert("Front "+part+" "+hand);
        for(std::string part:{
            "caliper face spring", "caliper inboard bleeder cap", "caliper inboard bleeder screw",
            "caliper inboard ferrule", "caliper inboard hose end",
            "caliper inboard lower mount sleeve", "caliper inboard piston",
            "caliper inboard piston boot", "caliper inboard upper mount sleeve", "inboard hose socket",
            "inner pad", "inner pad lower notch spring", "inner pad plate", "inner pad shim",
            "inner pad upper notch spring", "lower guide", "outer pad", "outer pad plate",
            "outer pad shim", "parking brake actuator cable end", "parking brake actuator lower screw",
            "parking brake actuator plug", "parking brake actuator upper screw", "slider lower sleeve",
            "slider upper sleeve", "upper guide"})
            out["brakes-rear"+suffix].insert("Rear "+part+" "+hand);
    }
    return out;
}
inline void check(const p2::Json& reports,const p2::Json& body,const p2::Json& vehicle){
    auto targets=expected();
    Names seen,installed;
    for(const auto& [file,labels]:targets)installed.insert(labels.begin(),labels.end());
    if(installed.size()!=160)throw std::logic_error("Incomplete brake CAD fixture");
    for(const auto& record:reports){
        std::string file=record.at("file");
        auto target=targets.find(file);
        if(target!=targets.end()){
            const auto& products=record.at("products");
            const auto& names=target->second;
            if(!seen.insert(file).second||record.at("valid")!=true||record.at("solids")!=names.size()||
               products.size()!=names.size()||products.get<Names>()!=names)
                throw std::runtime_error("Brake product mismatch in "+file);
        }else if(file!="body-and-discs.step"&&file!="vehicle.step"&&record.contains("products")){
            for(const std::string name:record.at("products"))
                if(installed.contains(name))throw std::runtime_error("Duplicate brake owner for "+name);
        }
    }
    if(seen.size()!=targets.size())throw std::runtime_error("Missing brake CAD module");
    for(const auto& name:installed){
        if(std::count(body.begin(),body.end(),name)!=1||std::count(vehicle.begin(),vehicle.end(),name)!=1)
            throw std::runtime_error("Missing or repeated brake product "+name);
    }
}
} // namespace brakeCadTest
