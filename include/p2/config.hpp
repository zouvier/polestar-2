#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace p2 {
using Json = nlohmann::json;
namespace fs = std::filesystem;

// Hard constraints in mm. X runs from the front extremity to the rear.
// +Y is vehicle right. Z=0 is the ground in the stock, nominal pose.
struct Car {
    static constexpr double length=4606, width=1859, span=1985, height=1473;
    static constexpr double front=860, base=2735, rear=front+base, tail=1011;
    static constexpr double trackF=1602, trackR=1601, clearanceF=146, clearanceR=161;
    static constexpr double discF=375, discR=340, thickF=35, thickR=20;
    static constexpr double hatF=48, hatR=43, pcd=108, hubDiameter=63.4;
    // Estimates from the MY24 Performance elevation. The illustrated wheel
    // centre is not a loaded radius measurement. Free radius = 352 mm.
    static constexpr double centerZ=345;
    static constexpr double opening(double x){return x==front?404:405;}
    static constexpr double flare(double x){return x==front?34:43;}
};
static_assert(Car::front+Car::base+Car::tail==Car::length);
constexpr double inch=25.4;

struct Wheel {
    double inches, widthInches, et, section, aspect;
    double rimRadius() const { return inches*inch/2; }
    double half() const { return widthInches*inch/2; }
    double radius() const { return rimRadius()+section*aspect/100; }
    // 03137370000 POL. Continental's 2024 guide gives 9.8 in on
    // 8.5 in. The customary 0.2 in per 0.5 in change is only an
    // estimate for the two rims here. Keep the size code for radius.
    double casingWidth(bool pol) const {
        return pol ? inch*(9.8+.4*(widthInches-8.5)) : section;
    }
    bool operator==(const Wheel&) const = default;
};
struct Axle {
    bool isFront;
    Wheel wheel;
    double x() const {return isFront?Car::front:Car::rear;}
    double halfTrackOEM() const {return (isFront?Car::trackF:Car::trackR)/2;}
    Wheel stock() const {return {20,isFront?8.:9.,isFront?50.:53.,245,40};}
    double face() const {return halfTrackOEM()+stock().et;}
    double center() const {return face()-wheel.et;}
    double disc() const {return isFront?Car::discF:Car::discR;}
    double thick() const {return isFront?Car::thickF:Car::thickR;}
    double hat() const {return isFront?Car::hatF:Car::hatR;}
    double nominalDelta() const {return wheel.radius()-stock().radius();}
    Json report() const;
};
struct Setup {
    std::string id, label, design, basis;
    Axle front{true,{20,8,50,245,40}}, rear{false,{20,9,53,245,40}};
    bool isStock() const;
    Json report() const;
};
Json readJson(const fs::path&);
void writeJson(const fs::path&,const Json&);
Setup parseSetup(const Json& config);
std::vector<Setup> readSetups(const fs::path&);
} // namespace p2
