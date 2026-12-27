#pragma once
#include "p2/openings.hpp"

namespace p2::assist {
void parking(Model&,const openings::Sensor&,const Solid&);
// Lower front seats come from the visible inserts. Share the same axis
// through the sensor trim, its socket and the native bezel surface.
openings::Hole cornerBore(const Patch& surface,bool left);
void frontLeads(Model&,const openings::Hole& inner,const openings::Hole& corner);
void rearLeads(Model&);
}
