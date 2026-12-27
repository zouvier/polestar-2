#include "p2/door_blades.hpp"
#include <cmath>
#include <vector>

namespace p2::blades {
namespace {
// Registration of the 32228592 and 32228594 left door photos to their
// opposite-hand 31672646 and 31672648 mouldings. The clips line up in
// the two rows. X and Z are scaled projections. Y is determined entirely
// by sections through our model at those sites. No MY24 mating survey.
enum Kind {Top, Bottom, Opening, Key, SideKey, Index};
// Where the drawn wall recedes near a web end, pitch the buried
// edge in the YZ section. Slopes are estimates from the blade itself.
constexpr double rising=.275, falling=-.08;
struct Mark {
    Kind kind;
    double x,z;
    double y;       // local seat on outer side of the stamped sheet
    double web;     // root datum for the moulded bridge or key
    double depth=10.5;
    double foreSlope=0.,aftSlope=0.;
};
// Only the roots follow the drawn trim. The clipped ends, slot depths
// and all hole centres stay on the original door coordinates. The short
// extension past each root joins the wall without breaking its face.
const std::vector<Mark> frontMarks{
    {Top,1411.,335.,892.6,898.2},{Top,1544.,336.5,898.6,903.7},
    {Top,1686.,338.5,900.1,905.9},{Top,1848.5,340.5,901.,906.5},
    {Top,2009.,344.,902.2,907.5},{Top,2175.5,348.5,903.8,908.9},
    {Top,2340.5,353.,904.3,909.5},
    {Bottom,1410.,311.,884.6,894.,7.2},{Bottom,1531.5,312.5,889.5,896.5,10.,rising,rising},
    {Bottom,1752.,315.,897.,903.,10.5,0.,rising},{Bottom,1981.5,319.,900.,905.7},
    {Bottom,2222.,325.5,903.1,909.},{Bottom,2340.5,329.,904.,910.3},
    {Opening,1472.,334.5,895.,904.},{Opening,1450.,309.5,881.,896.},
    {Opening,2248.,348.5,903.,914.},
    {SideKey,1431.,337.,893.,898.5},{Index,1911.5,341.5,900.4,906.7},
    {SideKey,2301.5,354.,903.4,909.1}
};
const std::vector<Mark> rearMarks{
    {Top,2460.,356.,904.4,911.,10.5,falling,0.},{Top,2567.,357.,904.3,909.7},
    {Top,2670.,354.5,904.6,909.6},{Top,2781.,348.5,905.2,910.5},
    {Top,2900.5,340.5,904.5,910.2},{Top,3001.,334.5,901.,906.3,10.5,rising,rising},
    {Top,3091.,329.5,895.6,901.9,9.4,rising,rising},
    {Bottom,2457.5,332.,904.5,912.1},{Bottom,2671.5,330.5,904.6,909.6},
    {Opening,2529.5,358.,904.,915.},{Opening,2584.5,333.,903.,914.},
    {Opening,3033.,332.5,895.,906.7},
    {Key,2485.,357.5,903.4,909.6},{Key,3071.,330.5,892.7,903.1}
};
bool bare(const std::string& n){
    return n=="Front door R"||n=="Front door L"||n=="Rear door R"||n=="Rear door L";
}
auto& marks(const std::string& n){return n.starts_with("Front")?frontMarks:rearMarks;}
openings::Plane plane(const Mark& m,double side){
    openings::Plane f{{m.x,side*m.y,m.z},{0.,side,0.}};
    f.u={1.,0.,0.};f.v={0.,0.,1.};return f;
}
profile::Recipe clip(const Mark& m){
    // Turned envelope of a captive push insert. The elastic arms and
    // material behaviour cannot be inferred from these views.
    profile::Recipe p;
    Poly section{{0.,-m.depth},{1.8,-m.depth},{3.92,1.9-m.depth},{3.92,2.7-m.depth},
        {3.15,3.1-m.depth},{3.15,-1.1},{4.18,-.85},{4.18,.1},
        {5.75,.15},{5.75,.92},{2.32,1.08},{2.32,2.93},
        {4.83,2.93},{4.83,4.08},{4.36,4.39},{0.,4.39}};
    for(auto& v:section)v.y+=m.y;
    p.add.push_back({profile::Feature::Turning,std::move(section),{m.x,m.z},0.,0.,36});
    return p;
}
} // namespace
void holes(const std::string& part,std::vector<openings::Hole>& list){
    if(!bare(part))return;
    double hand=part.ends_with(" R")?1.:-1.;
    for(auto& m:marks(part)){
        auto f=plane(m,hand);
        if(m.kind==Top||m.kind==Bottom)
            list.push_back({f.origin,f.normal,5.05});
        if(m.kind==Opening)
            list.push_back({f.origin,f.normal,m.x<2400.?12.4:12.15});
        if(m.kind==Key)list.push_back({f.origin,f.normal,6.1});
    }
}
void slots(const std::string& part,std::vector<openings::Slot>& list){
    if(!bare(part))return;
    double hand=part.ends_with(" R")?1.:-1.;
    for(auto& m:marks(part)){
        if(m.kind==SideKey||m.kind==Index){
            bool key=m.kind==SideKey;
            double a=key?8.4:5.4,b=key?4.25:6.1;
            list.push_back({plane(m,hand),rect(-a,-b,a,b,1.9,3),-14.,14.});
        }
    }
}
std::vector<openings::Slot> returns(const std::string& part){
    std::vector<openings::Slot> out;
    if(!part.starts_with("Front door cladding ")&&!part.starts_with("Rear door cladding "))return out;
    double s=part.ends_with(" R")?1.:-1.;
    for(auto& m:marks(part)){
        if(m.kind==Opening)continue;
        auto f=plane(m,s);
        // The broad shoes are part of the injection moulding. Their slots
        // are open at the top and retain separate mushroom heads.
        if(m.kind==Top||m.kind==Bottom){
            out.push_back({f,{{-7.78,-4.8},{-6.,-6.45},{6.,-6.45},{7.78,-4.8},
                {7.78,5.6},{3.55,5.6},{2.8,4.35},{2.8,-.52},{2.37,-1.89},
                {1.25,-2.72},{0.,-3.04},{-1.25,-2.72},{-2.37,-1.89},{-2.8,-.52},
                {-2.8,4.35},{-3.55,5.6},{-7.78,5.6}},1.32,2.58});
            for(double k:{-1.,1.}){
                double u=k*6.48;
                const double end=m.web-m.y+1.6;
                const double slope=k<0.?m.foreSlope:m.aftSlope;
                if(slope==0.){
                    out.push_back({f,rect(u-.95,-4.7,u+.95,5.1),2.1,end});
                    continue;
                }
                // Same foot, height and width. A single sloping end stays
                // inside the backing over the full web. Both mesh and CAD
                // fuse this prism directly into the unmodified outer wall.
                openings::Plane web{f.origin+u*f.u,f.u};
                web.u=f.normal;
                web.v=f.v;
                auto root=[&](double z){return P{end+.55+slope*z,z};};
                out.push_back({web,{{2.1,-4.7},root(-4.7),root(5.1),{2.1,5.1}},-.95,.95});
            }
        }else {
            // Separate locating blades and a vertical central key.
            bool vertical=m.kind==Index;
            double a=vertical?1.6:m.kind==Key?3.5:5.7,b=vertical?3.3:1.5;
            out.push_back({f,rect(-a,-b,a,b,.7,2),-6.4,m.web-m.y+1.7});
            out.push_back({f,rect(-1.1,-3.1,1.1,3.1),-4.8,m.web-m.y+1.22});
        }
    }
    return out;
}
std::vector<rockers::Piece> retainers(){
    std::vector<rockers::Piece> out;
    for(bool front:{true,false}){
        std::string title=front?"Front door":"Rear door";
        int i=0;
        for(auto& m:marks(title))if(m.kind==Top||m.kind==Bottom)
            out.push_back({title+" blade clip "+std::to_string(++i),Graphite,clip(m)});
    }
    return out;
}
} // namespace p2::blades
