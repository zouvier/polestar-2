// Relative motion and seating of two estimated rear opener lights in model mm.
// The lever has no measured pivot or animation. Exercise a trial axis inside
// its leading wall without adding a mechanical claim to the viewer.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/closures.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
void require(bool ok,const std::string& why){
    if(!ok)throw std::runtime_error(why);
}
bool overlaps(const Solid& a,const Solid& b){
    auto cut=a^b;
    require(cut.Status()==Solid::Error::NoError,"Failed interference test");
    return !cut.IsEmpty();
}
std::pair<double,double> wall(const Solid& s,V a,V b){
    auto hits=s.RayCast(a,b);
    require(hits.size()==2,"Expected an entry and exit in this section");
    return {hits[0].distance*length(b-a),hits[1].distance*length(b-a)};
}

void check(const std::map<std::string,const Part*>& parts,int side){
    std::string suffix=side<0?"-l":"-r",door="rear-door"+suffix;
    auto piece=[&](std::string name)->const Part&{
        return *parts.at("door-trim-rear-door-"+name+suffix);
    };
    const auto& light=piece("release-light");
    auto assignment=classify(light),cupFrame=classify(piece("release-cup"));
    require(links::track(light)==door&&fileId(assignment.title)==door&&
            assignment.role=="cabinside"&&length(assignment.apart-cupFrame.apart)==0.&&
            length(assignment.stack-cupFrame.stack)==0.&&light.op==Print::Skip,
            "Light must stay with its own card");
    auto lamp=exchangeMesh(light);
    require(lamp.Genus()==0&&lamp.NumDegenerateTris()==0&&lamp.Decompose().size()==1,"Lamp mesh");
    auto cup=exchangeMesh(piece("release-cup"));
    auto lever=exchangeMesh(piece("release-lever"));
    V y{0.,double(side),0.},z{0.,0.,1.};
    require(light.tone&&finish(light.mat).glow==0.,"Unlit diffuser");
    auto mesh=lamp.GetMeshGL64();
    size_t bright=0;
    for(size_t i=0;i<mesh.vertProperties.size();i+=mesh.numProp){
        V v(&mesh.vertProperties[i]);
        auto tone=light.tone(v,{});
        if(tone==255){
            require(std::abs(v.y)<664.8,"Diffuser beyond front lip");
            ++bright;
        }else require(tone==10&&std::abs(v.y)>665.3,"Body across window");
    }
    require(bright>30&&bright<lamp.NumVert()/4,"Missing diffuser or shaded return");
    // Probe a finite ceiling land, the curved neck and the outboard stop.
    for(double x:{2761.,2766.6,2772.})for(double d:{667.,669.,671.}){
        V a{x,d*side,955.},b=a+25.*z;
        auto [base,top]=wall(lamp,a,b);
        auto [inside,outside]=wall(cup,a,b);
        require(inside-top>.015&&inside-top<.025&&top-base>5.0&&outside-inside>3.,"Ceiling seat");
    }
    for(double d:{679.,682.,685.}){
        V a{2759.,d*side,955.};
        auto [base,top]=wall(lamp,a,a+25.*z);
        require(top-base>4.3&&top<wall(cup,a,a+25.*z).first-.2,"Neck relief");
    }
    for(double x:{2756.,2758.,2760.})for(double h:{960.,961.,962.5}){
        V a{x,685.*side,h},b=a+14.*y;
        auto [heel,stop]=wall(lamp,a,b);
        auto [inside,outside]=wall(cup,a,b);
        require(stop-heel>4.3&&inside-stop>.14&&inside-stop<.24&&outside-inside>3.,"Heel seat");
    }
    auto separation=clearance::surfaceSeparation(lamp,cup);
    require(separation>.015&&separation<.025,"Unexpected minimum clearance");
    require(overlaps(lamp.Translate(.06*z),cup)&&overlaps(lamp.Translate(.32*y),cup),
            "Lost a cup stop");
    // Keep a test volume through the middle of the aperture. This is
    // a model obstruction check only. Human reach is unverified.
    auto gauge=cylinderY(12.5,605.,685.,2802.,950.,64);
    if(side<0)gauge=mirror(gauge);
    for(auto s:{&lamp,&lever,&cup})
        require(!overlaps(gauge,*s)&&gauge.MinGap(*s,5.)>3.,"Central passage");
    require(overlaps(gauge.Translate({-35.4,0.,8.}),lamp),"Missing obstruction control");
    // Move down and aft into the aperture. A straight path at full
    // height hits the pull. Test both directions of travel.
    V lower=V{34.,0.,-14.}-2.*y,out=-70.*y;
    for(auto name:{"release-cup","release-bezel","release-lever","release-backing",
                   "release-surround","trim-card"}){
        auto part=exchangeMesh(piece(name));
        require(!overlaps(lamp,part),name);
        auto free=[&](Solid s,V delta){
            require(!clearance::linearContact(s,part,delta).found&&
                    !clearance::linearContact(s.Translate(delta),part,-delta).found,
                    std::string("Obstructed path at ")+name);
        };
        free(lamp,lower);
        free(lamp.Translate(lower),out);
    }
    auto hit=clearance::linearContact(lamp,lever,out);
    require(hit.found&&hit.fraction>.05&&hit.fraction<.1,"Expected pull obstruction");
    // Trial rotation toward the cabin. Bound the unsampled displacement
    // by arc length using the most distant corner of the lever box.
    V pivot{2744.,649.*side,950.};
    auto [start,end]=wall(lever,pivot-30.*z,pivot+30.*z);
    require(end-start>12.,"Trial axis outside pull");
    double radius=0.;
    for(double x:{low(lever).x,high(lever).x})for(double d:{low(lever).y,high(lever).y})
        radius=std::max(radius,std::hypot(x-pivot.x,d-pivot.y));
    constexpr double step=.25;
    double least=100.;
    for(int i=0;i<=100;++i){
        auto turned=lever.Translate(-pivot).Rotate(0.,0.,-side*step*i).Translate(pivot);
        least=std::min(least,turned.MinGap(lamp,6.));
    }
    require(least-radius*deg*step*.5>3.8,"Lever travel");
    std::cout<<door<<" cup "<<separation<<" mm, trial lever lower bound "
             <<least-radius*deg*step*.5<<" mm, direct path blocked at "<<hit.fraction<<"\n";
}
}

int main()try{
    using namespace p2;
    Model cards;
    addDoorCards(cards);
    checkLabels(cards);
    std::map<std::string,const Part*> parts;
    Catalogue ids;
    int lights=0;
    for(auto& p:cards.parts){
        auto key=ids.next(p);
        if(key.find("-release-light-")!=std::string::npos)++lights;
        parts.emplace(key,&p);
    }
    require(lights==2,"Rear pair only");
    for(int side:{-1,1})check(parts,side);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
