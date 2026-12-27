// Reconstructed rear trim, in model mm. Deliberate interference checks
// exercise the model only. They do not specify a vehicle service motion.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/closures.hpp"
#include "p2/seat.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace p2::seat { void rearSeats(Model&); }
namespace {
using namespace p2;
using std::string;

void need(bool ok,const string& message){
    if(!ok)throw std::runtime_error(message);
}

const Part& find(const Model& m,const string& id,const string& track={}){
    for(const auto& p:m.parts)if(fileId(p.group+" "+p.name)==id){
        need(links::track(p)==track&&p.op==Print::Skip,"Assignment "+id);
        need(p.solid.Status()==Solid::Error::NoError&&p.solid.Volume()>0.&&
             p.solid.Decompose().size()==1,"Invalid solid "+id);
        return p;
    }
    throw std::runtime_error("Missing "+id);
}

double overlap(const Solid& a,const Solid& b){
    auto hit=a^b;
    need(hit.Status()==Solid::Error::NoError,"Intersection failed");
    return hit.IsEmpty()?0.:hit.Volume();
}

double endAt(const Solid& pad,double y,double z){
    auto hits=pad.RayCast({2998.,y,z},{3100.,y,z});
    need(hits.size()==1,"Missing or disconnected tail");
    return hits.front().position.x;
}

void centre(const Model& m){
    const auto& pad=find(m,"rear-seats-bench-central-riser").solid;
    need(std::abs(endAt(pad,.1,565.)-3051.5)<.02,"Centre bight reach");
    need(std::abs(endAt(pad,.1,580.)-3021.5)<.12,"Centre taper");
    const auto& back=find(m,"backrest-r-centre-back-pad","backrest-r").solid;
    for(int i=0;i<=108;++i){
        auto moved=back.Transform(links::transform("backrest-r",i).matrix());
        need(pad.MinGap(moved,5.)>3.5,"Moving centre back pad");
        if(i==22)need(overlap(pad.Translate({0.,0.,15.}),moved)>1.,"Raised centre control");
    }
    // A high tail enters the cover early on the opposite edge of the
    // inspection square. Both coordinates must be exercised independently.
    const auto& cover=find(m,"battery-aft-top-cover");
    auto travel=classify(cover);
    auto raised=cover.solid.Translate(travel.stack);
    auto hit=clearance::linearContact(raised,pad,travel.apart);
    need(hit.found&&std::abs(hit.fraction-.685714)<.00001,"Pack cover approach");
    auto before=raised.Translate(.675*travel.apart);
    need(before.MinGap(pad,4.)>2.6&&overlap(before,pad)==0.,"Early pack cover crossing");
    need(overlap(raised.Translate(.69*travel.apart),pad)>1.,"Pack cover crossing control");
}

void side(const Model& m,int hand){
    const string id=hand<0?"l":"r",track="backrest-"+id;
    const auto& riser=find(m,"rear-seats-bench-riser-"+id).solid;
    const auto& frame=find(m,track+"-backrest-carrier-"+id,track).solid;
    const auto& lip=find(m,"cargo-backrest-carpet-lip-"+id,track+"/carpet").solid;
    const auto& ramp=find(m,"cargo-seatback-transition").solid;
    for(double y:{215.,335.,410.})for(double z:{565.,575.,580.})
        need(std::abs(endAt(riser,y*hand,z)-3065.5)<.02,"Outer bight reach");
    need(overlap(riser.Translate({10.,0.,0.}),frame)>1.,"Long riser control");
    for(int i=0;i<=108;++i){
        auto hinge=links::transform(track,i);
        auto fold=links::transform(track+"/carpet",i);
        need(length(hinge.apply(seat::axis)-seat::axis)<1.e-7&&
             length(fold.apply(seat::carpetLine)-seat::carpetLine)<1.e-7,"Axis drift");
        auto moving=lip.Transform(fold.matrix());
        double gap=moving.MinGap(ramp,2.);
        need(gap>1.45&&gap<1.8,"Running clearance at crease");
        need(riser.MinGap(frame.Transform(hinge.matrix()),6.)>5.2,"Outer pad clearance");
        if(i%54)continue;
        need(overlap(moving,ramp)==0.,"Return intersects transition");
        // The illustrative crease has no retainer. A shift into the
        // transition must hit it, a small lateral slide must stay free.
        need(overlap(moving.Translate({1.5,0.,-1.7}),ramp)>1.,"Crease interference control");
        for(double dy:{-.85,.85})need(overlap(moving.Translate({0.,dy,0.}),ramp)==0.,"Trapped hem");
        double angle=(78.-.5*i)*deg;
        V top{std::sin(angle),0.,std::cos(angle)};
        V aft{std::cos(angle),0.,-std::sin(angle)};
        V ray{std::cos(49.*deg),0.,-std::sin(49.*deg)};
        for(double y:{-475.,-305.5,-136.,-100.,43.75,187.5,331.25,475.}){
            if((y<-118.)!=(hand<0))continue;
            V p=seat::carpetLine+V{0.,y,0.};
            auto recess=ramp.RayCast(p,p+3.*ray);
            need(recess.size()==1&&std::abs(3.*recess[0].distance-1.9)<.01,"Split groove");
            V crown=p-3.*aft;
            auto face=moving.RayCast(crown,crown+3.*top);
            need(face.size()==1&&std::abs(3.*face[0].distance-2.4)<.01,"Broken carpet surface");
            for(double z:{-1.29,1.29}){
                V q=p+z*top;
                auto end=moving.RayCast(q-2.*aft,q+aft);
                need(end.size()==1&&std::abs(3.*end[0].distance-1.663)<.025,"Carpet taper");
            }
        }
    }
    // Test the display vectors on the articulated parts. A large roll
    // or bead reaches the load face early even with no installed clash.
    const auto& face=find(m,track+"-backrest-load-face-"+id,track);
    auto shift=classify(face).stack;
    auto stack=[&](double angle,const Solid& other){
        auto moving=face.solid.Transform(links::transform(track,angle).matrix());
        return clearance::linearContact(moving,other,shift);
    };
    auto moving=lip.Transform(links::transform(track+"/carpet",80.).matrix());
    auto early=stack(80.,moving);
    need(early.found&&early.fraction>.2644&&early.fraction<.267,"Folded lip approach");
    need(!stack(101.,ramp).found,"Added transition contact");
    auto over=face.solid.Translate(.25*shift);
    auto across=clearance::linearContact(over,lip,classify(face).apart);
    need(across.found&&across.fraction>.012&&across.fraction<.013,"Partial stack approach");
    const string door="rear-door-"+id;
    const auto& liner=find(m,"door-trim-rear-door-pocket-liner-"+id,door);
    auto travel=classify(liner);
    for(int a:{2,7,8}){
        auto panel=liner.solid.Transform(links::transform(door,a).matrix());
        auto d=travel.stack+(a==2?.2:.1)*travel.apart;
        auto hit=clearance::linearContact(panel,riser,d);
        if(a==2)need(!hit.found,"Added pocket contact");
        else need(hit.found&&std::abs(hit.fraction-(a==7?.83585:.86291))<.0001,
                  "Early pocket contact");
    }
}
}

int main()try{
    Model m;
    seat::rearSeats(m);
    addCabinLiners(m);
    addPack(m);
    addDoorCards(m);
    centre(m);
    for(int hand:{-1,1})side(m,hand);
    std::cout<<"Rear bight sections, pack cover, split carpet and fold controls passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
