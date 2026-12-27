// Digital registration and motion checks, in the existing vehicle frame
// (millimetres). No thread, pressure or physical engagement model.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/expansion_tank.hpp"
#include "p2/surface.hpp"
#include "p2/wheelhouses.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
using std::string;
void require(bool value,const string& what){
    if(!value)throw std::runtime_error("Expansion tank / "+what);
}
double common(const Solid& a,const Solid& b){
    auto s=a^b;
    require(s.Status()==Solid::Error::NoError,"invalid intersection");
    return s.IsEmpty()?0.:std::abs(s.Volume());
}
void clear(const Solid& a,const Solid& b,const string& what){
    require(common(a,b)<1.e-7,what);
}
void stop(const Solid& a,const Solid& b,const string& what){
    require(common(a,b)>.01,"missing stop "+what);
}
Solid web(){
    for(const auto& p:housing::apronPressings())
        if(p.name=="Front apron web R")
            return openings::pierce(adaptiveBand(p.faces,.055),p.name);
    throw std::runtime_error("Missing right front apron");
}

void passages(const Solid& tank,const Solid& cap){
    auto bore=[](P centre,double a,double b,double r){
        return Solid::Cylinder(b-a,r,r,{64}).Translate({centre.x,centre.y,a});
    };
    auto lower=[&](double r){
        return bore({},966.,1057.,r).Rotate(0.,90.).Translate({0.,251.,694.});
    };
    auto side=[](double r){return cylinderY(r,163.,243.,961.,744.,64);};
    auto fill=[&](double r){return bore({976.,258.},733.,781.,r);};
    clear(tank,side(4.7),"side bore");stop(tank,side(5.),"side bore wall");
    clear(tank,lower(7.5),"aft bore");stop(tank,lower(7.8),"aft bore wall");
    clear(tank,fill(16.5),"filler bore");stop(tank,fill(16.8),"filler bore wall");
    // Three overlapping probes reach the same void. A blind port
    // with an apparently clean mouth must also fail.
    clear(tank,tube({{961.,200.,744.},{961.,243.,744.},{976.,258.,735.},
                     {974.,251.,694.},{1035.,251.,694.}},3.),"internal passage");
    clear(tank,box({886.,156.,691.},{16.,19.,10.}),"blind landing");
    stop(tank,box({886.,167.,691.},{16.,3.,10.}),"landing floor");
    require(tank.Genus()==4,"two ear holes and three mouths");
    require(std::abs(tank.MinGap(cap,2.)-.30)<.002,"pilot seat");
    stop(tank,cap.Translate({0.,0.,-.55}),"cap axial");
    stop(tank,cap.Translate({1.,0.,0.}),"cap radial");
    require(!clearance::linearContact(cap,tank,{0.,0.,34.}).found,"cap withdrawal");
}

