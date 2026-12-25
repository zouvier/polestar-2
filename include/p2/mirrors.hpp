#pragma once
#include "p2/openings.hpp"
#include "p2/surface.hpp"
#include "p2/profile.hpp"
#include <variant>

namespace p2::mirrors {
// The native and sampled models share the same local fixtures, cutting
// tools and spline pole nets. Mount features are reconstructed estimates.
using openings::Plane;
using openings::Slot;
struct Pin {V base,axis;double length,radius;};
// Local X, Y, Z for a machined component are frame.u, .normal, .v.
struct Machined {Plane frame;profile::Recipe shape;};
using Form=std::variant<Bands,Pin,Slot,Machined>;
struct Piece {
    std::string name;
    Mat finish;
    Form solid;
    std::vector<Form> subtract,intersect,join{};
};
inline const V hinge{1632.,889.,990.};
inline constexpr double trialFold=48.;
bool folds(const std::string& name);
Plane seat(bool right=true);
void mount(std::vector<Piece>&);
V pad(V p);
Solid printHead();
void slots(const std::string& part,std::vector<Slot>& list);
void holes(const std::string& part,std::vector<openings::Hole>& list);
std::vector<Piece> pieces();
void add(Model& model);
} // namespace p2::mirrors
