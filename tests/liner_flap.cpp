// Estimated rear liner hardware in model mm. The checks cover the local
// display geometry only. A smooth pilot supplies no retention or fit data.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/shocks.hpp"
#include "p2/surface.hpp"
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>

namespace {
using namespace p2;
using Bodies=std::map<std::string,Solid>;
void check(bool pass,const std::string& what){
    if(!pass)throw std::runtime_error(what);
}
bool shared(const Solid& a,const Solid& b){
    auto v=a^b;
    check(v.Status()==Solid::Error::NoError,"Invalid intersection");
    return !v.IsEmpty()&&v.Volume()>1.e-7;
}
void travel(Solid s,std::vector<V> legs,std::vector<Solid> fixed){
    for(auto& f:fixed)check(!shared(s,f)&&s.MinGap(f,1.)>.03,"Initial material overlap or contact");
    for(auto d:legs){
        auto end=s.Translate(d);
        for(auto& f:fixed)
            check(!clearance::linearContact(s,f,d).found&&!clearance::linearContact(end,f,-d).found,
                  "Local display path blocked");
        s=end;
    }
}
std::vector<double> section(const Solid& s,V p,V d){
    std::vector<double> v;
    for(auto h:s.RayCast(p,p+d)){
        double t=length(d)*h.distance;
        if(v.empty()||t-v.back()>.0001)v.push_back(t);
    }
    return v;
}
void station(const Bodies& m,double sign,bool forward){
    std::string side=sign>0?" R":" L",key=forward?"Rear liner forward flap ":"Rear liner aft flap ";
    auto& felt=m.at("Rear liner"+side);
    auto& flap=m.at("Rear liner access flap"+side);
    auto& tub=m.at("Rear tub inner"+side);
    auto& tower=m.at("Rear damper tower"+side);
    auto& screw=m.at(key+"screw"+side);
    auto& spacer=m.at(key+"spacer"+side);
    auto& back=m.at(key+"backing seat"+side);
    auto& face=m.at(key+"face seat"+side);
    V out{0.,sign,0.},down{0.,0.,-15.};
    V center=forward?V{3513.,0.,595.}:V{3805.,0.,566.};
    double tip=forward?546.3:554.,head=forward?568.7:582.8;
    auto c=(low(screw)+high(screw))*.5;
    check(length(c-(center+out*((tip+head+4.6)*.5)))<.001,"Installed screw moved");
    auto tube=section(tub,center+out*500.,out*60.);
    check(tube.size()==2&&tube[1]<tip-504.,"Missing solid tub witness");
    for(int i=0;i<48;i++){
        double a=(i+.27)*pi/24.;
        V radial{std::cos(a),0.,std::sin(a)},p=center+out*(tip+2.16);
        auto stem=section(screw,p,radial*3.65),pilot=section(back,p,radial*3.65);
        check(stem.size()==1&&pilot.size()==2&&std::abs(stem[0]-2.7)<.005&&
              std::abs(pilot[0]-2.96)<.005&&std::abs(pilot[1]-3.33)<.005,"Open pilot or stem gauge");
        auto land=section(back,center+out*540.+radial*3.1,out*25.);
        check(land.size()==2&&std::abs(land[0]+540.-tip+.6)<.002&&
              std::abs(land[1]+540.-tip-(forward?4.3:6.15))<.002,"Backing land");
    }
    // Sample all three feet through the actual solids, including both
    // skins. A centred hole or a bounding cylinder cannot pass this test.
    for(P q:{P{5.2,0.},P{-2.6,4.5},P{-2.6,-4.5}}){
        for(int j=0;j<12;j++){
            double a=(j+.17)*pi/6.;
            V p=center+out*540.+V{q.x+std::cos(a),0.,q.y+std::sin(a)};
            double end=0.;
            for(auto s:{&back,&felt,&spacer,&flap,&face,&screw}){
                auto t=section(*s,p,out*55.);
                check(t.size()==2&&t[1]-t[0]>.6,"Missing material under pad");
                if(end>0.)check(t[0]-end>.06&&t[0]-end<1.45,"Pad gap or stack order");
                end=t[1];
            }
        }
    }
    auto stop=[&](const Solid& moving,const Solid& fixed,V d){
        auto h=clearance::linearContact(moving,fixed,d);
        check(h.found&&h.fraction>.065&&h.fraction<.16&&
              shared(moving.Translate(d*.35),fixed),"Missing bearing stop");
    };
    stop(back,felt,out);
    stop(spacer,felt,-out);
    stop(spacer,flap,out);
    stop(face,flap,-out);
    stop(face,screw,out);
    check(shared(back.Translate({.5,0.,0.}),screw),"Off-axis negative control");
    check(!shared(back,tub)&&back.MinGap(tub,16.)>4.,"Backing interferes with tub");
    travel(screw,{out*(forward?70.:64.)},{back,felt,spacer,flap,face,tub});
    travel(face,{out*28.},{flap,spacer});
    // Independent transfers after removing the screw. Keep the flap and
    // spacer in place while the pilot clears the liner and the tower.
    travel(back,{out*(forward?-3.95:-10.6),{forward?34.:-90.,0.,0.},{0.,0.,-18.},out*58.},
           {tub,felt,tower,flap,spacer,face});
    travel(flap,{down},{back,spacer});
    // The 15 mm trial is shorter than the liner-only drop because of
    // the rear tyre envelope. Check both spacer paths with the flap down.
    auto legs=forward?std::vector<V>{{34.,0.,-13.},{0.,0.,-28.},out*38.}:
                      std::vector<V>{{-30.,-sign*1.5,0.},{-43.,0.,0.},{0.,0.,-20.},out*38.};
    travel(spacer,legs,{felt,flap.Translate(down),back,tub,tower});
    std::cout<<key<<side.back()<<" passed\n";
}
void run(){
    Model m;
    shock::addClips(m);
    Bodies bodies;
    for(auto& p:m.parts){
        auto a=classify(p);
        auto s=exchangeMesh(p);
        double sign=p.name.ends_with(" R")?1.:-1.;
        double offset=p.name.find("backing seat")!=std::string::npos?-38.:
                      p.name.find("face seat")!=std::string::npos?195.:
                      p.name.find("spacer")!=std::string::npos?74.:249.;
        check(a.title=="Rear liner"+p.name.substr(p.name.size()-2)&&a.role=="hardware"&&
              !a.bodyPart&&p.op==Print::Skip&&length(a.stack-V{0.,sign*offset,0.})<.001,"Liner grouping");
        check(s.Status()==Solid::Error::NoError&&s.NumDegenerateTris()==0&&s.Decompose().size()==1&&
              s.Genus()==(offset==249.?0:1)&&bodies.emplace(p.name,s).second,"Invalid hardware");
    }
    check(bodies.size()==16,"Expected four screws with independent spacers, backing and face seats");
    auto panel=[&](const BodyPanel& p,double dev){
        Part part{"Wheel wells",p.name,WheelWell,openings::pierce(adaptiveBand(p.faces,dev),p.name),Print::Skip,""};
        bodies.emplace(p.name,exchangeMesh(part));
    };
    for(auto& p:wheelLiners())if(p.name.starts_with("Rear liner "))panel(p,.086);
    for(auto& p:housing::stampings(false))
        if(p.name.starts_with("Rear tub inner ")||p.name.starts_with("Rear damper tower "))panel(p,.055);
    for(double s:{1.,-1.})for(bool f:{true,false})station(bodies,s,f);
}
}
int main(){
    try{run();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
