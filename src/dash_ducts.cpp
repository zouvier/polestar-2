#include "dash_ducts.hpp"
#include "cockpit_frame.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2::ducts {
namespace {
// The MY24 donor shows a split inlet beneath the demister and a low
// rectangular register. The open earlier LHD donor shows three throats
// there, corresponding to the foam on the earlier climate box. Cross
// sections, seals, individual branch paths and mounts are estimates.
constexpr V X{1.,0.,0.},Y{0.,1.,0.},Z{0.,0.,1.};
struct Section {
    V p,u,v;
    double a,b,r;
    Loop ring(double inset)const{
        Loop row;
        for(auto t:rect(inset-a,inset-b,a-inset,b-inset,r-inset,5))
            row.push_back(p+t.x*u+t.y*v);
        return row;
    }
};
using Path=std::vector<Section>;
Solid sleeve(const Path& path,double wall=2.35){
    Bands loops;
    for(const auto& s:path)loops.push_back(s.ring(0.));
    for(auto i=path.rbegin();i!=path.rend();++i)loops.push_back(i->ring(wall));
    return loftRings(loops,false);
}
void put(Model& m,const std::string& name,Mat mat,Solid body){
    m.add("Cockpit",name,mat,body,Print::Skip,
          "Duct study. Visible port layout from donor parts. Internal paths, sections and mounting unverified.");
}
Path elbow(double y,double half){
    Path line;
    for(int i=0;i<=12;i++){
        double a=i*pi/24.;
        V v=-X*std::sin(a)+Z*std::cos(a);
        line.push_back({V{1445.,y,816.}-44.*v,Y,v,half,20.,5.4});
    }
    return line;
}
void facePorts(Model& m){
    // The paired register and its foam remain separate from the
    // independently pierced climate case. The centre channel is wider.
    auto rim=[](double d){
        return rect(-112.+d,740.+d,112.-d,802.-d,8.-d,7);
    };
    auto plate=[](Poly p,double a,double b){return prism(p,a,b-a).Rotate(90,0,90);};
    auto profile=[&](double a,double b,double inset){
        auto body=plate(rim(inset),a,b);
        for(double s:{-1.,0.,1.}){
            double c=s*81.,w=s?19.7:47.7;
            body-=plate(rect(c-w,753.7,c+w,790.3,4.1),a-1.,b+1.);
        }
        return body;
    };
    put(m,"Climate face register",Black,profile(1426.56,1439.8,0.));
    put(m,"Climate face gasket",Seal,profile(1440.35,1444.42,.95));
}
void outside(Model& m,double s){
    auto line=elbow(s*81.,22.);
    bool left=s<0.;
    double y=s*(518.+.58*(spigot(left)-518.));
    double b=.58*halfWidth(left);
    auto end=instrument::point({1449.35,y,827.});
    for(int i=0;i<=12;i++){
        double a=i*pi/24.;
        V u=Y*std::cos(a)-s*Z*std::sin(a);
        line.push_back({V{1489.,s*131.,867.}-s*50.*u,u,-X,22.,20.,6.});
    }
    double r=46.;
    for(int j=1;j<=20;j++){
        double t=j/20.;
        line.push_back({V{mix(1489.,end.x-r,t),mix(s*131.,y-s*r,t),mix(917.,end.z,t)+7.*std::sin(t*pi)},
                        -s*Z,-X,22.-t*3.,20.-t*3.,6.});
    }
    for(int j=1;j<=16;j++){
        double a=j*pi/32.,t=ease(j/16.);
        V v=-X*std::cos(a)+s*Y*std::sin(a);
        V p=end-s*r*Y+r*v;
        V u=-s*instrument::direction(Z);
        line.push_back({p,u,v,mix(19.,16.,t),mix(17.,b+2.1,t),mix(6.,5.,t)});
    }
    put(m,std::string("Climate face branch ")+(left?"L":"R"),WheelWell,sleeve(line));
}
void middle(Model& m){
    auto line=elbow(0.,50.);
    line.push_back({{1489.,0.,903.},Y,-X,51.,20.,6.});
    line.push_back({{1495.,0.,952.},Y,-X,58.,21.,7.});
    line.push_back({{1503.,0.,979.},Y,-X,92.,22.,8.});
    line.push_back({{1510.,0.,996.},Y,-X,104.,22.,8.});
    V n=instrument::direction({-1.,0.,.206});
    auto target=instrument::point({1446.,0.,999.-.206*166.-34.});
    line.push_back({target-Z*.81,Y,n,107.,22.,8.});
    put(m,"Climate centre riser",WheelWell,sleeve(line));
}

// The terminal flares are laid out on the pad surface, following its
// installed pitch and the outboard taper. Sampling the finished lands
// keeps the removable parts off the underside of the fascia.
using Pad=V(*)(V);
V seat(Pad pad,double x,double y,double h){
    auto p=pad({x,y,h});
    if(std::abs(p.y)>518.)
        p.y=std::copysign(518.+(std::abs(p.y)-518.)*.58,p.y);
    return instrument::point(p);
}
void demister(Model& m,double s,Pad pad){
    auto name=std::string(s<0.?"Left demister ":"Right demister ");
    auto panel=[](double x,double a,double y,double b,double r){
        return rect(x-a,y-b,x+a,y+b,r,5);
    };
    auto base=prism(panel(1303.,42.8,47.5,46.35,6.),901.64,93.);
    base-=prism(panel(1303.,40.35,47.5,43.9,4.),900.5,91.4);
    base-=prism(panel(1281.5,9.5,54.,32.,4.),990.5,7.);
    base-=prism(panel(1317.,15.9,54.,32.,4.),990.5,7.);
    base-=sectionPrism(panel(1315.,17.,963.,14.,3.5),90.,96.);
    put(m,name+"chamber",WheelWell,s<0.?mirror(base):base);
    auto rail=seat(pad,1195.,s*54.,-39.25);
    auto centre=seat(pad,1237.,s*72.,-25.1);
    auto nx=instrument::direction(X+.239*Z);
    put(m,name+"rail feed",WheelWell,sleeve({{{1281.5,s*54.,995.26},X,Y,11.6,34.3,4.7},
         {{1281.7,s*54.,1004.},X,Y,10.,36.,4.4},{rail,nx,Y,8.3,38.,4.}},2.1));
    put(m,name+"pad feed",WheelWell,sleeve({{{1317.,s*54.,995.26},X,Y,18.2,34.3,5.},
         {{1319.,s*62.,1017.},X,Y,16.5,41.8,5.5},{centre,nx,Y,13.9,46.1,5.}},2.1));

    auto land=[&](double x,double y){return seat(pad,x,s*y,-23.55);};
    auto top=land(1394.,581.);
    V u=-s*(land(1417.,581.)-land(1371.,581.))/28.;
    V v=-(land(1394.,597.)-land(1394.,565.))/19.;
    Path arm;
    // Curved side branches run above the face ducts and follow the glass.
    for(int i=0;i<=26;++i){
        double k=i/26.;
        auto p=V{mix(1315.,top.x,ease(k)),mix(94.55,std::abs(top.y)-31.,k)*s,963.};
        arm.push_back({p,-s*X,Z,mix(19.2,14.,k),mix(16.2,9.5,k),4.4});
    }
    for(int j=1;j<=12;++j){
        double a=j*pi/24.;
        V axis=std::cos(a)*Z-s*std::sin(a)*Y;
        arm.push_back({V{top.x,top.y-s*31.,994.}-31.*axis,-s*X,axis,14.,9.5,4.4});
    }
    arm.push_back({top,u,v,14.,9.5,4.4});
    put(m,name+"side run",WheelWell,sleeve(arm,2.2));
}
} // namespace
void add(Model& m,V (*pad)(V)){
    facePorts(m);
    middle(m);
    for(double side:{-1.,1.}){outside(m,side);demister(m,side,pad);}
}
} // namespace p2::ducts
