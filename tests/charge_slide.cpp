// Inspection translations in vehicle mm. The closed lid implies no engagement.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/surface.hpp"
#include "p2/wheelhouses.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
using std::string;
void require(bool ok,const string& why){
    if(!ok)throw std::runtime_error(why);
}
const Part& find(const Model& m,const string& name){
    for(auto& p:m.parts)if(p.name==name)return p;
    throw std::runtime_error("Missing "+name);
}
constexpr std::array<double,6> within{0.,.03,.12,.55,.7,1.};
using Stops=std::array<V,within.size()>;
Stops route(const Part& p,bool boot){
    auto a=classify(p);
    auto row=component(p,fileId(p.group+" "+p.name));
    require(row.at("assembly_id")=="charge-port-l"&&a.role=="hardware"&&!a.bodyPart&&
            row.at("motion_track")==""&&row.at("fit_verified")==false&&
            length(a.apart-V{37.,-365.,53.})<1.e-9&&length(a.stack-V{68.,0.,0.})<1.e-9,
            "Installed assignment "+p.name);
    require(row.contains("spread_path_mm"),"Missing inspection path "+p.name);
    auto& path=row.at("spread_path_mm");
    auto& knots=path.at("knots");
    require(path.at("rate")==Json{0.,100.}&&knots.size()==within.size(),"Within slider "+p.name);
    Stops stops;
    for(size_t i=0;i<stops.size();++i){
        auto& k=knots.at(i);
        require(k.size()==4&&std::abs(k.at(0).get<double>()-100.*within[i])<1.e-9,"Knot order");
        stops[i]=within[i]*a.stack+V{k[1],k[2],k[3]};
        require(std::isfinite(length(stops[i])),"Nonfinite displacement");
    }
    const V end=boot?V{50.,29.,-65.}:V{25.,-5.,-15.};
    require(length(stops.front())<1.e-9&&length(stops.back()-end)<1.e-9,"Inspection endpoints");
    return stops;
}
void clear(const Part& p,const Solid& other,V from,V to,const string& name){
    require(!clearance::linearContact(p.solid.Translate(from),other,to-from).found&&
            !clearance::linearContact(p.solid.Translate(to),other,from-to).found,p.name+" hit "+name);
}
void check(){
    Model m;
    addCompartments(m,{});
    for(auto& p:housing::stampings(false))if(p.name=="Rear quarter web L")
        m.add("Wheel wells",p.name,Paint,openings::pierce(adaptiveBand(p.faces,.055),p.name));
    auto& holder=find(m,"Flap catch socket");
    auto& boot=find(m,"Flap latch plunger");
    auto& bucket=find(m,"Inlet bucket");
    auto& web=find(m,"Rear quarter web L");
    auto a=classify(holder);
    const V spacing=a.apart-classify(web).apart;
    auto legacy=[](const Part& p,const Part& q,V start,V step,double expected){
        auto h=clearance::linearContact(p.solid.Translate(start),q.solid,step);
        require(h.found&&std::abs(h.fraction-expected)<.001,"Missed original overlap "+p.name+"/"+q.name);
    };
    legacy(holder,bucket,V(0.),a.stack-classify(bucket).stack,.05478);
    legacy(holder,web,V(0.),spacing+a.stack,.45716);
    legacy(boot,web,a.stack,spacing,.56694);
    auto h=route(holder,false),b=route(boot,true);
    for(auto& p:m.parts){
        if((p.group=="Charging"||p.group=="Flap carrier") && &p!=&holder && &p!=&boot)
            require(!component(p,fileId(p.group+" "+p.name)).contains("spread_path_mm"),"Extra path "+p.name);
    }
    auto gap=clearance::surfaceSeparation(holder.solid,boot.solid);
    require(std::abs(gap-.5)<.001,"Installed separation");
    for(size_t i=1;i<h.size();++i){
        if(within[i]<=.55)require(length(b[i]-h[i])<1.e-9,"Premature split");
        else clear(boot,holder.solid,b[i-1]-h[i-1],b[i]-h[i],holder.name);
        for(auto* part:{&holder,&boot}){
            auto& s=part==&holder?h:b;
            auto relative=[&](size_t j,const Part& peer,double u){
                auto k=classify(peer);
                return s[j]+u*(a.apart-k.apart)-within[j]*k.stack;
            };
            for(auto name:{"Inlet bucket","Release base","Inlet base"}){
                auto& peer=find(m,name);
                clear(*part,peer.solid,relative(i-1,peer,0.),relative(i,peer,0.),name);
            }
            for(auto name:{"Inlet swing arm","Inlet lid backing","Inlet lid pad"}){
                auto& peer=find(m,name);
                require(links::track(peer)=="charge-flap","Lost lid motion");
                for(double angle:{0.,1.,25.,98.}){
                    auto pose=links::resolve("charge-flap",{{"charge-flap",angle}});
                    auto moved=peer.solid.Transform(pose.matrix());
                    for(double u:{0.,.05})
                        clear(*part,moved,relative(i-1,peer,u),relative(i,peer,u),name);
                }
            }
            for(double u:{.45,.6,1.})
                clear(*part,web.solid,relative(i-1,web,u),relative(i,web,u),web.name);
            clear(*part,web.solid,relative(i-1,web,within[i-1]),relative(i,web,within[i]),web.name);
        }
    }
    require(clearance::surfaceSeparation(holder.solid.Translate(h.back()),boot.solid.Translate(b.back()))>12.,
            "Hidden boot");
    clear(boot,web.solid,b.back(),b.back()+spacing,web.name);
}
}
int main()try{
    check();
    std::cout<<"Charge port inspection legs clear both ways, three original overlaps detected.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
