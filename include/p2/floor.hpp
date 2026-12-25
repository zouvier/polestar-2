#pragma once
#include "p2/closures.hpp"
#include "p2/openings.hpp"

namespace p2::cabin {
// All levels are from the common vehicle datum in mm.
double finish(double x,double y);
BodyPanel floor(bool carpet=false);
BodyPanel benchPan();
void floorPorts(const std::string& part,std::vector<openings::Slot>& list);
BodyPanel lowerTub();
std::vector<BodyPanel> seatTransition();
std::vector<BodyPanel> rearDeck();
void addDeck(Model& model);
void writeCargoSections(const fs::path&,const Model&);
} // namespace p2::cabin