void test(){
    Model m;
    cooling::addExpansionTank(m);
    checkLabels(m);
    require(m.parts.size()==11,"component set");
    Catalogue catalogue;
    std::map<string,const Solid*> pieces;
    for(const auto& part:m.parts){
        string id=catalogue.next(part);
        auto row=component(part,id);
        require(row.at("assembly_id")=="coolant-reservoir-r"&&row.at("motion_track")==""&&
                row.at("fit_verified")==false&&part.op==Print::Skip&&part.group=="Cooling",id);
        require(pieces.emplace(id,&part.solid).second&&part.solid.Volume()>100.,id+" volume");
        auto a=classify(part);
        require(length(a.apart-V{0.,66.,0.})<1.e-8,id+" spacing");
        bool tank=id=="cooling-expansion-tank-r",cap=id=="cooling-expansion-tank-cap-r";
        bool bracket=id=="cooling-expansion-tank-cradle-r",insert=id.ends_with("-bushing-r");
        bool ear=id.ends_with("-ear-screw-r");
        double up=tank?16.:cap?31.:ear?48.:0.;
        double out=id.ends_with("-screw-r")&&!ear?8.:31.;
        require(length(a.stack-V{0.,out,up})<1.e-8&&a.bodyPart==(tank||bracket)&&
                a.role==(tank?"reservoir":cap?"cap":bracket?"support":insert?"bushing":"fastener"),
                id+" display assignment");
        for(const auto& other:m.parts)if(part.name<other.name){
            clear(part.solid,other.solid,id+" against "+other.name);
            V travel=a.stack-classify(other).stack;
            if(length(travel)>0.)
                require(!clearance::linearContact(part.solid,other.solid,travel).found,
                        id+" crosses "+other.name);
        }
    }
    auto get=[&](string suffix)->const Solid&{
        return *pieces.at("cooling-expansion-tank-"+suffix+"r");
    };
    const auto& tank=get("");
    const auto& seat=get("cradle-");
    require(length(low(tank)-V{818.,148.,668.})<.001&&
            length(high(tank)-V{1055.,403.,780.6})<.001,"body envelope");
    passages(tank,get("cap-"));
    require(std::abs(tank.MinGap(seat,2.)-.25)<.002,"support height");
    for(V delta:{V{0.,0.,-.55},V{.7,0.,0.},V{-.7,0.,0.},V{0.,.7,0.},V{0.,-.7,0.}})
        stop(tank.Translate(delta),seat,"lower register");
    for(double x:{852.,984.}){
        const auto& screw=get(x<900.?"front-ear-screw-":"rear-ear-screw-");
        auto pilot=Solid::Cylinder(29.,3.15,3.15,{64}).Translate({x,392.,697.});
        clear(pilot,seat,"receiver bore");clear(pilot,tank,"ear bore");
        stop(screw.Translate({.8,0.,0.}),tank,"eccentric ear screw");
        stop(screw.Translate({0.,.6,0.}),seat,"eccentric receiver");
        stop(screw.Translate({0.,0.,-1.}),seat,"blind receiver floor");
        stop(tank.Translate({0.,0.,.6}),screw,"upper restraint");
        require(!clearance::linearContact(screw,tank,{0.,0.,32.}).found&&
                !clearance::linearContact(screw,seat,{0.,0.,48.}).found,"ear withdrawal");
    }
    auto apron=web();
    for(const auto& p:m.parts){
        clear(p.solid,apron,p.name+" at apron");
        V travel=classify(p).stack-V{0.,31.,0.};
        if(length(travel)>0.)
            require(!clearance::linearContact(p.solid,apron,travel).found,"web withdrawal");
    }
    struct Opening {string name;double x,z;};
    for(const auto& hole:std::vector<Opening>{{"front",855.,788.},{"middle",914.,765.},{"rear",970.,805.}}){
        auto& b=get("web-"+hole.name+"-bushing-");
        auto& screw=get("web-"+hole.name+"-screw-");
        auto gauge=[&](double r){return cylinderY(r,402.,426.,hole.x,hole.z,64);};
        clear(apron,gauge(5.31),"host opening");
        stop(apron,gauge(5.55),"oversize web pilot");
        clear(seat,gauge(3.45),"carrier bore");clear(b,gauge(3.18),"bushing bore");
        stop(screw.Translate({0.,.6,0.}),seat,"web head");
        stop(screw.Translate({.7,0.,0.}),seat,"carrier eccentricity");
        stop(screw.Translate({0.,0.,.6}),b,"bushing eccentricity");
        stop(seat.Translate({0.,.6,0.}),b,"carrier to bushing");
        for(V d:{V{0.,1.,0.},V{0.,-1.,0.},V{.65,0.,0.},V{0.,0.,.65}})
            stop(b.Translate(d),apron,"web shoulder or stem");
    }
}
} // namespace
int main(){
    try{test();std::cout<<"Expansion tank aperture, seat and local motion checks passed\n";}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
