#include "p2/entry.hpp"
#include "p2/openings.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
namespace p2::entry {
namespace {
// The upper and lower sections are distinct loose covers on the 2024
// donor. The upper triangle carries the small surround-speaker grille.
// No fixings, speaker diameters or electronics are specified.
BodyPanel lowQuarter(){
    Patch skin{"Lower C post trim R",{},false};
    Patch back{"C post return",{},true};
    struct Row{double z,from,to,inside,flare;};
    for(auto r:std::vector<Row>{{463.,3064.,3121.,605.,24.},{494,3064,3132,606,24},
          {533,3064,3166,609,27},{556,3087,3194,611,29},{622,3126,3249,612,26},
          {716,3168,3317,609,25},{784,3182,3360,608,26},{843,3195,3387,604,27},
          {941,3204,3430,596,24},{1022,3201,3453,591,21},
          {1067,3182,3471,590,20},{1080,3179,3481,590,20},{1087,3179,3482,590,20}}){
        auto& paint=skin.poles.emplace_back();
        auto& inside=back.poles.emplace_back();
        for(auto p:Poly{{0.,1.},{.012,.61},{.033,.23},{.061,.09},{.174,.021},{.34,.0},
             {.45,0.},{.507,0.},{.548,0.},{.62,0.},{.79,.024},{.91,.074},
             {.955,.15},{.986,.38},{1.,.79}}){
            double twist=ease((r.z-598.)/108.)*ease((982.-r.z)/82.)*ease((.61-p.x)/.107)*ease(p.x/.11);
            double x=mix(r.from,r.to,p.x);
            double y=r.inside+p.y*r.flare+8.1*twist-23.*ease((x-3330.)/141.);
            paint.emplace_back(x,y,r.z);
            inside.emplace_back(x+2.33*(p.x>.5?-1:1)*ease(p.y/.67),
                                y+2.74-2.4*ease(p.y/.79),r.z);
        }
    }
    return {skin.name,closeSheet(skin,back)};
}
BodyPanel highQuarter(){
    Patch skin{"Upper C post trim R",{},false};
    // The diagonal follows the inside of the hatch rebate, meeting
    // the ledge above the load shelf. The front is hooked around the
    // rear grab handle, with the webbing emerging behind the seat.
    struct Row{double z,front,tail;};
    for(auto r:std::vector<Row>{{1090,3226,3472},{1093,3222,3483},{1102,3223,3520},
              {1128,3261,3600},{1139,3282,3706},{1144,3290,3814},{1146,3292,3839},
              {1156,3294,3839},{1173,3299,3804},{1191,3295,3764},{1212,3278,3685},
              {1233,3241,3627},{1241,3195,3594},{1241.5,3134,3592},
              {1242,3110,3590},{1249,3098,3564},{1262,3098,3525},
              {1271,3099,3500},{1275,3101,3460},{1278,3104,3432}}){
        auto& row=skin.poles.emplace_back();
        for(auto p:Poly{{0.,5.4},{.008,2.8},{.016,.48},{.04,0.},{.12,0.},{.214,0.},
            {.3,0.},{.44,0.},{.55,0.},{.68,0.},{.78,0.},{.84,0.},{.9,0.},
            {.962,.0},{.986,.68},{1.,5.}}){
            double x=mix(r.front,r.tail,p.x);
            double z=r.z;
            double y=542.-.303*(z-1191.)+p.y+
                     13.*ease((3334.-x)/108.)-20.*ease((x-3570.)/210.);
            row.emplace_back(x,y,z);
        }
    }
    return {skin.name,closeSheet(skin,{0.,2.84,0.})};
}
} // namespace
std::vector<BodyPanel> rearPosts(){return {lowQuarter(),highQuarter()};}
namespace {
openings::Plane quarterPlane(){return {{3451.,542.,1191.},{0.,-1.,-.303}};}
Poly speakerWindow(double d){
    return roundCorners({{-91.-d,-52.-d},{-86.-d,22.+d},{-61.-d,51.+d},
              {32.+d,51.+d},{91.+d,-18.-d},{91.+d,-52.-d}},15.,6);
}
}
void slots(const std::string& id,std::vector<openings::Slot>& slots){
    if(!id.starts_with("Upper C post trim "))return;
    auto f=quarterPlane();
    if(id.ends_with(" L")){
        f.normal.y*=-1.;f.v.y*=-1.;f.origin.y*=-1.;
    }
    slots.push_back({f,speakerWindow(0.),-18.,18.});
}
void quarterDetails(Model& model){
    auto add=[&](std::string label,Mat m,Solid s){
        model.both("Jambs",label,m,s,Print::Skip,"Rear trim and sound outlet study from 2024 post photos. No mounting pattern");
    };
    auto f=quarterPlane();
    auto place=[&](Solid s){return s.Transform(f.matrix());};
    auto edge=roundedPlate(speakerWindow(-1.8),-4.,.32,1.5);
    auto gap=prism(speakerWindow(-6.1),-8.,12.);
    add("Quarter speaker surround",Sill,place(edge-gap));
    auto plate=roundedPlate(speakerWindow(-7.),-2.9,-.44,1.);
    std::vector<Solid> slots;
    for(int i=-14;i<=14;i++){
        double u=5.1*i;
        double low=-36.;
        double high=std::min({36.,39.-1.16*(u-24.),26.+1.48*(u+65.)});
        if(high<low+7.)continue;
        slots.push_back(prism(rect(u-1.,low,u+1.,high,.97,3),-4.,6.));
    }
    add("C post grille",Graphite,place(plate-unite(slots)));
    // A removable rim and conical diaphragm behind the slotted plate.
    auto dish=revolved({{0,-13.},{7.,-14.},{18.,-21.},{32.,-9.},
        {34.,-8.},{39.,-8.},{39.,-12.},{32.,-14.},{18.,-24.},
        {7.,-18.},{0.,-17.}},56).Rotate(90.).Translate({-14.,0.,0.});
    add("Quarter speaker cone",Seal,place(dish));
    openings::Plane support{{3151.,533.65,1261.},{0.,-1.,-.303}};
    auto button=roundedPlate(rect(-16.,-10.,16.,10.,4.),1.2,3.1,.68).Transform(support.matrix());
    add("Quarter hook cover",Seal,button);
}
} // namespace p2::entry
