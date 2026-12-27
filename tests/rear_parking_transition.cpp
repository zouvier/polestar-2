// Model-space checks for the estimated rear parking junction. No service
// dimensions. All stations, gaps, negative offsets and bend targets in mm.
#include "../src/rear_parking_loom.hpp"
#include "p2/assembly.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace p2;
using namespace assist::rear_parking_loom;
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
int checks=0,negatives=0;
void expect(bool good,const std::string& why){
    ++checks;
    if(!good)throw std::runtime_error(why);
}
void near(double a,double b,const std::string& name,double eps=.002){
    expect(std::abs(a-b)<eps,name+" "+std::to_string(a)+" vs "+std::to_string(b));
}
double shared(const Solid& a,const Solid& b){
    auto t=a^b;
    expect(t.Status()==Solid::Error::NoError,"Intersection error");
    return t.IsEmpty()?0.:t.Volume();
}
void reject(std::string name,const Solid& a,const Solid& b){
    double v=shared(a,b);
    expect(v>.01,"Undetected "+name);
    std::cout<<"reject "<<name<<" "<<v<<" mm3\n";
    ++negatives;
}
void gap(std::string name,const Solid& a,const Solid& b,double lo,double hi){
    double d=a.MinGap(b,hi+.01);
    expect(d>lo&&d<hi&&shared(a,b)==0.,name+" clearance "+std::to_string(d));
    std::cout<<"gap "<<name<<" "<<d<<" mm\n";
}
std::vector<double> trace(const Solid& s,V origin,V axis,double lo,double hi){
    std::vector<double> hits;
    for(auto& h:s.RayCast(origin+axis*lo,origin+axis*hi))
        hits.push_back(dot(h.position-origin,axis));
    std::sort(hits.begin(),hits.end());
    hits.erase(std::unique(hits.begin(),hits.end(),[](double a,double b){
        return std::abs(a-b)<1.e-6;
    }),hits.end());
    return hits;
}
void spans(const Solid& s,V p,V axis,double lo,double hi,std::initializer_list<double> targets,
           const std::string& name,double tol=.002){
    auto hits=trace(s,p,axis,lo,hi);
    expect(hits.size()==targets.size(),"Crossings "+name+" "+std::to_string(hits.size()));
    size_t i=0;
    for(double target:targets)near(hits[i++],target,name,tol);
}
void path(const Loop& p,double required,const std::string& name){
    double lengthSum=0.,bend=1.e6;
    for(size_t i=1;i<p.size();++i){
        auto a=p[i]-p[i-1];
        lengthSum+=length(a);
        if(i+1>=p.size())continue;
        auto b=p[i+1]-p[i];
        if(length(cross(a,b))>1.e-8)
            bend=std::min(bend,length(a)*length(b)*length(a+b)/(2.*length(cross(a,b))));
    }
    std::cout<<name<<" length "<<lengthSum<<" sampled minimum bend "<<bend<<" mm\n";
    near(bend,required,name+" bend");
}
Solid host(std::vector<BodyPanel> panels,const std::string& name,double tol){
    for(auto& p:panels)if(p.name==name)
        return openings::pierce(adaptiveBand(p.faces,tol),name);
    throw std::runtime_error("Missing "+name);
}
} // namespace

