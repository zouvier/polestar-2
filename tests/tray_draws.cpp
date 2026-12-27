// Standalone p2core test of the five formed support seats. All lengths
// are digital vehicle mm. No recipes, catalogue dimensions or kit IDs
// substitute for measuring both annular lands on the installed solids.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/front_floor.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace drawTest {
using namespace p2;
constexpr V up{0,0,1};
struct Rejected : std::runtime_error {using std::runtime_error::runtime_error;};
void expect(bool ok,const std::string& why){if(!ok)throw Rejected(why);}
bool overlaps(const Solid& a,const Solid& b){
    auto v=a^b;
    if(v.Status()!=Solid::Error::NoError)throw std::runtime_error("Failed intersection");
    return !v.IsEmpty()&&v.Volume()>0.;
}
V bearing(const Solid& bolt){
    auto p=(high(bolt)+low(bolt))*.5;
    p.z=low(bolt).z+4.1;
    return p;
}
std::vector<double> section(const Solid& s,V p,V axis=up,double d=33.){
    std::vector<double> cuts;
    for(auto h:s.RayCast(p,p+d*axis)){
        double t=h.distance*d;
        if(cuts.empty()||t-cuts.back()>1.e-5)cuts.push_back(t);
    }
    return cuts;
}
Solid turn(const Solid& s,V p,double angle){
    return s.Translate(-p).Rotate(0.,0.,angle).Translate(p);
}
struct Range {
    double lo=1.e6,hi=-1.e6;
    void add(double v){lo=std::min(lo,v);hi=std::max(hi,v);}
};
struct Result {
    Range near,far,exit;
    double rise,fall;
};
Result inspect(const Solid& wall,const Solid& keeper,const Solid& screw,V p){
    expect(!keeper.IsEmpty()&&keeper.Decompose().size()==1&&keeper.Genus()==1,"sleeve continuity");
    expect(std::abs(high(screw).z-p.z-21.5)<.001,"reach");
    expect(section(keeper,p).empty()&&section(wall,p).empty(),"open passage");
    expect(!overlaps(keeper,screw)&&keeper.MinGap(screw,1.)>.24,"shaft");
    expect(!overlaps(keeper,wall)&&keeper.MinGap(wall,1.)>.1,"installed clearance");
    Result out{};
    // Separate axial samples at three radii. A flat annulus can give a
    // small first contact at one point while leaving a large gap opposite.
    for(int i=0;i<96;++i){
        double a=2.*pi*(i+.31)/96.;
        V r{std::cos(a),std::sin(a),0.};
        for(double radius:{5.34,6.,6.68}){
            auto land=section(keeper,p+radius*r),skin=section(wall,p+radius*r);
            expect(land.size()==6&&skin.size()==2,"incomplete lands");
            expect(std::abs(skin[1]-skin[0]-4.8)<.001,"support thickness");
            out.near.add(skin[0]-land[3]);
            out.far.add(land[4]-skin[1]);
            out.exit.add(high(screw).z-p.z-skin[1]);
            expect(high(screw).z-p.z>skin[0],"tip misses support");
        }
        for(double h:{9.1,12.,20.95}){
            auto bore=section(keeper,p+h*up,r,9.);
            expect(bore.size()==2&&std::abs(bore[0]-3.26)<.012,"bore");
        }
    }
    expect(out.exit.hi<0.,"bare exit flag lost");
    for(auto range:{out.near,out.far})
        expect(range.lo>.10&&range.hi<.33,"unsupported face");
    auto stop=[&](V d){
        auto hit=clearance::linearContact(keeper,wall,d);
        expect(hit.found&&hit.fraction>.1&&hit.fraction<.23,"axial capture");
        return hit.fraction;
    };
    out.rise=stop(up);out.fall=stop(-up);
    expect(out.rise<=out.near.lo+.001&&out.fall<=out.far.lo+.001,"missed contact");
    expect(overlaps(turn(keeper,p,180.),wall),"unindexed sleeve");
    return out;
}
void controls(const Solid& wall,const Solid& keeper,const Solid& screw,V p){
    auto reject=[&](const Solid& k,const Solid& bolt,const std::string& defect){
        try{inspect(wall,k,bolt,p);}
        catch(const Rejected&){return;}
        throw std::runtime_error("Undetected "+defect);
    };
    reject(Solid(),screw,"missing sleeve");
    reject(keeper.Translate({.42,0,0}),screw,"off-axis sleeve");
    reject(keeper.Translate(.43*up),screw,"displaced shoulder");
    reject(turn(keeper,p,180.),screw,"reversed draw");
    reject(keeper,screw-box(p+23.*up,{10.,10.,6.}),"short shaft");
    auto cap=Solid::Cylinder(.4,4.,4.,{48}).Translate(p+12.*up);
    reject(keeper+cap,screw,"plugged receiver");
    // A severed neck can leave both stops in place. Confirm that the
    // detached upper return and clipped sector are otherwise useful tests.
    auto h=section(wall,p+V{5.7,.18,0});
    expect(h.size()==2,"control support");
    double mid=.5*(h[0]+h[1]);
    auto split=keeper-box(p+mid*up,{19.,19.,.38});
    expect(split.Decompose().size()==2,"severed fixture");
    reject(split,screw,"detached return");
    auto chip=keeper-box(p+V{7.,0.,mid+4.},{3.6,2.1,6.});
    expect(chip.Genus()==1&&chip.Decompose().size()==1&&
           clearance::linearContact(chip,wall,-up).found,"clipped fixture");
    reject(chip,screw,"missing sector");
}
} // namespace drawTest

int main()try{
    using namespace drawTest;
    Model m;foredeck::addFrontShields(m);checkLabels(m);
    auto find=[&](const std::string& name)->const Solid&{
        for(const auto& part:m.parts)if(part.name==name)return part.solid;
        throw std::runtime_error("Missing "+name);
    };
    const auto& wall=find("Lower radiator support");
    for(int i=1;i<=5;++i){
        auto n=std::to_string(i);
        const auto& keeper=find("Tray seat keeper "+n);
        const auto& screw=find("Tray seat screw "+n);
        V p=bearing(screw);
        auto r=inspect(wall,keeper,screw,p);
        controls(wall,keeper,screw,p);
        std::cout<<"Seat "<<i<<" near "<<r.near.lo<<".."<<r.near.hi
                 <<" far "<<r.far.lo<<".."<<r.far.hi<<" first +Z/-Z "<<r.rise<<"/"<<r.fall
                 <<" sampled bare exit "<<r.exit.lo<<".."<<r.exit.hi
                 <<" rejected, 8 defect controls passed\n";
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
