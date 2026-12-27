// Digital seat and order checks in vehicle mm. The temporary translations
// below are geometry controls only. Thread and retention remain unresolved.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/expansion_tank.hpp"
#include "../src/front_axle.hpp"
#include <iostream>
#include <stdexcept>
namespace p2 { void addDriveUnits(Model&); }

namespace {
using namespace p2;
using std::string;
using Parts=std::map<string,Solid>;
constexpr V up{0.,0.,1.};
const string base="subframes-front-drive-shelf-";
void expect(bool ok,const string& what){
    if(!ok)throw std::runtime_error("Drive shelf "+what);
}
double volume(const Solid& s){
    expect(s.Status()==Solid::Error::NoError,"boolean failure");
    return s.IsEmpty()?0.:std::abs(s.Volume());
}
void stop(const Solid& a,const Solid& b,const string& what){
    expect(volume(a^b)>.01,"missing stop "+what);
}
void clear(const Solid& a,const Solid& b,V delta,const string& what){
    expect(volume(a^b)<1.e-7&&!clearance::linearContact(a,b,delta).found,"blocked "+what);
}
void check(const Parts& parts,bool right){
    const string end=right?"-r":"-l";
    const string drive=right?"drivetrain-front-upper-right-":"drivetrain-front-upper-left-";
    auto find=[&](const string& label)->const Solid&{return parts.at(base+label+end);};
    auto& post=find("centre-post");
    auto& seat=find("centre-seat");
    auto& sleeve=find("bridge-insert");
    auto& tray=find("bridge");
    auto& eye=parts.at(drive+"eye");
    auto& arm=parts.at(drive+"bridge");
    const V centre=right?V{905.,232.,0.}:V{918.,-216.,0.};
    const double h=right?533.:522.,toe=h-5.3;
    auto bore=[&](double r,double a,double b){
        return Solid::Cylinder(b-a,r,r,{96}).Translate(centre+a*up);
    };
    auto band=[&](double a,double b){
        return bore(10.3,a,b)-bore(8.9,a-.2,b+.2);
    };
    // Each opposed footprint must cover a complete annulus, including
    // the side facing away from the nearest rail or spoke.
    expect(volume(band(623.77,623.97)-tray)<1.e-7&&volume(band(624.23,624.43)-post)<1.e-7,
           "upper bearing footprint"+end);
    expect(volume(band(h+.57,h+.77)-seat)<1.e-7&&volume(band(h+1.03,h+1.23)-eye)<1.e-7,
           "lower bearing footprint"+end);
    auto gap=[&](const Solid& a,const Solid& b,double value,const string& label){
        expect(volume(a^b)<1.e-7&&std::abs(clearance::surfaceSeparation(a,b)-value)<.002,label+end);
    };
    gap(post,tray,.2,"head seat");
    gap(seat,eye,.2,"eye seat");
    gap(post,sleeve,.3,"head recess");
    gap(seat,sleeve,.3,"foot recess");
    gap(post,seat,.4,"smooth pilot");
    expect(volume(bore(4.95,toe-1.,626.)^sleeve)<1.e-7,"existing passage"+end);
    stop(bore(6.,toe-1.,626.),sleeve,"oversize shank");
    stop(bore(11.9,h-8.,h-2.),arm,"wide lower shoulder");
    stop(bore(7.7,624.2,625.3),sleeve,"flat head");
    stop(bore(7.7,toe-.3,toe+6.1),sleeve,"flat lower seat");
    stop(post.Translate(-.28*up),tray,"upper face");
    stop(seat.Translate(.28*up),eye,"lower face");
    stop(post.Translate({.6,0.,0.}),sleeve,"post off axis");
    stop(post.Translate({.6,0.,0.}),seat,"pilot off axis");
    stop(seat.Translate({1.,0.,0.}),arm,"lower seat off axis");
    // The lower pilot engages through the seat. A short post must fail.
    auto tip=bore(4.4,toe-9.,toe-.5);
    expect(volume(tip-post)<1.e-7&&volume(tip^seat)<1.e-7,"pilot reach"+end);
    const double rise=right?111.:122.;
    for(const auto& [id,s]:parts){
        if(id.starts_with("cooling-"))continue;
        if(id!=base+"centre-post"+end)clear(post,s,rise*up,id);
        if(id!=base+"centre-seat"+end)clear(seat,s,-39.*up,id);
    }
}
void order(const Parts& parts){
    const string prefix="cooling-expansion-tank-";
    auto& tank=parts.at(prefix+"r");
    auto& post=parts.at(base+"centre-post-r");
    auto& cradle=parts.at(prefix+"cradle-r");
    const V inward{0.,-12.,0.};
    stop(tank.Translate({0.,-1.,0.}),cradle,"unreleased cradle");
    auto hit=clearance::linearContact(post,tank,111.*up);
    expect(hit.found&&std::abs(hit.fraction*111.-37.884)<.02,"tank above right post");
    stop(post.Translate(66.*up),tank,"post in tank");
    for(string n:{"1","3"}){
        auto& pin=parts.at(base+"seat-"+n+"-pin-r");
        auto first=clearance::linearContact(pin,tank,62.3*up);
        expect(first.found&&std::abs(62.3*first.fraction-(n=="1"?52.352:51.524))<.02,"tank above pin "+n);
        stop(pin.Translate(53.*up),tank,"fixed tank "+n);
        clear(pin,tank.Translate(12.*up),62.3*up,"temporary raised tank "+n);
        clear(pin,tank,(62.3-12.)*up,"shared rise "+n);
    }
    auto lifted=[&](const string& id){
        return id==prefix+"r"||id==prefix+"cap-r"||id.ends_with("-ear-screw-r");
    };
    auto& front=parts.at(prefix+"front-ear-screw-r");
    stop(tank.Translate(.8*up),front,"fixed ear screw");
    auto& web=parts.at(prefix+"web-front-screw-r");
    expect(clearance::linearContact(front,web,80.*up).found,"unshifted web obstruction");
    for(const auto& [id,a]:parts)if(lifted(id)){
        for(const auto& [key,b]:parts)if(!lifted(key)){
            clear(a,b,36.*up,"joint rise "+key);
            clear(a.Translate(36.*up),b,inward,"shift "+key);
            clear(a.Translate(36.*up+inward),b,44.*up,"second rise "+key);
        }
        clear(post,a.Translate(80.*up+inward),111.*up,"post window "+id);
    }
}
} // namespace
int main()try{
    Model m;addFrontAxle(m);addDriveUnits(m);cooling::addExpansionTank(m);
    Catalogue ids;Parts parts;int count=0;
    for(const auto& p:m.parts){
        auto id=ids.next(p);
        if(!id.starts_with(base)&&!id.starts_with("drivetrain-front-upper-")&&
           !id.starts_with("cooling-expansion-tank-"))continue;
        if(id.starts_with(base+"centre-")){
            auto row=component(p,id);
            expect(row.at("assembly_id")=="front-subframe"&&row.at("motion_track")==""&&
                   row.at("fit_verified")==false&&p.op==Print::Skip&&!classify(p).bodyPart&&
                   classify(p).role==(id.starts_with(base+"centre-post-")?"fastener":"support"),id);
            ++count;
        }
        auto mesh=exchangeMesh(p);
        expect(mesh.Decompose().size()==1&&mesh.Volume()>0.&&!mesh.NumDegenerateTris(),id);
        expect(parts.emplace(id,mesh).second,"duplicate "+id);
    }
    expect(count==4,"two post and seat pairs");
    check(parts,false);check(parts,true);order(parts);
    std::cout<<"Drive shelf footprints and staged digital controls passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
