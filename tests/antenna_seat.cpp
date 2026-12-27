// Focused p2core regression for the estimated painted fin and perimeter tape.
// All values are vehicle mm. This is a nominal digital seat check only.
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <manifold/cross_section.h>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
using Section=manifold::CrossSection;
void require(bool ok,const char* why){
    if(!ok)throw std::runtime_error(why);
}
Solid substrate(){
    Skin skin;
    skin.patches=makePatches();
    for(const auto& panel:bodyPanelPatches(skin))
        if(panel.name=="Roof header")return adaptiveBand(panel.faces,.039);
    throw std::runtime_error("Missing header");
}
Section band(const Solid& roof,double x0,double x1){
    Poly a,b;
    for(int i=0;i<=360;++i){
        double x=mix(x0,x1,i/360.);
        auto hits=roof.RayCast({x,.001,1500.},{x,.001,1390.});
        require(!hits.empty(),"Lost antenna seat");
        double z=hits.front().position.z;
        a.emplace_back(x,z-.3);
        b.emplace_back(x,z+4.3);
    }
    a.insert(a.end(),b.rbegin(),b.rend());
    return Section(a);
}
Section side(const Solid& q){return Section::NonZero(q.Rotate(-90.).Project());}
void seat(){
    auto roof=substrate();
    const auto pair=aerialPatches();
    require(pair.size()==2&&pair[0].name=="Roof antenna"&&pair[1].name=="Roof antenna gasket","Fin pair");
    auto cap=sampleBand(pair[0].faces,6,6),ring=sampleBand(pair[1].faces,6,6);
    require(cap.Genus()==0&&ring.Genus()==1&&ring.Decompose().size()==1,"Expected one open tape loop");
    require(std::abs(high(cap).z-1473.)<.001,"Fin height");
    double lower=ring.MinGap(roof,.1),upper=ring.MinGap(cap,.5);
    require(lower>.001&&lower<.012&&upper>.05&&upper<.18,"Tape seat separation");
    require(cap.MinGap(roof,4.)>2.4,"Painted toe through header");
    for(int hand:{-1,1}){
        for(double z:{1428.75,1431.5}){
            auto hits=ring.RayCast({3353.75,hand*60.,z},{3353.75,-hand*60.,z});
            require(hits.size()==4,"Expected tape on each side");
        }
        for(auto [x,y]:Poly{{3325.,27.},{3353.75,31.},{3380.,32.},{3410.,31.}}){
            V a{x,hand*y,1490.},b{x,hand*y,1390.};
            auto foot=ring.RayCast(a,b),top=cap.RayCast(a,b),land=roof.RayCast(a,b);
            require(foot.size()==2&&top.size()==2&&land.size()>=2,"Incomplete seating stack");
            double d=foot.back().position.z-land.front().position.z;
            double c=top.back().position.z-foot.front().position.z;
            require(d>0.&&d<.04&&c>0.&&c<.35,"Gasket not between shoulder and header");
        }
    }
    auto opening=band(roof,3290.,3449.)-side(roof);
    auto capSide=side(cap),ringSide=side(ring);
    require((opening-capSide-ringSide).IsEmpty(),"Through path under cover");
    // Positive numerical separation can leave hairlines at the pointed ends.
    require((band(roof,3274.001,3452.599)-side(roof)-capSide-ringSide).Area()<.06,
            "Opening at ends");
    require((opening-capSide).Area()>400.,"Removal control");
    require((opening-capSide.Translate({0.,.05})-ringSide.Translate({0.,.05})).Area()>2.,"Lift control");
    require((ring.Translate({0.,0.,-.025})^roof).Volume()>1.,"Substrate control");
    require((cap.Translate({0.,0.,-.2})^ring).Volume()>1.,"Shoulder control");
    std::cout<<"Fin digital seat, roof and cap minima "<<lower<<" / "<<upper<<" mm\n";
}
}
int main()try{
    seat();
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
