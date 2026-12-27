// Standalone rear stabilizer section regression. Link p2core with src on the include path.
// Static envelopes only. Catalogue applicability remains unverified.
#include "p2/assembly.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include "rear_axle.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <numbers>
#include <stdexcept>

namespace {
using namespace p2;
using std::string;
constexpr V x{1.,0.,0.},y{0.,1.,0.},z{0.,0.,1.};
constexpr auto bridge="subframes-rear-cradle-front-crossmember";
constexpr auto bar="suspension-rear-stabilizer";
int checks=0;
void expect(bool ok,const string& why){
    ++checks;
    if(!ok)throw std::runtime_error(why);
}
void near(double a,double b,const string& why,double tol=.001){
    expect(std::abs(a-b)<tol,why+" observed "+std::to_string(a)+" expected "+std::to_string(b));
}
struct Scene {
    std::map<string,Solid> solids;
    Scene(){
        Model m;
        for(const auto& p:rearCarrier())
            m.add("Subframes",p.name,Chrome,aft::mesh(p),Print::Skip,"Estimated rear casting sections");
        addRearAxle(m);
        for(auto& p:endRails())if(p.name.starts_with("Rear side member")||p.name.starts_with("Rear rail kick-up"))
            m.add("End supports",p.name,Graphite,openings::pierce(adaptiveBand(p.faces,.085),p.name),
                  Print::Skip,"Inferred hollow package");
        Catalogue names;
        for(auto& p:m.parts){
            auto id=names.next(p);
            expect(solids.emplace(id,p.solid).second,"Duplicate "+id);
        }
    }
    const Solid& operator()(const string& id)const{return solids.at(id);}
};
bool hits(const Solid& left,const Solid& right){
    auto common=left^right;
    expect(common.Status()==Solid::Error::NoError,"Failed material operation");
    if(common.IsEmpty())return false;
    expect(common.Volume()>0.,"Unexpected zero volume");
    return true;
}
bool seated(const Solid& a,const Solid& b){
    return !hits(a,b)&&a.MinGap(b,2.)<1.e-6;
}
std::vector<double> trace(const Solid& solid,V origin,V direction,double a,double b){
    std::vector<double> out;
    for(auto& hit:solid.RayCast(origin+direction*a,origin+direction*b))
        out.push_back(dot(hit.position-origin,direction));
    std::sort(out.begin(),out.end());
    out.erase(std::unique(out.begin(),out.end(),[](auto l,auto r){return std::abs(l-r)<1.e-6;}),out.end());
    return out;
}
struct Station {
    V base,d;
    V radial(int i)const{
        const double angle=(i+.271)*std::numbers::pi/24.;
        return y*std::cos(angle)+(d.x?z:x)*std::sin(angle);
    }
    Solid gauge(double r,double start,double end)const{
        auto g=cylinderY(r,start,end,0.,0.,96);
        return (d.x?g.Rotate(0.,0.,-90.):g.Rotate(90.)).Translate(base);
    }
    void land(const Solid& s,double r,double first,double last,const string& what)const{
        for(int i=0;i<48;++i){
            auto t=trace(s,base+radial(i)*r,d,first-2.,last+2.);
            expect(t.size()==2,what+" discontinuity");
            near(t.front(),first,what+" entry");near(t.back(),last,what+" exit");
        }
    }
    double wall(const Solid& s,double t,double inner,double minWall,const string& what)const{
        double least=40.;
        for(int i=0;i<48;++i){
            auto cut=trace(s,base+d*t,radial(i),0.,40.);
            expect(!cut.empty(),what+" missing wall");
            expect(cut.front()>=inner-.025 && cut.front()<=inner+.001,what+" bore");
            least=std::min(least,(cut.size()>1?cut[1]:40.)-cut[0]);
        }
        expect(least>minWall,what+" minimum wall "+std::to_string(least));
        return least;
    }
    void envelope(const Solid& s,double grip,double major,double transition,double reach)const{
        land(s,.23,-10.,reach,"core");
        for(int i=0;i<48;++i){
            for(auto [t,r]:{std::pair{1.5,grip},std::pair{transition-.6,grip},
                              std::pair{transition+.1,major},std::pair{reach-1.1,major},
                              std::pair{reach-.2,major-.8}}){
                auto edge=trace(s,base+d*t,radial(i),0.,10.);
                expect(edge.size()==1 && edge[0]>r-.012 && edge[0]<r+.001,"Grip, major or nose changed");
            }
        }
    }
};
void strap(const Scene& parts,string hand,double sign,bool prior){
    const auto& ear=parts("subframes-rear-bar-strap"+hand);
    const auto& bush=parts("suspension-rear-stabilizer-bush"+hand);
    const auto& member=parts(bridge);
    for(bool high:{false,true}){
        string id=string("suspension-rear-stabilizer-strap-")+(high?"upper":"lower")+"-stud"+hand;
        const auto& screw=parts(id);
        Station at{{prior?3304.75:3308.,313.*sign,high?321.:257.},x};
        auto nominal=at.gauge(5.,0.,30.);
        if(prior){
            at.land(screw,.23,-10.,13.25,id);
            at.land(ear,6.25,1.05,14.25,id);
            expect(hits(ear,nominal)&&hits(member,nominal),id+" old diameter and length must fail");
            expect(!seated(screw,ear)&&!seated(ear,member),id+" old air");
            continue;
        }
        expect(seated(ear,screw)&&seated(ear,member),id+" two seats");
        expect(!hits(ear,nominal)&&!hits(member,nominal)&&!hits(member,screw),id+" unobstructed gauge");
        at.envelope(screw,4.9,5.,20.,30.);
        at.land(screw,5.70,-10.,0.,id+" bearing");
        at.land(ear,6.25,0.,20.,id+" tab");
        at.wall(ear,.02,5.35,4.4,id+" underhead land");
        auto lip=at.wall(ear,19.98,5.35,3.,id+" shoulder");
        auto seat=at.wall(member,19.98,9.3,5.,id+" seat");
        auto bore=at.wall(member,20.02,5.2,9.,id+" socket");
        auto end=at.wall(member,32.48,5.2,9.,id+" floor");
        for(int i=0;i<48;++i){
            auto traceAt=[&](double r){return trace(member,at.base+at.radial(i)*r,x,10.,55.);};
            auto floor=traceAt(4.8),shoulder=traceAt(6.25);
            expect(floor.size()==1 && shoulder.size()==1,id+" lost casting land");
            near(floor[0],32.5,id+" floor");near(shoulder[0],20.,id+" shoulder");
        }
        // Independent negative controls for an open socket, false coincidence,
        // overrun, a scaled head and a lateral registration error.
        auto punctured=member-at.gauge(5.2,30.,120.);
        auto witness=at.gauge(4.95,32.55,33.);
        expect(hits(member,witness)&&!hits(punctured,witness),id+" through-hole control");
        expect(hits(member,at.gauge(5.,0.,33.)),id+" overrun");
        expect(hits(ear,at.gauge(11.25,-1.6,-.31)),id+" scaled flange");
        expect(hits(member,screw.Translate(y*.32)),id+" offset receiver");
        expect(!seated(ear.Translate(x*(-.2)),member)&&hits(ear.Translate(x*.2),member),id+" shoulder shift");
        std::cout<<id<<" tab/seat/socket/floor radial walls "<<lip<<' '<<seat<<' '<<bore<<' '<<end<<'\n';
    }
    if(prior)return;
    expect(ear.MinGap(bush,2.)>.79,"Strap to bush");
    // Isolated roll perturbation at the straight part of the stabilizer.
    // There is no suspension trajectory or compliant element in this model.
    const V pivot{3294.,0.,289.};
    double clearance=2.;
    for(double angle:{-5.,-2.,0.,2.,5.}){
        auto turned=parts(bar).Translate(-pivot).Rotate(0.,angle).Translate(pivot);
        clearance=std::min(clearance,turned.MinGap(bush,2.));
        expect(!hits(ear,turned)&&!hits(parts("subframes-rear-forward-rail-cup"+hand),turned),"Bar roll interference");
    }
    expect(clearance>1.1,"Bar clearance");
    std::cout<<"Bar to bush "<<hand<<" minimum at sampled rotations "<<clearance<<'\n';
}
}
int main(int argc,char** argv)try{
    const bool prior=argc==2 && std::string(argv[1])=="--prior";
    expect(argc==1||prior,"Expected --prior or no argument");
    Scene parts;
    for(double d:{-1.,1.})strap(parts,d<0?"-l":"-r",d,prior);
    std::cout<<checks<<" strap assertions. Four strap locations.\n";
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
