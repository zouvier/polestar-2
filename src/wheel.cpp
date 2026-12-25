#include "p2/wheel.hpp"
#include "p2/rolling.hpp"
#include <manifold/polygon.h>
#include <algorithm>
#include <cmath>

namespace p2 {
Poly Feature::perimeter(double step)const{
    auto border=roundCorners(path,corner,4);
    border.push_back(border.front());
    auto line=roundedPath(border,step);
    line.pop_back();
    return line;
}
double Forging::rise(double r)const{
    return mix(wheel.et+31,wheel.half()+9,ease((r/wheel.rimRadius()-.17)/.68));
}
Poly Forging::hub()const{
    double h=rise(root()),et=wheel.et;
    double seat=std::max(67.8,73.35*scale);
    return {{root(),h},{seat+.18,et+33.7},{seat,et+23.5},
           {33,et+23.5},{Car::hubDiameter/2,et+22.},{Car::hubDiameter/2,et},
           {seat,et},{root(),h-gauge}};
}
Poly Forging::barrel()const{
    double lip=wheel.half(),z=rise(edge()),r=wheel.rimRadius();
    return {{edge(),z},{r-1,lip+12},{r+6,lip+12},{r+9,lip+12.6},{r+13,lip+9},
          {r+13,lip+5},{r,lip},
          // Opposed bead seats, short humps and the mounting well. These
          // unmeasured profiles also carry the angled valve counterbore.
          {r-1.1,lip-13},{r-.7,lip-14.5},{r+.65,lip-17},{r,lip-19.5},
          {r-2,lip-24.2},{r-4.6,lip-29},{r-6.5,lip-34},{r-7.15,lip-40},
          {r-7.15,lip-60},{r-5.95,lip-71},{r-4.37,-lip+58},{r-2,-lip+31},
          {r,-lip+19.5},{r+.65,-lip+17},{r-.7,-lip+14.5},{r-1.1,-lip+13},
          {r,-lip},{r+13,-lip-5},{r+13,-lip-7},{r+9,-lip-10},
          {r-7,-lip-10},{r-11,-lip-6},{r-11,-lip+26},{r-16,-lip+40},{r-16,lip-39},
          {r-10,lip-23},{edge(),z-gauge}};
}
Poly capMark(){
    return {{-25,0},{-3,3.2},{0,24},{3,3.2},{25,0},{3,-3.2},{0,-24},{-3,-3.2}};
}
// The factory motif has four polished forks and four pairs of dark
// ribs. The other motifs are generic studies at the selected dimensions.
Forging::Forging(const Wheel& w,const std::string& design):wheel(w),scale(w.rimRadius()/254.),count(4),phi(48.*deg){
    auto mark=[&](Poly points,double radius,double height=-gauge){
        for(auto& p:points)p=p*scale;
        (height<0?holes:lands).push_back({std::move(points),radius*scale,height});
    };
    auto sector=[&](const Poly& angles,double radius,double height=-gauge){
        Poly points;
        for(auto p:angles)points.push_back(polar(p.x,p.y*deg));
        mark(std::move(points),radius,height);
    };
    if(design=="split"){
        count=5;phi=17*deg;
        sector({{108,-1},{143,-4},{230,-9},{242,-8},{242,0},{242,8},{230,9},{143,4},{108,1}},4.);
        sector({{89,28},{112,24},{180,20},{235,19},{242,22},{242,34},{242,46},{242,50},
                {235,53},{180,52},{112,48},{89,44}},6.);
        for(double s:{-1.,1.})
            sector({{87,11.*s},{137,9.*s},{238,11.2*s},{243,14.*s},
                    {235,15.7*s},{146,15.4*s},{88,14.5*s}},3.,1.9);
        return;
    }
    if(design=="turbine"){
        count=9;phi=8*deg;
        sector({{96,5},{124,6},{189,11},{237,14},{242,17},{242,26},{239,30},
                {205,30},{147,27},{104,24},{88,20},{87,11}},5.);
        sector({{86,-5},{148,-4.2},{209,-1},{241,1},{241,9.5},{161,4},{98,1},{85,.1}},4.,1.9);
        return;
    }
    if(design=="radial"){
        count=10;phi=6.*deg;
        sector({{96,10},{115,8},{227,6.6},{240,8},{242,18},{240,28},{227,29.4},
                {115,28},{96,26},{89,19}},6.);
        sector({{88,-3},{166,-2.6},{242,-2.3},{242,2.3},{166,2.6},{88,3}},3.,2.2);
        return;
    }
    // MY24 4-Multi. Inferred frontal sections only. The dark cheeks
    // between the milled fork and the throat are part of the web.
    mark({{133.,4.},{133.,-4.},{138.,-8.8},{181.,-29.4},{188.,-31.},
          {222.,-27.4},{240.,-25.},{242.,0.},{240.,25.},{222.,27.4},
          {188.,31.},{181.,29.4},{138.,8.8}},6.);
    // In-plane longitudinal and transverse coordinates along a bisector. Each pair of
    // dark ribs encloses a narrow slot, with a later start to either side.
    auto across=[](Poly path,double hand){
        for(auto& p:path)p=P{p.x+p.y,hand*(p.x-p.y)}/std::sqrt(2.);
        return path;
    };
    for(double hand:{-1.,1.})
        mark(across({{115.,24.},{115.,29.},{127.,44.},{137.,50.},
             {163.,53.},{214.,58.8},{232.,59.5},{236.,54.},{241.,31.},
             {240.,25.},{219.,24.5},{133.,24.}},hand),6.);
    mark(across({{108.,-3.7},{114.,-5.3},{140.,-6.5},{186.,-7.3},
          {236.,-8.1},{243.,-7.4},{243.,7.4},{236.,8.1},{186.,7.3},
          {140.,6.5},{114.,5.3},{108.,3.7}},-1.),3.);
    mark({{82.,-7.65},{99.,-7.9},{219.,-112.25},{229.,-92.8},{234.,-79.},
          {237.6,-66.8},{232.,-61.9},{134.,-11.55},{128.,-7.},{128.,7.},
          {134.,11.55},{232.,61.9},{237.6,66.8},{234.,79.},{229.,92.8},
          {219.,112.25},{99.,7.9},{82.,7.65}},5.,1.9);
    for(double hand:{-1.,1.})
        mark(across({{80.,10.8},{102.,12.3},{143.,13.8},{232.,14.7},
             {245.,15.4},{244.,19.4},{146.,18.6},{102.,17.4},{80.,14.}},hand),2.,2.2);
}

Solid wheelMesh(const Forging& rim){
    Net body;
    constexpr double chord=8.2;
    constexpr int samples=256;
    const auto circle=[](double r){return ellipse({0.,0.},{r,r},samples);};
    auto place=[&](P q,double height){return V{q.x,rim.rise(length(q))+height,q.y};};
    auto turn=[&](Poly profile,bool hub){
        for(size_t i=1;i<profile.size();i++){
            auto at=[&](size_t k,int j){
                auto p=polar(profile[k].x,2.*pi*(j%samples)/samples);
                return V{p.x,profile[k].y,p.y};
            };
            for(int j=0;j<samples;++j)
                body.quad(at(i-1,j),at(i-1,j+1),at(i,j+1),at(i,j),hub);
        }
    };
    turn(rim.hub(),true);turn(rim.barrel(),false);
    auto hub=circle(rim.root());
    std::reverse(hub.begin(),hub.end());
    manifold::Polygons loops{circle(rim.edge()),hub};
    auto plane=[&](const manifold::Polygons& limits,double height,bool front){
        Poly all;
        for(auto& poly:limits)all.insert(all.end(),poly.begin(),poly.end());
        // The same stopping rule is used on either side of an edge.
        // No hanging vertices on the web or along a punched opening.
        auto triangle=[&](auto&& self,P a,P b,P c)->void{
            double u=length(a-b),v=length(b-c),w=length(c-a);
            if(std::max({u,v,w})>chord){
                if(v>u&&v>=w){auto m=(b+c)*.5;self(self,b,m,a);self(self,m,c,a);}
                else if(w>u){auto m=(c+a)*.5;self(self,c,m,b);self(self,m,a,b);}
                else {auto m=(a+b)*.5;self(self,a,m,c);self(self,m,b,c);}
                return;
            }
            body.quad(place(a,height),place(b,height),place(c,height),place(a,height),front);
        };
        for(auto t:manifold::Triangulate(limits,-1.,false))triangle(triangle,all[t.x],all[t.y],all[t.z]);
    };
    auto features=[&](const std::vector<Feature>& list){
        for(int i=0;i<rim.count;i++)for(auto& mark:list){
            double theta=i*rim.period();
            Poly path=mark.perimeter(6.);
            for(auto& p:path)p=polar(length(p),std::atan2(p.y,p.x)+theta);
            double area=0.;
            for(size_t j=0;j<path.size();j++)area+=cross(path[j],path[(j+1)%path.size()]);
            if(area>0.)std::reverse(path.begin(),path.end());
            for(size_t j=0;j<path.size();j++){
                auto a=path[j],b=path[(j+1)%path.size()];
                body.quad(place(a,0.),place(b,0.),place(b,mark.height),place(a,mark.height));
            }
            loops.push_back(path);
            if(mark.height>0){
                std::reverse(path.begin(),path.end());plane({path},mark.height,true);
            }
        }
    };
    features(rim.holes);
    plane(loops,-rim.gauge,false);
    features(rim.lands);
    plane(loops,0.,true);
    auto solid=body.solid("Forged rim");
    if(solid.Genus()!=int(rim.holes.size())*rim.count+1)
        throw std::runtime_error("Unexpected wheel web topology");
    return rolling::drill(solid,rim.wheel.et);
}
} // namespace p2
