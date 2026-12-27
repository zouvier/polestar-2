// Estimated liftback foot stack. These probes concern vehicle-space solids only.
#include "gate_hardware.hpp"
#include "p2/closures.hpp"
#include "p2/linkages.hpp"
#include "p2/surface.hpp"
#include "p2/uprights.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
using std::string;
constexpr V up{0.,0.,1.};
void require(bool ok,const string& label){
    if(!ok)throw std::runtime_error("Gate foot "+label);
}
void near(double a,double b,const string& label){
    require(std::abs(a-b)<.003,label+" "+std::to_string(a));
}
bool interferes(const Solid& a,const Solid& b){
    auto joint=a^b;
    require(joint.Status()==Solid::Error::NoError,"intersection failure");
    if(joint.IsEmpty())return false;
    require(joint.Volume()>0.,"degenerate intersection");
    return true;
}
// Sample full opposed lands around a common axis, including the narrow
// side of the hexagon. A close wall by itself cannot pass this check.
bool land(const Solid& s,V centre,double bottom,double top){
    for(int i=0;i<48;i++){
        auto a=(i+.23)*pi/24.;
        auto cut=[&](double radius){
            auto p=centre+V{std::cos(a),std::sin(a),0.}*radius;
            return s.RayCast(p-65.*up,p-35.*up);
        };
        if(!cut(4.5).empty())return false;
        for(double r:{5.1,6.7}){
            auto hits=cut(r);
            if(hits.size()!=2||std::abs(hits[0].position.z-centre.z-bottom)>.003||
               std::abs(hits[1].position.z-centre.z-top)>.003)return false;
        }
    }
    return true;
}
void check(){
    Model m;
    gate::install(m);
    Solid base,arch,jamb;
    for(auto& p:posts::headers())if(p.name=="Rear roof crossmember base"){
        base=adaptiveBand(p.faces,posts::chord(p.name));
        arch=openings::pierce(base,p.name);
    }
    for(auto& p:hatchAperture())if(p.name=="Tailgate top ledge")jamb=sampleBand(p.faces,6,6);
    require(!arch.IsEmpty()&&!jamb.IsEmpty()&&arch.Decompose().size()==1&&arch.Genus()==2,
            "both pierced saddles must belong to one arch");
    require(!interferes(arch,jamb)&&arch.MinGap(jamb,4.)>1.,"clearance over jamb");
    for(int h:{-1,1}){
        auto part=[&](const string& label)->const Solid&{
            for(auto& p:m.parts)if(p.name=="Gate hinge "+label+(h<0?" L":" R"))return p.solid;
            throw std::runtime_error("Missing "+label);
        };
        const auto &fork=part("fork"),&post=part("support"),&screw=part("foot screw"),
                   &nut=part("foot nut"),&leaf=part("upper leaf");
        V axis{3460.,h*341.,1387.};
        require(land(fork,axis,-48.82,-43.2)&&land(arch,axis,-51.06,-49.06)&&
                land(post,axis,-53.5,-51.3)&&land(nut,axis,-60.4,-54.02),"opposed faces");
        auto core=screw.RayCast(axis-64.*up,axis-34.*up);
        require(core.size()==2,"continuous screw");
        near(core.front().position.z-axis.z,-61.55,"tip");
        near(core.back().position.z-axis.z,-36.06,"head");
        for(auto s:{&post,&fork}){
            require(!interferes(arch,*s),"pad intersection");
            near(arch.MinGap(*s,1.),.24,"face clearance");
        }
        for(auto s:std::array<const Solid*,4>{&post,&fork,&nut,&arch})
            require(!interferes(*s,screw),"blocked shank");
        near(arch.MinGap(screw,1.),.659,"shank clearance");
        near(fork.MinGap(screw,1.),.48,"head clearance");
        near(post.MinGap(nut,1.),.52,"keeper clearance");
        require(post.MinGap(jamb,1.)>.1&&post.MinGap(jamb,1.)<.9,"retain toe");
        // Dropping the new feature preserves the old toe clearance but
        // loses the through seat. A skewed hole or a raised foot binds.
        require(!land(base,axis,-51.06,-49.06)&&!land(jamb,axis,-51.06,-49.06),"no-seat control");
        require(interferes(arch,screw.Translate({0.,1.*h,0.}))&&
                interferes(arch,post.Translate(.4*up))&&
                interferes(arch,fork.Translate(-.4*up)),"displacement controls");
        for(double a:{0.,15.,22.5,30.,45.,60.}){
            auto q=leaf.Transform(links::transform("liftback",a).matrix());
            require(arch.MinGap(q,3.)>2.&&post.MinGap(q,3.)>2.,"moving hinge");
        }
        std::cout<<(h<0?"Left":"Right")<<" arch and hinge stack pass\n";
    }
}
}
int main()try{
    check();
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
