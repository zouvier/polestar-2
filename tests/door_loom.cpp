// Standalone test linked with p2core. Include the private src directory.
// These probes inspect finished solids in installed vehicle millimetres.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/closures.hpp"
#include "p2/hinges.hpp"
#include "../src/window_lift.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace lock_test {
using namespace p2;
void require(bool ok,const std::string& msg){if(!ok)throw std::runtime_error(msg);}
bool intersects(const Solid& a,const Solid& b){
    Solid s=a^b;
    require(s.Status()==Solid::Error::NoError,"Invalid intersection");
    return !s.IsEmpty()&&std::abs(s.Volume())>1.e-6;
}
std::vector<double> ray(const Solid& s,V p,V axis,double a,double b){
    std::vector<double> heights;
    for(auto h:s.RayCast(p+a*axis,p+b*axis)){
        double v=a+(b-a)*h.distance;
        if(heights.empty()||v-heights.back()>.001)heights.push_back(v);
    }
    return heights;
}
void stations(const std::vector<double>& found,std::initializer_list<double> expected,
              const std::string& what,double tol=.002){
    require(found.size()==expected.size(),what+" surface count");
    size_t i=0;
    for(auto d:expected){
        require(std::abs(found[i]-d)<tol,what+" at "+std::to_string(d)+" found "+std::to_string(found[i]));
        ++i;
    }
}
void verify(const Model& model,bool rear,bool left){
    std::string door=rear?"Rear door ":"Front door ",side=left?" L":" R";
    auto get=[&](std::string label)->const Solid&{
        auto name=door+label+side;
        for(const auto& p:model.parts)if(p.name==name){
            require(classify(p).role=="hardware"&&p.op==Print::Skip&&
                links::track(p)==fileId(door+side)&&p.solid.Decompose().size()==1,name+" assignment or shell");
            return p.solid;
        }
        throw std::runtime_error("Missing "+name);
    };
    auto f=posts::catchFrame(rear);
    if(left)for(int i=0;i<4;i++)f[i]=mirrorY(f[i]);
    auto x=f[0],y=f[1],z=f[2],o=f[3];
    auto& socket=get("latch socket");
    auto& plug=get("lock loom plug");
    auto& keeper=get("lock loom keeper");
    auto& lead=get("lock loom lead");
    auto& clip=get("lock loom feed clip");
    auto& ring=get(rear?"lift cable grommet 3":"lift cable grommet 4");
    auto check=[&](bool ok,const char* what){require(ok,door+side.back()+" "+what);};
    std::array<const Solid*,7> bodies{&plug,&keeper,&lead,&clip,&socket,&ring,&get("latch guide")};
    for(size_t i=0;i<4;++i)for(size_t j=i+1;j<bodies.size();++j)
        check(!intersects(*bodies[i],*bodies[j]),"installed overlap");
    auto bearing=[&](const Solid& a,const Solid& b){
        check(clearance::surfaceSeparation(a,b)<.001,"missing bearing");
    };
    bearing(plug,socket);bearing(plug,keeper);bearing(lead,plug);
    bearing(lead,clip);bearing(clip,ring);

    // The inner rib in the positive drawing is removed by the final
    // negative extrusion. A probe through its nominal centre must see
    // the same blind end as a probe either side of it.
    for(double u:{3.7,5.44,8.9}){
        stations(ray(socket,o+y*u,x,-71.,-54.),{-61.70,-55.70},"blind depth");
        stations(ray(plug,o+y*u,x,-69.,-61.),{-62.02},"plug tip");
    }
    stations(ray(socket,o+x*(-67.),y,-1.,16.),{1.,2.48,10.12,11.6},"mouth");
    stations(ray(socket,o+x*(-67.)+y*6.,z,-16.,19.),{-12.2,-10.75,14.05,15.5},"sides");
    stations(ray(plug,o+x*(-67.),y,-1.,16.),{2.48,9.84},"tongue");
    stations(ray(plug,o+x*(-67.)+y*6.,z,-16.,19.),{-10.47,13.77},"tongue sides");
    stations(ray(plug,o+y*1.6,x,-69.,-67.),{-68.64},"shoulder");
    stations(ray(socket,o+y*1.6,x,-69.,-67.),{-68.4},"mouth plane");
    stations(ray(socket,o+12.4*y-2.*z,x,-70.,-57.),{-66.4,-61.58},"catch");
    stations(ray(keeper,o+12.4*y-2.*z,x,-67.,-59.),{-61.31,-60.41},"hook");
    auto free=[&](const Solid& a,const Solid& b,V bias,V delta){
        auto start=a.Translate(bias);
        check(!intersects(start,b)&&!clearance::linearContact(start,b,delta).found&&
              !clearance::linearContact(start.Translate(delta),b,-delta).found,"blocked approach");
    };
    // Take up play away from the intended bearing for a two-way path.
    for(auto mate:{&socket,&plug,&lead,&clip})free(keeper,*mate,-.11*y,22.5*z);
    free(plug,socket,.12*y,-8.*x);
    free(lead,clip,.12*y,-8.*x);
    free(clip,ring,.10*y,14.*y);
    check(intersects(keeper.Translate(-.53*x),socket),"keeper misses catch");
    check(intersects(keeper.Translate(.58*y),plug),"T rail not captive");
    check(intersects(plug.Translate(.52*x),socket),"no insertion stop");
    for(auto dir:{y,-y,z,-z})
        check(intersects(plug.Translate(.59*dir-4.*x),socket),"missing tongue guidance");

    V port=rear?V{3054.,0.,768.}:V{2188.,0.,757.};
    V heel=o-x*75.5+y*6.3+z*1.65;
    V along=normalize(heel-port-y*dot(heel,y)),across=normalize(cross(along,y));
    auto r=rear?16.2:19.8;
    for(int j=0;j<24;++j){
        double a=(j+.31)*pi/12.;
        V d=std::cos(a)*along+std::sin(a)*across;
        auto hole=ray(ring,port+733.*y,d,0.,25.);
        auto rim=ray(ring,port+738.*y,d,0.,25.);
        check(hole.size()==2&&rim.size()==2&&std::abs(hole.front()-r)<.02&&
              std::abs(rim.front()-r-1.35)<.02,"wrong carrier aperture");
    }
    // Test the actual end of the moulded sleeve in the grommet, its
    // outer bearing and the exposed entry at the other end of the boot.
    V end=heel-(rear?57.:48.)*along;
    double land=rear?770.55:756.15;
    stations(ray(clip,port+733.*y,along,-9.,9.),{-2.3,2.3},"end width");
    stations(ray(clip,port+733.*y,across,-9.,9.),{-3.1,3.1},"end height");
    stations(ray(clip,port,y,724.,742.),{731.5},"unassigned end");
    stations(ray(clip,port-(r+2.2)*along,y,741.,747.),{743.1,745.22},"outer shoulder");
    stations(ray(ring,port-(r+2.2)*along,y,742.,747.),{743.1},"bearing plane");
    end-=dot(end,y)*y;
    stations(ray(clip,end,y,land-1.,land+1.),{land},"sleeve mouth");
    stations(ray(lead,end,y,land-1.,land+1.),{land},"jacket seat");
    stations(ray(lead,end+(land+.24)*y,along,-6.,6.),{-2.3,2.3},"jacket width");
    stations(ray(lead,end+(land+.24)*y,across,-6.,6.),{-3.1,3.1},"jacket height");
    if(rear)stations(ray(lead,heel,along,-5.,3.),{0.},"heel");
    else{
        // Entry through the inboard wall. The heel remains blind on the
        // socket side. Probe the throat, both grip lands and the jacket.
        auto centre=heel-2.65*along;
        stations(ray(lead,centre,y,-5.5,1.),{-3.10},"front plug entry");
        stations(ray(plug,centre,y,-9.,4.),{2.57},"front pocket");
        stations(ray(plug,centre-4.8*y,along,-4.,4.),{-3.58,2.55},"clocked opening");
        stations(ray(lead,centre-3.3*y,along,-4.,4.),{-2.3,2.3},"clocked jacket");
        stations(ray(lead,centre-3.3*y,across,-5.,5.),{-3.1,3.1},"front jacket thickness");
        for(auto dir:{along,-along,across,-across})
            check(intersects(lead.Translate(.40*dir),plug),"lost throat guidance");
        check(intersects(lead.Translate(.38*y),plug),"missing landing");
    }
    stations(ray(plug,heel,along,-5.,3.),{.28},"heel socket");
    for(auto d:{along,-along,across,-across})
        check(intersects(clip.Translate(.75*d),ring),"lost skirt guidance");
    check(intersects(lead.Translate(-.43*y),clip),"missing cuff");
    check(intersects(clip.Translate(-.44*y),ring),"unsupported flange");
    check(intersects(lead.Translate(.64*along),plug),"missing pocket floor");
    check(clearance::surfaceSeparation(lead.Translate(.6*y),clip)>.55,"false bearing control");
    std::cout<<fileId(door+side)<<" plug, keeper, lead, boot, bearing and release controls passed\n";
}
// Mixed display regression. The glass is a child of the door, but the
// viewer adds assembly and component offsets in the vehicle frame.
void movingGuide(const Model& m,const std::string& side){
    auto part=[&](std::string label)->const Part&{
        for(auto& p:m.parts)if(p.name=="Front door "+label+side)return p;
        throw std::runtime_error("Missing front guide witness "+label);
    };
    auto& lead=part("lock loom lead");
    auto& bush=part("trailing lift carriage glass bush");
    auto a=classify(lead),b=classify(bush);
    require(a.title==b.title&&length(a.apart-b.apart)<1.e-8,"lost common spacing");
    auto door=links::track(lead),window=links::track(bush);
    require(links::channels().at(window).parent==door,"wrong lift parent");
    for(auto sample:{V{67.,28.,.89},V{67.,31.,.99},V{67.,28.,1.}}){
        links::Settings pose{{door,sample.x},{window,sample.y}};
        auto jacket=lead.solid.Transform(links::resolve(door,pose).matrix()).Translate(a.stack*sample.z);
        auto ring=bush.solid.Transform(links::resolve(window,pose).matrix()).Translate(b.stack*sample.z);
        require(!intersects(jacket,ring)&&clearance::surfaceSeparation(jacket,ring)>.05,
                "front lock lead crosses moving bush"+side);
    }
}
} // namespace lock_test

int main()try{
    using namespace p2;
    Model m;
    addDoorHardware(m);
    for(auto& p:lift::fittings())if(p.label.ends_with("lift cable grommet 4")||
                                    p.label.ends_with("lift cable grommet 3")||
                                    p.label=="Front door trailing lift carriage glass bush")
        m.both("Window lifts",p.label,p.finish,profile::fromAxes(p.x,p.y,p.z,p.label).Transform(p.frame));
    checkLabels(m);
    lock_test::require(std::count_if(m.parts.begin(),m.parts.end(),[](const Part& p){
        return p.name.find(" lock loom plug ")!=std::string::npos||
               p.name.find(" lock loom keeper ")!=std::string::npos;})==8,"connector inventory");
    lock_test::require(std::count_if(m.parts.begin(),m.parts.end(),[](const Part& p){
        return p.name.find(" lock loom ")!=std::string::npos;})==16,"branch inventory");
    for(bool rear:{false,true})for(bool left:{false,true})lock_test::verify(m,rear,left);
    for(auto side:{" L"," R"})lock_test::movingGuide(m,side);
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<"\n";
    return 1;
}
