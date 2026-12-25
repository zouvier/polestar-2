#include "sash_hardware.hpp"
#include "p2/surface.hpp"

namespace p2::sash {
namespace {
using openings::Plane;
using openings::Slot;
struct Seat {
    V position;
    V out;
    double lean;
    Plane frame(bool left=false)const{
        Plane f(position,out);
        f.u=normalize(cross(f.normal,V{lean,0.,1.}));
        f.v=cross(f.u,f.normal);
        if(left){
            f.origin=mirrorY(f.origin); f.normal=mirrorY(f.normal);
            f.u=mirrorY(f.u); f.v=mirrorY(f.v);
        }
        return f;
    }
};
// Three locations per cover are visible on loose 31672580 and 31672582.
// These points and normals belong to our pressings. None is a physical
// datum. The plug, blade, latch, tab angles and engagement are hypotheses.
constexpr std::array<Seat,3> leading{{
    {{2434.,767.901,1076.},{-.055,1.,.303},.31},
    {{2468.,735.402,1184.},{-.041,1.,.349},.31},
    {{2502.,695.799,1292.},{-.025,1.,.409},.31}
}},trailing{{
    {{2576.,768.021,1076.},{.043,1.,.282},.093},
    {{2586.,734.054,1184.},{.060,1.,.341},.093},
    {{2596.,693.063,1292.},{.085,1.,.407},.093}
}};
Plane tongue(const Plane& q){
    Plane f(q.origin,q.u);
    f.u=q.normal;
    f.v=q.v;
    return f;
}
void mouldClip(profile::Recipe& p){
    // Shoulders straddle the pierced shell. Leave the two side notches
    // open and a free central passage for the moulded tab. An inward
    // tooth catches in its aperture. Its running gaps are intentional.
    p.extrude(roundCorners({{-6.4,-4.},{-6.4,-5.4},{-4.,-7.55},{4.,-7.55},
        {6.4,-5.4},{6.4,-.46},{4.57,-.46},{4.57,.46},{6.4,.46},
        {6.4,4.92},{4.1,7.55},{-4.1,7.55},{-6.4,5.},
        {-6.4,.46},{-4.57,.46},{-4.57,-.46},{-6.4,-.46}},.38,3),.98,2.38);
    p.extrude(rect(-3.90,-5.43,3.90,5.43,.94,4),-6.8,1.38);
    p.extrude(rect(-3.48,-4.90,3.48,4.90,1.14,4),-7.55,-6.36);
    for(int s:{-1,1}){
        double x=4.13*s;
        p.extrude(rect(x-1.19,-3.37,x+1.19,3.37,.63,4),-5.8,-2.08);
    }
    auto slot=[&](double x,double z,double a,double b,double start,double end){
        p.cut.push_back({profile::Feature::Extrusion,rect(x,z,a,b),{},start,end});
    };
    slot(-1.27,-4.42,1.27,4.42,-9.,-4.42);
    slot(-1.27,-4.42,1.27,4.42,-2.14,3.8);
    slot(.48,-4.42,1.27,4.42,-4.5,-2.);
    slot(-1.27,1.64,.59,4.42,-4.56,-2.01);
    slot(-1.27,-4.42,.59,-1.64,-4.56,-2.01);
}
} // namespace
std::vector<Slot> tabs(const std::string& part){
    std::vector<Slot> returns;
    if(part.find(" door B post applique ")==std::string::npos)return returns;
    for(auto& p:part.starts_with("Front")?leading:trailing){
        auto f=tongue(p.frame(part.ends_with(" L")));
        returns.push_back({f,roundCorners({{-6.38,-2.9},{-5.32,-3.96},{2.95,-3.96},{2.95,-7.3},
            {9.13,-8.34},{9.13,8.34},{2.95,7.3},{2.95,3.96},{-5.32,3.96},{-6.38,2.9}},.34,3),-.83,.83});
    }
    return returns;
}
void slots(const std::string& part,std::vector<Slot>& out){
    bool shell=part.find(" door sash outer pressing ")!=std::string::npos;
    if(!shell&&part.find(" door B post applique ")==std::string::npos)return;
    for(auto& p:part.starts_with("Front")?leading:trailing){
        auto f=p.frame(part.ends_with(" L"));
        if(shell)out.push_back({f,rect(-4.36,-5.87,4.36,5.87,1.15,4),-4.,4.});
        else out.push_back({tongue(f),rect(-4.95,-2.18,-1.63,2.18,.48,4),-1.76,1.76});
    }
}
std::vector<Hardware> hardware(){
    std::vector<Hardware> items;
    for(bool front:{true,false}){
        int n=0;
        for(auto& station:front?leading:trailing){
            auto f=station.frame();
            std::string label=front?"Front door":"Rear door";
            auto& clip=items.emplace_back(Hardware{label+" post clip "+std::to_string(++n),Paint,
                {f.u,f.normal,f.v,f.origin},{},{},{}});
            mouldClip(clip.y);
        }
    }
    return items;
}
Solid sheet(const Solid& host,const std::string& name){
    std::vector<Solid> stack{host};
    for(auto& t:tabs(name))
        stack.push_back(prism(t.loop,t.start,t.end-t.start).Transform(t.frame.matrix()));
    return openings::pierce(stack.size()==1?host:unite(stack),name);
}
void install(Model& model){
    for(const auto& p:hardware()){
        auto solid=profile::fromAxes(p.x,p.y,p.z,p.label).Transform(p.frame);
        model.both("Door hardware",p.label,p.finish,solid,Print::Skip,
                   "Post clip study. Count from trim photos, geometry and coordinates estimated");
    }
}
// Short formed reinforcements at both feet of each sash. The inner
// skirt laps the inner pressing, the upper shelf turns under the window
// channel. Fit the top and skirt to independent cross-sections of this
// model, with assembly gaps. No weld schedule is implied.
namespace {
struct Foot {
    double x,leg,waist,draw,rail,level,outer;
};
BodyPanel gusset(std::string name,const std::vector<Foot>& net){
    Patch p{name+" inside",{}},q{name+" outside",{}};
    for(size_t i=0;i<net.size();++i){
        auto [x,y,z,t,r,h,o]=net[i];
        double w=double(i)/(net.size()-1);
        double bead=ease((w-.23)/.22)*ease((.77-w)/.22);
        double toe=1.6*ease((.19-std::min(w,1.-w))/.19);
        y-=2.13;
        h-=.39;
        double reach=std::min(o-2.05,r+12.);
        // The end ramp and the central pressed rib both turn inward.
        double bend=r-2.4-1.75*bead;
        Poly wall{
            {y+t*.93,z-14.+toe},{y+.69*t,z-10.4},{y+.16*t,z-2.8},
            {y,z+.34},{y,z+2.92},{mix(y,bend,.28)-1.55*bead,z+.34*(h-z)},
            {mix(y,bend,.76)-2.*bead,z+.64*(h-z)},{bend,h-6.74},
            {bend,h-2.47},{bend+.16,h-.25},{bend+2.1,h},
            {r+2.33,h},{mix(r+2.33,reach,.72),h},{reach,h}};
        if(name=="Front door forward sash foot R"){
            // Bring the upper curve under the bonded strip at the door
            // mirror. The outer shelf continues behind the garnish.
            double draw=ease((x-1442.)/13.)*ease((1478.-x)/16.);
            double roof=r-14.39-0.43*(x-1457.);
            double newBack=mix(bend,roof,draw);
            wall[5].x+=.03*draw;
            wall[6].x-=2.65*draw;
            wall[7]={mix(bend,newBack,.61),h-5.82};
            wall[8]={newBack+.57,h-2.54};
            wall[9]={newBack-.53-2.11*draw,h-.59+2.48*draw};
            wall[10]={newBack+1.71-1.33*draw,h+1.26*draw};
            wall[11].y-=.43*draw;
        }
        auto& a=p.poles.emplace_back();
        auto& b=q.poles.emplace_back();
        for(size_t k=0;k<wall.size();++k){
            auto v=wall[k];
            auto tangent=normalize(wall[std::min(k+1,wall.size()-1)]-wall[k?k-1:0]);
            P inner=v+P{tangent.y,-tangent.x}*1.23;
            a.emplace_back(x,v.x,v.y);
            b.emplace_back(x,inner.x,inner.y);
        }
    }
    return {name,closeSheet(std::move(p),std::move(q))};
}
} // namespace
std::vector<BodyPanel> feet(bool front){
    if(front)return {
        gusset("Front door forward sash foot R",{
        {1435.00,815.53,950.52,1.39,796.24,978.95,819.38},
        {1442.00,809.79,951.38,1.17,796.63,979.20,818.93},
        {1449.00,802.74,952.13,1.24,796.98,979.45,817.92},
        {1456.00,794.89,952.78,1.35,797.26,979.69,816.54},
        {1463.00,786.60,953.36,1.42,797.53,979.93,815.03},
        {1470.00,778.19,953.89,1.67,797.74,980.17,811.59},
        {1477.00,770.20,954.38,1.89,797.93,980.41,811.55},
        {1484.00,763.04,954.83,1.86,798.08,980.65,811.68},
        {1491.00,757.00,955.25,1.76,798.21,980.89,811.80},
        }),
        gusset("Front door aft sash foot R",{
        {2400.00,783.62,991.75,2.19,801.02,1013.78,825.93},
        {2404.86,786.44,991.81,1.79,800.93,1013.99,825.83},
        {2409.71,789.44,991.84,1.38,800.84,1014.20,825.72},
        {2414.57,792.45,991.83,0.92,800.75,1014.41,825.61},
        {2419.43,795.11,991.74,0.80,800.65,1014.62,825.50},
        {2424.29,797.22,991.56,1.50,800.56,1014.83,825.38},
        {2429.14,798.80,991.18,2.26,800.46,1015.05,825.27},
        {2434.00,799.87,990.30,3.80,800.35,1015.26,825.15},
        })
    };
    return {
        gusset("Rear door forward sash foot R",{
        {2510.00,804.35,989.04,3.80,799.10,1018.90,815.63},
        {2517.50,801.68,991.64,2.67,798.90,1019.24,815.40},
        {2525.00,799.32,993.29,1.84,798.65,1019.61,815.18},
        {2532.50,796.43,994.45,1.50,798.38,1019.99,814.96},
        {2540.00,793.00,995.30,1.62,798.10,1020.37,814.73},
        {2547.50,789.24,995.97,1.86,797.78,1020.75,814.50},
        {2555.00,785.57,996.50,2.31,797.45,1021.14,814.27},
        {2562.50,782.44,996.94,2.56,797.12,1021.53,814.03},
        {2570.00,780.15,997.32,2.62,796.77,1021.92,813.80},
        }),
        gusset("Rear door aft sash foot R",{
        {3378.00,741.60,1086.35,0.80,753.37,1109.60,767.78},
        {3383.14,741.87,1088.01,0.69,752.62,1111.73,766.41},
        {3388.29,742.18,1089.40,0.78,751.87,1113.87,763.82},
        {3393.43,742.58,1090.44,1.02,751.13,1116.02,762.69},
        {3398.57,743.13,1090.98,1.59,750.38,1118.16,762.48},
        {3403.71,743.95,1090.81,2.35,749.63,1120.30,761.23},
        {3408.86,745.35,1089.56,3.66,748.88,1122.45,760.02},
        {3414.00,747.82,1086.78,3.80,748.13,1124.59,758.24},
        })
    };
}

} // namespace p2::sash