int main()try{
    using namespace p2;
    using namespace p2::assist::rear_parking_loom;
    Model m;
    append(m);
    Catalogue ids;
    std::map<std::string,Solid> parts;
    checkLabels(m);
    for(auto& p:m.parts){
        auto id=ids.next(p);
        expect(parts.emplace(id,exchangeMesh(p)).second,"Repeated ID "+id);
        expect(p.op==Print::Skip&&component(p,id).at("motion_track")=="","Print or pose drift");
    }
    expect(parts.size()==15,"Local component count");
    const std::string prefix="rear-bumper-rear-parking-harness-",floor="cargo-rear-floor-loom-";
    const auto& take=parts.at(prefix+"takeoff");
    const auto& tail=parts.at(prefix+"tail");
    const auto& plug=parts.at(prefix+"tail-cap");
    const auto& cup=parts.at(floor+"socket");
    const auto& boot=parts.at(floor+"grommet");
    const auto& lead=parts.at(floor+"branch");
    const auto& clip=parts.at(floor+"edge-clip");
    const auto sheet=host(rear::wall(),"Cargo back tie panel",.053);
    const Transition t;
    const V anchor{4363.5,-605.,677.8},axis=normalize(V{693.,0.,-82.}),u=cross(axis,Y);
    const V foot{4312.59484574,-605.,559.};
    auto p=[&](double d){return anchor+d*axis;};
    path(t.tailPath(),52.,"bumper");
    path(t.floorPath(),34.,"floor");
    near(length(t.tailPath().front()-V{4510.,-439.,587.84}),0.,"tap position");
    near(length(t.tailPath().back()-p(53.1)),0.,"bumper exit");
    near(length(t.floorPath().front()-p(27.35)),0.,"floor exit");
    near(length(t.floorPath().back()-foot),0.,"open end");
    gap("takeoff-tail",take,tail,.46,.61);
    gap("tail-cap",tail,plug,.39,.52);
    gap("cap-mouth",plug,cup,.38,.42);
    gap("socket-holder",cup,boot,.38,.47);
    gap("socket-lead",cup,lead,.41,.50);
    gap("holder-lead",boot,lead,.45,.55);
    gap("holder-panel",boot,sheet,.25,.55);
    gap("clip-lead",clip,lead,.45,.55);
    gap("clip-hem",clip,sheet,.45,.55);
    gap("loom-panel",lead,sheet,6.,8.);
    // No terminal proxy. These are the hollow tongue, blind end webs,
    // offset mechanical key, engagement depth and external axial stop.
    spans(plug,p(0.)+.17*Y,axis,29.,71.,{45.6,52.55},"tail seat");
    spans(cup,p(0.)+.17*Y,axis,8.,48.,{27.9,31.7},"floor seat");
    spans(plug,p(0.)+13.1*Y,axis,30.,61.,{43.4,56.},"plug shoulder");
    spans(cup,p(0.)+13.1*Y,axis,23.,52.,{29.45,43.},"socket stop");
    spans(plug,p(37.)-5.2*Y,u,0.,16.,{5.35,8.85},"upper key");
    spans(cup,p(37.)-5.2*Y,u,0.,16.,{9.30,11.55},"key pocket");
    spans(plug,p(37.)+5.2*Y,u,0.,16.,{5.35,7.2},"tongue");
    spans(cup,p(37.)+5.2*Y,u,0.,16.,{7.65,11.55},"socket wall");
    spans(cup,p(0.)+8.4*Y,axis,7.,25.5,{9.7,12.4,22.},"retained neck");
    spans(boot,p(0.)+8.4*Y,axis,7.,25.5,{9.2,12.85,21.55},"holder shoulders");
    for(int i=0;i<48;++i){
        double a=(i+.37)*pi/24.;
        V r=Y*std::cos(a)+u*std::sin(a);
        spans(boot,p(10.75),r,0.,10.,{9.62},"annular seat",.024);
        auto wall=trace(boot,p(11.8),r,0.,110.);
        expect(wall.size()>=2&&wall[1]-wall[0]>.99,"Thin retaining lip "+std::to_string(i)+" hits "+std::to_string(wall.size()));
        spans(cup,p(16.),r,0.,6.,{4.98},"floor throat",.014);
        spans(plug,p(62.),r,0.,9.,{4.98,6.95},"tail throat",.017);
        spans(lead,p(0.),r,0.,8.,{4.52},"continuous jacket",.043);
        spans(sheet,p(0.)+r*5.4,axis,-25.,25.,{},"blocked tie opening");
    }
    // Lower return and open spring tips. Check the actual pierced
    // panel, with both cheeks outside the metal and a web below it.
    for(double y:{-609.,-605.,-601.}){
        V o{4345.,y,564.};
        auto grip=trace(clip,o,X,-13.,13.);
        auto metal=trace(sheet,o,X,-13.,13.);
        expect(grip.size()==4&&metal.size()==2&&grip[1]<metal[0]&&metal[1]<grip[2],"Lower hem capture");
        near(metal[1]-metal[0],2.25,"hem thickness",.028);
        V under=o+X*((metal[0]+metal[1])*.5);
        spans(clip,under,Z,-8.,0.,{-5.,-3.5},"return");
    }
    spans(clip,foot+9.*Z-4.1*X,Y,-4.,4.,{-3.2,3.2},"jaw opening");
    // All material must come from the former takeoff. Its blind stop
    // remains, while the side slot lets the lead withdraw diagonally.
    auto before=takeoff();
    auto excess=take-before;
    expect(excess.Status()==Solid::Error::NoError&&excess.Volume()<1.e-6,"Expanded guide");
    spans(take,t.tap+13.*Z+3.5*X,Y,-5.5,5.5,{-5.04,5.04},"open guide");
    spans(take,t.tap,Z,6.,12.,{7.2},"guide stop");
    auto released=tail.Translate(V{1.73,0.,1.13}+.46*axis);
    expect(shared(take,released)==0.,"Blocked lateral release");
    reject("uncut guide",before,released);
    for(double y:{-610.,-607.,-605.,-602.,-600.}){
        for(double z:{663.5,690.5}){
            V o{4380.,y,z};
            auto lips=trace(boot,o,X,-110.,55.);
            auto metal=trace(sheet,o,X,-110.,55.);
            expect(lips.size()==4&&metal.size()==2&&lips[1]<metal[0]&&metal[1]<lips[2],"Panel capture");
            near(metal[1]-metal[0],2.25,"sheet section",.028);
        }
    }
    for(double d:{0.,2.,5.,10.,12.,25.})
        expect(shared(plug.Translate(axis*d),cup)==0.,"keyed withdrawal");
    reject("axial overtravel",plug.Translate(-axis*.8),cup);
    reject("misclocked tongue",plug.Transform({axis*axis.x-u*u.x,-Y,axis*axis.z-u*u.z,
           anchor-axis*dot(anchor,axis)+Y*anchor.y+u*dot(anchor,u)}),cup);
    reject("side error",plug.Translate(Y*.9),cup);
    reject("socket outward",cup.Translate(axis*.95),boot);
    reject("socket inward",cup.Translate(-axis*.95),boot);
    reject("holder outward",boot.Translate(X*1.35),sheet);
    reject("holder inward",boot.Translate(-X*1.35),sheet);
    reject("lip shift",boot.Translate(Z*1.1),sheet);
    reject("jacket rub",lead.Translate(Y*1.1),boot);
    reject("clip escape",lead.Translate(-X*3.),clip);
    reject("clip forward",clip.Translate(-X*1.35),sheet);
    reject("clip up",clip.Translate(Z*.95),sheet);
    reject("clip into edge",clip.Translate(X*1.5),sheet);
    std::cout<<checks<<" checks including "<<negatives<<" deliberate faults\n";
    return 0;
}catch(std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
