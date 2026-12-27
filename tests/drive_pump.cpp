// Independent nominal checks in vehicle millimetres. The gaps are for
// the digital assembly only. No hose, thread or terminal is inferred.
#include "pickup_glb.hpp"
#include "p2/clearance.hpp"
#include "p2/surface.hpp"
#include <iostream>
namespace p2 { void addDriveUnits(Model&); }

namespace {
using namespace wheelSpeedTest;
using std::string;
const string base="Front drive coolant pump ";
const V centre{780.,-290.,510.},X{1.,0.,0.},Y{0.,1.,0.},Z{0.,0.,1.};
const Solid& pick(const Model& m,const string& label){
    for(auto& a:m.parts)if(a.name==base+label+" L")return a.solid;
    throw std::runtime_error("Missing "+label);
}
double common(const Solid& a,const Solid& b){
    auto q=a^b;
    require(q.Status()==Solid::Error::NoError,"Intersection failed");
    return q.IsEmpty()?0.:q.Volume();
}
void near(double a,double b,double eps,const string& why){
    require(std::isfinite(a)&&std::abs(a-b)<eps,why);
}
void pull(const Solid& a,const Solid& b,V step){
    require(!clearance::linearContact(a,b,step).found,"Withdrawal blocked");
    auto off=a.Translate(step);
    require(common(off,b)<1.e-7&&!clearance::linearContact(off,b,-step).found,"Insertion blocked");
}
void land(const Solid& body,const Solid& foot,const Solid& screw,int i){
    const double x=i?814.:786.,front=i?-143.3:-154.3,seat=i?-133.:-146.;
    auto ray=[&](const Solid& s,double r,double phase){
        auto p=polar(r,phase);
        return s.RayCast({x+p.x,front-1.,538.+p.y},{x+p.x,front+29.,538.+p.y});
    };
    for(int k=0;k<32;++k){
        double angle=(k+.27)*11.25*deg;
        for(double r:{3.6,4.5,5.5}){
            auto f=ray(foot,r,angle),h=ray(body,r,angle);
            require(f.size()==2&&h.size()==1,"Partial bearing");
            near(f[0].position.y,front,.001,"Washer land r "+std::to_string(r)+" y "+std::to_string(f[0].position.y));
            near(f[1].position.y,seat-.3,.001,"Pad extent");
            near(h[0].position.y,seat,.001,"Case relief");
        }
        auto through=ray(foot,3.33,angle),blind=ray(body,3.1,angle);
        require(through.empty()&&blind.size()==1,"Missing clearance bore");
        near(blind[0].position.y-high(screw).y,.65,.001,"Pilot bottom gap");
    }
    double reach=high(screw).y-seat;
    near(reach,i?14.45:16.45,.001,"Mount screw reach");
    near(low(screw).y,front-6.35,.001,"Flange height");
    require(common(screw.Translate(.4*X),body)>1.&&common(screw.Translate(Y),body)>1.,"Missed offset or deep screw");
    require(common(foot.Translate(.5*Y),body)>1.,"Pad does not register");
    std::cout<<"Land "<<i+1<<" thickness "<<seat-.3-front<<" reach "<<reach<<" floor gap 0.65\n";
}
void openings(const Solid& body){
    for(bool axial:{true,false}){
        const V start=axial?V{708.,-290.,510.}:V{750.,-355.,531.};
        V axis=axial?X:Y,side=axial?Y:X;
        for(double depth:{4.5,12.}){
            V c=start+depth*axis;
            for(int i=0;i<32;++i){
                auto p=polar(17.,(i+.39)*11.25*deg);
                auto h=body.RayCast(c,c+p.x*side+p.y*Z);
                require(h.size()==2,"Closed bore or missing bead");
                double inner=length(h.front().position-c),outer=length(h.back().position-c);
                near(inner,7.9,.015,"Bore radius");
                near(outer,depth==12.?10.5:11.6,.021,"Barb radius");
                require(outer-inner>2.58,"Thin wall");
            }
        }
    }
    auto a=cylinderY(7.84,705.,749.,290.,510.,48).Rotate(0.,0.,-90.);
    auto b=cylinderY(7.84,-358.,-292.,750.,531.,48);
    auto link=cylinderY(2.,508.,533.,750.,290.,32).Rotate(90.);
    require(common(a,body)+common(b,body)+common(link,body)<1.e-7,"Blocked internal path");
    auto cap=box({718.,-290.,510.},{1.,18.,18.});
    require(common(a,body+cap)>100.,"Blocked neck challenge");
    require(common(a.Translate(.4*Z),body)>1.&&common(b.Translate(.4*X),body)>1.,"Loose bore challenge");
    auto socket=box({822.,-320.,491.},{19.,12.,7.});
    require(common(socket,body)<1.e-7&&common(socket.Translate(-2.*X),body)>1.,"Receptacle floor");
}
void check(){
    Model m;
    addDriveUnits(m);
    checkLabels(m);
    std::vector<const Part*> all;
    for(auto& p:m.parts)if(p.name.starts_with(base)||p.name=="Front Drive electronics case"){
        auto id=fileId(p.group+" "+p.name);
        auto info=component(p,id);
        require(p.group=="Drivetrain"&&p.op==Print::Skip&&info.at("assembly_id")=="front-drive"&&
                info.at("motion_track")==""&&info.at("fit_verified")==false,"Metadata "+id);
        require(p.name.starts_with(base)==info.contains("spread_path_mm"),"Missing staged movement "+id);
        int genus=p.name.ends_with("brace L")?4:p.name.ends_with("bracket L")?5:p.name.ends_with("50 W L")?1:0;
        require(p.mat==(genus==1?Graphite:genus==4?WheelWell:p.name.find("screw")!=string::npos?Alloy:Chrome),"Material "+id);
        for(auto& s:{p.solid,exchangeMesh(p)})
            require(s.Decompose().size()==1&&s.Genus()==genus&&s.Volume()>200.,"Invalid connected shell "+id);
        all.push_back(&p);
    }
    require(all.size()==10&&all.front()->name=="Front Drive electronics case","Drive set");
    auto& housing=all.front()->solid;
    auto& pump=pick(m,"50 W");auto& brace=pick(m,"50 W brace");
    auto& bolt=pick(m,"50 W closure screw");auto& bracket=pick(m,"bracket");
    for(auto a:all)for(auto b:all){
        if(a==b)break;
        require(common(a->solid,b->solid)<1.e-7&&a->solid.MinGap(b->solid,2.)>.18,"Overlap "+a->name+" with "+b->name);
        if(b!=all.front())pull(a->solid,b->solid,classify(*a).stack-classify(*b).stack);
    }
    for(int i=0;i<2;++i)land(housing,bracket,pick(m,"mount screw "+std::to_string(i+1)),i);
    for(auto a:all)if(a->name.find("screw")!=string::npos){
        bool cover=a->name.find("cover")!=string::npos;
        for(auto b:all)if(a!=b)pull(a->solid,b->solid,cover?-17.*X:-27.*Y);
        if(cover){
            near(high(a->solid).x-738.,12.8,.001,"Cover screw reach");
            require(common(a->solid.Translate(.35*Z),pump)>.1,"Cover pilot offset");
        }
    }
    pull(brace,pump,-42.*Y);pull(brace,bracket,-42.*Y);pull(pump,bracket,-42.*Y);
    near(high(bolt).y-(-289.6),15.,.001,"Closure engagement");
    near(brace.MinGap(pump,1.),.5,.002,"Band clearance");
    require(common(bolt.Translate(.5*X),bracket)>1.&&common(pump.Translate(.8*X),brace)>1.,"Misaligned screw or band");
    require(common(brace.Translate(.7*Z),bracket)>1.,"Lost tongue");
    require(common(pump.Translate(-centre).Rotate(20.).Translate(centre),bracket)>1.,"Lost index");
    openings(pump);
    std::cout<<"PASS drive pump, two pads, brace, six screws, two open mouths and keyed recess\n";
}
}
int main()try{check();return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
