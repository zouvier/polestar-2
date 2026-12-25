#pragma once
#include "p2/linkages.hpp"
#include "p2/contact.hpp"
#include <optional>

namespace p2::clearance {
// Triangle surface distance only. Two closed bodies can contain common
// material without touching at their surfaces. Test volume separately.
double surfaceSeparation(const Solid&,const Solid&);
// Earliest surface encounter under a straight translation of a relative
// to stationary b. Include t=0 and t=1. Initial containment is a separate
// volume test. The trajectory is in the same axes and units as the solids.
struct PathHit {
    bool found=false;
    double fraction=1.;
    V moving{},fixed{};
    size_t trianglePairs=0;
};
PathHit linearContact(const Solid& a,const Solid& b,V travel);
Json checkStack(const Model& group);
struct Request {
    fs::path file,output,bundle;
    std::string wheel,attach,sweep;
    double within=10.;
    int intervals=0;
    links::Settings settings;
    // Finite vehicle-space displacement after the optional attachment pose.
    // The vehicle remains fixed during a continuous translation.
    std::optional<V> travel;
    // Optional minimum material gap to examine between uniform sweep samples.
    std::optional<double> guard;
};
// One closed binary STL in vehicle millimetres in the installed (zero)
// pose. Moving with a part never exempts that part from testing.
Solid candidate(const fs::path& path);
contact::Selection bundleSelection(const fs::path& folder,const std::string& id,bool assembly);
Json evaluate(const Request&,const Solid&,const Model&);
} // namespace p2::clearance
