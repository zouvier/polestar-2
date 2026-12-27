// Local p2core regression for the estimated fixed gutter and moving lid.
// Vehicle millimetres, nominal digital poses only.
#include "p2/closures.hpp"
#include "p2/linkages.hpp"
#include "p2/openings.hpp"
#include "p2/surface.hpp"
#include <manifold/cross_section.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
using Section=manifold::CrossSection;
void require(bool ok,const char* why){
    if(!ok)throw std::runtime_error(why);
}
// Project each return on its own. Glazing, inner trim and the other
// side of the car cannot count as backing for an oblique corner path.
void rearCorners(const Solid& seal,const Solid& header){
    for(int hand:{-1,1}){
        auto uncovered=[&](const Solid& part,P slope,double z0,P origin,P size){
            const double u=slope.x,v=hand*slope.y;
            manifold::mat3x4 view{{1.,0.,0.},{0.,1.,0.},{u,v,1.},{-u*z0,-v*z0,0.}};
            auto area=Section::Square(size).Translate({origin.x,hand>0?origin.y:-origin.y-size.y});
            return (area-Section::NonZero(part.Transform(view).Project())).Area();
        };
        require(uncovered(seal,{0.,.5},1430.,{3316.,501.25},{5.25,1.25})<1.e-5,
                "Inner rail visible beyond rear seal foot");
        require(uncovered(header,{.35,-.35},1400.,{3459.,626.5},{1.25,2.25})<1.e-5,
                "Shelf visible beyond outer gutter");
    }
}
void gutter(){
    Skin skin;
    skin.patches=makePatches();
    Model m;
    Solid header,lid;
    for(auto& panel:bodyPanelPatches(skin)){
        if(panel.name!="Roof header"&&panel.name!="Liftback")continue;
        auto body=openings::finish(m,panel.name,adaptiveBand(panel.faces,.039));
        if(panel.name=="Roof header")header=body;
        else lid=body;
    }
    require(header.Genus()==0&&header.Decompose().size()==1,"One integral header");
    double closed=header.MinGap(lid,6.);
    require(closed>4.45&&closed<4.60,"Preserve moving reveal");
    for(int hand:{-1,1}){
        V a{3446.5625,hand*544.4375,1450.},b{a.x,a.y,1260.};
        auto hits=header.RayCast(a,b);
        require(hits.size()==2&&hits.front().position.z>1344.,"Speaker visible");
        require(header.TrimByPlane({0.,0.,1.},1370.).RayCast(a,b).empty(),"Removal control");
        for(double z:{1376.,1380.,1386.}){
            V left{3444.90625,hand*735.,z},right{left.x,-left.y,z};
            require(!header.RayCast(left,right).empty(),"Side tunnel");
        }
    }
    auto roof=lid.TrimByPlane({0.,0.,1.},1344.);
    for(auto [x,y]:Poly{{0.,0.},{-.2,0.},{.2,0.},{.35,-.35},{.35,.35},{-.35,.35},{-.35,-.35}}){
        manifold::mat3x4 map{{1.,0.,0.},{0.,1.,0.},{x,y,1.},{-1400.*x,-1400.*y,0.}};
        auto opening=Section::Square({45.,1150.}).Translate({3430.,-575.});
        for(auto p:{&header,&roof})opening-=Section::NonZero(p->Transform(map).Project());
        require(opening.Area()<1.e-5,"Plan or oblique ray reached interior");
    }
    Model glazing;
    addGlazing(glazing,skin);
    const auto& parts=glazing.parts;
    auto seal=std::find_if(parts.begin(),parts.end(),[](const Part& p){
        return p.name=="Plus panoramic glass seal";
    });
    require(seal!=parts.end(),"Missing panoramic seal");
    rearCorners(seal->solid,header);
    // Check both the centre roll and the later minimum at the outer hem.
    for(double a:{0.,10.,19.4,19.423828125,22.5,22.75,30.,40.,50.,52.5,60.}){
        auto moving=lid.Transform(links::transform("liftback",a).matrix());
        auto d=header.MinGap(moving,6.);
        require(d>2.25,"Moving clearance");
        // A displaced header clears both endpoints while crossing the lid
        // between them. An endpoint-only test must fail this challenge.
        if(a==0.||a==22.5||a==60.){
            auto challenge=header.Translate({2.6,0.,0.})^moving;
            require(challenge.Status()==Solid::Error::NoError,"Control intersection failed");
            require(a==22.5?challenge.Volume()>1.:challenge.IsEmpty(),"Insensitive pose control");
        }
        std::cout<<a<<" deg  "<<d<<" mm\n";
    }
}
}
int main()try{
    gutter();
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
