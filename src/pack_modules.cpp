#include "p2/pack_modules.hpp"
#include <stdexcept>

namespace p2::pack_interior {
namespace {
// Vehicle mm. Counts and orientation follow the launch section and
// exploded views. Positions, allowances, steps and supports are studies.
// Each numbered core occupies one module volume. It contains no cells.
using Items=std::vector<Piece>;
constexpr double height=80.;
constexpr double lowerBed=187.25,spineBed=282.,aftBed=229.25,upperBed=319.;
constexpr double plateGauge=5.,reveal=.25;
constexpr double foreX[]{1657.,1821.,2043.,2207.};
constexpr double aftX=2983.;
constexpr double pitch=148.;

std::string number(int i){
    return (i<10?"0":"")+std::to_string(i);
}
Piece& start(Items& list,std::string name,Mat mat,V origin={},int turn=0){
    V u=turn?V(0.,turn,0.):V(1.,0.,0.);
    list.push_back({std::move(name),mat,{u,{-u.y,u.x,0.},{0.,0.,1.},origin},{},{},{}});
    return list.back();
}
// Local plan viewed along Z. The recipe maps its second coordinate to -Y.
Poly clipped(double x,double y,double dx,double dy,double r){
    double a=x-dx,b=x+dx,c=-y-dy,d=-y+dy;
    return {{a+r,c},{b-r,c},{b,c+r},{b,d-r},
            {b-r,d},{a+r,d},{a,d-r},{a,c+r}};
}
// A single flat plate with a land under each module. Splits and
// reliefs are illustrative. No inference of internal fluid geometry.
constexpr double step=1.;
size_t plate(Items& list,const std::string& label,double x0,double x1,
             double y0,double y1,double z){
    auto& p=start(list,label,Graphite,{0.,0.,z});
    p.thermal=true;
    p.z.extrude(clipped((x0+x1)/2,(y0+y1)/2,(x1-x0)/2,(y1-y0)/2,6.),0.,plateGauge-step);
    return list.size()-1;
}

// X recipes run from local -Y to Z. End masks and folded sides are
// symmetric about the long axis. Numbering is for this study only.
void unit(Items& list,size_t bed,int id,const std::string& bay,
          double x,double y,int turn=0,double h=height){
    auto& deck=list.at(bed);
    deck.z.extrude(clipped(x,y,turn?68.:174.,turn?174.:68.,5.),plateGauge-2*step,plateGauge);
    V foot{x,y,deck.frame[3].z+plateGauge+reveal};
    auto part=[&](const char* detail,Mat mat)->Piece&{
        return start(list,bay+" "+detail+" "+number(id),mat,foot,turn);
    };
    auto& core=part("envelope",Alloy);
    core.x.extrude({{-66.,0.},{66.,0.},{69.,2.4},{69.,5.4},{71.,7.4},
                    {71.,h-5.2},{68.8,h-3.},{-68.8,h-3.},{-71.,h-5.2},
                    {-71.,7.4},{-69.,5.4},{-69.,2.4}},-171.,171.);
    // Bright independent cover with rolled shoulders. The early black
    // presentation top is superseded here by the visible CMA analogue.
    auto& lid=part("lid",Chrome);
    lid.x.extrude({{-70.45,h-2.75},{70.45,h-2.75},{70.45,h-1.75},
                   {68.,h-.45},{65.,h},{-65.,h},{-68.,h-.45},
                   {-70.45,h-1.75}},-170.8,170.8);
    // Broad dark end masks only. No bus hardware, routing or contacts.
    auto& brow=part("recessed end",Sensor);
    brow.x.extrude({{-65.,1.},{65.,1.},{69.,5.},{69.,h-11.},
        {64.,h-6.},{58.,h-6.},{58.,h-.8},{29.,h-.8},{29.,h-9.5},
        {24.,h-14.5},{-24.,h-14.5},{-29.,h-9.5},{-29.,h-.8},
        {-58.,h-.8},{-58.,h-6.},{-64.,h-6.},{-69.,h-11.},{-69.,5.}},
        -175.,-171.25);
    brow.x.extrude({{-53.,7.},{53.,7.},{60.,14.},{60.,h-18.},{-60.,h-18.},{-60.,14.}},
        -177.,-173.);
    auto& heel=part("stepped end",Graphite);
    heel.x.extrude({{-66.,1.},{66.,1.},{69.5,4.5},{69.5,h-6.},{65.,h-1.5},
        {40.,h-1.5},{37.,h-4.5},{-37.,h-4.5},{-40.,h-1.5},
        {-65.,h-1.5},{-69.5,h-6.},{-69.5,4.5}},171.25,174.);
    heel.x.extrude({{-60.,6.},{60.,6.},{60.,h-16.},{36.,h-16.},
        {31.,h-11.},{-31.,h-11.},{-36.,h-16.},{-60.,h-16.}},173.,177.);
}


// Raised cross members are visible between the outboard pairs in the
// opened comparison pack. The folded section is a packaging proposal.
void forward(Items& list){
    int id=0;
    for(int s:{-1,0,1}){
        double y=s*412.;
        std::string bay=s<0?"Forward left":s>0?"Forward right":"Forward centre";
        for(int j:{0,1}){
            double x=foreX[2*j];
            auto bed=plate(list,bay+" flat plate "+number(j+1),x-81.,x+245.,y-185.,y+185.,lowerBed);
            // The ID mapping preserves older centre keys. Raised laps
            // now clear the same envelope across all three forward banks.
            for(int k:{2*j,2*j+1})
                unit(list,bed,++id,bay,foreX[k],y,s?s:1);
        }
        if(!s)continue;
        auto& rail=start(list,"Forward pair divider "+std::string(s<0?"L":"R"),Alloy,{1932.,y,lowerBed});
        rail.y.extrude({{-28.,0.},{-13.,0.},{-13.,87.},{13.,87.},{13.,0.},{28.,0.},
                        {28.,3.},{16.,3.},{16.,86.},{12.,90.},{-12.,90.},{-16.,86.},
                        {-16.,3.},{-28.,3.}},-180.,180.);
        // Indicative apertures in the divider only. No inferred tray holes.
        for(double station:{-120.,0.,120.})
            rail.z.bore(profile::axis(4.8,85.,92.),{0.,station},32);
    }
}

void tunnel(Items& list){
    auto floor=plate(list,"Lower spine flat plate",2330.,2700.,-83.,83.,lowerBed);
    unit(list,floor,13,"Lower spine",2516.,0.);
    auto deck=plate(list,"Upper spine flat plate",1499.,2718.,-86.,86.,spineBed);
    int id=13;
    for(double x:{1688.,2096.,2516.})
        unit(list,deck,++id,"Upper spine",x,0.);

    // Open bridges rise in the inter-bank gaps, leaving the pocket floors
    // empty. The rails clear the carrier and upper plate by a model seam.
    int i=0;
    for(double x:{1557.,1932.,2303.,2714.}){
        double h=spineBed-lowerBed-reveal;
        auto& arch=start(list,"Spine bridge "+number(++i),Graphite,{x,0.,lowerBed});
        arch.x.extrude({{-87.,0.},{-74.,0.},{-74.,h-7.},{-70.,h-3.},{70.,h-3.},
                        {74.,h-7.},{74.,0.},{87.,0.},{87.,3.},{77.,3.},{77.,h-5.5},
                        {71.5,h},{-71.5,h},{-77.,h-5.5},{-77.,3.},{-87.,3.}},-10.,10.);
    }
}

void aft(Items& list){
    // The local pan rises at both rear corners. Preserve one aligned row
    // on an elevated bed rather than shortening the outboard envelopes.
    int i=0;
    for(double x:{2818.,2956.,3095.}){
        double h=aftBed-lowerBed-reveal;
        auto& rail=start(list,"Aft bed crossrail "+number(++i),Chrome,{x,0.,lowerBed});
        rail.y.extrude({{-23.,0.},{23.,0.},{23.,h-5.},{18.,h},{-18.,h},{-23.,h-5.}},
                       -441.,441.);
        rail.y.cut.push_back({profile::Feature::Extrusion,
            {{-20.,3.},{20.,3.},{20.,h-6.5},{16.5,h-3.},{-16.5,h-3.},{-20.,h-6.5}},
            {},-444.,444.});
    }
    auto floor=plate(list,"Lower aft flat plate",2792.,3174.,-448.,448.,aftBed);
    for(int j=0;j<6;++j)
        unit(list,floor,17+j,"Lower aft",aftX,(j-2.5)*pitch);

    for(int sign:{-1,1}){
        auto& wall=start(list,sign<0?"Aft forward riser":"Aft trailing riser",Graphite,
                          {aftX+sign*184.,0.,aftBed+plateGauge-step+reveal});
        double h=upperBed-aftBed-plateGauge+step-2*reveal;
        wall.y.extrude({{-4.5,0.},{4.5,0.},{4.5,3.},{1.4,3.},{1.4,h-3.},
                        {4.5,h-3.},{4.5,h},{-4.5,h},{-4.5,h-3.},{-1.4,h-3.},
                        {-1.4,3.},{-4.5,3.}},-379.,379.);
    }
    auto deck=plate(list,"Upper aft flat plate",2792.,3174.,-385.,385.,upperBed);
    for(int j=0;j<5;++j)
        unit(list,deck,23+j,"Upper aft",aftX,(j-2.)*pitch);
}
} // namespace

std::vector<Piece> fittings(){
    Items parts;
    forward(parts);
    tunnel(parts);
    aft(parts);
    return parts;
}
} // namespace p2::pack_interior

namespace p2 {
void addPackModules(Model& m){
    for(const auto& part:pack_interior::disconnect()){
        auto body=profile::fromAxes(part.x,part.y,part.z,part.label).Transform(part.frame);
        if(body.Decompose().size()!=1)throw std::logic_error("Disconnected "+part.label);
        m.add("Battery disconnect",part.label,part.finish,body,Print::Skip,
              "Polestar bulletin 00-043P pp. 3-4. Inferred external shape only. No wiring, terminals or mounting coordinates.");
    }
    for(const auto& part:pack_interior::fittings()){
        auto body=profile::fromAxes(part.x,part.y,part.z,part.label).Transform(part.frame);
        if(body.Decompose().size()!=1)throw std::logic_error("Disconnected "+part.label);
        bool centre=part.label.starts_with("Forward centre");
        m.add(part.thermal?"Battery thermal":"Battery modules",part.label,part.finish,body,Print::Skip,
            centre?"78 kWh study. The raised cover joint allows a common module height. All dimensions inferred.":
            part.thermal?"78 kWh flat plate envelope. Splits, seats and dimensions inferred. No fluid routing.":
            "78 kWh packaging study. Layout inferred from early Polestar and CMA images. No cells or fit data.");
    }
}
} // namespace p2
