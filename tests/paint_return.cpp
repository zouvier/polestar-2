// Standalone p2core regression. Model mm, opaque exterior. These are
// reconstruction witnesses, not measured vehicle dimensions or fit data.
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include "p2/openings.hpp"
#include "p2/uprights.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
void require(bool ok,const std::string& reason){
    if(!ok)throw std::runtime_error(reason);
}
const Solid& part(const Model& model,const std::string& name){
    for(const auto& p:model.parts)if(p.name==name)return p.solid;
    throw std::runtime_error("Missing "+name);
}
struct Sight {
    double x,y,dx,dy;
    V at(int hand,double z)const{
        return {x+dx*(1430.-z),hand*(y+dy*(1430.-z)),z};
    }
};
// Pixel centres on H3p lines of sight to the roof side channel. Sweep
// along the joint and vary the obliquity, including beyond the original
// nine views. Require an actual interval of the pressing before the
// channel. The adjacent sash, pane, seal and quarter cannot supply it.
constexpr std::array<Sight,8> probes{{
    {2066.8125,603.5625,.4,-.4},   {2075.0625,596.6875,0.,-.15},
    {2074.9375,600.0625,0.,-.25},  {2056.9375,599.6875,.5,-.25},
    {2060.9375,596.1875,.5,-.15},  {2046.8125,596.6875,.75,-.15},
    {2056.1875,599.4375,.75,-.25}, {2051.8125,605.9375,.75,-.45}}};
double backing(const Solid& metal,const Sight& sight,int hand){
    auto hits=metal.RayCast(sight.at(hand,1430.),sight.at(hand,1360.));
    if(hits.size()<2||hits.size()%2)return 0.;
    double z=hits.front().position.z;
    if(z<1386.||z>1398.)return 0.;
    return length(hits[1].position-hits[0].position);
}
void run(const Model& model){
    auto& header=part(model,"Roof leading panel");
    auto& seal=part(model,"Plus panoramic glass seal");
    require(header.Status()==Solid::Error::NoError&&header.Volume()>0.&&
            header.Genus()==0&&header.Decompose().size()==1,"Split or hollow roof pressing");
    require(seal.MinGap(header,2.)>.90,"Leading edge cuts glass seal");
    for(int hand:{-1,1}){
        std::string suffix=hand<0?" L":" R";
        // At the aft turn a grazing vertical can skip the upper lip.
        // Guard the native foot and the two flanks independently of
        // rounding or simplification for display and exchange.
        for(double offset:{-.01,0.,.01}){
            const double y=hand*(508.5625+offset);
            auto hits=seal.RayCast({3256.4375,y,1460.},{3256.4375,y,1300.});
            const bool lip=offset<0.;
            require(hits.size()==(lip?4u:2u)&&
                    std::abs(hits.front().position.z-(lip?1421.32:1405.87))<.05,
                    "Moved aft seal turn"+suffix);
        }
        auto& rail=part(model,"Rear quarter and roof rail"+suffix);
        require(header.MinGap(rail,6.)>4.2,"Closed roof seam"+suffix);
        const auto& channel=part(model,"Roof side channel"+suffix);
        const double gap=header.MinGap(channel,6.);
        std::cout<<suffix<<" side channel "<<gap<<" mm\n";
        require(gap>4.5,"Roof side channel floor"+suffix);
        double least=1.e9;
        for(const auto& line:probes){
            double through=backing(header,line,hand);
            least=std::min(least,through);
            require(through>.6,"Unbacked painted joint"+suffix+" at "+std::to_string(line.x));
        }
        // The coarser grid found one sight between the finer pixel centres.
        const Sight steep{2059.15625,607.34375,.75,-.55};
        const double chord=backing(header,steep,hand);
        std::cout<<suffix<<" steep return chord "<<chord<<" mm\n";
        require(chord>0.,"Missing steep backing"+suffix);
        auto& line=probes[1];
        auto notch=box(line.at(hand,1389.),{4.,6.,12.});
        require(backing(header-notch,line,hand)==0.,"Missed cut return"+suffix);
        require(backing(header.Translate({0.,-hand*8.,0.}),line,hand)==0.,"Missed inward shift"+suffix);
        std::cout<<suffix<<" "<<probes.size()<<" backed lines, minimum metal "<<least<<" mm\n";
    }
    auto common=header.Translate({0.,0.,2.})^seal;
    require(common.Status()==Solid::Error::NoError&&common.Volume()>1.,"Missed raised return");
}
}
int main()try{
    using namespace p2;
    Skin skin;skin.patches=makePatches();
    Model m;addGlazing(m,skin);
    for(auto& p:bodyPanelPatches(skin))
        if(p.name=="Roof leading panel"||p.name.starts_with("Rear quarter and roof rail "))
            m.add("Panels",p.name,Paint,adaptiveBand(p.faces,.039));
    for(const auto& p:structurePatches(skin))if(p.name.starts_with("Roof side channel "))
        m.add("Aperture supports",p.name,Paint,openings::pierce(adaptiveBand(p.faces,posts::chord(p.name)),p.name));
    run(m);
    std::cout<<"Painted panorama joint and displaced controls passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
