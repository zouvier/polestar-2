#pragma once
#include "p2/profile.hpp"
#include "p2/wheelhouses.hpp"

namespace p2::shock {
// Local X aft, Y out and Z up the damper, starting at the mounting eye.
// An axial operation uses R/Z, a transverse operation uses X/Z and Y.
// No movement, fastener specification or mounting datum is resolved.
struct Unit {
    std::string label;
    Mat finish;
    profile::Recipe axial,transverse;
    bool sheet=false;
};
std::vector<Unit> rear();
std::vector<Unit> front();
void addFront(Model& model);
void addUnits(Model& model,bool isFront);
BodyPanel seat();
BodyPanel returnWall();
struct Stud {
    std::string name;
    Mat finish;
    P hole;
    profile::Recipe form;
};
std::vector<Stud> clips();
void passages(const std::string& name,std::vector<openings::Hole>& holes);
void addClips(Model& m);
manifold::mat3x4 frame(bool front);
V point(V local);
void add(Model& model);
} // namespace p2::shock
