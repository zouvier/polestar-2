#include "p2/rockers.hpp"
#include "p2/panels.hpp"
#include "p2/mirrors.hpp"
#include <algorithm>
#include <stdexcept>

namespace p2 {
namespace {
using Solids=std::vector<Solid>;
void addBoth(Solids& out,const Solid& s) {out.push_back(s);out.push_back(mirror(s));}
Solid printWheel(const Axle& a,const std::string& design,bool stock) {
    double r=a.wheel.rimRadius(),R=a.wheel.radius(),b=a.wheel.casingWidth(stock)*.5;
    double f=a.wheel.half()+10;
    // Integrate a hidden hub into the body. This intentional web and the
    // filled barrel are exclusive to the single-piece display print.
    double bottom=Car::centerZ+a.nominalDelta();
    auto profile=Poly{{0,535-a.center()},{79,535-a.center()},{79,-b+22},{r-45,-b+22},
          {r,-b+14},{r+23,-b+3},{r+(R-r)*.48,-b},{R-21,-b+4},{R-6,-b+16},
          {R,-b+33},{R,-.44*b-6},{R-7,-.44*b-5},{R-7,-.44*b+5},{R,-.44*b+6},
          {R,.44*b-6},{R-7,.44*b-5},{R-7,.44*b+5},{R,.44*b+6},
          {R,b-33},{R-6,b-16},{R-21,b-4},{r+(R-r)*.48,b},{r+23,b-3},{r+14,f-6},
          {r+10,f+1},{r-8,f+1},{r-13,f-4},{r-15,f-40},{98,f-40},{74,f-31},{71,f-15},
          {34,f-15},{31,f-9},{0,f-9}};
    auto wheel=revolved(profile,160);
    auto floorCut=box({0,0,-bottom-100},{1000,800,200});
    wheel=wheel-floorCut;
    Solids join{wheel};
    auto add=[&](Poly p,double angle,double h){
        auto s=sectionPrism(p,f-47,f+h).Scale({r/254,1,r/254}).Rotate(0,angle,0);
        join.push_back(s);
    };
    if(design=="performance"){
        for(int i=0;i<4;i++){
            add({{55,-15},{88,-14},{222,-126},{245,-62},{140,-7},{136,0},{140,7},{245,62},
                 {222,126},{88,14},{55,15}},i*90,-2);
            for(double s:{-1.,1.})add({{50,s*3},{248,s*6},{248,s*23},{63,s*21}},i*90+45,-8);
        }
    }else{
        int count=design=="turbine"?9:10;
        for(int k=0;k<count;k++){
            double d=design=="turbine"?37:0;
            double spread=design=="split"?(k%2?1.:-1.)*7:0;
            add({{54,-15},{249,d-14},{249,d+14},{54,15}},k*360./count+spread,-2);
        }
    }
    Solids wells;
    for(int j=0;j<5;++j){
        double a=pi/2+j*2*pi/5;
        wells.push_back(cylinderY(9.6,f-29,f+6,54*std::cos(a),54*std::sin(a),24));
    }
    return checked(unite(join)-unite(wells),"One-piece wheel").Translate({a.x(),a.center(),Car::centerZ});
}
// A rounded scribe centred on each spline joint. Simplify only the
// cutting path. Individual round-ended segments handle the sharp turns
// around lamp pockets without folding a swept tube back over itself.
void creases(const Skin& skin,Solids& cuts) {
    // Match the one-piece blank at the same XZ stations. The
    // independent sheet assembly has deeper shoulder folds that
    // would bury a scribe and leave hidden tunnels in this blank.
    auto paths=panelSeams(skin,SeamTarget::PrintBlank);
    for(size_t k=0;k<paths.size();++k){
        auto& line=paths[k];
        auto wedge=[&](auto&& self,size_t i,size_t j)->void{
            auto c=line[j]-line[i];
            double span=dot(c,c),worst=.48;
            size_t split=0;
            for(size_t q=i+1;q<j;q++){
                auto v=line[q]-line[i];
                double e=length(v-c*(span>1.e-8?clamp(dot(v,c)/span):0.));
                if(e>worst){worst=e;split=q;}
            }
            if(split){self(self,i,split);self(self,split,j);}
            else if(span>.01)cuts.push_back(capsule(line[i],line[j],k==17?7.25:9.5,12));
        };
        wedge(wedge,0,line.size()-1);
    }
}
void trim(const Skin& skin,const Model& exterior,Solids& add){
    Project side{skin.raw,View::Side};
    for(auto& p:exterior.parts){
        if(p.name=="Roof antenna"){
            // The 35 mm downward sweep can yield a second positive shell
            // inside the convex envelope. Union every shell before the roof
            // clips the fin. Never discard a disconnected piece by size.
            auto hull=checked(Solid::Hull({p.solid,p.solid.Translate({0,0,-35})}),"Roof antenna hull");
            auto shells=hull.Decompose();
            for(auto& shell:shells)checked(shell,"Roof antenna hull shell");
            auto fin=checked(unite(shells),"Roof antenna print");
            if(fin.Decompose().size()!=1||fin.Genus()!=0)
                throw std::runtime_error("Roof antenna print must be one genus-zero solid");
            add.push_back(fin);
        }
        if(p.name=="Housing R"){
            addBoth(add,mirrors::printHead());
            addBoth(add,capsule({1667,832,928},mirrors::hinge+V{0.,0.,44.},43.,24));
        }
    }
    for(auto [x,z]:{P{2265,924},P{3233,946}}){
        addBoth(add,side.badge(rect(x-122,z-21.5,x+122,z+21.5,16,6),30,53,13));
    }
    for(double x:{Car::front,Car::rear}){
        double r=Car::opening(x),h=r+Car::flare(x);
        Poly in,out;
        for(int i=-4;i<=108;i++){
            double t=pi*clamp(i/104.);
            auto o=P{x,Car::centerZ-21.*std::max({-i,0,i-104})};
            in.push_back(o+polar(r-2.7,t));out.push_back(o+polar(h,t));
        }
        addBoth(add,side.web(in,out,10.8,33.,3));
    }
    Poly top=panelRocker(),sill;
    for(auto p:top)sill.push_back({p.x,rockers::split(p.x)});
    addBoth(add,side.web(sill,top,10,31,5));
}
void rebates(const Skin& skin,Solids& subtract) {
    Project side{skin.raw,View::Side},top{skin.raw,View::Top},nose{skin.raw,View::Nose},tail{skin.raw,View::Tail};
    addBoth(subtract,side.badge(roundCorners({{1445,985},{1590,1070},{1855,1234},{2017,1318},
        {2158,1348},{2528,1357},{2420,1017}},28),26,43,24));
    addBoth(subtract,side.badge(roundCorners({{2553,1023},{2584,1360},{2810,1361},{3124,1349},
        {3344,1297},{3340,1132},{3085,1053}},34),26,43,24));
    addBoth(subtract,side.badge(roundCorners({{3385,1152},{3385,1292},{3456,1264},{3460,1182}},19),26,43,17));
    auto glass=[&](double x0,double x1,double y0,double y1,double curve0,double curve1,bool canopy=false){
        Poly fore,aft;
        for(int i=-33;i<=33;i++) {
            double t=i/33.,u=std::abs(t);
            fore.emplace_back(x0+curve0*t*t+36*std::pow(u,18.),y0*t);
            double end=canopy?panoRearX(t)-18.:x1+curve1*t*t;
            aft.emplace_back(end-33*std::pow(u,18.),y1*t);
        }
        subtract.push_back(top.web(fore,aft,30,42,46));
    };
    glass(1140,1835,686,588,157,104);
    glass(2048,0,570,535,65,0,true);
    glass(3592,4236,547,608,-16,-30);
    creases(skin,subtract);
    // Projected front and rear recesses are for display only.
    subtract.push_back(nose.badge(roundCorners({{-480,747},{480,747},{473,629},{366,553},{-366,553},
          {-473,629}},20),24,46,19));
    addBoth(subtract,nose.badge(roundCorners({{510,744},{635,775},{820,815},{873,814},{860,741},
          {826,640},{662,620},{576,684},{508,685}},13),26,57,12));
    subtract.push_back(nose.badge({{-555,309},{555,309},{515,376},{-515,376}},21,48,19));
    addBoth(subtract,nose.badge(roundCorners({{665,375},{781,579},{800,566},{798,323},
          {775,312},{690,353}},24),22,53,16));
    subtract.push_back(tail.badge(rect(-725,820,725,866,18),28,50,14));
    addBoth(subtract,tail.badge(roundCorners({{390,1009},{817,1006},{858,991},{848,936},{811,825},
            {665,824},{669,957},{413,964}},12),24,54,11));
    subtract.push_back(tail.badge(rect(-176,466,176,585,13),24,45,12));
    addBoth(subtract,tail.badge({{468,508},{736,500},{787,474},{793,450},{497,466}},17,37,12));
}
} // namespace
Solid buildPrint(const Skin& skin,const Model& outside,const Setup& setup) {
    Solids add,remove;
    trim(skin,outside,add);
    for(auto a:{setup.front,setup.rear})addBoth(add,printWheel(a,setup.design,setup.isStock()));
    rebates(skin,remove);
    auto print=checked(skin.cut-unite(remove),"Panel reveals");
    add.push_back(print);
    print=checked(unite(add),"Trim and wheel union");
    Project nose{skin.raw,View::Nose},tail{skin.raw,View::Tail};
    Solids details{print};
    // Integral relief across the closed panel and the daytime lamps.
    details.push_back(nose.badge({{-443,721},{443,721},{436,645},{380,607},{-380,607},{-436,645}},-5,35,21));
    details.push_back(nose.badge(rect(-60,626,60,711,8),6,27,14));
    addBoth(details,nose.badge({{513,699},{807,721},{809,744},{516,718}},-2,51,12));
    addBoth(details,nose.badge({{784,646},{805,645},{829,805},{805,799}},-1,51,11));
    for(double z:{328.,353.})
        details.push_back(nose.badge(rect(-496,z-6.5,496,z+6.5,4.5),-5,34,16));
    // Recessed light bar with a raised continuous central rib.
    details.push_back(tail.badge(rect(-724,836,724,852,6),-4,32,16));
    addBoth(details,tail.badge({{417,991},{706,988},{748,980},{750,917},{735,916},{726,968},{439,973}},-4,33,11));
    addBoth(details,nose.badge(rect(736,367,783,395,8),-8,33,9));
    // Broaden the emblem to make the relief legible on the miniature.
    Poly star{{-60,0},{-12,10},{0,56},{12,10},{60,0},{12,-9},{0,-56},{-12,-9}};
    Poly front,rear;
    for(auto p:star){front.push_back({p.x*.78+88,p.y*.92});rear.push_back({p.x,921+p.y*.85});}
    Project top{skin.raw,View::Top};
    details.push_back(top.badge(front,10,25,7));
    details.push_back(tail.badge(rear,10,25,7));
    // At vehicle scale, reserve enough tolerance for a float32 STL
    // round-trip. Collapsing only degeneracies keeps the character lines.
    print=checked(unite(details).WithPrecision(2e-7).RemoveDegenerates(),"Single print");
    auto shells=print.Decompose();
    if(shells.size()!=1 || print.Genus()!=0){
        std::string error="Print must have one connected genus-zero skin. Genus "+std::to_string(print.Genus())+". Volumes in mm^3:";
        for(auto& component:shells){
            auto a=low(component),b=high(component);
            error+=" "+std::to_string(component.Volume())+" [";
            for(int i=0;i<3;i++)error+=std::to_string(a[i])+","+std::to_string(b[i])+" ";
            error+="]";
        }
        throw std::runtime_error(error);
    }
    return print;
}
} // namespace p2
