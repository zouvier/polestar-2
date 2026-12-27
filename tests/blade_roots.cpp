// Standalone p2core regression for the two ribs on each blade shoe.
// A partly detached web can leave the whole moulding a single solid.
// These are model sections only. No strength or physical fit is inferred.
#include "p2/closures.hpp"
#include "p2/door_blades.hpp"
#include "p2/surface.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
void require(bool yes,const std::string& what){
    if(!yes)throw std::runtime_error(what);
}
struct Count {
    int blades=0,ribs=0,rays=0,openRibs=0,openRays=0;
};
void check(const BodyPanel& panel,Count& n){
    bool front=panel.name.starts_with("Front");
    std::string door=std::string(front?"Front":"Rear")+" door "+panel.name.back();
    auto backing=sampleBand(panel.faces,4,4);
    auto blade=rockers::mould(backing,panel.name);
    require(blade.Decompose().size()==1&&blade.Genus()==(front?13:9),panel.name+" topology");
    std::vector<openings::Hole> holes;
    blades::holes(door,holes);
    int number=0;
    for(auto& h:holes)if(h.radius==5.05){
        ++number;
        auto cut=[&](const Solid& shape,double x,double z){
            V p=h.origin+V{x,0.,z};
            return shape.RayCast(p-h.axis*2.,p+h.axis*20.);
        };
        for(double side:{-1.,1.}){
            // Read the lip independently of the web at this mount.
            auto lip=cut(blade,4.10*side,.04);
            require(lip.size()==4,door+" shoe profile");
            double entry=dot(lip.front().position,h.axis);
            int open=0;
            for(int i=0;i<19;++i)for(int j=0;j<98;++j){
                double x=side*(5.58+.10*i),z=-4.65+.10*j;
                auto wall=cut(backing,x,z),full=cut(blade,x,z);
                require(wall.size()==2&&!full.empty(),door+" missing wall");
                require(std::abs(dot(full.front().position,h.axis)-entry)<1.e-6,door+" rib start");
                require(length(full.back().position-wall.back().position)<1.e-6,door+" exposed tip");
                open+=full.size()!=2;
                ++n.rays;
            }
            if(open)std::cerr<<door<<" "<<number<<(side<0.?" fore ":" aft ")<<open<<" open sections\n";
            n.openRibs+=open!=0;
            n.openRays+=open;
            ++n.ribs;
        }
    }
    require(number==(front?13:9),door+" station count");
    ++n.blades;
}
} // namespace
int main()try{
    Count n;
    for(auto& p:p2::claddingPatches(p2::buildSkin()))
        if(p.name.find(" door cladding ")!=std::string::npos)check(p,n);
    std::cout<<n.blades<<" blades, "<<n.ribs<<" webs, "<<n.rays<<" sections, "
             <<n.openRibs<<" incomplete webs, "<<n.openRays<<" open sections.\n";
    require(n.blades==4&&n.ribs==88&&n.rays==163856,"missing coverage");
    require(!n.openRibs,"interrupted blade support");
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
