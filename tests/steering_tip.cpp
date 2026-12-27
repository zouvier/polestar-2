// Standalone p2core regression. All distances are in the vehicle frame, mm.
// These are checks on the estimated joint, with the ear and nut fixed.
#include "../src/front_axle.hpp"
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

namespace {
using namespace p2;
using std::string;
constexpr V up{0.,0.,1.};

void expect(bool ok,const string& message){
    if(!ok)throw std::runtime_error(message);
}
double common(const Solid& a,const Solid& b){
    auto s=a^b;
    expect(s.Status()==Solid::Error::NoError,"Intersection failed");
    return s.IsEmpty()?0.:s.Volume();
}
double first(const Solid& s,V from,V to){
    auto hits=s.RayCast(from,to);
    expect(!hits.empty(),"Missing material on witness ray");
    return length(hits.front().position-from);
}
void oneBody(const Solid& s,int genus){
    expect(s.Status()==Solid::Error::NoError&&!s.IsEmpty()&&s.Volume()>0.&&
           s.Decompose().size()==1&&s.Genus()==genus&&s.NumDegenerateTris()==0,
           "Open, disconnected or degenerate joint member");
}
struct Tip {
    Solid link,pin,seal,ear,nut;
    void check(double side)const{
        using clearance::surfaceSeparation;
        using clearance::linearContact;
        oneBody(link,0);oneBody(pin,0);oneBody(seal,1);
        oneBody(ear,1);oneBody(nut,1);
        const V axis{996.,side*676.,0.};
        const Solid* all[]{&link,&pin,&seal,&ear,&nut};
        for(int i=0;i<5;i++)for(int j=i+1;j<5;j++)
            expect(common(*all[i],*all[j])==0.,"Installed solids intersect");
        expect(surfaceSeparation(pin,link)<1.e-5,"Unseated stud");
        expect(surfaceSeparation(seal,link)<1.e-5,"Unsupported gaiter");
        expect(surfaceSeparation(pin,seal)>.85&&surfaceSeparation(pin,ear)>1.05&&
               surfaceSeparation(pin,nut)>.50,"Stem passage");
        expect(std::abs(high(pin).z-382.)<.001&&std::abs(low(pin).z-307.)<.001,
               "Stud reach");
        expect(std::abs(low(ear).z-350.)<.001&&std::abs(low(nut).z-371.)<.001&&
               std::abs(high(nut).z-380.6)<.001,"Ear and nut datums");

        for(int i=0;i<96;++i){
            double angle=(i+.31)*2.*pi/96.;
            V d{std::cos(angle),std::sin(angle),0.};
            auto radial=[&](const Solid& s,double z){
                V a=axis+z*up;
                return first(s,a,a+26.*d);
            };
            auto top=[&](double radius){
                V a=axis+radius*d+334.*up;
                return 334.-first(link,a,a-32.*up);
            };
            auto bottom=[&](const Solid& s,double radius){
                V a=axis+radius*d+303.*up;
                return 303.+first(s,a,a+50.*up);
            };
            V pole=axis+.27*d+317.*up;
            double bed=317.-first(link,pole,pole-18.*up);
            expect(bed-bottom(link,.27)>2.6&&bed<306.7,"Socket floor");
            // Multiple radii through the same opposed annular bearing.
            for(double r:{5.55,6.05,6.45}){
                V a=axis+r*d+317.*up;
                double floor=317.-first(link,a,a-18.*up);
                expect(floor>308.&&floor<310.&&std::abs(bottom(pin,r)-floor)<.001,
                       "Missing annular seat");
            }
            double ball=radial(pin,317.51),cup=radial(link,317.51);
            expect(ball>10.46&&ball<10.51&&cup-ball>.33&&cup-ball<.37,"Ball clearance");
            auto wall=link.RayCast(axis+317.51*up,axis+317.51*up+8.01*d+cup*d);
            expect(wall.size()==1,"Interrupted equatorial wall");
            expect(ball-radial(link,324.49)>2.10&&radial(link,324.49)-radial(pin,324.49)>.42,
                   "Open or tight throat");
            for(double r:{10.6,11.3,14.65}){
                expect(std::abs(top(r)-331.)<.001&&std::abs(top(r)-bottom(seal,r))<.001,
                       "Missing seal land");
            }
            expect(std::abs(top(13.)-328.9)<.001&&std::abs(bottom(seal,13.)-329.25)<.001,
                   "Gaiter pilot");
            V start=axis+330.*up;
            auto groove=link.RayCast(start,start+15.*d),foot=seal.RayCast(start,start+15.*d);
            expect(groove.size()==3&&foot.size()==2,"Open register");
            double inside=dot(d,foot.front().position-groove[1].position);
            double outside=dot(d,groove[2].position-foot.back().position);
            expect(inside>.29&&inside<.31&&outside>.29&&outside<.31,"Gaiter side clearances");
            for(double z:{333.,347.,359.,375.8})
                expect(std::abs(radial(pin,z)-6.1)<.02,"Discontinuous stem");
            expect(radial(ear,359.)<7.21&&radial(nut,375.8)<6.67,"Missing upper receiver");
        }

        // A captured joint allows limited take-up. Start inside that free
        // interval to distinguish the upper stop from initial bearing contact.
        auto free=pin.Translate(.13*up);
        expect(common(free,link)==0.&&surfaceSeparation(free,link)>.09,"No free interval");
        auto stop=linearContact(free,link,28.*up);
        expect(stop.found&&stop.fraction*28.>.39&&stop.fraction*28.<.49,
               "No return over ball");
        expect(common(pin.Translate(-.1*up),link)>5.&&common(pin.Translate(.7*up),link)>3.,
               "Stops do not engage");
        expect(common(seal.Translate(-.1*up),link)>10.,"False seal support");
        expect(!linearContact(nut,pin,13.*up).found,"Nut passage blocked");
        // Local passage only. The inner end has a separate cradle constraint.
        expect(!linearContact(pin,ear,-34.*up).found,"Stud cannot clear ear");
        expect(linearContact(pin,ear,V{1.3,0.,-1.}).found,"Missed eccentric stem control");
    }
};

void test(){
    Model m;
    addFrontAxle(m);
    Catalogue ids;
    std::map<string,Solid> shapes;
    for(const auto& p:m.parts){
        auto id=ids.next(p);
        if(!id.starts_with("suspension-front-steering-"))continue;
        shapes.emplace(id,exchangeMesh(p));
    }
    for(double side:{-1.,1.}){
        auto get=[&](const string& label){
            return shapes.at("suspension-front-steering-"+label+(side<0?"-l":"-r"));
        };
        Tip t{get("link"),get("tip-pin"),get("tip-seal"),get("ear"),get("tip-nut")};
        t.check(side);
    }
}
} // namespace

int main()try{
    test();
    std::cout<<"Both estimated steering tips passed seating and passage checks.\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
