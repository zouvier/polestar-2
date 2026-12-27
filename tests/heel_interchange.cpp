// Rigid interchange in the estimated model. No elasticity or physical fit is implied.
#include "p2/assembly.hpp"
#include "p2/closures.hpp"
#include "p2/linkages.hpp"
#include "p2/rockers.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
using std::string;
void require(bool ok,const string& message){
    if(!ok)throw std::runtime_error(message);
}
struct Location {
    int number;
    string side;
    double sign()const{return side=="R"?1.:-1.;}
    V origin()const{return {number==1?1320.:1362.,809.*sign(),274.32};}
    string name()const{return "Front rocker heel clip "+std::to_string(number)+" "+side;}
};
const std::array<Location,4> seats{{{1,"L"},{1,"R"},{2,"L"},{2,"R"}}};
// Both mesh and CAD consumers start from the same turning recipe.
void recipeCheck(){
    auto parts=rockers::pieces();
    auto section=[&](int i){
        auto id="Front rocker heel clip "+std::to_string(i);
        auto p=std::find_if(parts.begin(),parts.end(),[&](auto& part){return part.name==id;});
        require(p!=parts.end()&&p->shape.add.size()==1&&p->shape.cut.empty(),"Missing turning");
        auto f=p->shape.add.front();
        require(f.kind==profile::Feature::Turning&&f.samples==48&&f.outline.size()==19&&
                f.center.x==(i==1?1320.:1362.)&&f.center.y==274.32,"Changed station or feature");
        return f.outline;
    };
    auto a=section(1),b=section(2);
    for(size_t i=0;i<a.size();++i)require(length(a[i]-b[i])==0.,"Noncongruent heel recipes");
}
Solid place(const Solid& donor,const Location& from,const Location& to){
    // Half-turn about X aligns the two outward axes without reflecting a part.
    auto body=donor.Translate(-from.origin());
    if(from.side!=to.side)body=body.Rotate(180.);
    return body.Translate(to.origin());
}
bool clear(const Solid& a,const Solid& b){
    auto overlap=a^b;
    require(overlap.Status()==Solid::Error::NoError,"Invalid contact");
    return overlap.IsEmpty()||overlap.Volume()==0.;
}
bool congruent(const Solid& a,const Solid& b){
    auto empty=[](const Solid& difference){
        require(difference.Status()==Solid::Error::NoError,"Invalid difference");
        return difference.IsEmpty()||std::abs(difference.Volume())<1.e-6;
    };
    return empty(a-b)&&empty(b-a);
}
void seatCheck(const Solid& cap,const Solid& host,const Location& site){
    auto offset=[&](double x,double n){return cap.Translate({x,n*site.sign(),0.});};
    double gap=cap.MinGap(host,1.),reserve=offset(-.25,0.).MinGap(host,1.);
    require(clear(cap,host)&&clear(offset(-.25,0.),host),"Contact at "+site.name());
    if(site.number==1){
        require(gap>.48&&gap<.49&&reserve>.48&&reserve<.49,"First pocket drift");
    }else{
        require(gap>.306316&&gap<.32&&reserve>.10,"Insufficient second pocket reserve");
        require(clear(offset(-.30,0.),host)&&!clear(offset(-.40,0.),host),"Forward stop");
        require(clear(offset(0.,.32),host)&&!clear(offset(0.,.35),host),"Outboard stop");
    }
}
}
int main()try{
    recipeCheck();
    Model parts;
    rockers::add(parts);
    auto clip=[&](const Location& site){
        auto name=site.name();
        auto found=std::find_if(parts.parts.begin(),parts.parts.end(),[&](auto& p){return p.name==name;});
        require(found!=parts.parts.end()&&found->op==Print::Skip&&classify(*found).role=="hardware"&&
                links::track(*found).empty()&&found->basis.find("Hypothetical")!=string::npos,"Clip identity");
        return found->solid;
    };
    std::map<string,Solid> sills;
    for(auto& p:claddingPatches(buildSkin()))if(p.name.starts_with("Lower sill ")){
        auto wall=rockers::mould(sampleBand(p.faces,4,4),p.name);
        require(wall.Genus()==7&&wall.Decompose().size()==1,"Sill topology");
        sills.emplace(p.name.substr(p.name.size()-1),wall);
    }
    require(sills.size()==2,"Both sills required");
    int count=0;
    for(auto& to:seats){
        auto reference=clip(to);
        auto local=reference.Translate(-to.origin());
        require(!congruent(local,local.Translate({.02,0.,0.})),"Accepted registration drift");
        require(!congruent(local,local.Rotate(180.)),"Accepted reversed insertion axis");
        for(auto& from:seats){
            auto candidate=place(clip(from),from,to);
            require(congruent(candidate,reference),"Noncongruent heel clips");
            seatCheck(candidate,sills.at(to.side),to);
            ++count;
        }
    }
    require(count==16,"Incomplete swaps");
    std::cout<<count<<" ordered rigid heel placements and 8 rejected orientation or datum changes\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
