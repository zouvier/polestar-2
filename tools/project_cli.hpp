#pragma once

#include "p2/linkages.hpp"
#include <set>
#include <tuple>

namespace p2::project {
inline constexpr auto origin="Nominal front plane, car centre plane and stock tyre ground. Body overhangs X=0.";
inline void parked(links::Settings& settings,const std::string& sweep={}){
    for(auto seat:{"front-seat-l","front-seat-r"})
        if(seat!=sweep)settings.try_emplace(seat,55.);
}

// Mirror installedMesh / posedMatrix. A linkage is registered as a unit
// after motion. Other panel offsets turn with the panel. The seats and
// their children already contain their 55% travel in the installed files.
struct Frame {
    std::string track;
    V offset{0.};
    bool seat=false;
    auto key()const{return std::tuple(track,offset.x,offset.y,offset.z);}
    links::Rigid pose(const links::Settings& settings)const{
        auto t=links::resolve(track,settings);
        t.shift-=t.rotate(offset);
        if(!seat)t.shift+=offset;
        return t;
    }
    void install(const Json& row){
        if(track.empty())return;
        auto group=row.at("class").get<std::string>();
        auto id=row.at("component_id").get<std::string>();
        seat=track.starts_with("front-seat-")||track.starts_with("thigh-");
        bool linkage=group=="Hatch linkage"||group=="Bonnet hardware"||
            group=="Charging"||group=="Flap carrier"||
            ((group=="Door hardware"||group=="Pillar hardware")&&
             (id.find("-hinge-")!=id.npos||id.find("-check-")!=id.npos||id.find("-latch-")!=id.npos));
        if(!seat&&!linkage)return;
        if(row.at("solid_source")!="translated")
            throw std::invalid_argument("Missing installed registration for "+id);
        const auto& a=row.at("solid_detail").at("translation_mm");
        offset={a.at(0),a.at(1),a.at(2)};
        links::Settings rest;
        parked(rest);
        if(a.size()!=3||!(length(offset)<1000.)||
           (seat&&length(offset-links::resolve(track,rest).shift)>1.e-8))
            throw std::invalid_argument("Invalid installed registration for "+id);
    }
};
using FrameKey=decltype(Frame{}.key());

// All rows retain their catalogue ID. Only physical mesh owners participate
// in selection, distance, ordered inspection CRC and assembly output.
inline void checkCatalogue(const Json& doc){
    auto& rows=doc.at("components");
    auto digest=[](const std::string& s){
        return s.size()==64&&s.find_first_not_of("0123456789abcdef")==s.npos;
    };
    if(doc.at("origin")!=origin||doc.at("fit_verified")!=false||doc.at("wheel")!="factory20"||
       rows.size()!=5634||doc.at("installed_solid_count")!=5396||
       !digest(doc.at("vehicle_sha256"))||!digest(doc.at("project_map_sha256")))
        throw std::invalid_argument("Expected a complete installed P2 project bundle");
    std::map<std::string,const Json*> owners;
    static const std::set<std::string> sources{"unchanged","translated","fitted","exterior"};
    for(auto& row:rows){
        if(!row.at("individual_stl").get<bool>())continue;
        auto id=row.at("component_id").get<std::string>();
        if(row.contains("shared_owner")||!sources.contains(row.at("solid_source").get<std::string>())||
           row.at("fit_verified")!=false||!row.at("stl_crc32").is_number_unsigned()||
           row.at("stl_crc32")>UINT32_MAX||!owners.emplace(id,&row).second)
            throw std::invalid_argument("Invalid installed solid "+id);
    }
    if(owners.size()!=doc.at("installed_solid_count"))
        throw std::invalid_argument("Wrong number of installed solids");
    for(auto& row:rows)if(!row.at("individual_stl").get<bool>()){
        auto owner=owners.find(row.at("shared_owner").get<std::string>());
        if(owner==owners.end()||row.at("solid_source")!="alias"||row.at("fit_verified")!=false||
           row.contains("geometry")||row.contains("stl")||row.contains("stl_crc32")||
           owner->second->at("motion_track")!=row.at("motion_track")||
           owner->second->at("assembly_id")!=row.at("assembly_id"))
            throw std::invalid_argument("Invalid shared surface for "+row.at("component_id").get<std::string>());
    }
}
} // namespace p2::project
