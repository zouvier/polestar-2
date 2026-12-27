// Standalone test linked with p2core. Include the private src directory.
// These probes inspect finished solids in installed vehicle millimetres.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/closures.hpp"
#include "p2/hinges.hpp"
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
    auto check=[&](bool ok,const char* what){require(ok,door+side.back()+" "+what);};
    std::array<const Solid*,4> bodies{&plug,&keeper,&socket,&get("latch guide")};
    for(size_t i=0;i<2;++i)for(size_t j=i+1;j<bodies.size();++j)
        check(!intersects(*bodies[i],*bodies[j]),"installed overlap");
    auto bearing=[&](const Solid& a,const Solid& b){
        check(clearance::surfaceSeparation(a,b)<.001,"missing bearing");
    };
    bearing(plug,socket);bearing(plug,keeper);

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
    for(auto mate:{&socket,&plug})free(keeper,*mate,-.11*y,22.5*z);
    free(plug,socket,.12*y,-8.*x);
    check(intersects(keeper.Translate(-.53*x),socket),"keeper misses catch");
    check(intersects(keeper.Translate(.58*y),plug),"T rail not captive");
    check(intersects(plug.Translate(.52*x),socket),"no insertion stop");
    for(auto dir:{y,-y,z,-z})
        check(intersects(plug.Translate(.59*dir-4.*x),socket),"missing tongue guidance");

    V port=rear?V{3054.,0.,768.}:V{2188.,0.,757.};
    V heel=o-x*75.5+y*6.3+z*1.65;
    V along=normalize(heel-port-y*dot(heel,y));
    stations(ray(plug,heel,along,-5.,3.),{.28},"heel socket");
    std::cout<<fileId(door+side)<<" mounted, guided, keeper stop, entry and fault controls passed\n";
}
} // namespace lock_test

int main()try{
    using namespace p2;
    Model m;
    addDoorHardware(m);
    checkLabels(m);
    lock_test::require(std::count_if(m.parts.begin(),m.parts.end(),[](const Part& p){
        return p.name.find(" lock loom ")!=std::string::npos;})==8,"connector inventory");
    for(bool rear:{false,true})for(bool left:{false,true})lock_test::verify(m,rear,left);
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<"\n";
    return 1;
}
