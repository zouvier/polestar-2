#include "p2/config.hpp"
#include <cmath>
#include <fstream>
#include <set>
#include <stdexcept>

namespace p2 {
Json readJson(const fs::path& file){
    std::ifstream f(file);
    if(!f) throw std::runtime_error("Cannot open "+file.string());
    return Json::parse(f);
}
void writeJson(const fs::path& file,const Json& value){
    std::ofstream f(file);
    f.exceptions(std::ios::badbit|std::ios::failbit);
    f<<value.dump(2)<<'\n';
}
static double within(const Json& j, const char* key,double a,double b) {
    const auto& item=j.at(key);
    if(!item.is_number()) throw std::invalid_argument(std::string(key)+" must be numeric");
    double v=item.get<double>();
    if(!std::isfinite(v)||v<a||v>b) throw std::invalid_argument(std::string(key)+" outside geometry generator range");
    return v;
}
static Wheel readWheel(const Json& j) {
    if(!j.is_object()||j.size()!=5) throw std::invalid_argument("Expected five wheel parameters per axle");
    Wheel w{within(j,"rim_in",18,23),within(j,"width_in",7,11),within(j,"et_mm",15,75),
            within(j,"tyre_mm",205,315),within(j,"aspect_pct",25,60)};
    if(w.radius()<312||w.radius()>392||w.radius()-w.rimRadius()<57||
       w.half()>w.section/2+5||w.half()<w.section/2-55)
        throw std::invalid_argument("Tyre/rim dimensions outside this geometric model");
    return w;
}
Setup parseSetup(const Json& j) {
    Setup s;
    if(!j.is_object()||j.size()!=6) throw std::invalid_argument("Unknown or missing setup fields");
    s.id=j.at("id").get<std::string>(); s.label=j.at("label").get<std::string>();
    s.design=j.at("design").get<std::string>(); s.basis=j.at("basis").get<std::string>();
    if(s.id.empty()||s.id=="cabin"||s.id=="exterior"||s.id=="__proto__"||s.id.size()>40 || s.id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")!=std::string::npos)
        throw std::invalid_argument("Unsafe configuration id");
    if(s.label.empty()||s.basis.empty())throw std::invalid_argument("A wheel setup needs a label and source note");
    if(s.design!="performance"&&s.design!="radial"&&s.design!="split"&&s.design!="turbine")
        throw std::invalid_argument("Unknown wheel face");
    s.front.wheel=readWheel(j.at("front")); s.rear.wheel=readWheel(j.at("rear"));
    if(s.id=="factory20"&&!s.isStock()) throw std::invalid_argument("The factory20 identifier is reserved for the published specification");
    return s;
}
std::vector<Setup> readSetups(const fs::path& path) {
    Json all=readJson(path);
    if(!all.is_array()||all.empty()) throw std::invalid_argument("Supply a nonempty wheel setup array");
    std::vector<Setup> out;
    std::set<std::string> seen;
    for(auto& j:all){
        auto s=parseSetup(j);
        if(!seen.insert(s.id).second) throw std::invalid_argument("Duplicate wheel setup "+s.id);
        out.push_back(s);
    }
    return out;
}
bool Setup::isStock() const {
    return front.wheel==front.stock()&&rear.wheel==rear.stock()&&design=="performance";
}
Json Axle::report() const {
    double shift=center()-halfTrackOEM(), dw=wheel.half()-stock().half();
    auto round3=[](double x){return std::round(x*1000.)/1000.;};
    return {{"x_mm",x()},{"hub_plane_abs_y_mm_inferred",face()},{"track_mm",2*center()},
        {"rim_diameter_in",wheel.inches},{"bead_width_in",wheel.widthInches},{"offset_mm",wheel.et},
        {"section_mm",wheel.section},{"aspect_pct",wheel.aspect},
        {"nominal_free_diameter_mm",round3(2*wheel.radius())},
        {"nominal_radius_delta_mm",round3(nominalDelta())},
        {"nominal_diameter_change_pct",round3(nominalDelta()/stock().radius()*100)},
        {"wheel_center_out_delta_mm",round3(shift)},
        {"outer_bead_out_delta_mm",round3(shift+dw)},{"inner_bead_in_delta_mm",round3(dw-shift)},
        {"nominal_tyre_outer_abs_y_mm",round3(center()+wheel.section/2)},
        {"rim_bead_inner_abs_y_mm",round3(center()-wheel.half())},
        {"rim_bead_outer_abs_y_mm",round3(center()+wheel.half())},
        {"disc_od_mm",disc()},{"disc_thickness_mm",thick()},
        {"disc_center_abs_y_mm_inferred",face()-hat()+thick()/2}};
}
Json Setup::report() const {
    auto dimensions=[&](const Axle& a){
        Json info=a.report();
        double b=a.wheel.casingWidth(isStock());
        info["casing_width_estimate_mm"]=std::round(b*1000.)/1000.;
        info["casing_outer_abs_y_estimate_mm"]=std::round((a.center()+.5*b)*1000.)/1000.;
        if(isStock())
            info["tyre_reference"]={{"article","03137370000"},{"width_in",9.8},{"measuring_rim_in",8.5},
                {"nominal_od_in_rounded",27.7},{"tread_depth_in",9./32.},{"section_change_per_rim_in",.4},
                {"basis","Continental 2024 Tire Guide p15. Sidewall adjustment estimated, load and pressure unknown."}};
        return info;
    };
    return {{"id",id},{"label",label},{"basis",basis},{"front",dimensions(front)},{"rear",dimensions(rear)},
        {"matches_factory_dimensions_and_style",isStock()},{"fit_verified",false},
        {"pose","Fixed hubs. Nominal rolling-radius change moves the contact plane, not the body. Loaded radii unknown."},
        {"exclusions",{"caliper clearance","physical mounting fit","suspension travel","steering sweep","load rating","tyre approval"}}};
}
} // namespace p2
