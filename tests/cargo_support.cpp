// Cargo bearing faces in the reconstruction. No physical load or fastening data.
#include "p2/assembly.hpp"
#include "p2/floor.hpp"
#include "p2/linkages.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;

void need(bool condition,const std::string& where){
    if(!condition)throw std::runtime_error(where);
}

const Part& find(const Model& model,const std::string& id){
    for(const auto& p:model.parts)if(fileId(p.group+" "+p.name)==id)return p;
    throw std::runtime_error("Missing "+id);
}

double overlap(const Solid& a,const Solid& b){
    auto hit=a^b;
    need(hit.Status()==Solid::Error::NoError,"Failed cargo intersection");
    return hit.IsEmpty()?0.:std::abs(hit.Volume());
}

void checkSide(const Model& model,int hand){
    std::string side=hand>0?"r":"l";
    const auto& part=find(model,"cargo-load-floor-support-"+side);
    auto rail=exchangeMesh(part);
    need(links::track(part).empty()&&part.op==Print::Skip&&classify(part).role=="interior",
         "Support assignment "+side);
    need(rail.Decompose().size()==1&&rail.Genus()==5&&rail.NumDegenerateTris()==0&&
         low(rail).y*hand>400.&&high(rail).y*hand>400.,"Support shell "+side);
    // Probe each bearing from both faces and move the rail in both directions.
    auto bearing=[&](const std::string& id,double z,double dz,double y,const std::vector<double>& xs){
        const auto& target=find(model,id).solid;
        need(overlap(rail,target)==0.&&overlap(rail.Translate({0.,0.,dz}),target)>100.,id);
        need(rail.Translate({0.,0.,-dz}).MinGap(target,1.)>.24,"Opening "+id);
        for(double x:xs)for(double dy:{-2.,2.}){
            V a{x,hand*(y+dy),z},d{0.,0.,dz};
            auto first=rail.RayCast(a+d,a-d),second=target.RayCast(a-d,a+d);
            need(first.size()==1&&second.size()==1&&length(first[0].position-a)<1.e-6&&
                 length(second[0].position-a)<1.e-6,"Bearing "+id);
        }
    };
    bearing("cargo-load-floor",635.,.25,457.,{3447.,3701.,3888.,4211.});
    bearing("cargo-side-pocket-shelf-"+side,635.,.25,483.,{3447.,3701.,3888.,4211.});
    bearing("aperture-supports-cargo-side-flange-"+side,558.5,-.25,505.,{3885.});
    const auto& flange=find(model,"aperture-supports-cargo-side-flange-"+side).solid;
    const auto& pan=find(model,"aperture-supports-cargo-floor-pan").solid;
    auto mount=[&](const std::string& label){
        const auto& item=find(model,"cargo-"+label+"-"+side);
        auto s=exchangeMesh(item);
        need(item.op==Print::Skip&&classify(item).role=="interior"&&links::track(item).empty()&&
             s.Decompose().size()==1&&s.NumDegenerateTris()==0,label+" assignment "+side);
        return s;
    };
    auto front=mount("front-floor-rail-clip"),rear=mount("rear-floor-rail-clip");
    V out{0.,double(hand),0.},aft{1.,0.,0.},up{0.,0.,1.};
    for(bool last:{false,true}){
        const auto& clip=last?rear:front;
        // The pan and flange remain uncut. The seam takes both lateral
        // offsets, the two ends stop opposite translations along the sill.
        need(overlap(clip,flange)<1.e-6&&overlap(clip,pan)<1.e-6&&
             overlap(rail,clip)<1.e-6&&overlap(clip.Translate(-.25*up),flange)>10.&&
             overlap(rail.Translate(-.25*up),clip)>100.,"Shoe and clip "+side);
        need(overlap(clip.Translate(.5*up),flange)>1.&&overlap(clip.Translate(.5*out),flange)>1.&&
             overlap(clip.Translate(-.5*out),pan)>1.&&
             overlap(clip.Translate((last?-.5:.5)*aft),flange)>1.,"Edge stops "+side);
        // Opposed faces at both extremes of the board strips. These
        // stations detect loss of the front or aft bearing on either hand.
        for(double x:last?std::vector<double>{4303.,4350.}:std::vector<double>{3404.,3460.})
            for(double y:{453.,491.}){
                V a{x,y*hand,574.};
                auto upper=rail.RayCast(a-up,a+up),lower=clip.RayCast(a+up,a-up);
                need(upper.size()==1&&lower.size()==1&&length(upper[0].position-a)<1.e-6&&
                     length(lower[0].position-a)<1.e-6,"End bearing "+side);
            }
    }
    // Horizontal return seat below the end screw.
    auto pad=box({4380.,505.*hand,597.},{6.,8.,1.});
    need(overlap(pad,rail)>23.9&&overlap(pad,rear)>23.9,"End return "+side);
    struct Seat {std::string name;V origin;bool last;};
    for(auto seat:std::vector<Seat>{{"inner",{3442.,hand*452.,582.},false},
            {"outer",{3422.,hand*485.5,582.},false},{"end",{4375.,hand*506.,607.},true}}){
        auto screw=mount(seat.name+"-floor-rail-screw");
        auto& clip=seat.last?rear:front;
        auto dir=seat.last?aft:-up;
        auto pass=Solid::Cylinder(seat.last?9.:8.,3.,3.,{36});
        pass=(seat.last?pass.Rotate(0.,90.,0.):pass.Rotate(180.,0.,0.)).Translate(seat.origin);
        need(pass.MinGap(rail,.5)>.37&&overlap(screw,rail)<1.e-6&&
             overlap(screw,clip)<1.e-6&&screw.MinGap(clip,.2)>.08,"Paired passage "+seat.name+side);
        auto draw=Solid::Cylinder(26.99,5.61,5.61,{48}).Translate({0.,0.,-27.});
        draw=(seat.last?draw.Rotate(0.,90.,0.):draw.Rotate(180.,0.,0.)).Translate(seat.origin);
        need(overlap(draw,rail)<1.e-6&&overlap(draw,clip)<1.e-6,"Head path "+seat.name+side);
        // Force an axial pull without unwinding, then advance the head
        // through its land. Both must displace material in the model.
        need(overlap(screw.Translate(-.5*dir),clip)>.1&&overlap(screw.Translate(.25*dir),rail)>5.&&
             overlap(screw.Translate(.65*out),rail)>.1,"Seat and thread "+seat.name+side);
    }
    auto reserve=box({4110.,493.*hand,589.},{258.,192.,44.});
    need(rail.MinGap(reserve,8.)>6.99&&overlap(rail,box({4110.,493.*hand,591.},{258.,192.,56.}))>100.,
         "Underfloor packaging gauge "+side);
    const auto& tub=find(model,"cargo-lower-tub").solid;
    const auto& liner=find(model,"cargo-side-liner-"+side).solid;
    need(rail.MinGap(tub,2.)>.9&&overlap(rail.Translate({0.,0.,-1.5}),tub)>100.,"Tub "+side);
    need(rail.MinGap(liner,5.)>2.9&&overlap(rail.Translate({0.,hand*5.,0.}),liner)>100.,"Liner "+side);
    need(rail.MinGap(find(model,"cargo-threshold").solid,10.)>7.9,"Threshold "+side);
}
}

int main() try{
    p2::Model model;
    p2::addCabinLiners(model);
    p2::cabin::addDeck(model);
    for(int hand:{-1,1})checkSide(model,hand);
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
