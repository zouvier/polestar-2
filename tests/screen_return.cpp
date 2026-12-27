// Standalone p2core regression for the reconstructed front screen joint.
// Vehicle mm. Glass counts as opaque. The allowances are digital only.
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <manifold/cross_section.h>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
using Section=manifold::CrossSection;

void require(bool ok,const std::string& text){
    if(!ok)throw std::runtime_error(text);
}
const Solid& find(const Model& model,const std::string& name){
    for(const auto& p:model.parts)if(p.name==name)return p.solid;
    throw std::runtime_error("Missing "+name);
}
double common(const Solid& a,const Solid& b){
    auto hit=a^b;
    require(hit.Status()==Solid::Error::NoError,"Failed intersection");
    return hit.IsEmpty()?0.:std::abs(hit.Volume());
}

void front(const Model& m){
    auto& pane=find(m,"Windscreen");
    auto& bed=find(m,"Windscreen seal");
    auto& plate=find(m,"Roof leading panel");
    require(plate.Genus()==0&&plate.Decompose().size()==1,"Split roof panel");
    require(bed.Genus()==1&&bed.Decompose().size()==1,"Broken perimeter");
    // The slits on the two sides of the bead are independent. A raked
    // view can cross the fixed covers near the corners. No credit
    // for ceramic, lining, adjacent hardware or any other cabin surface.
    for(P tilt:Poly{{0.,0.},{-.5,0.},{.5,0.},{0.,-.5},{0.,.5},
                    {-.4,-.4},{-.4,.4},{.4,-.4},{.4,.4}}){
        auto project=[&](const Solid& s){
            manifold::mat3x4 view{{1.,0.,0.},{0.,1.,0.},{tilt.x,tilt.y,1.},
                                 {-1378.*tilt.x,-1378.*tilt.y,0.}};
            return Section::NonZero(s.Transform(view).Project());
        };
        auto glass=project(pane),rubber=project(bed),metal=project(plate);
        auto area=Section::Square({155.,1190.}).Translate({1830.,-595.});
        auto left=area-glass-rubber-project(find(m,"A pillar applique L"))
                                       -project(find(m,"A pillar applique R"));
        require(left.Area()>1000.&&(left-metal).IsEmpty(),"Unbacked screen header");
        if(tilt.x==0.&&tilt.y==0.){
            // Follow the actual curved post at both hands. Stop above the
            // cowl and before the screen hands off to the lateral roof rail.
            auto margin=glass.Offset(9.)-glass;
            for(int side:{-1,1}){
                std::string hand=side<0?" L":" R";
                auto strip=Section::Square({605.,130.}).Translate({1340.,side<0?-718.:588.});
                auto reveal=(margin^strip)-project(find(m,"A pillar applique"+hand))-metal;
                require(reveal.Area()>300.&&(reveal-rubber).IsEmpty(),"Unbacked screen post"+hand);
            }
        }
    }
    for(int side:{-1,1}){
        for(P p:Poly{{1931.4375,518.9375},{1937.1875,527.8125},{1921.5625,474.1875}}){
            auto hits=plate.RayCast({p.x,side*p.y,1430.},{p.x,side*p.y,1340.});
            require(hits.size()==2&&length(hits[1].position-hits[0].position)>.9,
                    "Missing folded return");
        }
        std::string hand=side<0?" L":" R";
        auto& trim=find(m,"A pillar applique"+hand);
        auto& rail=find(m,"Rear quarter and roof rail"+hand);
        require(bed.MinGap(trim,3.)>1.54&&bed.MinGap(rail,3.)>.58,"Screen reveal"+hand);
        require(plate.MinGap(rail,6.)>4.2,"Roof edge return"+hand);
    }
    require(bed.MinGap(pane,2.)>.60&&bed.MinGap(find(m,"Windscreen frit"),2.)>.60,
            "Screen bed through glass");
    require(plate.MinGap(find(m,"Plus panoramic glass seal"),2.)>.90,"Panorama return");
    require(plate.MinGap(bed,2.)>.8&&plate.MinGap(pane,2.)>.9,"Panel through screen");
    require(common(plate,bed)<1.e-7&&common(plate,pane)<1.e-7&&common(bed,pane)<1.e-7,
            "Common material at screen");
    require(common(plate.Translate({0.,0.,3.}),pane)>1.,"Undetected raised fold");
}
} // namespace

int main()try{
    using namespace p2;
    Skin skin;
    skin.patches=makePatches();
    Model m;
    addGlazing(m,skin);
    for(auto& panel:bodyPanelPatches(skin))
        if(panel.name=="Roof leading panel"||panel.name.starts_with("Rear quarter and roof rail"))
            m.add("Panels",panel.name,Paint,adaptiveBand(panel.faces,.039));
    front(m);
    std::cout<<"Front screen, paired post returns and raised-fold control passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
