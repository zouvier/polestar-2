#pragma once
#include "p2/hinges.hpp"
#include "p2/linkages.hpp"

namespace p2::stays {
// Local Z through the door hinge axis. The eye and guide both pivot
// around parallel axes. Stroke, attachment and detail are unmeasured.
struct Layout {
    V origin,u,v,n;
    double heel,wall;
    P eye,guide;
    V at(double x,double y,double h=0.) const{return origin+u*x+v*y+n*h;}
    V anchor() const{return at(eye.x,eye.y);}
    V throat() const{return at(guide.x,guide.y);}
};
Layout locate(bool rear);
void holes(const std::string&,std::vector<openings::Hole>&);
void slots(const std::string&,std::vector<openings::Slot>&);
void hardware(std::vector<posts::Fitting>& kit,bool rear);
} // namespace p2::stays
