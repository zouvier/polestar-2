#include "screen_drive.hpp"
#include <algorithm>
#include <cmath>
#include <deque>
#include <stdexcept>

namespace p2::wipe {
namespace {
using Frame=manifold::mat3x4;
using Kit=std::deque<Fitting>; // keep earlier recipes stable while placing clamps
using profile::axis;
using profile::Recipe;
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
V flat(V p){return {p.x,p.y,0.};}
Frame upright(V p){return {X,Z,-Y,p};}
Frame along(V p,V v,V normal=Z){
    V x=normalize(v),z=normalize(cross(x,normal));
    return {x,cross(z,x),z,p};
}
Fitting& make(Kit& out,const std::string& name,Mat mat,const Frame& frame){
    return out.emplace_back(Fitting{"Wiper "+name,mat,frame,{},{},{}});
}
Recipe& turn(Kit& out,const std::string& name,Mat mat,V p){
    return make(out,name,mat,upright(p)).y;
}
Poly hex(double r,double phase=0.){
    Poly s;for(int i=0;i<6;i++)s.push_back(polar(r,phase+i*pi/3.));
    return s;
}
void pocket(Recipe& r,Poly p,double a,double b){
    r.cut.push_back({profile::Feature::Extrusion,std::move(p),{},a,b});
}
void emit(Model& model,std::string label,Mat finish,Solid s){
    // Condition narrow Boolean faces before either float32 exchange path.
    s=s.WithPrecision(2.5e-6).RemoveDegenerates();
    if(s.Decompose().size()!=1)throw std::runtime_error("Wiper split: "+label);
    model.add("Cowl hardware","Wiper "+label,finish,std::move(s),Print::Skip,
        "LHD photo study. 600 and 475 mm nominal replacement guides. Unmeasured shape, mounting and throw");
}

// Bosses, rod ends and crank orientation follow the architecture of
// 32372746. These plain pins, bearings and clearances are model geometry.
// Short drag link above the driven lever, long synchroniser beneath it.
constexpr V crankCenter{1178.,-290.,0.},offset{-37.,-41.,0.};
constexpr double driveZ=907.67, motorZ=902.45;
V crankTip(){
    auto p=flat(wiperPivots()[1])+offset;
    return crankCenter+normalize(crankCenter-p)*32.36;
}
void lever(Kit& out,std::string name,V o,V reach,double a,double b,double hub){
    double span=length(reach);
    auto& r=make(out,name,Alloy,along(o,reach)).y;
    r.extrude(roundCorners({{-9.2,-7.},{-5.5,-10.5},{6.,-10.4},{16.,-7.6},
                {span+4.,-7.6},{span+7.,-3.},{span+7.,3.},{span+4.,7.6},
                {15.,7.6},{7.,10.5},{-5.,10.5},{-9.2,6.}},2.,4),a,b);
    r.bore(axis(hub,a-1.,b+1.),{},48);
    r.bore(axis(2.74,a-1.,b+1.),{span,0.});
}
void ball(Kit& out,const std::string& id,V p,double start,double end,double seat,bool down=false){
    // Stem crosses the rocker. The two right joints share a stem.
    auto& r=turn(out,id,Brake,flat(p));
    r.turn(axis(2.45,start,end),40);
    r.pin(3.66,seat-.96,seat-.26,{});
    auto head=[&](double z){
        Poly ball{{0.,z-3.45}};
        for(int i=-9;i<=9;++i){
            auto v=polar(3.61,i*8.2*deg);
            ball.emplace_back(v.x,z+v.y);
        }
        ball.emplace_back(0.,z+3.45);
        r.turn(ball,40);
    };
    head(p.z);
    if(down)head(driveZ);
}
void rod(Kit& out,std::string label,V a,V b){
    auto f=along(a,b-a);
    auto span=length(a-b);
    auto& link=make(out,label+" link",Alloy,f).y;
    // Coined eyes and a narrow raised channel along the pressed strip.
    auto edge=[&](double x,double w,Poly& s){s.emplace_back(x,w);};
    Poly half{{-8.,0.},{-7.5,4.},{-4.,7.6},{0.,8.12},{12.,8.12},
              {28.,7.7},{36.,5.2},{46.,5.}};
    Poly contour=half;
    for(auto i=half.rbegin();i!=half.rend();++i)edge(span-i->x,i->y,contour);
    auto copy=contour;
    for(int i=int(copy.size())-2;i>0;--i)edge(copy[i].x,-copy[i].y,contour);
    auto stamp=[&](double a,double b,double width,double radius){
        auto s=rect(a,-width,b,width,radius,5);
        if(label=="motor"){
            auto stations=Poly{{span-43.,width-7.},{span-58.,width-11.},{61.,width-11.},{42.,width-7.}};
            s.insert(s.begin()+6,stations.begin(),stations.end());
            for(auto& v:stations)v.y-=width*2.;
            std::reverse(stations.begin(),stations.end());
            s.insert(s.end()-6,stations.begin(),stations.end());
        }
        return s;
    };
    if(label=="motor"){
        auto bend=[&](P v){return -11.*ease((std::min(v.x,span-v.x)-24.)/40.);};
        for(auto& v:contour)v.y+=bend(v);
        contour.insert(contour.begin()+8,{{62.,-5.9},{span-62.,-5.9}});
        contour.insert(contour.end()-7,{{span-62.,-16.1},{62.,-16.1}});
    }
    link.extrude(roundCorners(contour,1.3,3),-1.56,1.56);
    link.extrude(stamp(19.,span-19.,3.95,3.55),1.25,3.53);
    pocket(link,stamp(21.,span-21.,2.62,2.28),-2.,2.13);
    for(double x:{0.,span}){
        link.bore(axis(5.78,-2.,2.),{x,0.},48);
        link.bore(axis(1.12,-2.,2.),{x>0.?x-14.:14.,0.},24);
    }
    for(int k=0;k<2;++k){
        V p=k?b:a;
        auto seat=f;seat[3]=p;
        if(label=="equaliser"){seat[1]=-seat[1];seat[2]=-seat[2];}
        auto& cup=make(out,label+(k?" follower socket":" drive socket"),Seal,seat).y;
        Poly profile{{0.,5.07},{4.55,5.07},{6.37,4.12},{6.37,1.91},{5.47,1.91},
                     {5.47,-1.91},{6.22,-1.91},{6.22,-3.14},{5.68,-3.95},{3.25,-3.95}};
        for(int i=-4;i<=10;++i){
            auto v=polar(3.92,i*8.7*deg);
            profile.emplace_back(v.x,v.y);
        }
        profile.emplace_back(0.,3.92);
        cup.turn(profile,48);
    }
}
void transmission(Kit& out){
    V l=flat(wiperPivots()[0]),r=flat(wiperPivots()[1]);
    lever(out,"rocker L",l,offset,937.8,942.2,4.68);
    lever(out,"rocker R",r,offset,889.3,893.7,4.68);
    lever(out,"output crank",crankCenter,crankTip()-crankCenter,motorZ-1.15,motorZ+1.15,4.18);
    V a=l+offset+Z*924.5,b=r+offset+Z*878.5,c=crankTip()+Z*driveZ;
    ball(out,"equaliser ball L",a,924.85,943.62,937.8);
    ball(out,"compound ball R",b,878.82,907.79,889.3,true);
    ball(out,"crank ball",c,900.34,907.5,motorZ-1.15);
    rod(out,"equaliser",b,a);
    rod(out,"motor",c,r+offset+Z*driveZ);
}


// The trough's two rear-wall eyes and a shelf port are pre-existing
// model features. Their association with this module is unverified.
void mount(Kit& kit,const Frame& f,const std::string& label,double land,double back){
    auto makePart=[&](std::string suffix,Mat finish)->Recipe&{
        return make(kit,"mount "+label+" "+suffix,finish,f).y;
    };
    auto& bush=makePart("isolator",Seal);
    bush.turn({{4.63,-4.5},{8.91,-4.5},{9.48,-3.88},{9.48,-2.43},
               {7.32,-2.43},{7.32,2.43},{9.42,2.43},{9.42,land-.49},
               {8.98,land-.17},{4.63,land-.17}},48);
    makePart("sleeve",Alloy).turn({{3.35,-4.79},{4.31,-4.79},{4.31,land},{3.35,land}},48);
    auto& bolt=makePart("bolt",Brake);
    bolt.turn({{0.,-7.25},{6.44,-7.25},{7.85,-6.46},{7.85,-5.02},{2.96,-5.02},
               {2.96,back+8.31},{2.33,back+8.98},{0.,back+8.98}},48);
    bolt.extrude(hex(5.96,.13),-10.61,-6.52);
    auto& nut=makePart("collar",Graphite);
    nut.turn({{0.,back},{7.42,back},{7.42,back+1.3},{5.42,back+1.76},{0.,back+1.76}},48);
    nut.extrude(hex(5.93,.42),back+1.,back+5.54);
    nut.bore(axis(3.29,back-1.,back+7.),{},40);
}
constexpr V leftMount{1215.,-520.,893.},motorMount{1211.,-238.,893.},rightMount{1119.,-40.,862.};
void supports(Kit& kit){
    mount(kit,{-Y,X,Z,leftMount},"outboard",8.4,12.68);
    mount(kit,{-Y,X,Z,motorMount},"central",7.68,13.43);
    mount(kit,{X,-Z,Y,rightMount},"inboard",7.37,11.74);
    // Open, bent double wall to the socket under the LH spindle.
    auto& cheek=make(kit,"outboard stay",Alloy,{X,Y,Z,leftMount});
    cheek.x.extrude(roundCorners({{-11.,-7.6},{-6.,-11.5},{6.,-11.5},{11.,-6.},
                    {11.,38.},{8.,48.},{-9.,48.},{-11.,38.}},2.3),-2.13,2.13);
    cheek.x.bore(axis(7.65,-3.,3.),{},56);
    // Saddle around the bent carrier. Rails are socketed, with open ends.
    cheek.y.extrude(roundCorners({{-2.13,34.},{2.13,35.},{2.13,43.},{23.,51.},
                   {27.,59.},{24.,68.},{14.,70.},{-1.4,56.}},2.),-8.8,8.8);
    cheek.y.pin(11.,-10.,10.,{15.,56.});
    cheek.y.bore(axis(8.76,-12.,12.),{15.,56.},48);
    auto& foot=make(kit,"inboard stay",Alloy,{X,Y,Z,rightMount});
    foot.z.extrude(roundCorners({{-11.,-8.},{-8.,-11.},{8.,-11.},{11.,-7.},{11.,13.},
                        {-11.,13.}},2.5),-2.08,2.08);
    foot.z.bore(axis(7.66,-3.,3.),{},56);
    foot.y.extrude(roundCorners({{-11.,-2.},{11.,-2.},{11.,53.},{-14.,53.},{-11.,13.}},2.),-14.,-11.4);
    pocket(foot.y,rect(-7.6,6.,6.5,39.,3.2),-16.,-10.);
    for(double x:{-10.4,8.3})foot.z.extrude(rect(x,12.,x+2.,16.),.52,44.);
    foot.z.extrude(rect(-11.,12.,10.9,28.,1.7),44.,47.4);
    foot.z.pin(3.06,46.,54.6,{-4.,22.});
    // A separate bored base on the casting slips over the locating spigot.
}
// Bearing housings and blind-ended cross tube receivers.
void towers(Kit& kit,bool lh){
    unsigned i=lh?0:1;
    auto pos=wiperPivots()[i];
    std::string s=lh?" L":" R";
    V p=flat(pos);
    double bottom=lh?937.8:889.3;
    auto& pin=turn(kit,"spindle"+s,Brake,p);
    pin.turn({{0.,bottom-2.15},{5.2,bottom-2.15},{5.85,bottom-1.64},
            {5.85,bottom-.27},{4.37,bottom-.27},{4.37,bottom+6.74},
            {4.12,bottom+7.46},{4.12,pos.z-9.8},{3.78,pos.z-8.7},
            {3.78,pos.z+9.3},{3.12,pos.z+10.1},{0,pos.z+10.1}},56);
    auto& h=make(kit,"pivot carrier"+s,Alloy,{X,Y,Z,p});
    double lo=bottom+5.1,hi=lh?965.2:919.94;
    h.z.turn({{0.,lo},{9.34,lo},{10.71,lo+1.4},{10.71,hi-2.},
              {11.84,hi-1.4},{11.84,hi+.42},{0,hi+.42}},56);
    h.z.bore(axis(6.22,lo-2.,hi+2.),{},56);
    double station=lh?954.6:909.7;
    double a=lh?4.6:-23.5,b=lh?39.5:-4.6;
    h.y.pin(10.58,a,b,{0.,station},48);
    h.y.bore(axis(8.54,lh?13.:a-1.,lh?b+1.:-13.),{0.,station},48);
    if(!lh){
        h.z.extrude(roundCorners({{-8.,0.},{7.,0.},{14.,-23.},{5.,-29.},{-4.,-26.}},2.),910.,914.23);
        h.z.bore(axis(3.43,909.,916.),{rightMount.x-p.x-4.,-24.},40);
        for(double y:{-17.,-9.})
            h.z.extrude(rect(-5.,y,8.,y+1.4),908.6,918.);
    }
    turn(kit,"pivot bush"+s,Graphite,p).turn({{4.56,lo-.3},{5.94,lo-.3},{5.94,hi+.77},
                 {7.97,hi+.77},{7.97,hi+2.28},{4.56,hi+2.28}},56);
    // Hollow rotating shoulder below the arm. Separate the exposed
    // neck above the boot from the stationary lower bearing.
    double start=lh?989.6:965.36;
    turn(kit,"upper sleeve"+s,Seal,p).turn({{4.51,start},{6.47,start},
        {6.92,start+2.05},{6.17,start+3.47},{5.74,pos.z-10.},
        {7.21,pos.z-8.93},{7.21,pos.z-6.12},{4.51,pos.z-6.12}},48);
    if(!lh)turn(kit,"lower sleeve R",Graphite,p).turn({{4.53,922.7},{7.93,922.7},
            {7.93,925.1},{7.08,925.8},{7.08,938.9},{6.17,940.07},{4.53,940.07}},48);
    auto& nut=turn(kit,"arm nut"+s,Graphite,pos);
    nut.turn({{0.,4.04},{7.53,4.04},{7.53,5.18},{6.,5.64},{0.,5.64}},48);
    nut.extrude(hex(6.74,.2),5.09,9.67);
    nut.bore(axis(4.03,3.8,11.),{},48);
    turn(kit,"arm cap"+s,Seal,pos).turn({{8.17,3.97},{9.4,3.97},{9.4,7.27},
          {9.04,9.64},{8.,10.9},{5.9,11.67},{2.2,12.1},{0.,12.16},
          {0.,10.75},{5.,10.71},{7.28,9.96},{7.62,6.93},{8.17,5.67}},56);
}
// Angled gear casting with a single transverse motor, ribbed electronics
// lid, crank boss and open terminal neck. No internal drive or wiring.
void gearbox(Kit& kit){
    V o=crankCenter;
    auto& body=make(kit,"reduction housing",Alloy,{X,Y,Z,o});
    body.z.extrude(roundCorners({{-24.,-27.},{13.,-27.},{22.,-18.},{22.,3.},{22.,25.},
                     {-21.,25.},{-26.,15.},{-26.,-21.}},4.,4),854.2,887.2);
    body.z.pin(20.16,886.,891.3,{0.,0.},64);
    body.z.pin(9.82,890.,895.3,{0.,0.},52);
    body.z.bore(axis(4.69,852.,897.),{},48);
    body.z.extrude(rect(-25.,-26.,24.,26.,6.3),851.67,856.);
    // Two lugs either side of the motor extend into the folded yoke.
    for(double side:{-1.,1.}){
        body.z.extrude(rect(18.*side-4.,-44.,18.*side+4.,-21.,2.),885.1,888.2);
        body.z.bore(axis(2.37,883.,890.),{side*18.,-36.},32);
    }
    body.y.pin(16.2,24.,28.,{0.,868.},56);
    body.y.bore(axis(11.,23.,29.),{0.,868.},48);
    turn(kit,"reducer shaft",Brake,o).turn({{0.,852.33},{4.38,852.33},{4.38,896.8},
        {3.88,897.6},{3.88,903.92},{5.42,903.92},{5.42,905.1},{0.,905.1}},48);
    auto& cover=turn(kit,"controller cover",Graphite,o);
    cover.extrude(rect(-25.1,-26.,24.,26.,6.),847.7,851.29);
    for(double x:{-18.,-13.2,-8.4})
        cover.extrude(rect(x,-13.,x+2.,17.,.81),846.27,848.25);
    auto& motor=make(kit,"motor can",Alloy,{X,Y,Z,o+Z*868.}).y;
    motor.turn({{0.,24.16},{10.43,24.16},{10.43,28.36},{18.45,28.36},{19.86,30.1},
                {20.12,42.},{20.76,43.},{20.76,44.4},{20.12,45.1},{20.12,80.},
                {20.43,80.5},{20.43,82.2},{20.12,82.9},{20.12,85.},{18.61,87.55},{8.32,88.08},{7.24,91.77},
                {5.41,92.93},{0.,92.93}},64);
    auto& term=make(kit,"motor receptacle",Seal,{X,Y,Z,o}).y;
    term.extrude(rect(-19.,852.,3.,864.,2.),-46.,-27.32);
    term.extrude(rect(-13.,849.5,-5.,853.),-33.4,-26.49);
    pocket(term,rect(-17.36,853.57,1.36,862.43,1.),-47.,-29.);
    for(int x=-15;x<0;x+=4)term.extrude(rect(x,857.,x+.85,859.),-42.,-27.81);
    // Short keyed tongue. Keep the connector cavity open at the cable end.
    pocket(body.y,rect(-14.11,855.46,-3.72,861.71,.9),-28.,-20.);
    term.extrude(rect(-13.8,855.77,-4.03,861.4,.72),-28.68,-20.42);
    // Returned lid clips over the flanged edges. Recess rather than a
    // label or moulded identification. Only the exterior is represented.
    pocket(cover,rect(-3.,-19.,19.,16.,2.3),846.,848.58);
    for(int i=0;i<2;++i){
        double y=i==0?-11.6:10.8;
        make(kit,i==0?"case clip left":"case clip right",Brake,{X,Y,Z,o}).y.extrude(
              roundCorners({{20.3,846.3},{25.28,846.3},{25.57,857.31},{22.43,857.31},
                           {22.43,856.34},{24.41,856.34},{24.37,847.4},{20.3,847.4}},.34,3),
              y-4.53,y+4.53);
    }
    make(kit,"case clip end",Brake,{X,Y,Z,o}).x.extrude(
           roundCorners({{22.12,846.3},{27.35,846.3},{27.35,857.36},{25.37,857.36},
                        {25.37,856.36},{26.38,856.36},{26.38,847.39},{22.12,847.39}},.37,3),
           5.43,14.51);
}

void saddle(Kit& kit){
    auto& s=make(kit,"cradle",Alloy,{X,Y,Z,motorMount});
    s.x.extrude(roundCorners({{-12.,-6.},{-8.,-10.75},{19.6,-10.75},{21.,-4.},
               {20.,2.},{11.,10.85},{-7.,10.85},{-12.,7.}},1.8),-1.72,1.78);
    s.x.bore(axis(7.66,-2.5,3.45),{},52);
    s.y.extrude(roundCorners({{1.62,-1.25},{1.62,25.},{-15.,43.},{-28.,56.},
               {-36.,45.},{-29.,35.},{-10.,31.},{-1.68,20.},{-1.68,-1.25}},1.35),3.8,10.8);
    s.y.pin(10.86,.3,16.3,{-27.,47.},48);
    s.y.bore(axis(8.56,-.7,17.3) ,{-27.,47.},56);
    s.z.extrude(roundCorners({{-56.,19.7},{1.55,19.7},{1.55,10.9},{-56.,10.9}},1.25),-4.51,-1.93);
    for(double sign:{-1.,1.}){
        double x=18.*sign-33.;
        s.z.bore(axis(2.38,-5.,-1.),{x,16.},36);
        auto& pin=turn(kit,sign<0.?"gear foot forward":"gear foot aft",Brake,motorMount+V{x,-16.,0.});
        pin.turn({{0.,-8.9},{3.56,-8.9},{3.56,-8.17},{2.08,-8.17},{2.08,-1.57},
                  {3.63,-1.57},{3.63,.36},{2.77,.94},{0.,.94}},36);
    }
}
constexpr double tubeRadius=8.15,boreRatio=.80;
Loop centreline(){
    // Hollow swaged tube. Y-normal sections keep both straight sockets
    // cylindrical and let the centre dogleg clear the trough and screen.
    auto l=wiperPivots()[0],r=wiperPivots()[1];
    return {{l.x,l.y+14.,954.6},{l.x,-562.,954.6},{l.x,-557.,954.6},
       {1243.,-547.,953.},{1230.,-539.,949.},{1230.,-533.,949.},
       {1230.,-507.,949.},{1230.,-500.,949.},{1223.,-457.,946.},
       {1190.,-381.,940.},{1184.,-342.,940.},{1184.,-324.,940.},
       {1184.,-240.,940.},{1184.,-216.,940.},{1184.,-210.,940.},{1176.,-195.,939.},
       {1157.,-177.,926.},{1147.,-164.,918.},{1140.,-147.,914.},{1132.,-136.,912.},
       {1116.,-121.,909.8},{r.x,-115.,909.7},{r.x,-111.,909.7},{r.x,r.y-14.,909.7}};
}
void spine(Model& m){
    Bands bands;
    for(auto p:openSpline(centreline(),4)){
        auto& ring=bands.emplace_back();
        for(int j=0;j<48;++j){
            auto v=polar(tubeRadius,2.*pi*j/48.);
            ring.emplace_back(p.x+v.x,p.y,p.z-v.y);
        }
    }
    auto inner=bands;
    for(auto& a:inner){
        auto c=(a.front()+a[a.size()/2])*.5;
        for(auto& q:a)q=c+(q-c)*boreRatio;
    }
    for(auto i=inner.rbegin();i!=inner.rend();++i)bands.push_back(*i);
    emit(m,"carrier tube",Alloy,loftRings(bands,false));
}
// Parked flat blades. Arc stations come from the glass surface, not
// distances along Y. The lip is held off the pane for this rigid study.
struct Blade {
    const Patch& glass;
    const bool lh;
    double start,span;
    std::vector<double> arc;
    explicit Blade(const Patch& g,bool left):glass(g),lh(left),start(left?.183:.604),span(left?600.:475.){
        V p=line(start);
        arc.push_back(0.);
        for(int i=1;arc.back()<span+2.;++i){
            double u=start+.001*i;
            if(u>=1.)throw std::runtime_error("Blade overhang");
            auto q=line(u);arc.push_back(arc.back()+length(q-p));p=q;
        }
    }
    V point(double u,double dv)const{
        double v=(lh?.114:.042)-(lh?.042:.040)*(u-start)+dv;
        return glass.at(u*glass.spansU(),v*glass.spansV());
    }
    V line(double u)const{return point(u,0.);}
    Frame at(double d)const{
        auto i=std::lower_bound(arc.begin()+1,arc.end(),d)-arc.begin();
        double u=start+.001*(i-1+(d-arc[i-1])/(arc[i]-arc[i-1]));
        auto y=normalize(line(u+.0001)-line(u-.0001));
        auto z=normalize(cross(point(u,.0001)-point(u,-.0001),y));
        return {cross(y,z),y,z,line(u)};
    }
    Frame adapter()const{return at(span*.5);}
    Frame socket()const{
        auto f=adapter();f[3]+=f[2]*3.63;return f;
    }
    Bands strip(const Poly& profile,double begin,double end,bool taper=false)const{
        Bands skin;
        int count=std::max(3,int(std::ceil((end-begin)/6.)));
        for(int k=0;k<=count;++k){
            auto& row=skin.emplace_back();
            double d=mix(begin,end,double(k)/count);
            auto f=at(d);
            for(auto a:profile){
                double h=taper?mix(8.4,a.y,.56+.44*ease(std::min(d,span-d)/(span*.4))):a.y;
                row.push_back(f[3]+f[0]*a.x+f[2]*h);
            }
        }
        return skin;
    }
    void rails(std::vector<Strip>& kit)const{
        std::string side=lh?" L":" R";
        kit.emplace_back("Wiper blade rubber"+side,Tyre,strip({{-.34,.62},{.34,.62},{1.61,3.98},
             {1.85,5.22},{-1.85,5.22},{-1.61,3.98}},0.,span));
        kit.emplace_back("Wiper blade rail"+side,Black,strip({{-6.8,5.91},{-6.18,5.53},{6.18,5.53},
             {6.8,5.91},{6.8,7.43},{6.17,7.89},{-6.17,7.89},{-6.8,7.43}},.36,span-.36));
        for(int end=0;end<=1;++end){
            const double a=end?span*.5+32.4:11.3,b=end?span-11.3:span*.5-32.4;
            kit.emplace_back(std::string(end?"Wiper blade spoiler tip":"Wiper blade spoiler heel")+side,Seal,
                 strip({{-6.47,8.2},{6.47,8.2},{6.34,10.35},{4.48,12.89},
                    {2.06,14.63},{.27,14.91},{-5.43,10.67}},a,b,true));
        }
    }
    void fasteners(Kit& kit)const{
        std::string side=lh?" L":" R";
        // Folded end return captures the backbone at both edges.
        for(bool tip:{false,true}){
            auto& cap=make(kit,std::string(tip?"blade tip":"blade heel")+side,Graphite,at(tip?span-5.4:5.4));
            cap.y.extrude({{-8.,4.22},{-2.39,4.22},{-2.39,5.12},{-7.16,5.12},
                {-7.16,8.28},{7.16,8.28},{7.16,5.12},{2.39,5.12},{2.39,4.22},{8.,4.22},
                {8.35,6.57},{8.26,8.28},{7.11,10.31},{3.,11.42},{-3.,11.42},{-7.11,10.31},
                {-8.26,8.28},{-8.35,6.57}},-5.36,5.36);
        }
        auto f=adapter();
        auto& clip=make(kit,"blade clip"+side,Graphite,f);
        clip.y.extrude({{-8.6,4.18},{-2.7,4.18},{-2.7,5.02},{-7.46,5.02},{-7.46,8.54},
               {7.46,8.54},{7.46,5.02},{2.7,5.02},{2.7,4.18},{8.6,4.18},{8.6,9.2},
               {7.48,10.66},{-7.48,10.66},{-8.6,9.2}},-31.7,31.7);
        clip.x.extrude(roundCorners({{-15.,9.94},{15.,9.94},{6.,19.51},{3.2,22.37},
                    {-3.2,22.37},{-6.,19.76}},1.6),-3.32,3.32);
        clip.x.bore(axis(2.36,-6.,6.),{0.,15.41+3.63},40);
        f=socket();
        auto& shoe=make(kit,"arm tip"+side,Black,f);
        // U connector, open below. Shoulder is retained by the recessed button.
        shoe.y.extrude({{-8.4,11.47},{-5.71,11.47},{-5.71,20.22},{5.71,20.22},
                 {5.71,11.47},{8.4,11.47},{8.4,20.01},{7.51,22.11},
                 {6.5,22.62},{-6.5,22.62},{-7.51,22.11},{-8.4,20.01}},-31.92,26.9);
        // The pin belongs to the removable insert, not the outer
        // channel. Keep an open longitudinal exit past both cheeks.
        for(double x:{-6.3,4.22})
            shoe.y.extrude(rect(x,10.36,x+2.08,12.22,.23),-8.4,25.3);
        shoe.x.bore(axis(1.44,-10.,10.),{24.,17.55},36);
        pocket(shoe.z,rect(-3.44,-20.12,3.44,-10.01,.82),18.8,24.);
        auto& slot=make(kit,"blade insert"+side,Graphite,f);
        slot.y.extrude({{-5.37,12.67},{-3.66,12.67},{-3.66,19.02},
                {3.66,19.02},{3.66,12.67},{5.37,12.67},{5.37,19.89},{-5.37,19.89}},-11.7,24.);
        // Counterrecesses keep the trunnion heads within the slider width.
        slot.x.bore(axis(2.39,-6.,6.),{0.,15.41},40);
        for(double x:{-6.,4.65})slot.x.bore(axis(2.91,x,x+1.35),{0.,15.41},40);
        pocket(slot.z,rect(-3.44,-20.12,3.44,-10.01,.82),18.7,20.22);
        // The raised nose leaves with the slider. Its turned-down edges
        // stop short of the spoiler and the fixed channel's open end.
        slot.y.extrude(rect(-5.18,16.44,5.18,19.77,.36),22.82,28.53);
        slot.y.extrude(roundCorners({{-8.29,12.82},{-6.82,12.82},{-6.82,20.64},
                  {6.82,20.64},{6.82,12.82},{8.29,12.82},{8.29,20.13},
                  {6.54,22.51},{-6.54,22.51},{-8.29,20.13}},.52,3),27.38,35.14);
        slot.y.extrude(roundCorners({{-7.54,14.48},{7.54,14.48},{7.54,21.5},
                  {-7.54,21.5}},1.05,3),27.68,29.23);
        auto& pin=make(kit,"blade pin"+side,Brake,f).x;
        pin.turn({{0.,-5.45},{2.48,-5.45},{2.67,-5.29},{2.67,-4.88},{2.08,-4.88},
                  {2.08,4.88},{2.67,4.88},{2.67,5.29},{2.48,5.45},{0.,5.45}},40);
        kit.back().frame[3]+=f[2]*15.41;
        auto& latch=make(kit,"blade release"+side,Graphite,f);
        latch.z.extrude(rect(-3.06,-19.74,3.06,-10.39,.62),18.1,23.53);
        latch.z.extrude(rect(-3.34,-20.92,3.34,-9.86,.52),17.72,18.69);
    }
};
V offsetBy(const Frame& f,V p){return f[3]+p.x*f[0]+p.y*f[1]+p.z*f[2];}
Frame heelFrame(bool lh){
    double a=lh?-.107:.307;
    return {{std::cos(a),-std::sin(a),0.},{std::sin(a),std::cos(a),0.},Z,wiperPivots()[lh?0:1]};
}
double rise(bool lh){return lh?16.2:26.8;}
double upArm(bool lh,double y){return rise(lh)*clamp((y-14.)/60.);}
V springRoot(bool lh){return {0.,56.,upArm(lh,56.)-4.};}
Frame channelFrame(bool lh){
    // The raised neck lets the transverse hinge clear the lower glass
    // when the pin swings. The return takes the tongue back to the rail.
    Frame f=heelFrame(lh);
    auto top=offsetBy(f,{0.,78.,8.68+rise(lh)});
    double a=lh?-.072:-.112;
    f[1]=f[1]*std::cos(a)+Z*std::sin(a);
    f[2]=cross(f[0],f[1]);
    f[3]=top-f[1]*78.-f[2]*8.68;
    return f;
}
void rivet(Kit& kit,std::string label,Frame f,V p,double shank,double half,double head){
    f[3]=offsetBy(f,p);
    make(kit,label,Brake,f).x.turn({{0.,-half-1.48},{head*.78,-half-1.48},
           {head,-half-.82},{head,-half},{shank,-half},{shank,half},
           {head,half},{head,half+.82},{head*.78,half+1.48},{0.,half+1.48}},40);
}
void base(Kit& kit,const Blade& blade){
    std::string side=blade.lh?" L":" R";
    auto f=heelFrame(blade.lh);
    auto& heel=make(kit,"pivot"+side,Black,f);
    heel.z.turn({{0.,-5.6},{10.11,-5.6},{11.6,-4.91},{11.64,2.47},
                 {10.73,3.66},{0.,3.66}},64);
    heel.z.extrude(roundCorners({{-11.5,1.},{-11.38,-9.},{-9.72,-17.78},
                      {9.72,-17.78},{11.38,-9.},{11.5,1.}},3.76),-4.23,3.04);
    heel.z.bore(axis(4.09,-8.,6.),{},56);
    auto raised=[&](Poly course){
        for(auto& q:course)q.y+=upArm(blade.lh,-q.x);
        return course;
    };
    heel.x.extrude(roundCorners(raised({{-11.,2.43},{-14.,3.56},{-36.,4.56},{-46.,4.68},
               {-68.,12.81},{-75.,14.13},{-79.,12.3},{-81.,3.82},{-72.,3.1},
               {-52.,-.87},{-28.,-4.},{-12.,-4.11}}),1.38),-6.15,6.15);
    for(double x:{-9.75,5.4})
        heel.x.extrude(roundCorners(raised({{-14.,2.89},{-31.,4.53},{-48.,4.25},
                       {-52.,.32},{-34.,-3.1},{-14.,-3.52}}),1.09),x,x+4.35);
    // Underside relief, through-slot and two cheek lands for the lift hinge.
    heel.x.cut.push_back({profile::Feature::Extrusion,roundCorners(raised({
          {-17.,-6.},{-18.,1.63},{-46.,2.46},{-49.,-2.71}}),1.42),{},-4.8,4.8});
    pocket(heel.z,rect(-2.65,-34.,2.65,-26.,1.55),-5.,20.);
    for(double x:{-5.54,1.89})
        heel.x.extrude(roundCorners(raised({{-52.,2.},{-60.,2.88},{-60.,-5.15},
                       {-57.,-7.67},{-54.,-7.67},{-52.,-5.32}}),1.43),x,x+3.65);
    heel.x.bore(axis(1.54,-7.,7.),{-56.,springRoot(blade.lh).z},32);
    heel.x.pin(5.89,-6.53,6.53,{-78.,8.68+rise(blade.lh)},44);
    heel.x.bore(axis(2.67,-8.,8.),{-78.,8.68+rise(blade.lh)},40);
    f=channelFrame(blade.lh);

    // Independent folded channel and tang. Two working transverse bores
    // keep the arm captured between the hinge shoulders and blade adapter.
    auto& arm=make(kit,"arm"+side,Black,f);
    Poly cheek=roundCorners({{-71.,9.},{-73.1,13.72},{-83.,15.8},{-153.,21.98},
             {-183.,21.98},{-185.,18.},{-183.,11.88},{-145.,11.14},
             {-91.,3.4},{-77.,2.32}},2.23);
    for(double x:{-8.86,6.93})arm.x.extrude(cheek,x,x+1.93);
    arm.x.extrude({{-85.,15.96},{-153.,22.58},{-183.,22.58},
             {-183.,20.76},{-153.,20.76},{-85.,14.28}},-7.98,7.98);
    arm.x.bore(axis(2.66,-10.,10.),{-78.,8.68},40);
    arm.x.bore(axis(1.45,-10.,10.),{-143.,13.65},32);
    arm.x.bore(axis(1.66,-10.,10.),{-165.,17.2},36);
    rivet(kit,"arm hinge"+side,f,{0.,78.,8.68},2.39,9.13,4.13);
    rivet(kit,"arm ferrule"+side,f,{0.,165.,17.2},1.36,9.19,2.66);
    auto adapter=blade.socket();
    rivet(kit,"arm rivet"+side,adapter,{0.,-24.,17.55},1.16,8.71,2.17);
    // Nozzles share a small feed at the upper edge of each arm.
    auto& jet=make(kit,"washer jet"+side,Graphite,adapter);
    jet.y.extrude(roundCorners({{-15.7,14.64},{-14.82,13.3},{-8.88,13.3},
                  {-8.88,21.21},{-14.6,21.21},{-15.7,20.42}},1.),-30.4,-6.52);
    pocket(jet.y,rect(-10.6,14.89,-7.5,20.21,.35),-26.71,-21.29);
    jet.y.pin(3.43,-40.3,-29.7,{-12.21,17.15});
    jet.y.bore(axis(2.51,-41.,-32.36),{-12.21,17.15});
    jet.y.bore(axis(1.12,-34.,-9.),{-12.21,17.15},24);
    // Two small outlet ports on the exposed glass-facing edge.
    // Placement and spray pattern are not measured.
    for(double y:{11.,16.6})jet.z.bore(axis(.63,12.6,17.48),{-12.21,y},24);
    jet.y.extrude(rect(-13.23,20.7,-4.72,23.94,.41),-19.51,-14.33);
    pocket(jet.y,rect(-8.8,20.,-3.8,22.99),-21.,-13.);
    // In the MY24 US manual animation the driver-side shell runs much
    // farther past the button. Keep both outlet paths and the end open.
    if(blade.lh){
        jet.y.extrude(roundCorners({{-17.21,13.44},{-16.06,13.44},{-16.06,20.85},
              {-14.15,21.65},{-9.54,21.65},{-8.35,23.06},{-5.21,23.06},
              {-5.21,24.22},{-9.04,24.22},{-10.1,22.83},{-14.91,22.83},
              {-17.21,21.17}},.55,3),-28.6,25.91);
        jet.y.extrude(roundCorners({{-16.63,14.06},{-9.19,14.06},{-9.19,21.86},
             {-10.52,21.86},{-10.52,15.28},{-16.63,15.28}},.33,3),-4.7,24.08);
    }
}
// Bendable steel strap. Registered first and last straight sections
// share the two drilled axes with the formed channel and the adapter.
Strip strap(const Blade& blade){
    auto root=channelFrame(blade.lh),end=blade.socket();
    auto a=[&](double d){return offsetBy(root,{0.,d,17.2});};
    auto b=[&](double d){return offsetBy(end,{0.,d,17.55});};
    Loop guide{a(156.),a(165.),a(186.),a(199.)};
    if(blade.lh){
        guide.insert(guide.end(),{{1216.,-356.,1041.},{1201.,-294.,1047.},
                  {1196.,-230.,1051.}});
    }else{
        guide.insert(guide.end(),{{1168.,169.,1032.},{1166.,236.,1028.},
                  {1170.,281.,1026.},{1173.,298.,1025.}});
    }
    guide.insert(guide.end(),{b(-48.),b(-37.),b(-24.),b(-18.9)});
    auto path=openSpline(guide,6);
    Bands bars;
    auto section=rect(-5.04,-2.18,5.04,2.18,.61,3);
    for(size_t i=0;i<path.size();++i){
        auto d=path[i];
        auto y=normalize(path[std::min(i+1,path.size()-1)]-path[i?i-1:0]);
        auto blend=ease((d.y-a(186.).y)/(b(-48.).y-a(186.).y));
        auto x=normalize(cross(y,Z*(1.-blend)+end[2]*blend));
        auto z=normalize(cross(x,y));
        auto& row=bars.emplace_back();
        for(auto pt:section)row.push_back(d+x*pt.x+z*pt.y);
    }
    return {blade.lh?"Wiper arm strap L":"Wiper arm strap R",Black,std::move(bars),
                       {{a(165.),root[0],1.61},{b(-24.),end[0],1.42}}};
}
// Guide bores and tube routes are a parked interpretation of the cowl
// and arm photographs. The vehicle-side inlet stops at the local tee.
constexpr V branch{1139.,-270.,945.};
V supply(bool lh){return lh?V{1216.,-522.,978.48}:V{1107.,-28.,948.3};}
Solid hose(const Loop& guide){
    auto path=openSpline(guide,4);
    Bands outer,inner;
    V x=X;
    for(size_t i=0;i<path.size();++i){
        auto d=normalize(path[std::min(i+1,path.size()-1)]-path[i?i-1:0]);
        auto y=normalize(cross(d,x));x=cross(y,d);
        auto& a=outer.emplace_back();auto& b=inner.emplace_back();
        for(int j=0;j<20;++j){
            auto unit=polar(1.,j*pi/10.);
            V v=x*unit.x+y*unit.y;
            a.push_back(path[i]+v*2.15);
            b.push_back(path[i]+v*1.28);
        }
    }
    for(auto i=inner.rbegin();i!=inner.rend();++i)outer.push_back(*i);
    return loftRings(outer,false);
}
void manifoldTee(Kit& kit){
    auto& fitting=make(kit,"washer tee",Graphite,{X,Y,Z,branch});
    fitting.y.turn({{0.,-11.23},{1.,-11.23},{1.,-6.49},{2.71,-6.49},
       {2.71,6.49},{1.,6.49},{1.,11.23},{0.,11.23}},40);
    fitting.x.pin(2.76,-8.,0.,{});
    fitting.x.pin(2.99,-9.34,-7.14,{});
    fitting.x.bore(axis(1.23,-10.,.1),{},32);
    fitting.y.bore(axis(.71,-12.,12.),{},28);
}
void washer(Kit& kit,const Blade& blade){
    std::string side=blade.lh?" L":" R";
    auto& post=turn(kit,"washer union"+side,Graphite,supply(blade.lh));
    post.turn({{.68,-11.56},{1.,-11.56},{1.,-7.75},{2.45,-7.75},
         {2.45,4.91},{3.47,4.91},{3.47,6.65},{1.,6.65},{1.,12.64},{.68,12.64}},40);
    // A formed saddle over the straight run, with open returns for
    // the flat arm and a parallel gallery for the washer hose.
    bool l=blade.lh;
    V at=l?V{1211.53,-338.,1042.78}:V{1168.1,174.,1031.56};
    V y=normalize(l?V{-.214,1.,.089}:V{-.037,1.,-.055});
    V x=normalize(cross(y,Z));
    auto& saddle=make(kit,"arm jacket"+side,Black,{x,y,cross(x,y),at}).y;
    saddle.extrude(roundCorners({{-13.51,-3.21},{-12.05,-5.18},{-1.94,-5.18},
                 {-1.94,-3.97},{-11.32,-3.97},{-12.33,-3.06},{-12.33,1.91},
                 {-10.35,3.51},{5.94,3.51},{5.94,-3.65},{2.04,-3.65},
                 {2.04,-4.9},{7.26,-4.9},{7.26,3.26},{5.92,4.82},
                 {-10.63,4.82},{-13.51,2.45}},.67,4),-34.,34.);

    // Pivot just aft of the cast heel and a second one in the channel
    // carry the visible tension coil. The model does not apply force.
    auto f=channelFrame(blade.lh);
    auto& guide=make(kit,"washer saddle"+side,Graphite,f).y;
    guide.pin(3.54,122.,129.,{-13.7,13.});
    guide.bore(axis(2.78,121.,130.),{-13.7,13.});
    guide.extrude({{-11.54,10.65},{-11.54,6.24},{-5.07,6.24},{-5.07,12.62},
          {-6.48,12.62},{-6.48,7.41},{-9.43,7.41},{-9.43,13.36},{-10.9,13.36}},122.,129.);
    rivet(kit,"arm anchor"+side,heelFrame(blade.lh),springRoot(blade.lh),1.24,5.88,2.1);
    rivet(kit,"arm keeper"+side,f,{0.,143.,13.65},1.17,9.15,2.03);
}
void hoses(Model& m,const Blade& blade){
    bool lh=blade.lh;
    std::string side=lh?" L":" R";
    auto p=supply(lh);
    auto f=channelFrame(lh);
    auto a=[&](double x,double y,double z){return offsetBy(f,{x,y,z});};
    auto b=[&](double y){return offsetBy(blade.socket(),{-12.21,y,17.15});};
    Loop forward{p+Z*7.18,p+Z*11.82,p+Z*16.88,
                 p+(lh?V{-1.5,-3.,21.81}:V{-3.,-.99,21.81})};
    if(lh)forward.insert(forward.end(),{{1212.,-535.,1003.},{1201.,-553.,993.},
              {1206.,-577.,995.},{1224.,-584.,999.}});
    else forward.insert(forward.end(),{{1096.,-32.,978.},{1081.,-52.,979.},
               {1083.,-70.,985.},{1098.,-72.,994.}});
    forward.insert(forward.end(),{a(-3.,37.,-29.),a(-14.4,66.,-9.),
          a(-14.4,78.,7.),a(-13.7,103.,11.),a(-13.7,125.,13.),a(-13.7,145.,14.),a(-13.7,169.,16.),
          a(-12.7,185.,16.8),a(-10.,202.,17.)});
    if(lh)forward.insert(forward.end(),{{1207.,-356.,1040.},{1192.,-294.,1046.},
            {1185.,-232.,1049.}});
    else forward.insert(forward.end(),{{1159.,169.,1031.},{1157.,236.,1027.},
            {1161.,281.,1025.},{1162.,298.,1024.}});
    forward.insert(forward.end(),{b(-50.),b(-43.),b(-38.),b(-32.97)});
    emit(m,"washer feed"+side,Seal,hose(forward));
    Loop under{p-Z*8.2,p-Z*11.88,p-Z*16.48};
    if(lh)under.insert(under.end(),{{1212.,-516.,960.},{1198.,-487.,959.},
            {1180.,-437.,957.},{1163.,-370.,955.},{1143.,-306.,947.},
            branch-Y*17.,branch-Y*12.,branch-Y*6.96});
    else under.insert(under.end(),{{1105.,-35.,932.4},{1101.6,-58.,936.7},
            {1100.6,-85.,937.6},{1103.,-126.,938.},{1118.,-177.,940.},
            {1133.,-230.,944.},branch+Y*17.,branch+Y*12.,branch+Y*6.96});
    emit(m,"washer branch"+side,Seal,hose(under));
}
void coil(Model& m,const Blade& blade){
    auto f=heelFrame(blade.lh);
    auto a=offsetBy(heelFrame(blade.lh),springRoot(blade.lh)),b=offsetBy(channelFrame(blade.lh),{0.,143.,13.65});
    auto y=normalize(b-a),x=f[0],z=cross(x,y);
    Loop wire;
    for(int i=-4;i<=10;++i){
        auto u=polar(2.41,pi*(.5+.081*i));
        wire.push_back(a+y*u.x+z*u.y);
    }
    wire.insert(wire.end(),{a+y*11.-z*3.8,a+y*22.-z*4.52});
    // Leave a free lead between the hook and coil under the lift boss.
    V start=a+y*37.1-z*3.04;
    V end=b-y*10.-z*2.44;
    constexpr int turns=22;
    for(int i=0;i<=turns*16;++i){
        double t=i/double(turns*16);
        auto u=polar(2.36,2.*pi*t*turns-pi*.5);
        wire.push_back(start*(1.-t)+end*t+x*u.x+z*u.y);
    }
    wire.push_back(b-y*5.-z*3.98);
    for(int i=0;i<=14;++i){
        auto u=polar(2.29,pi*(-.5+.09*i));
        wire.push_back(b+y*u.x+z*u.y);
    }
    emit(m,blade.lh?"arm spring L":"arm spring R",Graphite,tube(wire,.774,10));
}
} // namespace
std::vector<Patch> carrier(){
    // Same clamped spine as the GLB. Scale the periodic section poles
    // so the cubic circle passes through the specified radius at each knot.
    constexpr int n=16;
    double factor=3./(2.+std::cos(2.*pi/n));
    auto ring=[&](V p,double radius){
        Loop section;
        for(int i=0;i<n;++i){
            auto a=polar(radius*factor,i*2.*pi/n);
            section.emplace_back(p.x+a.x,p.y,p.z-a.y);
        }
        return section;
    };
    auto poles=centreline();
    Bands outer,inner;
    for(auto p:poles){
        outer.push_back(ring(p,tubeRadius));
        inner.push_back(ring(p,tubeRadius*boreRatio));
    }
    auto end=[&](V p){
        Bands bridge;
        for(int j=0;j<=3;++j)bridge.push_back(ring(p,tubeRadius*mix(1.,boreRatio,j/3.)));
        return bridge;
    };
    return rolledBand("Wiper carrier tube",{outer,inner,end(poles.front()),end(poles.back())});
}
std::vector<Strip> formed(const Patch& glass,bool lh){
    std::vector<Strip> result;
    Blade blade(glass,lh);
    blade.rails(result);
    result.push_back(strap(blade));
    return result;
}
std::vector<Port> ports(const std::string& panel){
    if(panel!="Lower windscreen cowl"&&panel!="Front compartment surround")return {};
    auto p=wiperPivots();
    if(panel=="Front compartment surround")return {{flat(p[1])+Z*910.,8.52}};
    return {{flat(p[0])+Z*910.,7.67},{flat(p[1])+Z*910.,7.67},
            {flat(supply(true))+Z*910.,4.71},{flat(supply(false))+Z*910.,4.71}};
}
std::vector<Fitting> hardware(const Patch& glass){
    Kit kit;
    transmission(kit);gearbox(kit);supports(kit);saddle(kit);
    for(bool lh:{true,false}){
        towers(kit,lh);
        Blade blade(glass,lh);
        blade.fasteners(kit);base(kit,blade);washer(kit,blade);
    }
    manifoldTee(kit);
    return {kit.begin(),kit.end()};
}
void seals(Model& m,const Solid& cowl){
    for(bool lh:{false,true}){
        V p=supply(lh);
        Bands sections;
        for(auto q:Poly{{2.82,-5.2},{5.21,-5.2},{5.21,-4.37},{4.31,-4.37},
              {4.31,.48},{6.12,.48},{6.12,1.38},{4.92,2.62},{2.82,2.62}}){
            auto& row=sections.emplace_back();
            for(int j=0;j<48;++j){
                auto uv=polar(q.x,pi*j/24.);
                V c{p.x+uv.x,p.y+uv.y,0.};
                c.z=surfacePoint(cowl,c+Z*1010.,c+Z*922.).z+q.y;
                row.push_back(c);
            }
        }
        emit(m,lh?"washer grommet L":"washer grommet R",Seal,loftRings(sections,false));
    }
    for(auto pin:wiperPivots()){
        auto top=[&](V q){return surfacePoint(cowl,V{q.x,q.y,1010.},V{q.x,q.y,922.}).z;};
        double seat=top(pin);
        Bands sections;
        for(auto q:Poly{{4.46,-6.12},{7.16,-6.12},{7.16,.54},{11.62,.54},{11.9,1.6},
                    {10.8,2.84},{8.2,3.38},{7.02,6.18},{7.04,8.41},{6.14,10.67},{4.46,10.67}}){
            auto& row=sections.emplace_back();
            for(int j=0;j<56;++j){
                auto uv=polar(q.x,pi*j/28.);
                V c{pin.x+uv.x,pin.y+uv.y,0.};
                c.z=mix(top(c),seat,ease((q.y-2.)/8.))+q.y;
                row.push_back(c);
            }
        }
        emit(m,pin.y<-500.?"boot L":"boot R",Seal,loftRings(sections,false));
    }
}
void install(Model& m,const Patch& glass){
    for(auto& h:hardware(glass)){
        auto s=profile::fromAxes(h.x,h.y,h.z,h.label).Transform(h.frame);
        emit(m,h.label.substr(6),h.finish,std::move(s));
    }
    spine(m);
    for(bool lh:{true,false}){
        Blade blade(glass,lh);
        for(const auto& strip:formed(glass,lh)){
            auto s=loftRings(strip.rows);
            for(auto [p,dir,r]:strip.holes){
                auto x=normalize(cross(dir,Z));
                s=s-cylinderY(r,-12.,12.,0.,0.,40).Transform({x,dir,cross(x,dir),p});
            }
            emit(m,strip.label.substr(6),strip.finish,std::move(s));
        }
        hoses(m,blade);coil(m,blade);
    }
}
} // namespace p2::wipe
