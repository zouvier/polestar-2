// Section regressions on the original clamped sheets, before trims.
// Distances are model millimetres. All dimensions are estimates.
#include "p2/panels.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
void check(bool pass,const char* message){
    if(!pass)throw std::runtime_error(message);
}
const BodyPanel& panel(const std::vector<BodyPanel>& parts,const char* name){
    for(const auto& p:parts)if(p.name==name)return p;
    throw std::runtime_error(name);
}
// The shoulder and web nets have different layouts. Solve for the same
// vehicle location on each face regardless of pole indexing.
double height(const Patch& face,double x,double y){
    const double endU=face.spansU(),endV=face.spansV(),du=1.e-4;
    double u=.5*endU,v=.5*endV;
    for(int i=0;i<32;++i){
        auto p=face.at(u,v);
        if(std::hypot(x-p.x,y-p.y)<1.e-7)return p.z;
        auto a=face.at(u+du,v)-face.at(u-du,v);
        auto b=face.at(u,v+du)-face.at(u,v-du);
        double d=a.x*b.y-b.x*a.y;
        check(std::abs(d)>1.e-14,"Singular hood chart");
        // The narrow end spans at the rim can overshoot the fold.
        const double stepU=2.*du*((x-p.x)*b.y-(y-p.y)*b.x)/d;
        const double stepV=2.*du*((y-p.y)*a.x-(x-p.x)*a.y)/d;
        u=std::clamp(u+std::clamp(stepU,-4.,4.),du,endU-du);
        v=std::clamp(v+std::clamp(stepV,-4.,4.),0.,endV-du);
    }
    std::cerr<<face.name<<" ("<<x<<", "<<y<<")\n";
    throw std::runtime_error("Hood section missed");
}
} // namespace

int main()try{
    Skin skin;
    skin.patches=makePatches();
    const auto panels=bodyPanelPatches(skin),webs=closureBackingPatches(skin);
    const auto& lid=panel(panels,"Hood").faces;
    const auto& web=panel(webs,"Hood inner pressing").faces;
    for(int side:{0,1}){
        const double sign=side?-1.:1.;
        auto top=[&](double x,double y){return height(lid.at(side),x,sign*y);};
        struct Section{double x,drop;};
        for(auto [x,drop]:{Section{450,49.66},Section{660,48.47},Section{820,51.91},Section{960,51.80}})
            check(std::abs(top(x,0)-top(x,680)-drop)<.12,"Outboard crown");
        check(std::abs(top(1025,0)-top(1025,680)-49.91)<.12,"Aft shoulder");
        check(std::abs(top(860,550)-top(860,600)-11.334)<.01,"Axle fold");
        check(std::abs(top(450,0)-940.506)<.01&&std::abs(top(660,0)-974.581)<.01,
              "Moved centreline");
        check(std::abs(top(450,530)-908.02)<.10&&std::abs(top(660,650)-928.77)<.10,
              "Shoulder path");
        check(std::abs(top(860,400)-992.386)<.01&&std::abs(top(860,550)-976.994)<.01,
              "Moved gauge");
        const auto& crown=lid.at(side);
        const auto& wing=lid.at(2+side);
        check(crown.spansU()==wing.spansU(),"Shoulder charts");
        const double end=crown.spansV();
        for(int j=1;j<4*crown.spansU();++j){
            const double u=.25*j,d=.0001;
            const V p=crown.at(u,end);
            check(length(p-wing.at(u,0.))<1.e-7,"Split shoulder");
            if(p.x<310.||p.x>1110.)continue;
            const auto along=crown.at(u+d,end)-crown.at(u-d,end);
            const auto a=normalize(cross(along,p-crown.at(u,end-d)));
            const auto b=normalize(cross(along,wing.at(u,d)-p));
            check(dot(a,b)>std::cos(.16*deg),"Shoulder normal turn");
        }
        check(std::abs(height(wing,450,sign*765)-887.59)<.10&&
              std::abs(height(wing,660,sign*765)-924.13)<.10,"Shoulder run-out");
        for(int x=320;x<=1040;x+=15){
            double prev=top(x,400.),pitch=0.;
            double section[80]={prev};
            auto outerY=[&](const Patch& face){
                double lo=0.,hi=face.spansU();
                const double v=face.spansV();
                for(int i=0;i<35;++i){
                    const double u=(lo+hi)*.5;
                    if(face.at(u,v).x<x)lo=u;else hi=u;
                }
                return sign*face.at((lo+hi)*.5,v).y;
            };
            const double joint=outerY(crown),rim=outerY(wing);
            for(int y=405;y<=795;y+=5){
                const double z=y<joint?top(x,y):height(wing,x,sign*y);
                // The last 25 mm over the lamp turn down faster than
                // the crown. Check that roll all the way to this cut.
                const bool lip=y>rim-25.;
                check(prev>z&&prev-z<(lip?3.1:1.8),"Shoulder reversal or excessive pitch");
                const int i=(y-400)/5;
                section[i]=z;
                if(i>=4){
                    // Limit the change in pitch on adjacent 20 mm chords.
                    double angle=std::atan((section[i-4]-z)/20.);
                    const double limit=lip?.068:(y>760?.045:.042);
                    if(i>4)check(std::abs(angle-pitch)<limit,"Abrupt shoulder turn");
                    // Spread the highlight as the crest runs into the ledge.
                    if(x>=450&&x<=660&&y>=565&&y<=645)
                        check(std::abs(angle-pitch)<2.*deg,"Sharp turn above headlamp");
                    pitch=angle;
                }
                prev=z;
            }
        }
        const double fall=top(540.,585.)-top(540.,625.);
        check(fall>3.5&&fall<3.8,"Lamp ledge fall");
        const double back=height(lid.at(6+side),890,sign*770);
        const double outer=height(wing,890,sign*770);
        const double inner=height(web.at(12+side),890,sign*770);
        check(std::abs(outer-back-1.18)<.001,"Wing thickness");
        check(std::abs(back-inner-19.93)<.35,"Wing cavity");
        // The web follows the shoulder on each side of the access window.
        struct Seat{int index;double x,y,gap;};
        for(auto [i,x,y,gap]:{Seat{10,450,575,6.71},Seat{10,650,590,4.70},Seat{12,960,655,8.73}}){
            const double under=height(lid.at(4+side),x,sign*y);
            const double front=height(web.at(i+side),x,sign*y);
            check(std::abs(top(x,y)-under-1.18)<.001,"Outer draw thickness");
            check(std::abs(front-height(web.at(24+i+side),x,sign*y)-1.18)<.001,"Web draw thickness");
            check(std::abs(under-front-gap)<.35,"Shoulder cavity");
        }
    }
    std::cout<<"Hood roll, axle fold and paired draw checked on both sides\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
