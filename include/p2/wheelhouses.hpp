#pragma once
#include "p2/openings.hpp"
#include "p2/closures.hpp"
namespace p2::housing {
V origin(bool front);
BodyPanel opposite(BodyPanel p);
V direction(bool front);
std::vector<BodyPanel> stampings(bool front);
void apertures(const std::string& name,std::vector<openings::Hole>& holes);
struct Grille {
    std::string name;
    Mat color;
    openings::Plane frame;
    Poly border;
    double start{},end{};
    std::vector<Poly> slots;
};
std::vector<Grille> vents();
std::vector<BodyPanel> quarterSteel();
std::vector<BodyPanel> apronPressings();
std::vector<BodyPanel> stays();
void apronPorts(const std::string& name,std::vector<openings::Slot>& slots);
void ports(const std::string& name,std::vector<openings::Slot>& out);
void add(Model& m,bool front);
} // namespace p2::housing
