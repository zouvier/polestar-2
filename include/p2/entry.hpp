#pragma once
#include "p2/closures.hpp"
#include "p2/openings.hpp"
namespace p2::entry {
struct Moulding { BodyPanel sheet; Mat mat; };
std::vector<BodyPanel> rearPosts();
std::vector<Moulding> pressings();
void slots(const std::string&,std::vector<openings::Slot>&);
void quarterDetails(Model&);
void add(Model&);
} // namespace p2::entry
