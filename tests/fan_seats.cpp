// Standalone p2core regression. All dimensions are digital study values
// in millimetres. The stationary shroud, frame and four screws remain separate.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/cooling.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
constexpr V aft{1.,0.,0.};
void require(bool ok,const std::string& what){
    if(!ok)throw std::runtime_error(what);
}
double volume(Solid s){
    require(s.Status()==Solid::Error::NoError,"Failed Boolean operation");
    return s.IsEmpty()?0.:std::abs(s.Volume());
}
const Part& find(const Model& m,const std::string& name){
    for(const auto& part:m.parts)if(part.name==name){
        require(part.op==Print::Skip&&links::track(part).empty()&&
                classify(part).title=="Cooling module",name+" assembly changed");
        return part;
    }
    throw std::runtime_error("Missing "+name);
}
void joint(const Model& m,const Part& shroud,const Part& frame,V o){
    auto name=std::string("Fan tab screw ")+(o.z<400.?"lower":"upper")+(o.y<0.?" L":" R");
    const auto& fastener=find(m,name);
    const auto& screw=fastener.solid;
    const auto& tab=shroud.solid;
    const auto& rail=frame.solid;
    auto check=[&](bool ok,const char* why){require(ok,name+" / "+why);};
    // Local depth is measured forwards from the rear tab face.
    auto gauge=[&](double r,double start,double stop,double dy=0.){
        return Solid::Cylinder(stop-start,r,r,{96}).Rotate(0,-90.)
                    .Translate(o-start*aft+V{0.,dy,0.});
    };
    auto ring=[&](double a,double b,double inner,double outer){
        return gauge(outer,a,b)-gauge(inner,a-.1,b+.1);
    };
    auto axial=[&](const Solid& s,double r,V dir){
        std::vector<double> hits;
        for(auto h:s.RayCast(o+7.*aft+r*dir,o-26.*aft+r*dir)){
            double depth=33.*h.distance-7.;
            if(hits.empty()||depth-hits.back()>1.e-6)hits.push_back(depth);
        }
        return hits;
    };
    auto radial=[&](const Solid& s,double depth,V dir){
        V v=o-depth*aft;
        auto h=s.RayCast(v,v+8.*dir);
        check(!h.empty(),"missing radial wall");
        return 8.*h.front().distance;
    };
    auto close=[](double a,double b){return std::abs(a-b)<.0001;};
    auto blind=axial(rail,0.,{});
    check(blind.size()==1&&close(blind[0],24.5),"blind pocket floor");
    check(axial(tab,0.,{}).empty(),"tab obstruction");
    check(close(o.x-low(screw).x,22.)&&close(high(screw).x-o.x,5.9),"head or tip");
    check(volume(screw^tab)<1.e-7&&volume(screw^rail)<1.e-7,"screw intersects solid");
    // Check a full annulus of material on each side, including the rounded
    // outboard edge. A few axial rays alone would miss an unsupported arc.
    check(volume(ring(-1.3,0.,4.,6.25)-screw)<1.e-7,"incomplete flange");
    check(volume(ring(0.,10.,4.,6.25)-tab)<1.e-7,"thin or incomplete tab");
    check(volume(ring(10.,24.5,3.85,6.25)-rail)<1.e-7,"broken receiver wall");
    check(volume(gauge(5.95,24.5,26.5)-rail)<1.e-7,"open floor");
    check(volume(gauge(3.91,-.1,10.1)^tab)<1.e-7,"tab aperture");
    check(volume(gauge(3.235,9.9,24.09)^rail)<1.e-7,"receiver aperture");
    check(volume(gauge(3.3,10.,22.)^rail)>.1,"oversize control");
    check(volume(gauge(3.,10.,22.,.45)^rail)>.1,"offset control");
    check(volume(gauge(3.,-.1,10.1,1.15)^tab)>.1,"offset tab control");
    for(int k=0;k<60;k++){
        double a=2.*pi*(k+.31)/60.;
        V d{0.,std::cos(a),std::sin(a)};
        auto flange=axial(screw,5.,d),wall=axial(tab,5.,d),land=axial(rail,5.,d);
        check(flange.size()==2&&wall.size()==2&&land.size()==1&&
              close(flange[1],0.)&&close(wall[0],0.)&&close(wall[1],10.)&&
              close(land[0],10.),"bearing planes");
        for(double t:{.05,5.,9.95}){
            double r=radial(tab,t,d);
            check(r>=3.924&&r<=3.951,"tab axis or radius");
        }
        for(double t:{10.56,17.,24.09})
            check(std::abs(radial(rail,t,d)-3.25)<.005,"receiver axis or radius");
        for(double t:{.41,10.,21.39})
            check(std::abs(radial(screw,t,d)-3.)<.005,"stem axis or radius");
    }
    // Spacing first withdraws the stem by 27 mm. The independent linear
    // within stroke can only increase that clearance before the turn.
    auto motion=classify(fastener);
    check(motion.role=="accessory"&&!motion.bodyPart&&
          length(motion.apart-V{-289.,0.,-458.})<1.e-8,"screw assignment");
    auto row=component(fastener,fileId(fastener.group+" "+fastener.name));
    double side=o.y<0.?-1.:1.;
    auto& path=row.at("spread_path_mm");
    check(path.at("rate")==Json{100.,0.}&&path.at("knots")==Json::array({
        {0.,0.,0.,0.},{6.,27.,0.,0.},{38.,-12.,160.*side,140.},{100.,25.,160.*side,64.}
    }),"withdrawal, rail detour or shield offset changed");
    auto withdrawal=[&](const Part& host,double expected){
        auto seat=classify(host);
        check(length(motion.apart-seat.apart)<1.e-8,"different linear spacing");
        V travel=motion.stack-seat.stack;
        for(double within:{.01,.04,1.})
            check(volume(screw.Translate(within*travel)^host.solid)<1.e-7,"display interference");
        check(length(travel-expected*aft)<1.e-8,"off-axis or incorrect withdrawal");
        // Lift off the intentional bearing contact by 5 micrometres.
        auto loose=screw.Translate(.005*aft);
        check(volume(loose^host.solid)<1.e-7&&
              !clearance::linearContact(loose,host.solid,travel+(27.-.005)*aft).found,"axial withdrawal");
        auto& knots=path.at("knots");
        auto offset=[&](size_t i){
            auto& k=knots[i];
            return V{k[1],k[2],k[3]};
        };
        for(size_t i=1;i<knots.size();++i){
            V start=offset(i);
            auto atKnot=screw.Translate(start);
            check(volume(atKnot^host.solid)<1.e-7&&
                  !clearance::linearContact(atKnot,host.solid,travel).found,
                  "within stroke at spacing knot");
            if(i+1<knots.size())for(double within:{0.,1.}){
                auto from=atKnot.Translate(within*travel);
                check(!clearance::linearContact(from,host.solid,offset(i+1)-start).found,
                      "spacing leg after axial release");
            }
        }
    };
    withdrawal(frame,129.);
    withdrawal(shroud,25.);
    std::cout<<name<<" bearing planes, blind floor, gauges and display withdrawal passed\n";
}
} // namespace

int main()try{
    Model m;
    cooling::add(m);
    checkLabels(m);
    const auto& rail=find(m,"Front Heat exchanger frame");
    const auto& tab=find(m,"Twin fan shroud");
    const auto& core=find(m,"Front Heat exchanger core").solid;
    require(volume(tab.solid^rail.solid)<1.e-7,"Shroud embedded in frame");
    V separation=classify(tab).stack-classify(rail).stack;
    auto released=tab.solid.Translate(.005*aft);
    require(length(separation-104.*aft)<1.e-8&&volume(released^rail.solid)<1.e-7&&
            !clearance::linearContact(released,rail.solid,separation-.005*aft).found,
            "Shroud withdrawal through frame");
    // The unchanged corners set the original 0.698 mm minimum.
    double gap=rail.solid.MinGap(core,4.),overlap=volume(rail.solid^core);
    std::cout<<"Frame to core gap "<<gap<<" overlap "<<overlap<<"\n";
    require(overlap<1.e-7&&gap>.69,"Core encroachment");
    for(double y:{-360.,360.})for(double z:{305.,544.})joint(m,tab,rail,{302.,y,z});
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
