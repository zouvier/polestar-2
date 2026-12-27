#include "knuckles.hpp"
#include "pickup_leads.hpp"
#include "front_axle.hpp"
#include "rear_axle.hpp"
#include "p2/closures.hpp"
#include "p2/shocks.hpp"
#include "p2/cooling.hpp"
#include "p2/expansion_tank.hpp"
#include "p2/rolling.hpp"
#include "p2/surface.hpp"
#include "p2/wheelhouses.hpp"
#include <cmath>

namespace p2 {
void addDriveUnits(Model&);
namespace {
// Packaging studies from public drive-layout illustrations. They give the
// body, wheel wells and suspension visible neighbors. No coordinate below
// this point defines a mounting, bearing, motion, service or safety limit.
using Solids=std::vector<Solid>;
constexpr auto study="Unmeasured package from illustrations. Location and size estimated. No mounting or functional data";
struct Corner {
    Model& m;
    bool front;
    double x;
    std::string name;
    Corner(Model& model,bool f):m(model),front(f),x(f?Car::front:Car::rear),name(f?"Front ":"Rear "){}
    void drive(std::string part,Mat mat,Solid solid,bool pair=false)const{
        if(pair)m.both("Drivetrain",name+part,mat,solid,Print::Skip,study);
        else m.add("Drivetrain",name+part,mat,solid,Print::Skip,study);
    }
    void arch()const{housing::add(m,front);}
    void frontStrut()const{shock::addFront(m);}
    void rearSpring()const{
        shock::add(m);
        addRearAxle(m);
    }
    void carrier()const{
        addKnuckles(m,front);
        Axle datum{front,{}};
        pickup::lead::addSections(m,{datum});
        auto install=[&](std::string title,Mat mat,const rolling::Recipe& shape){
            m.both("Suspension",name+title,mat,rolling::mesh(shape).Translate(rolling::origin(datum)),
               Print::Skip,"GSP 9340006K nominal diameters. Unverified offset convention, axial reach and carrier shape");
        };
        install("Bearing envelope",Graphite,rolling::bearing());
        install("Wheel hub proxy",Chrome,rolling::flange());
        if(front)addFrontAxle(m);
    }
    void shafts()const{
        const double start=front?205.:224.,face=start-20.,z=Car::centerZ;
        auto bell=[&](double at,bool outboard){
            Poly shape;
            // Axial distance from the wide end, then radius. Leave the
            // wheel ends alone. Return along the inboard folds
            // to the neck and shoulder. An open relief separates the
            // locating ring from the original wide rolled edge.
            for(auto q:Poly{{0,53},{8,53},{11,48},{16,48},{19,51},{25,46},
                {29,39},{35,45},{40,45},{44,34},{51,40},{56,40},{61,30},
                {68,34},{73,33},{79,23},{85,23}})
                shape.push_back({q.y,at+(outboard?-1.:1.)*q.x});
            if(outboard)shape.insert(shape.end(),{{0,at-85.},{0,at}});
            else for(auto q:Poly{{85,20.8},{78,20.8},{71,28},{68,29},{61,25},
                {54,35},{51,35},{44,29},{38,39},{35,39},{29,33},
                {23,27},{19,20.8},{15.5,20.8},{15.5,23.4},{1.5,23.4},{0,24.9},
                {0,31.8},{2,33},{12,33},{14,35},{14,37.5},{12,38.6},{2,38.6},{0,39.8}})
                shape.push_back({q.y,at+q.x});
            return revolved(shape,56).Translate({x,0.,z});
        };
        drive("Inboard boot",Seal,bell(start,false),true);
        drive("Outboard boot",Seal,bell(675.,true),true);
        // MY24 rear diagrams show a stub passing through the seal on
        // each side. Smooth joint envelope only. Estimate the journal
        // inside the R22 lip and carry the pilot past the 27 mm boss.
        // The shoulder sits in the boot pocket with a 1.5 mm end gap.
        // Return to the shaft diameter just behind the locating land.
        // The neck can slide over both existing enlargements. No spline,
        // expanding ring, internal gear or CV articulation is specified.
        auto shaft=front?
            cylinderY(16.,start+86.,588.,x,z,48)
                +cylinderY(20.,start+92.,start+125.,x,z,48)
                +cylinderY(19.,559.,581.,x,z,48):
            revolved({{0,face-36},{16,face-36},{17.5,face-34.5},
            {17.5,face-15},{21,face-11.5},{21,face+17},{21.5,start},
            {22.5,start+2},{22.5,start+13.5},{22.25,start+14},{19.5,start+14},
            {19.5,start+15},{16,start+19},{16,start+70},
            {19.8,start+75},{19.8,start+83},{16,start+85},
            {16,start+92},{20,start+92},{20,start+125},{16,start+125},
            {16,559},{19,559},{19,581},{16,581},{16,588},{0,588}},48)
            .Translate({x,0.,z});
        drive("Halfshaft",Chrome,shaft,true);
        Axle a{front,{}};
        auto place=[&](std::string part,Mat mat,const profile::Recipe& spec){
            drive(part,mat,profile::mesh(spec).Translate(rolling::origin(a)),true);
        };
        place("Joint shank",Graphite,rolling::joint(a));
        place("Axle washer",Chrome,rolling::axleWasher());
        place("Axle bolt",Chrome,rolling::axleBolt());
    }
};
} // namespace
void addChassis(Model& model){
    for(bool f:{true,false}){
        Corner c{model,f};
        if(f){cooling::add(model);addDriveUnits(model);}
        c.shafts();c.carrier();c.arch();
        if(f)c.frontStrut();else c.rearSpring();
    }
    cooling::addExpansionTank(model);
}
} // namespace p2
