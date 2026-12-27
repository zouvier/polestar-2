// Model-only regression for the second rocker heel. Dimensions are estimates.
#include "p2/closures.hpp"
#include "p2/rockers.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
using Slot=openings::Slot;
using std::string;

void check(bool ok,const string& issue){
    if(!ok)throw std::runtime_error(issue);
}
Slot secondWell(const string& side){
    auto ribs=rockers::returns("Lower sill "+side);
    auto it=std::find_if(ribs.begin(),ribs.end(),[](auto& w){return w.frame.origin.x==1362.;});
    check(it!=ribs.end()&&it->loop.size()==13&&it->start==-10.3&&it->end==13.5,"Missing return");
    return *it;
}
// Shortest distance between opposing sides, for an already validated simple loop.
double web(const Poly& p){
    auto distance=[](P a,P b,P x){
        auto e=b-a;
        return length(a+clamp(dot(x-a,e)/dot(e,e))*e-x);
    };
    double w=1.e6;
    for(int i=1;i<=5;i++)for(int j=9;j<=11;j++){
        auto a=p[i],b=p[i+1],c=p[j],d=p[j+1];
        w=std::min({w,distance(a,b,c),distance(a,b,d),distance(c,d,a),distance(c,d,b)});
    }
    return w;
}
// Find the nearest *exit*, so added material beyond an intervening void gets no credit.
double thickness(const Solid& body,V point,V inward){
    auto hits=body.RayCast(point-.01*inward,point+48.*inward);
    check(hits.size()>=2&&hits[0].crossing==1&&hits[1].crossing==-1&&
          length(hits[0].position-point)<1.e-6&&dot(hits[0].normal,inward)<-.999999,"Missing normal entry");
    return length(hits[1].position-hits[0].position);
}
V through(const Slot& s,int face){
    P d=s.loop[face+1]-s.loop[face];
    auto& f=s.frame;
    double hand=f.origin.y>0?1.:-1.;
    return hand*normalize(cross(f.normal,d.x*f.u+d.y*f.v));
}
double normals(const Slot& w,const Solid& sill,int face){
    auto a=w.loop[face],b=w.loop[face+1];
    auto dir=through(w,face);
    double thin=100.;
    for(double z:{-9.,-8.,-6.,-4.,-2.,-.25,.925,2.,4.,5.}){
        for(int i=0;i<24;i++){
            auto p=w.frame.at(a+(i+.37)/24.*(b-a),z);
            thin=std::min(thin,thickness(sill,p,dir));
        }
    }
    return thin;
}
// At the top, a deliberate door-hem cutback clips the panel. Check the
// full surviving Q volume separately from the uncut band around the cap.
Solid stockReturn(double hand){
    openings::Plane wall{{1362.,hand*820.,274.32},{.024,-hand*.085,1.}};
    Poly plan{{1352.,814.8},{1354.24,814.8},{1354.24,817.28},{1354.56,817.8},
              {1355.52,818.76},{1357.4,819.12},{1359.,820.4},{1373.85,820.4},
              {1373.85,822.45},{1357.3,822.45},{1355.11,819.5},{1353.65,817.14},{1352.,816.98}};
    for(auto& p:plan){
        auto d=V{p.x,hand*p.y,274.32}-wall.origin;
        p={dot(d,wall.u),dot(d,wall.v)};
    }
    return prism(plan,-10.3,23.8).Transform(wall.matrix());
}
Solid doorRelief(double hand){
    openings::Plane f{{0.,815.*hand,0.},{0.,-1.,0.}};
    Poly path{{1330.2,291.},{1330.2,285.},{1333.5,280.},{1352.9,280.},{1355.4,284.5},{1355.4,291.}};
    return prism(path,-5.,10.).Transform(f.matrix());
}
bool emptyVolume(const Solid& solid){
    check(solid.Status()==Solid::Error::NoError,"Invalid difference");
    return solid.IsEmpty()||std::abs(solid.Volume())<1.e-6;
}
void wallCheck(const Slot& w,const Solid& sill){
    check(web(w.loop)>.4257486,"Thinned projected web");
    double hand=w.frame.origin.y>0?1.:-1.;
    auto cut=doorRelief(hand),remaining=stockReturn(hand)-cut;
    check(emptyVolume(remaining-sill),"Missing stock wall material");
    check(emptyVolume(sill^cut),"Blocked door cutback");
    for(int k:{2,3,4,9,10,11})check(normals(w,sill,k)>.4257486,"Thinned solid web");
    auto a=w.loop[10],d=w.loop[11]-a;
    double t=dot(w.loop[3]-a,d)/dot(d,d);
    check(t>0.&&t<1.,"Bad corner projection");
    for(double z:{-9.,-8.,-.2,.935,5.}){
        auto foot=w.frame.at(a+t*d,z);
        check(std::abs(thickness(sill,foot,through(w,10))-web(w.loop))<1.e-6,"Missing material at minimum");
    }
}
void capCheck(const Solid& cap,double hand,int position){
    check(cap.Genus()==0&&cap.Volume()>0.&&cap.Decompose().size()==1,"Bad clip");
    V axis{0.,hand,0.},origin{position==2?1362.:1320.,0.,274.32};
    constexpr double bevel=.89;
    for(int i=0;i<48;i++){
        // Stay on the flat of each facet, accounting for its polygonal apothem.
        double theta=(i+.5)*pi/24.;
        V radial{std::cos(theta),0.,std::sin(theta)};
        double c=std::cos(pi/48.);
        auto span=[&](double r){
            auto p=origin+radial*(r*c);
            auto hits=cap.RayCast(p+816.*axis,p+819.*axis);
            check(hits.size()==2&&std::abs(dot(hits[0].position,axis)-816.19)<1.e-6,"Lost bearing face");
            return dot(hits[1].position,axis);
        };
        check(std::abs(span(7.299)-(818.3-bevel+.001))<1.e-6&&
              std::abs(span(7.3-bevel-.01)-818.3)<1.e-6,"Wrong bevel");
        for(double t:{.001,.5,.999}){
            auto p=origin+radial*((7.3-t*bevel)*c)+axis*(818.3-(1.-t)*bevel);
            V in=-normalize(radial+c*axis);
            double chord=thickness(cap,p,in);
            check(std::abs(chord*dot(-in,axis)-(dot(p,axis)-816.19))<1.e-6,"Unsupported bevel");
        }
    }
}
} // namespace

int main()try{
    Model clips;
    rockers::add(clips);
    int count=0;
    for(auto& panel:claddingPatches(buildSkin()))if(panel.name.starts_with("Lower sill ")){
        auto side=panel.name.substr(panel.name.size()-1);
        auto sill=rockers::mould(sampleBand(panel.faces,4,4),panel.name);
        check(sill.Genus()==7&&sill.Decompose().size()==1,"Bad sill");
        auto w=secondWell(side);
        wallCheck(w,sill);
        for(int number:{1,2}){
            auto name="Front rocker heel clip "+std::to_string(number)+" "+side;
            auto p=std::find_if(clips.parts.begin(),clips.parts.end(),[&](auto& piece){return piece.name==name;});
            check(p!=clips.parts.end()&&p->basis.find("Hypothetical")!=string::npos,"Missing estimated clip");
            capCheck(p->solid,side=="R"?1.:-1.,number);
            ++count;
        }
        std::cout<<panel.name<<" web "<<web(w.loop)<<" mm, 1445 wall and 288 bevel normal rays passed\n";
    }
    check(count==4,"Heel inventory");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
