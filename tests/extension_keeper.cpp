// Display model only. The fork has no demonstrated lock of its own.
#include "p2/assembly.hpp"
#include "p2/carrier.hpp"
#include "p2/clearance.hpp"
#include "p2/impact.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>

namespace {
using namespace p2;
using std::string;
void require(bool ok,const string& why){if(!ok)throw std::runtime_error(why);}
void near(double x,double target){
    require(std::abs(x-target)<.001,std::to_string(x)+" expected "+std::to_string(target));
}
double common(const Solid& a,const Solid& b){
    auto q=a^b;
    require(q.Status()==Solid::Error::NoError,"Boolean failure");
    return q.IsEmpty()?0.:q.Volume();
}
void travel(const Solid& a,const Solid& b,V from,V to){
    auto start=a.Translate(from),end=a.Translate(to);
    require(!clearance::linearContact(start,b,to-from).found&&
            !clearance::linearContact(end,b,from-to).found,"Blocked display leg");
}
void stop(const Solid& a,const Solid& b,V direction,double gap){
    auto hit=clearance::linearContact(a,b,direction*(gap+.2));
    require(hit.found&&common(a.Translate(direction*(gap+.2)),b)>.05,"Missing stop");
    near(hit.fraction*(gap+.2),gap);
}
void check(const Model& m,double s){
    const V out{0.,s,0.},up{0.,0.,1.};
    const string hand=s>0.?" R":" L";
    auto pick=[&](const string& item)->const Part&{
        auto name="Front extension "+item+hand;
        for(const auto& p:m.parts)if(p.name==name)return p;
        throw std::runtime_error(name);
    };
    auto& wall=pick("box").solid;
    auto& tab=pick("side tab").solid;
    auto rail=std::find_if(m.parts.begin(),m.parts.end(),[&](const Part& p){
        return p.name=="Front lamp lower rail"+hand;
    });
    require(rail!=m.parts.end(),"Missing lamp rail");
    auto offset=classify(*rail);
    V spacing=classify(pick("box")).apart-offset.apart;
    // Two separate lower-cell windows, including the left parking seats.
    for(auto c:Poly{{279.,562.},{340.,561.}}){
        double r=c.x==279.?6.2:10.1;
        for(int j=0;j<24;++j)for(double d:{-.1,.1}){
            auto q=c+polar(r+d,(j+.3)*pi/12.);
            auto hits=wall.RayCast({q.x,s*q.y,430.},{q.x,s*q.y,438.});
            require(hits.size()==(d<0.?0u:2u),"Underside opening");
        }
    }
    std::array<Solid,2> forks;
    std::array<Json,2> paths;
    std::set<double> times;
    for(int i=0;i<2;++i){
        const string label=i?"aft ":"forward ";
        double x=i?356.:304.;
        auto& stud=pick(label+"pin");
        auto& part=pick(label+"keeper");
        auto& pin=stud.solid;
        forks[i]=part.solid;
        auto& fork=forks[i];
        for(auto p:{&stud,&part}){
            auto info=component(*p,fileId(p->group+" "+p->name));
            require(info.at("assembly_id")==string("front-crash-box-")+(s>0.?"r":"l")&&
                    info.at("explode_mm")==Json{-478.,310.*s,36.}&&info.at("role")=="fastener"&&
                    info.at("stack_mm")==Json{0.,p==&stud?277.*s:0.,0.}&&
                    info.contains("spread_path_mm")==(p==&part)&&info.at("motion_track")==""&&
                    info.at("fit_verified")==false&&p->op==Print::Skip,"Assignment "+p->name);
            for(auto& mesh:{p->solid,exchangeMesh(*p)})
                require(mesh.Genus()==0&&mesh.Decompose().size()==1&&mesh.Volume()>100.,"Invalid shell");
            if(p==&part){
                require(info.at("spread_path_mm").at("rate")==Json{0.,100.},"Fork rate");
                paths[i]=info.at("spread_path_mm").at("knots");
            }
        }
        // Axial rays across both prongs. Verify the waist, the wall
        // outside the bore, the tab and the opposite bearing face.
        auto section=[&](const Solid& p,double dx,std::initializer_list<double> values,double y0=480.){
            V o{x+dx,0.,505.031};
            auto hits=p.RayCast(o+y0*out,o+600.*out);
            require(hits.size()==values.size(),"Missing material");
            size_t k=0;
            for(auto y:values)near(dot(hits[k++].position,out),y);
        };
        section(wall,.017,{483.,486.3});
        section(pin,.017,{565.,597.6});
        for(double h:{-1.,1.}){
            section(fork,h*3.8,{577.9,580.35});
            section(pin,h*3.8,{577.,580.65,597.6},567.);
            section(fork,h*6.4,{577.9,580.35});
            section(wall,h*6.4,{483.,486.3,580.7,584.});
            section(tab,h*6.4,{585.4,588.3});
            section(pin,h*6.4,{589.,597.6});
        }
        for(auto a:{&pin,&part.solid})for(auto b:{&wall,&tab,&pick("outrigger").solid})
            require(common(*a,*b)<1.e-7,"Installed clash");
        require(common(pin,fork)<1.e-7,"Waist collision");
        require(common(fork,rail->solid)<1.e-7,"Installed rail clash");
        stop(pin,fork,out,.9);
        stop(fork,wall,out,.35);
        stop(pin,tab,-out,.7);
        require(common(cylinderY(4.38,s>0.?576.:-582.,s>0.?582.:-576.,x,505.),fork)>1.,
                "Plain shank accepted");
        travel(pin,wall,V(0.),25.*out);
        travel(pin,tab,V(0.),25.*out);
        require(common(fork.Translate(20.4*up-95.*out),wall)>1.,"Wrong exit accepted");
        for(auto& knot:paths[i])times.insert(knot.at(0).get<double>());
    }
    require(times.size()>2&&*times.begin()==0.&&*times.rbegin()==100.,"Incomplete fork stages");
    auto shift=[&](int i,double t){
        const auto& path=paths[i];
        for(size_t k=1;k<path.size();++k){
            auto& a=path[k-1];auto& b=path[k];
            if(t>b[0].get<double>())continue;
            auto p=V{a[1],a[2],a[3]},q=V{b[1],b[2],b[3]};
            return p+(q-p)*((t-a[0].get<double>())/(b[0].get<double>()-a[0].get<double>()));
        }
        throw std::runtime_error("Short fork path");
    };
    for(int i=0;i<2;++i){
        auto& fork=forks[i];
        require(std::max(std::abs(low(fork).y),std::abs(high(fork).y))+s*shift(i,100.).y<483.,
                "Fork still inside");
        for(auto it=std::next(times.begin());it!=times.end();++it){
            double lo=*std::prev(it),hi=*it;
            V a=shift(i,lo),b=shift(i,hi);
            travel(fork,wall,a,b);
            travel(fork,forks[1-i],a-shift(1-i,lo),b-shift(1-i,hi));
            for(double u:{0.,.01,.1,1.})
                travel(fork,rail->solid,a+u*spacing-.01*lo*offset.stack,b+u*spacing-.01*hi*offset.stack);
            for(auto name:{"forward pin","aft pin"}){
                auto& pin=pick(name).solid;
                travel(fork,pin,a,b);
                travel(fork,pin,a-2.77*lo*out,b-2.77*hi*out);
            }
        }
    }
    // The first trial delayed the aft crossing to 12–30% Within and
    // met the descending lamp rail. Preserve a material witness.
    V late{-38.,-105.*s*(23.4-12.)/18.,20.4};
    require(common(forks[1].Translate(late+.01*spacing-.234*offset.stack),rail->solid)>.001,
            "Late exit control");
}
}
int main()try{
    p2::Model m;
    p2::impact::add(m);
    for(auto& p:p2::carrier::pressings())if(p.name.starts_with("Front lamp lower rail "))
        m.add("End supports",p.name,p2::Graphite,p2::openings::pierce(p2::adaptiveBand(p.faces,.085),p.name));
    p2::checkLabels(m);
    for(double s:{-1.,1.})check(m,s);
    std::cout<<"Four extension pin stops, fork paths and lower openings checked\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
