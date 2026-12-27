// Standalone p2core test. The tray frame is independent of the part recipes.
// Vehicle mm, nominal rigid model only. No fastening or thread specification.
#include "../src/console.hpp"
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace socket_test {
using namespace p2;
const double c=std::cos(38.5*deg),s=std::sin(38.5*deg);
const V u{-c,0.,-s},v{0.,-1.,0.},w{-s,0.,c};
const V tray=V{1864.,0.,792.}+45.03*u+8.695*w;
void need(bool ok,const std::string& what){
    if(!ok)throw std::runtime_error(what);
}
bool near(double a,double b){return std::abs(a-b)<.001;}
const Solid& fixed(const Model& model,const std::string& name){
    for(auto& p:model.parts)if(p.name==name){
        need(p.group=="Centre console"&&p.op==Print::Skip&&links::track(p).empty(),name+" assignment");
        return p.solid;
    }
    throw std::runtime_error("Missing "+name);
}
std::vector<double> cuts(const Solid& part,V origin,V axis,double a,double b){
    std::vector<double> out;
    for(auto h:part.RayCast(origin+a*axis,origin+b*axis)){
        double d=mix(a,b,h.distance);
        if(out.empty()||d-out.back()>1.e-5)out.push_back(d);
    }
    return out;
}
double overlap(const Solid& a,const Solid& b){
    auto common=a^b;
    need(common.Status()==Solid::Error::NoError,"Bad intersection");
    return common.IsEmpty()?0.:common.Volume();
}
void clear(const Solid& a,const Solid& b,const std::string& label){
    need(a.MinGap(b,2.)>.001&&overlap(a,b)==0.,label);
}
void aperture(const Model& m,bool inner){
    std::string side=inner?"inner":"outer",track="usb-"+side;
    V axis=tray+27.5*u+(inner?-36.:-58.)*v;
    for(double d:{-3.,0.,3.}){
        auto depths=[&](const std::string& name){
            return cuts(fixed(m,name),axis+d*v,w,-22.,12.);
        };
        for(auto label:{"Charging mat","Charging shelf support","Front socket carrier"})
            need(depths(label).empty(),side+" mouth blocked by "+label);
        for(auto label:{"Charging socket rim ","Charging socket trim "})
            need(depths(label+side).empty(),side+" mouth obstructed");
        auto contact=depths("Charging contact "+side),body=depths("Charging socket "+side);
        need(contact.size()==2&&near(contact.back(),-4.65)&&
             body.size()==2&&near(body.back(),-15.7),side+" tongue or port base");
    }
    // Same rectangular sightline as the tray visibility study. It stops
    // above the contact and makes no assumption about a mating plug.
    auto gauge=box({0.,0.,14.4},{5.4,10.2,35.}).Transform({u,v,w,axis});
    int moving=0;
    for(auto& part:m.parts){
        if(part.name!="Charging cover "+side){
            need(overlap(gauge,part.solid)==0.,side+" access blocked by "+part.name);
            continue;
        }
        ++moving;
        need(links::track(part)==track&&links::channels().at(track).maximum==104.&&
             overlap(gauge,part.solid)>100.,side+" closed control");
        for(int angle=0;angle<=104;++angle){
            auto lid=part.solid.Transform(links::transform(track,angle).matrix());
            if(angle>=90)need(lid.MinGap(gauge,50.)>10.,side+" raised control");
            for(auto label:{"Front socket housing","Front socket backing strip",
                            "Front socket housing screw inner","Front socket housing screw outer"})
                need(lid.MinGap(fixed(m,label),30.)>16.,side+" sweep into "+label);
        }
    }
    need(moving==1,side+" lid count");
}
void seat(const Model& m,bool inner){
    std::string side=inner?"inner":"outer";
    auto check=[&](bool ok,std::string why){need(ok,side+" "+why);};
    auto& shell=fixed(m,"Front socket housing");
    auto& strip=fixed(m,"Front socket backing strip");
    auto& screw=fixed(m,"Front socket housing screw "+side);
    const V o=tray+20.*u+(inner?-37.:-56.)*v;
    auto axial=[&](const Solid& p,V r){return cuts(p,o+r,w,-48.,-30.);};
    check(shell.Genus()==3&&strip.Genus()==0&&screw.Genus()==0,"unexpected passage");
    clear(screw,shell,"underhead");
    clear(screw,strip,"shank");
    auto tip=axial(screw,{}),cap=axial(strip,{});
    check(axial(shell,{}).empty()&&tip.size()==2&&cap.size()==2,"centre line");
    check(near(tip.front(),-42.63)&&near(tip.back(),-34.58),"recess or tip");
    check(near(cap.front()-tip.back(),.52)&&near(cap.back()-cap.front(),1.4),"blind end");
    double reserve=1.,reach=10.;
    for(int i=0;i<48;++i){
        double a=(i+.37)*2.*pi/48.;
        const V ray=std::cos(a)*u+std::sin(a)*v;
        for(double r:{1.49,1.95,2.46}){
            auto head=axial(screw,r*ray),wall=axial(shell,r*ray),land=axial(strip,r*ray);
            check(head.size()==2&&wall.size()==2&&land.size()==2,"incomplete bearing annulus");
            check(near(head.back(),-42.02)&&near(wall.front()-head.back(),.02)&&
                  near(wall.back()-wall.front(),1.4)&&near(land.front()-wall.back(),.02),
                  "head, floor or foot");
            check(near(tip.back()-head.back(),7.44),"screw length");
            reach=std::min(reach,tip.back()-land.front()-.24); // omit lead-in
        }
        auto end=axial(strip,.98*ray);
        check(end.size()==2&&near(end[0],cap[0])&&near(end[1],cap[1]),"partial cap");
        auto lead=axial(strip,1.22*ray);
        check(lead.size()==2&&lead[0]>-40.365&&lead[0]<-40.359,"entry chamfer");
        for(double z:{-41.35,-40.31,-39.27,-38.,-36.,-34.65}){
            auto radial=[&](const Solid& p){return cuts(p,o+z*w,ray,0.,4.);};
            bool floor=z<-40.6;
            auto pin=radial(screw),receiver=radial(floor?shell:strip);
            check(pin.size()==1&&!receiver.empty(),"no shaft or receiving wall");
            double d=receiver[0]-pin[0];
            check(pin[0]>.995&&pin[0]<1.001&&
                (floor?(d>.362&&d<.376):(d>.195&&d<.206)),"radial reserve");
            if(!floor){
                check(receiver.size()==1||receiver[1]-receiver[0]>1.34,"thin barrel");
                reserve=std::min(reserve,d);
            }
        }
        // Translate in the actual inclined plane. Exercise both limits of
        // the display separation, then force sideways contact at each seat.
        if(i%6==0){
            for(double dw:{-.01,.01}){
                auto moved=screw.Translate(.12*ray+dw*w);
                clear(moved,strip,"offset into strip");
                clear(moved,shell,"offset into floor");
            }
            check(overlap(screw.Translate(.26*ray),strip)>.01&&
                  overlap(screw.Translate(.43*ray),shell)>.01,"offset controls");
        }
    }
    check(near(reach,5.76),"short straight reach");
    auto rod=[&](double r,double z){
        return Solid::Cylinder(z+42.5,r,r,{72}).Transform({u,v,w,o-42.5*w});
    };
    clear(rod(1.12,-34.58),strip,"obstructed path");
    check(overlap(rod(1.26,-34.58),strip)>.1&&overlap(rod(1.,-33.91),strip)>.1,
          "width and bottom controls");
    auto stop=clearance::linearContact(screw,shell,.20*w);
    check(stop.found&&near(.20*stop.fraction,.02)&&overlap(screw.Translate(.08*w),shell)>.5,
          "missing head stop");
    for(auto* p:{&shell,&strip,&fixed(m,"Front socket rear ferrule"),&fixed(m,"Front socket rear terminal")})
        check(!clearance::linearContact(screw,*p,-12.*w).found,"backside access");
    std::cout<<side<<" straight reach "<<reach<<", minimum sampled radial gap "<<reserve
             <<", tip margin "<<cap[0]-tip[1]<<", head travel "<<.20*stop.fraction<<" mm\n";
}
void run(){
    Model m;
    tunnel::add(m);
    checkLabels(m);
    auto& strip=fixed(m,"Front socket backing strip");
    auto& shell=fixed(m,"Front socket housing");
    clear(strip,shell,"strip against housing");
    for(double station:{-51.,-46.5,-42.}){
        V centre=tray+20.*u+station*v;
        auto rib=cuts(strip,centre,w,-41.,-30.);
        auto foot=cuts(strip,centre+2.*u,w,-41.,-30.);
        need(rib.size()==2&&foot.size()==2&&near(rib[0],foot[0])&&
             near(foot[1]-foot[0],1.4)&&near(rib[1]-foot[1],2.4),"strip web");
    }
    auto stop=clearance::linearContact(strip,shell,-.20*w);
    need(stop.found&&near(.20*stop.fraction,.02)&&overlap(strip.Translate(-.08*w),shell)>4.,
         "missing internal bearing");
    need(!clearance::linearContact(strip,shell,20.2*w).found,"strip cannot clear loose case");
    for(auto& p:m.parts){
        if(p.name.starts_with("Front socket "))
            need(component(p,fileId(p.group+" "+p.name)).at("fit_verified")==false,p.name+" fit flag");
        if(p.name.starts_with("Loom ")||p.name.starts_with("Charging ")||
           p.name.starts_with("Front socket rear ")||p.name=="Front socket carrier")
            clear(strip,p.solid,"strip intersects "+p.name);
    }
    seat(m,false);
    seat(m,true);
    aperture(m,false);
    aperture(m,true);
    std::cout<<"Both mouths open at 90 through 104 degrees. Closed controls passed.\n";
}
} // namespace socket_test

int main()try{
    socket_test::run();
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
