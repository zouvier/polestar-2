#pragma once
#include "p2/openings.hpp"
#include "p2/profile.hpp"

namespace p2::tracks {
// Approximate donor proportions in the vehicle frame. These numbers
// describe a reconstruction. No surveyed vehicle fixture is available.
inline constexpr double leading=1815.,trailing=2241.;
inline constexpr double inboard=174.,outboard=584.,mid=(inboard+outboard)/2.;
inline constexpr double trackBase=348.4,stroke=216.;
inline constexpr double driveX=1978.,driveZ=trackBase+14.6;
// Keep the trial front seats clear of the descending rear head
// restraints. This is a viewer constraint, not a vehicle interlock.
inline constexpr double foldLimit=40.;
bool moves(std::string_view label);
struct Member {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
std::vector<Member> components();
void slots(const std::string& name,std::vector<openings::Slot>& list);
void install(Model& m);
} // namespace p2::tracks
