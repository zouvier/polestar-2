// Estimated seats in the fixed bumper, independent of the liftback handle.
#include "../src/plate_light.hpp"
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/openings.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
using std::string;
const auto frame=openings::reversing();
void require(bool pass,const string& why){
    if(!pass)throw std::runtime_error(why);
}
double overlap(const Solid& a,const Solid& b){
    auto q=a^b;
    require(q.Status()==Solid::Error::NoError,"Intersection failed");
    return q.IsEmpty()?0.:q.Volume();
}
void passage(const Solid& part,const Solid& peer,V d){
    auto start=part.Translate(d);
    require(overlap(part,peer)<1.e-7&&overlap(start,peer)<1.e-7&&
            !clearance::linearContact(part,peer,d).found&&
            !clearance::linearContact(start,peer,-d).found,"Blocked display translation");
}
void site(const std::map<string,Solid>& parts,const Solid& window,string suffix,double u){
    auto& body=parts.at("cassette");
    auto& screw=parts.at("screw-"+suffix);
    auto& seat=parts.at("bridge-"+suffix);
    auto axis=frame.normal;
    auto head=clearance::linearContact(screw,body,-axis);
    require(head.found&&std::abs(head.fraction-.03)<.001&&
            overlap(screw.Translate(-.1*axis),body)>2.,"Counterbore stop");
    // Smooth pilot, open back, and solid material around the shank.
    auto core=[&](double r){
        return Solid::Cylinder(7.2,r,r,{64}).Translate({u,0.,-10.9}).Transform(frame.matrix());
    };
    auto wall=core(5.4)-core(3.25);
    require(overlap(core(3.15),seat)<1.e-7&&
            std::abs(overlap(wall,seat)-wall.Volume())<1.e-6,
            "Pilot or continuous boss wall");
    require(overlap(screw.Translate(.45*frame.u),seat)>1.,"Missing pilot stop");
    auto back=[&](const Solid& q,double radius){
        auto p=frame.at({u+radius,.2},0.);
        auto hit=q.RayCast(p-20.*axis,p+9.*axis);
        require(!hit.empty(),"Missing tip or pilot end");
        return dot(hit.front().position-p,axis);
    };
    require(std::abs(back(seat,4.)-back(screw,.2)-1.15)<.001,"Projection");
    // Compare both outlines with the real opening profile. All angles
    // of the turn and the surrounding parts need separate scene checks.
    double centre=u<0.?-89.:u>100.?152.:91.;
    auto rotate=[&](V d){
        return dot(d,frame.u)*frame.v-dot(d,frame.v)*frame.u+dot(d,axis)*axis;
    };
    auto turned=seat.Translate(-frame.at({u,0.},0.)).Transform({
        rotate({1.,0.,0.}),rotate({0.,1.,0.}),rotate({0.,0.,1.}),frame.at({centre,0.},0.)});
    require(overlap(seat,window)<seat.Volume()-10.&&
            std::abs(overlap(turned,window)-turned.Volume())<1.e-6,"Through-window orientation");
    passage(screw,body,21.*axis);
    passage(screw,seat,21.*axis);
    passage(seat,screw,-18.*axis);
    passage(seat,body,-18.*axis);
    passage(body,seat,26.*axis);
    // Independent samples on the two opposing window rims. Rounded
    // references in reversing coordinates from the valance section.
    for(double v:{-14.85,14.85}){
        auto p=frame.at({u,v},0.);
        auto inner=seat.RayCast(p,p-12.*axis),outer=body.RayCast(p-5.*axis,p+9.*axis);
        require(inner.size()==2&&outer.size()>=2,"Opposed lands");
        double back=u>100.?(v>0.?-.837:-4.563):(v>0.?-.632:-4.463);
        double front=u>100.?(v>0.?.347:-3.075):(v>0.?.533:-2.988);
        require(std::abs(dot(inner.front().position-p,axis)-back+.035)<.01&&
                std::abs(dot(outer.front().position-p,axis)-front-.30)<.01,"Window register");
    }
}
} // namespace
int main()try{
    Model m;plateLight::addPlate(m);checkLabels(m);Catalogue ids;
    std::map<string,Solid> parts;
    const string prefix="rear-bumper-plate-light-";
    for(auto& p:m.parts){
        auto id=ids.next(p);
        if(!id.starts_with(prefix))continue;
        auto c=classify(p);
        require(c.title=="Rear bumper"&&c.role=="insert"&&p.op==Print::Skip&&
                links::track(p).empty()&&length(c.stack-V{280.,0.,0.})<1.e-7&&
                length(c.apart-V{693.,0.,-82.})<1.e-7,"Plate light assignment");
        parts.emplace(id.substr(prefix.size()),exchangeMesh(p));
    }
    Solid window;
    for(auto& slot:openings::slots("Lower rear valance"))
        if(length(slot.frame.origin-frame.origin)<.001)
            window=prism(slot.loop,-18.,36.).Transform(slot.frame.matrix());
    require(!window.IsEmpty(),"Missing light opening");
    site(parts,window,"91",-91.);site(parts,window,"91-2",91.);site(parts,window,"154",154.);
    std::cout<<"Three cassette seats and reversible model strokes passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
