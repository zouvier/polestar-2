// Digital clearances on the assembled, estimated lower sill. No physical tolerance claim.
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
void expect(bool good,const std::string& detail){
    if(!good)throw std::runtime_error(detail);
}
// Direct section distances between the opposing paths of the projected web.
void web(const std::string& name){
    auto ribs=rockers::returns(name);
    auto it=std::find_if(ribs.begin(),ribs.end(),[](auto& r){return r.frame.origin.x==1362.;});
    expect(it!=ribs.end()&&it->loop.size()==13,name+" missing cap return");
    const auto& plan=it->loop;
    auto distance=[](P a,P b,P p){
        auto e=b-a;
        return length(p-a-clamp(dot(p-a,e)/dot(e,e))*e);
    };
    double width=1.e8;
    for(int i=1;i<6;++i)for(int j=9;j<12;++j){
        auto a=plan[i],b=plan[i+1],c=plan[j],d=plan[j+1];
        width=std::min({width,distance(a,b,c),distance(a,b,d),distance(c,d,a),distance(c,d,b)});
    }
    expect(width>.31,name+" thin wall");
    double side=name.ends_with(" R")?1.:-1.;
    int k=9;
    for(auto p:Poly{{1357.3,822.45},{1355.11,819.5},{1353.65,817.14},{1352.,816.98}}){
        auto d=V{p.x,p.y*side,274.32}-it->frame.origin;
        expect(length(plan[k++]-P{dot(d,it->frame.u),dot(d,it->frame.v)})<1.e-6,name+" exterior drift");
    }
}
bool overlaps(const Solid& a,const Solid& b){
    auto intersection=a^b;
    expect(intersection.Status()==Solid::Error::NoError,"Invalid pocket intersection");
    return !intersection.IsEmpty()&&intersection.Volume()>0.;
}
void check(const Part& fastener,const Solid& sill,int number,double hand){
    const auto& cap=fastener.solid;
    const auto& name=fastener.name;
    expect(cap.Genus()==0&&cap.Decompose().size()==1&&classify(fastener).role=="hardware"&&
           fastener.op==Print::Skip&&links::track(fastener).empty(),name+" identity");
    double x=number==1?1320.:1362.;
    V outward{0.,hand,0.};
    for(int i=0;i<48;++i){
        double a=(i+.17)*pi/24.;
        V from{x,812.*hand,274.32},radial{std::cos(a),0.,std::sin(a)};
        auto scan=[&](double r){
            auto origin=from+radial*r;
            return sill.RayCast(origin,origin+4.*outward);
        };
        expect(scan(4.13).empty(),name+" uncut lower seat");
        auto rim=scan(4.17);
        expect(rim.size()==2&&std::abs(hand*rim[0].position.y-812.60)<1.e-5&&
               std::abs(hand*rim[1].position.y-815.55)<1.e-5,name+" seat or thickness drift");
    }
    auto gap=cap.MinGap(sill,1.);
    auto shifted=cap.Translate({-.25,0.,0.});
    auto reserve=shifted.MinGap(sill,1.);
    std::cout<<name<<" surface gap "<<gap<<" mm, after -0.25 X "<<reserve<<" mm\n";
    expect(!overlaps(cap,sill)&&!overlaps(shifted,sill),name+" collision");
    if(number==1){
        expect(gap>.48&&gap<.49,name+" original first pocket");
        return;
    }
    // Keep the original short clip and leave the backing as the limiting layer.
    expect(gap>.306&&gap<.32&&reserve>.10,name+" insufficient second corner relief");
    expect(!overlaps(cap.Translate({-.30,0.,0.}),sill),name+" displaced cap");
    expect(overlaps(cap.Translate({-.40,0.,0.}),sill),name+" missing corner");
    expect(!overlaps(cap.Translate(.32*outward),sill)&&overlaps(cap.Translate(.35*outward),sill),
           name+" outward stop");
}
}
int main()try{
    using namespace p2;
    Model clips;
    rockers::add(clips);
    int count=0;
    for(auto& panel:claddingPatches(buildSkin()))if(panel.name.starts_with("Lower sill ")){
        web(panel.name);
        auto sill=rockers::mould(sampleBand(panel.faces,4,4),panel.name);
        expect(sill.Genus()==7&&sill.Volume()>0.&&sill.Decompose().size()==1,"Sill connectivity");
        auto side=panel.name.substr(panel.name.size()-1);
        for(int n:{1,2}){
            auto name="Front rocker heel clip "+std::to_string(n)+" "+side;
            for(auto& clip:clips.parts)if(clip.name==name){
                check(clip,sill,n,side=="R"?1.:-1.);
                ++count;
            }
        }
    }
    expect(count==4,"Missing heel clips");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
