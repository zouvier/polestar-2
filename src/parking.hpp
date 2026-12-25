#pragma once
#include "p2/openings.hpp"

namespace p2::assist {
void parking(Model&,const openings::Sensor&,const Solid&);
void rearLeads(Model&);
}
