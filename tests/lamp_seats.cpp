// Standalone p2core check of lamp seats and leads. All coordinates
// in vehicle mm. No assumptions about how many screws the car uses.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/closures.hpp"
#include "p2/smartzone.hpp"
#include "p2/surface.hpp"
#include "p2/wheelhouses.hpp"
#include "../src/lamp_retention.hpp"
#include "../src/body_lamp_lead.hpp"
#include "../src/lid_lamp_lead.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
constexpr V X{1,0,0},Z{0,0,1};
void require(bool ok,const std::string& why){
    if(!ok)throw std::runtime_error(why);
}
const Part& part(const Model& m,const std::string& key){
    for(const auto& p:m.parts)if(p.name==key){
        auto a=classify(p);
        require(a.role=="hardware"&&a.title=="Rear lamp"+key.substr(key.size()-2)&&
                p.op==Print::Skip&&links::track(p).empty(),key+" assignment");
        return p;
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
// Check the two shoulders against actual outlet faces, independently
// of the frame used to place the jacket. All distances are model mm.
void lead(const Model& model,const Solid& carrier,double sign){
    std::string side=sign<0.?" L":" R";
    const auto& port=part(model,"Lamp stay lead outlet"+side);
    const auto& stub=part(model,"Lamp stay lead jacket"+side);
    const auto& outlet=port.solid;
    const auto& jacket=stub.solid;
    const auto mount=classify(stub),base=classify(port);
    require(length(mount.apart-base.apart)<1.e-9&&length(mount.stack-base.stack)<1.e-9&&
            stub.basis.find("Both ends unassigned")!=std::string::npos,"Lead assignment"+side);
    V axis=normalize(V{1.,sign,0.}),across=normalize(V{-1.,sign,0.});
    V o=V{4408.,641.*sign,911.}+112.*across;
    auto axial=[&](const Solid& s,V r){return crossings(s,o+r,axis,-60.,-15.);};
    auto ends=axial(jacket,{});
    require(jacket.Decompose().size()==1&&jacket.Genus()==0&&ends.size()==2&&
            std::abs(ends[0]+51.)<.002&&std::abs(ends[1]+16.49)<.002,"Lead limits"+side);
    for(int i=0;i<56;++i){
        double t=2.*pi*(i+.37)/56.;
        V r=std::cos(t)*across+std::sin(t)*Z;
        auto land=axial(outlet,4.8*r),seat=axial(jacket,4.8*r);
        require(land.size()==2&&seat.size()==4&&std::abs(land[0]-seat[1]-.23)<.002&&
                std::abs(seat[2]-land[1]-.23)<.002,"Missing lead seat"+side);
        auto bore=crossings(outlet,o-25.*axis,r,0.,6.);
        auto core=crossings(jacket,o-25.*axis,r,0.,6.);
        require(bore.size()==1&&core.size()==1&&std::abs(bore[0]-core[0]-1.31)<.008,
                "Lead bore relief"+side);
        auto rim=crossings(outlet,o-29.75*axis,r,0.,9.);
        auto cuff=crossings(jacket,o-29.75*axis,r,0.,9.);
        require(rim.size()==2&&cuff.size()==3&&std::abs(cuff[1]-rim[1]-.4)<.013,
                "Lead cuff spacing"+side);
    }
    gap(jacket,outlet);
    require(gap(jacket,carrier)>1.,"Lead at carrier"+side);
    // Independent display sliders translate the support and lamp
    // differently. Bound the whole rectangular sweep. A 6 mm longer
    // stub would cut the pressing at just 7% assembly spacing.
    Model support;
    for(const auto& p:housing::stampings(false))if(p.name=="Rear quarter lamp support"+side)
        support.add("Wheel wells",p.name,Paint,openings::pierce(adaptiveBand(p.faces,.055),p.name));
    require(support.parts.size()==1,"Lamp support"+side);
    const auto& pan=support.parts.front();
    auto a=mount.apart-classify(pan).apart,b=mount.stack-classify(pan).stack;
    auto sweep=Solid::Hull(std::vector<Solid>{jacket,jacket.Translate(a),jacket.Translate(b),jacket.Translate(a+b)});
    require(gap(sweep,pan.solid)>2.,"Lamp support sweep"+side);
    require(common(jacket.Translate(.07*a-6.*axis),pan.solid)>1.,"Support control"+side);
    for(V offset:{.35*axis,-.35*axis,.55*across})
        require(common(jacket.Translate(offset),outlet)>0.,"Insensitive lead control"+side);
}
void lidLead(const Model& pair,const Part& sheet,const Solid& lamp,double sign){
    std::string side=sign<0.?" L":" R";
    auto it=std::find_if(pair.parts.begin(),pair.parts.end(),[&](const Part& p){
        return p.name=="Liftback upper lamp lead"+side;
    });
    require(it!=pair.parts.end(),"Missing upper lead"+side);
    const auto& s=it->solid;
    auto a=classify(*it),b=classify(sheet);
    require(a.title=="Liftback"&&a.role=="lamp"&&!a.bodyPart&&it->op==Print::Skip&&
            it->group=="Tail lamps"&&it->mat==Seal&&links::track(*it)=="liftback"&&
            length(a.apart-b.apart)<1.e-9&&length(a.stack-V{194,0,35})<1.e-9&&
            it->basis.find("Both ends unassigned")!=std::string::npos,"Upper lead assignment"+side);
    require(s.Decompose().size()==1&&s.Genus()==0&&std::abs(low(s).y*sign-(sign>0?374.:424.))<.001&&
            std::abs(high(s).y-low(s).y-50.)<.001,"Upper lead extent"+side);
    // Probe both faces at the collar, through the bend and across both bands.
    auto seat=[&](double y,double z,double depth){
        V p{0.,sign*y,z};
        auto jacket=crossings(s,p,X,4480.,4510.);
        auto skin=crossings(sheet.solid,p,X,4450.,4510.);
        auto light=crossings(lamp,p,X,4490.,4540.);
        require(jacket.size()==2&&!skin.empty()&&light.size()==2&&
                std::abs(jacket.back()-jacket.front()-depth)<.002&&
                jacket.front()-skin.back()>.30&&light.front()-jacket.back()>.20&&
                light.front()-jacket.back()<(y>410.?.35:.85),"Upper lead seat"+side);
    };
    for(double y:{415.3,418.4,422.3})for(double z:{981.,985.,989.})seat(y,z,2.52);
    seat(397.,988.4,1.9);
    seat(380.4,994.,2.32);seat(378.8,994.,1.9);seat(377.4,994.,2.32);
    // In lid coordinates the relative stack vector rotates by +0..60
    // degrees. The tangent intersection bounds the arc between the stops.
    V v=a.stack-b.stack;
    require(v.y==0.&&b.title=="Liftback"&&links::track(sheet)=="liftback","Sheet track");
    auto turn=[&](double angle){
        double c=std::cos(angle*deg),t=std::sin(angle*deg);
        return V{c*v.x+t*v.z,0.,-t*v.x+c*v.z};
    };
    auto envelope=Solid::Hull(std::vector<Solid>{s,s.Translate(v),s.Translate(turn(60.)),
                                                s.Translate(turn(30.)/std::cos(30.*deg))});
    double back=gap(s,lamp),panel=gap(envelope,sheet.solid);
    require(common(s.Translate(.5*X),lamp)>1.&&common(s.Translate(-.8*X),sheet.solid)>1.,
            "Insensitive upper lead controls"+side);
    std::cout<<"Upper lead"<<side<<" lamp gap "<<back<<" mm, sheet sweep bound "<<panel<<" mm\n";
}
void verify(const Model& model,const Solid& channel,const Solid& carrier,bool upper,double sign){
    std::string tag=std::string(upper?"upper":"lower")+(sign>0?" R":" L");
    const auto& bolt=part(model,"Lamp stay screw "+tag).solid;
    const auto& clip=part(model,"Lamp stay insert "+tag).solid;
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
    pod::addBodyLeads(fittings);
    checkLabels(fittings);
    auto aperture=hatchAperture();
    auto skin=buildSkin();
    auto lights=opticalPatches(skin);
    Model lid,pair;
    for(const auto& panel:bodyPanelPatches(skin))if(panel.name=="Liftback"){
        auto solid=adaptiveBand(panel.faces,.039);
        lid.add("Panels",panel.name,Paint,openings::finish(lid,panel.name,solid));
    }
    pod::addLidLeads(pair);
    require(lid.parts.size()==1&&pair.parts.size()==2,"Liftback parts");
    checkLabels(pair);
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
        lead(fittings,carrier,sign);
        lidLead(pair,lid.parts.front(),sheet(lights,"Liftback upper light"+side,3),sign);
        for(bool upper:{false,true})verify(fittings,channel,carrier,upper,sign);
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
