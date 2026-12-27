// Focused side-station regression, independent of the construction recipe.
// All positions and clearances are model mm. Smooth overlap is not thread
// engagement. Check each hand independently, including off-axis controls.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/front_floor.hpp"
#include "p2/impact.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace traySides {
using namespace p2;
constexpr V up{0.,0.,1.},aft{1.,0.,0.};
struct Rejected:std::runtime_error{using std::runtime_error::runtime_error;};
void expect(bool ok,const std::string& what){if(!ok)throw Rejected(what);}
bool common(const Solid& a,const Solid& b){
    auto cut=a^b;
    if(cut.Status()!=Solid::Error::NoError)throw std::runtime_error("Invalid intersection result");
    return !cut.IsEmpty()&&cut.Volume()>1.e-8;
}
void clear(const Solid& a,const Solid& b,V delta){
    expect(!common(a,b)&&clearance::surfaceSeparation(a,b)>.001,"Initial overlap");
    expect(!clearance::linearContact(a,b,delta).found&&
           !clearance::linearContact(a.Translate(delta),b,-delta).found,"Extraction or return");
}
double stop(const Solid& a,const Solid& b,V dir,double lo,double hi){
    auto h=clearance::linearContact(a,b,dir);
    expect(h.found&&h.fraction>lo&&h.fraction<hi,"Stop at "+std::to_string(h.fraction)+", expected "+std::to_string(lo)+".."+std::to_string(hi));
    return h.fraction;
}
std::vector<double> cuts(const Solid& s,V p,V axis=up,double distance=30.){
    std::vector<double> hits;
    for(auto h:s.RayCast(p,p+distance*axis)){
        double t=distance*h.distance;
        if(hits.empty()||t-hits.back()>1.e-5)hits.push_back(t);
    }
    return hits;
}
struct Range {
    double lo=1.e6,hi=-1.e6;
    void add(double t){lo=std::min(lo,t);hi=std::max(hi,t);}
    bool inside(double a,double b)const{return lo>a&&hi<b&&hi>=lo;}
};
struct Station {
    V origin;
    Range head,lower,upper,barrel,radial,lap,exit,frontLap;
};
Station measure(int number,const Solid& bolt,const Solid& guide,const Solid& tray,
                const Solid& bridge,const Solid& clip){
    bool first=number<=2;
    V p=(low(bolt)+high(bolt))*.5;
    p.z=low(bolt).z+4.1;
    V nominal{first?485.:number<=4?680.:799.,(number%2?1.:-1.)*(first?503.:number<=4?461.:447.),
              first?153.25114:151.42};
    double tip=high(bolt).z-p.z;
    expect(length(p-nominal)<.002&&std::abs(tip-17.10)<.001,"Side, position or screw length");
    for(auto s:{&guide,&tray,&bridge,&clip})
        expect(cuts(*s,p).empty()&&!common(bolt,*s),"Plugged or displaced seat");
    Station r{};
    r.origin=p;
    for(int i=0;i<96;++i){
        const double a=2.*pi*(i+.273)/96.;
        V dir{std::cos(a),std::sin(a),0.};
        auto axial=[&](const Solid& s,double rad){
            auto h=cuts(s,p+dir*rad-5.*up);
            expect(h.size()==2,"Incomplete bearing land");
            return P{h[0]-5.,h[1]-5.};
        };
        auto radius=[&](const Solid& s,double h,double nominalRadius){
            auto hit=cuts(s,p+h*up,dir,12.);
            expect(!hit.empty()&&std::abs(hit[0]-nominalRadius)<.012,"Bore, stem or axis");
            return hit[0];
        };
        for(double radiusMm:{4.12,4.86,6.1}){
            auto head=axial(bolt,radiusMm),lip=axial(guide,radiusMm);
            auto panel=axial(tray,radiusMm),foot=axial(bridge,radiusMm);
            expect(std::abs(head.y)<.001&&std::abs(panel.y-panel.x-4.6)<.002,"Head or tray thickness");
            r.head.add(lip.x-head.y);
            r.lower.add(panel.x-lip.y);
            r.upper.add(foot.x-panel.y);
            auto neck=axial(guide,3.4);
            r.barrel.add(panel.y-panel.x-(neck.y-lip.y));
            if(first){
                auto cap=axial(clip,radiusMm);
                expect(cap.x-foot.y>.22&&cap.x-foot.y<.34,"Front register shoulder");
            }
        }
        radius(tray,3.,3.85);
        radius(guide,3.,3.18);
        for(double h:{6.45,7.7,8.83,10.1,12.6,14.48}){
            auto& wall=first&&h>9.?clip:bridge;
            double gap=radius(wall,h,3.08)-radius(bolt,h,2.88);
            r.radial.add(gap);
        }
        // Sample just outside the straight bore, allowing for the
        // polygon chords and bevels. Keep separated lengths distinct.
        auto passage=axial(bridge,3.09);
        auto last=first?axial(clip,3.09):passage;
        auto stem=axial(bolt,2.87),exit=axial(first?clip:bridge,3.5);
        r.lap.add(std::min(last.y,stem.y)-last.x-.05);
        r.exit.add(tip-exit.y);
        if(first)r.frontLap.add(passage.y-passage.x-.05);
    }
    expect(r.head.inside(.15,.17)&&r.lower.inside(.15,.24)&&r.upper.inside(.18,.32),"Loose or missing land");
    expect(r.radial.inside(.194,.206)&&r.barrel.inside(.28,.76),"Passage or collar bottoming");
    expect(r.exit.inside(first?1.93:2.30,first?1.97:2.34),"Tip exit");
    expect(r.lap.lo>(first?5.14:8.50)&&(!first||r.frontLap.lo>3.10),"Short straight coverage");
    return r;
}
struct Support {
    double lift,fall,along,shelf,end,registerGap;
};
Support support(int hand,const Solid& splash,const Solid& rail,const Solid& clip,const Solid& bridge){
    V out{0.,double(hand),0.};
    for(auto s:{&clip,&bridge,&splash,&rail})
        expect(!s->IsEmpty()&&s->Status()==Solid::Error::NoError&&s->Volume()>0.&&s->Decompose().size()==1,
               "Open or severed host");
    expect(clip.Genus()==1&&bridge.Genus()==3,"Passage count");
    // Two jaws around an existing wall. Check the full width, including
    // the tapered rear edge, separately from the registration barrel.
    for(double x:{446.4,448.1,450.4})for(double y:{496.,500.,505.,509.}){
        V from{x,hand*y,160.};
        auto jaw=cuts(clip,from),wall=cuts(splash,from);
        expect(jaw.size()==4&&wall.size()==2&&std::abs(wall[1]-wall[0]-4.1)<.002,"Splash capture");
        for(double d:{wall[0]-jaw[1],jaw[2]-wall[1]})expect(d>.20&&d<.57,"Jaw relief");
    }
    for(double x:{668.5,676.,688.})for(double y:{378.,384.,390.}){
        V from{x,hand*y,149.};
        auto shoe=cuts(bridge,from),seat=cuts(rail,from,up,38.);
        expect(shoe.size()==2&&seat.size()==4&&std::abs(seat[0]-shoe[1]-.26)<.002,"Rail saddle");
    }
    for(auto p:{P{540.,486.},P{595.,458.},P{650.,458.},P{673.,428.},P{725.,455.},P{775.,447.}}){
        auto web=cuts(bridge,{p.x,p.y*hand,151.});
        expect(web.size()==2&&web[1]-web[0]>2.8,"Bridge web");
    }
    clear(clip,splash,24.*aft);
    clear(bridge,rail,-176.*up);
    clear(bridge,clip,-176.*up);
    return {stop(clip,splash,up,.17,.29),stop(clip,splash,-up,.27,.42),
            stop(clip,splash,-aft,.45,.55),stop(bridge,rail,up,.25,.27),
            stop(bridge,rail,-out,.29,.31),stop(bridge,clip,aft,.26,.28)};
}
Solid rearRail(){
    for(auto& part:impact::fittings())if(part.name=="Front lower frame rear rail"){
        auto f=part.datum;
        auto raw=profile::mesh(part.section).Transform({f.u,f.normal,-f.v,f.origin});
        return openings::pierce(raw,part.name);
    }
    throw std::runtime_error("No rear rail");
}
const Solid& get(const Model& m,const std::string& name){
    for(auto& p:m.parts)if(p.name==name){
        expect(links::track(p).empty()&&p.op==Print::Skip,"Stage "+name);
        if(name.starts_with("Tray side ")){
            auto a=classify(p);
            double dz=name.starts_with("Tray side service ")?-176.:0.;
            expect(a.role=="hardware"&&a.title=="Underbody"&&length(a.apart+342.*up)<1.e-8&&
                   length(a.stack-dz*up)<1.e-8&&!a.bodyPart,"Display "+name);
        }
        return p.solid;
    }
    throw Rejected("Missing "+name);
}
template<class Fn>void reject(Fn check,const std::string& what){
    try{check();}catch(const Rejected&){return;}
    throw Rejected("Missed control "+what);
}
void run(const Model& m){
    auto rail=rearRail();
    const auto& tray=get(m,"Front service shield");
    const auto& splash=get(m,"Front splash shield");
    for(int hand:{1,-1}){
        std::string key=hand>0?"1":"2";
        const auto& clip=get(m,"Tray side keeper "+key);
        const auto& bridge=get(m,"Tray side service keeper "+key);
        auto h=support(hand,splash,rail,clip,bridge);
        std::cout<<"Clip "<<key<<" stop +Z/-Z/-X "<<h.lift<<" "<<h.fall<<" "<<h.along
                 <<", rail +Z/inboard "<<h.shelf<<" "<<h.end<<", register "<<h.registerGap<<"\n";
        auto split=bridge-Solid::Cube({2.,60.,30.}).Translate({588.,hand*458.-30.,149.});
        expect(split.Decompose().size()==2,"Severed web fixture");
        reject([&]{support(hand,splash,rail,clip,split);},"severed web");
        reject([&]{support(hand,splash,rail,clip.Translate(2.*up),bridge);},"missing jaw");
        reject([&]{support(hand,splash,rail.Translate(2.*up),clip,bridge);},"floating shelf");
        for(int n=(hand>0?1:2);n<=6;n+=2){
            auto tag=std::to_string(n);
            const auto& bolt=get(m,"Tray edge screw "+tag);
            const auto& guide=get(m,"Tray side service collar "+tag);
            auto t=measure(n,bolt,guide,tray,bridge,clip);
            V p=t.origin;
            auto gauge=[&](double r,double x){return Solid::Cylinder(18.,r,r,{72}).Translate(p+x*aft);};
            expect(!common(bridge,gauge(2.88,0.))&&common(bridge,gauge(3.2,0.))
                   &&common(bridge,gauge(2.88,.35)),"Pass and fail gauges");
            for(auto s:{&tray,&guide,&bridge,&clip})clear(bolt,*s,-25.*up);
            clear(guide,tray,-9.*up);
            stop(bolt,guide,up,.15,.17);
            stop(bridge,bolt,aft,.19,.21);
            reject([&]{measure(n,bolt,guide,tray,bridge.Translate(.4*aft),clip);},"offset bore");
            if(n<=2){
                auto flipped=guide.Translate(-p).Rotate(0.,0.,180.).Translate(p);
                expect(common(flipped,tray),"Reversed rake fixture");
                reject([&]{measure(n,bolt,flipped,tray,bridge,clip);},"reversed rake");
            }
            auto shortScrew=bolt-Solid::Cube({12.,12.,10.}).Translate(p+V{-6.,-6.,11.});
            reject([&]{measure(n,shortScrew,guide,tray,bridge,clip);},"short screw");
            auto blocked=bridge+Solid::Cylinder(1.,4.,4.,{48}).Translate(p+7.*up);
            reject([&]{measure(n,bolt,guide,tray,blocked,clip);},"plugged receiver");
            reject([&]{measure(n,bolt,guide.Translate(-.32*up),tray,bridge,clip);},"head overlap");
            std::cout<<"Side "<<tag<<" straight lower bound "<<t.lap.lo;
            if(n<=2)std::cout<<" plus separate pilot "<<t.frontLap.lo;
            std::cout<<", tip beyond "<<t.exit.lo<<", radial "<<t.radial.lo
                     <<", head "<<t.head.lo<<", lower "<<t.lower.lo<<".."<<t.lower.hi
                     <<", upper "<<t.upper.lo<<".."<<t.upper.hi<<"\n";
        }
    }
}
} // namespace traySides

int main()try{
    p2::Model m;
    p2::foredeck::addFrontShields(m);
    p2::checkLabels(m);
    traySides::run(m);
    std::cout<<"PASS six side screws, two clips and bridges, 32 rejection controls\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
