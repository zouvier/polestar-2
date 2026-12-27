// Standalone p2core check of the four model interfaces. All coordinates
// in vehicle mm. No assumptions about how many screws the car uses.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/closures.hpp"
#include "p2/smartzone.hpp"
#include "p2/surface.hpp"
#include "../src/lamp_retention.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
constexpr V X{1,0,0},Z{0,0,1};
void require(bool ok,const std::string& why){
    if(!ok)throw std::runtime_error(why);
}
const Solid& part(const Model& m,const std::string& key){
    for(const auto& p:m.parts)if(p.name==key){
        auto a=classify(p);
        require(a.role=="hardware"&&a.title=="Rear lamp"+key.substr(key.size()-2)&&
                p.op==Print::Skip&&links::track(p).empty(),key+" assignment");
        return p.solid;
    }
    throw std::runtime_error("Missing "+key);
}
std::vector<double> crossings(const Solid& s,V o,V axis,double lo,double hi){
    std::vector<double> out;
    for(auto h:s.RayCast(o+lo*axis,o+hi*axis)){
        double t=lo+(hi-lo)*h.distance;
        if(out.empty()||t-out.back()>1e-6)out.push_back(t);
    }
    return out;
}
double common(const Solid& a,const Solid& b){
    auto s=a^b;
    require(s.Status()==Solid::Error::NoError,"Boolean failed");
    return s.IsEmpty()?0.:s.Volume();
}
double gap(const Solid& a,const Solid& b){
    require(common(a,b)==0,"Overlap");
    double d=a.MinGap(b,5.);
    require(d>.15,"Insufficient model relief");
    return d;
}
void verify(const Model& model,const Solid& channel,const Solid& carrier,bool upper,double sign){
    std::string tag=std::string(upper?"upper":"lower")+(sign>0?" R":" L");
    const auto& bolt=part(model,"Lamp stay screw "+tag);
    const auto& clip=part(model,"Lamp stay insert "+tag);
    V o=upper?V{4393,0,964}:V{4410,0,853},n{0,sign,0};
    auto check=[&](bool ok,const char* what){require(ok,tag+" "+what);};
    auto near=[&](double observed,double expected,const char* what){
        check(std::abs(observed-expected)<.002,what);
    };
    auto axial=[&](const Solid& s,V offset){return crossings(s,o+offset,n,599.,720.);};
    double tip=std::max(dot(high(bolt),n),dot(low(bolt),n));
    near(tip,631.94,"tip");
    check(axial(clip,{}).empty()&&axial(channel,{}).empty(),"blocked channel or sleeve");
    // At the three closed lands the clip surrounds the support. At the
    // fourth the bridge passes through the open side, clear of the shaft.
    for(auto r:{-X,Z,-Z}){
        auto head=axial(bolt,4.8*r),sleeve=axial(clip,4.8*r),wall=axial(channel,4.8*r);
        auto boss=axial(carrier,4.8*r);
        check(head.size()==2&&sleeve.size()==4&&wall.size()==2&&boss.size()>=2,"missing land");
        near(head[1],607.24,"head datum");
        near(tip-head[1],24.7,"under-head length");
        near(sleeve[0]-head[1],.28,"guide seat");
        near(wall[0]-sleeve[1],.33,"inboard lip");
        near(wall[0],613.61,"channel datum");
        near(wall[1]-wall[0],2.88,"channel wall");
        near(sleeve[2]-wall[1],.32,"outboard lip");
        near(boss[0]-sleeve[3],.29,"socket registration");
    }
    auto throat=axial(clip,4.55*X);
    check(throat.size()==2&&throat[0]<608.&&throat[1]>618.&&
          axial(channel,4.55*X).empty(),"open slot or bridge");
    auto slot=crossings(channel,o+615.*n,Z,-5.,5.);
    check(slot.size()==2,"slot edges");
    near(slot[0],-3.21,"slot bottom");near(slot[1],3.21,"slot top");
    auto key=crossings(clip,o+615.*n,X,0.,8.);
    check(key.size()==2&&key[0]>3.7&&key[1]<5.4,"web in shaft path");
    double overlap=100.;
    for(int i=0;i<48;++i){
        double angle=2.*pi*(i+.31)/48.;
        V r=X*std::cos(angle)+Z*std::sin(angle);
        auto radius=[&](const Solid& s,double y,double expected){
            auto h=crossings(s,o+y*n,r,0.,8.);
            check(!h.empty()&&std::abs(h.front()-expected)<.02,"offset or radius");
        };
        for(double y:{608.,615.,622.,631.3})radius(bolt,y,3.);
        radius(clip,610.,3.4);radius(clip,624.,3.26);radius(carrier,624.,4.41);
        auto tube=crossings(clip,o+624.*n,r,0.,8.);
        check(tube.size()==2&&std::abs(tube[1]-4.03)<.02,"insert wall");
        auto receiver=axial(clip,3.51*r),shaft=axial(bolt,2.98*r);
        check(receiver.size()==4&&shaft.size()==2,"incomplete sleeve");
        near(receiver[2],616.81,"receiver start");near(receiver[3]-tip,1.16,"end margin");
        overlap=std::min(overlap,shaft[1]-receiver[2]-.04);
    }
    check(overlap>14.55,"short reach");
    // Use a real solid for each control. The pre-existing backing web
    // below the lower lamp makes the old head plane untenable there.
    auto gauge=[&](double r,double dz){
        return Solid::Cylinder(24.7,r,r,{72}).Rotate(-90.*sign).Translate(o+607.24*n+dz*Z);
    };
    auto good=gauge(3.,0.),wide=gauge(3.5,0.),shift=gauge(3.,.45);
    for(const auto* s:{&clip,&channel}){
        check(common(good,*s)==0&&common(wide,*s)>0&&common(shift,*s)>0,"gauge control");
    }
    double clash=common(bolt.Translate(6.04*n),carrier);
    check(upper?clash==0:clash>1.,"old head control");
    if(!upper){
        auto web=axial(carrier,{});
        check(!web.empty(),"missing backing web");near(web[0],636.30,"backing web");
    }
    // Local open-slot motion only. Do not infer whole-lamp removal.
    for(const auto* s:{&bolt,&clip})
        check(!clearance::linearContact(*s,channel,25.*X).found,"aft exit");
    check(clearance::linearContact(bolt,channel,-1.*X).found,"forward obstruction");
    double body=gap(clip,carrier),edge=gap(bolt,channel),inside=gap(bolt,clip);
    gap(clip,channel);gap(bolt,carrier);
    std::cout<<tag<<" sampled overlap >= "<<overlap<<" mm, gaps (slot, insert, socket) "
             <<edge<<" "<<inside<<" "<<body<<" mm, old plane interference "
             <<clash<<" mm^3\n";
}
} // namespace

int main()try{
    Model fittings;
    pod::install(fittings);
    checkLabels(fittings);
    auto aperture=hatchAperture();
    auto lights=opticalPatches(buildSkin());
    for(double sign:{-1.,1.}){
        std::string side=sign<0.?" L":" R";
        auto sheet=[](const auto& parts,const std::string& name,int n){
            for(auto& p:parts)if(p.name==name){
                auto host=sampleBand(p.faces,n,n);
                if(name.starts_with("Outer"))host=smart::mould(name,host);
                return openings::pierce(host,name);
            }
            throw std::runtime_error("Missing "+name);
        };
        auto channel=sheet(aperture,"Tailgate channel"+side,12);
        auto carrier=sheet(lights,"Outer tail lamp carrier"+side,3);
        for(bool upper:{false,true})verify(fittings,channel,carrier,upper,sign);
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
