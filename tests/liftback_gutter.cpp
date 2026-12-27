// Local p2core regression for the estimated fixed gutter and moving lid.
// Vehicle millimetres, nominal digital poses only.
#include "p2/assembly.hpp"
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
        // Back each rear side opening with the fixed header itself.
        // Oblique image coordinates are in mm at vehicle Z = 1400.
        auto backed=[&](P slope,P origin,P size){
            require(uncovered(header,slope,1400.,origin,size)<1.e-5,
                    "Open path through rear header return");
            auto shoulder=header.TrimByPlane({0.,0.,1.},1372.);
            require(uncovered(shoulder,slope,1400.,origin,size)>.8*size.x*size.y,
                    "Return removal did not reveal the opening");
        };
        backed({.15,-.25},{3417.25,615.5},{2.,3.});
        backed({.15,-.35},{3482.,628.75},{2.,1.75});
        backed({-.10,-.35},{3440.5,625.},{1.,.75});
        backed({-.50,-.30},{3554.5,630.5},{2.,1.});
    }
}
// Bare glass and folded lid move with this section. The forward part of
// the joint still has the painted inner pressing immediately beneath it.
void checkRearSeal(const Part& bead,const Solid& glass,const Solid& lid){
    const auto& seal=bead.solid;
    require(seal.Genus()==1&&seal.Decompose().size()==1,"One continuous backlight seal");
    require(seal.MinGap(glass,1.)>.25,"Backlight edge clearance");
    require(seal.MinGap(lid,3.)>1.4,"Backlight foot to folded sheet");
    // Early in the exploded view, an over-wide foot can catch the lid
    // even if it clears the closed position and moves with the hatch.
    auto lift=classify(bead).stack-classify({"Panels","Liftback",Paint,{},Print::Skip,{}}).stack;
    for(double t:{.01,.0125,.015,.0175,.02})
        require(seal.Translate(t*lift).MinGap(lid,1.)>.01,"Return catches lifting edge");
    for(int hand:{-1,1}){
        auto vertical=[&](double x,double y){
            return seal.RayCast({x,hand*y,1400.},{x,hand*y,1050.});
        };
        require(vertical(3800.,599.25).empty()&&vertical(3940.,610.15).empty(),
                "Painted inner pressing obscured");
        auto nose=vertical(4050.,622.4);
        require(!nose.empty()&&nose.front().position.z>1172.,"Exterior bead displaced");
        auto foot=[&](double x,double y,double z){
            auto hits=vertical(x,y);
            require(hits.size()==2&&std::abs(hits.front().position.z-z)<1.&&
                    hits.front().position.z-hits.back().position.z>1.4,
                    "Open or thin backlight return");
        };
        foot(3940.,613.85,1203.);
        foot(4050.,620.75,1159.);
        foot(4050.,624.3,1159.);
        foot(4090.,628.3,1143.);
        V line{4050.,hand*624.3,1175.},slope{.5,hand*.04,-1.};
        auto angled=seal.RayCast(line-20.*slope,line+55.*slope);
        require(angled.size()==2&&length(angled[0].position-angled[1].position)>1.4,
                "Oblique backlight path");
        // Remove the lower web. A positive result then means another
        // portion of the seal has accidentally covered the witness.
        const V a{4050.,hand*624.3,1190.},b{4050.,hand*624.3,1135.};
        require(seal.TrimByPlane({0.,0.,1.},1164.).RayCast(a,b).empty(),
                "Insensitive backlight removal control");
    }
}
// Estimated deck shape on the moving sheet. Check the centre and both
// shoulders between the glass and the rear fold, away from the returns.
void checkDeck(const Solid& lid){
    for(double y:{-360.,-180.,0.,180.,360.}){
        double z[21];
        for(int i=0;i<=20;++i){
            double x=4300.+10.*i;
            auto hits=lid.RayCast({x,y,1180.},{x,y,1070.});
            require(hits.size()==2,"Missing deck wall");
            z[i]=hits[0].position.z;
            double wall=z[i]-hits[1].position.z;
            // The draw turns towards the back beyond the broad crown.
            // A vertical cut there is no longer the nominal sheet gauge.
            require(wall>0.8&&wall<1.22,"Deck return depth");
            if(x<=4440.)require(std::abs(wall-1.18)<.03,"Deck wall depth");
        }
        // Preserve a shallow dip and a progressive turn into the lip.
        double sag=.5*(z[0]+z[20])-z[10];
        require(sag>4.2&&sag<5.6,"Liftback deck bow");
        for(int i=1;i<20;++i){
            double bend=z[i-1]-2.*z[i]+z[i+1];
            require(bend>0.&&bend<.35,"Liftback deck turn");
        }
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
    checkDeck(lid);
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
    auto findRear=[&](const std::string& name)->const Part&{
        for(const auto& part:parts)if(part.name==name)return part;
        throw std::runtime_error("Missing backlight component");
    };
    checkRearSeal(findRear("Heated rear glass seal"),findRear("Heated rear glass").solid,lid);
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
