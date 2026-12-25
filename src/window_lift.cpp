#include "window_lift.hpp"
#include "p2/closures.hpp"
#include "p2/linkages.hpp"
#include <manifold/polygon.h>
#include <stdexcept>

namespace p2::lift {
namespace {
struct Frame {
    V centre,along,out,up;
    V at(double x,double n,double z=0.)const{return centre+along*x+out*n+up*z;}
    manifold::mat3x4 axes()const{return {along,out,up,centre};}
};
struct Runner {
    bool front;
    double u,s; // unrolled coordinates at the glass skin, referenced to Z=1060
    std::string label()const{
        if(!front)return "Rear door single lift ";
        return u<1900.?"Front door leading lift ":"Front door trailing lift ";
    }
    double face()const{return u>1900.?-1.:1.;}
    double head()const{return front?-49.:-59.;}
    double foot()const{return front?430.:328.;}
    Frame station(double d)const{
        const auto& w=front?links::frontGlass:links::rearGlass;
        V a=w.direction(),right{-a.y,a.x,0.},vertical{0.,0.,1.};
        double theta=w.angle+(s-d)/w.radius;
        V n=right*std::cos(theta)+vertical*std::sin(theta);
        V point=w.center()+n*w.radius+a*(u-w.x+w.slide*d);
        V up=normalize(vertical*std::cos(theta)-right*std::sin(theta)-a*w.slide);
        return {point,normalize(cross(n,up)),n,up};
    }
};
// See tools/glass-study. These are rounded study coordinates, not dimensions
// taken from an installed MY24 car. One rear clamp is visible on the donors.
constexpr Runner guides[]={{true,1782.,-244.},{true,2110.,-244.},{false,2943.,-216.}};
} // namespace
namespace {
struct Seat {Frame axes;std::string id;bool terminal;};
std::array<Seat,4> stations(const Runner& g){
    auto end=[&](bool top){
        auto f=g.station(top?g.head():g.foot());
        f.centre=f.at(0.,0.,top?-27.5:27.5);
        return Seat{f,top?"head":"foot",true};
    };
    auto mount=[&](bool top){
        auto f=g.station(top?67.:g.front?288.:248.);
        f.centre=f.at(4.7,0.);
        return Seat{f,top?"upper":"lower",false};
    };
    return {end(true),end(false),mount(true),mount(false)};
}
V drumCentre(bool);
std::array<P,3> mounts(bool front){
    double s=front?1.:-1.;
    return {{{37.*s,4.},{-22.*s,27.},{-23.*s,-26.}}};
}
// The perimeter follows visible seats on a front and a rear carrier.
// Locators are projected to our shells. These Y values record the four
// limiting faces over a 15.8 mm seat in the model. No OE drilling data.
struct Anchor {double x,z,inside,edge,land,outside;};
const std::vector<Anchor>& anchors(bool front){
    static const std::vector<Anchor> trailing{
        {2562.,655.,738.6,742.4,745.5,754.5},
        {2585.,458.,738.5,742.4,744.0,747.5},
        {2761.,416.,738.6,742.4,744.2,754.4},
        {2934.,432.,738.6,742.4,745.1,754.4},
        {3030.,504.,737.9,741.1,744.0,754.2},
        {3139.,628.,737.2,738.6,740.5,751.6},
        {3226.,769.,737.1,738.4,740.6,746.4},
        {3219.,882.,737.2,738.4,745.1,748.9},
        {3080.,914.,737.5,739.9,747.8,754.4},
        {2912.,913.,738.4,742.2,750.1,760.3},
        {2755.,909.,738.0,742.4,749.9,760.2},
        {2636.,876.,738.4,742.4,748.9,754.5}
    };
    static const std::vector<Anchor> leading{
        {1485.,601.,738.5,742.4,744.3,754.5},
        {1496.,467.,738.7,742.4,746.0,754.5},
        {1704.,434.,738.1,742.4,744.0,747.9},
        {1907.,435.,738.1,742.4,744.0,749.2},
        {2084.,431.,738.5,742.4,744.0,754.1},
        {2275.,488.,738.7,742.4,746.2,754.5},
        {2294.,630.,738.5,742.4,744.0,748.5},
        {2289.,837.,738.7,742.4,747.5,751.8},
        {2166.,893.,738.3,742.4,749.9,754.6},
        {1987.,903.,738.2,742.4,752.2,760.2},
        {1865.,902.,738.2,742.4,749.9,760.2},
        {1682.,823.,738.5,742.4,746.7,750.9},
        {1557.,766.,738.3,742.4,744.7,749.4}
    };
    return front?leading:trailing;
}
void sockets(const std::string& label,std::vector<openings::Hole>& holes){
    bool face=label.find("door service cover ")!=std::string::npos;
    bool pressing=label.find("door inner pressing ")!=std::string::npos;
    if(!face&&!pressing&&label.find("lift guide channel ")==std::string::npos)return;
    bool left=label.ends_with(" L");
    if(face||pressing){
        double side=left?-1.:1.;
        for(auto& a:anchors(label.starts_with("Front"))){
            V c{a.x,side*(face?(a.inside+a.edge)/2.:(a.land+a.outside)/2.),a.z};
            holes.push_back({c,{0.,side,0.},face?3.4:4.23,14.,44});
        }
        if(pressing)return;
    }
    if(face){
        bool front=label.starts_with("Front");
        auto p=drumCentre(front);
        V n=left?V{0.,-1.,0.}:V{0.,1.,0.};
        auto bore=[&](P offset,double r){
            V q{p.x+offset.x,734.,p.z+offset.y};
            holes.push_back({left?mirrorY(q):q,n,r,10.,60});
        };
        bore({},9.5);
        for(P mount:mounts(front))bore(mount,3.28);
    }
    for(auto& g:guides){
        if(face?g.front!=label.starts_with("Front"):!label.starts_with(g.label()))continue;
        for(const auto& m:stations(g)){
            if(face&&m.terminal)continue;
            auto f=m.axes;
            auto o=f.at(0.,face?(734.-f.centre.y)/f.out.y:-24.);
            holes.push_back({left?mirrorY(o):o,left?mirrorY(f.out):f.out,face?4.42:2.48,7.,40});
        }
    }
}
} // namespace
void apertures(const std::string& label,std::vector<openings::Hole>& bores){
    sockets(label,bores);
    bool front=label.starts_with("Front");
    if(!label.starts_with("Front door glass ")&&!label.starts_with("Rear door glass "))return;
    for(auto& guide:guides)if(guide.front==front){
        auto f=guide.station(0.);
        bool left=label.ends_with(" L");
        bores.push_back({left?mirrorY(f.centre):f.centre,left?mirrorY(f.out):f.out,7.4,12.,72});
    }
}

namespace {
// Sweep a folded hat section with its working face toward the pane. A short
// clamped spline follows the glass helix between the two pulley seats.
Form rail(const Runner& g){
    Form shape{g.label()+"guide channel",Graphite,{}};
    Poly outline{{-17.8,-16.6},{-17.8,-18.05},{-11.34,-18.05},{-11.34,-24.5},
                 {11.34,-24.5},{11.34,-18.05},{17.8,-18.05},{17.8,-16.6},
                 {9.98,-16.6},{9.98,-23.14},{-9.98,-23.14},{-9.98,-16.6}};
    Poly shape2d;
    for(size_t i=0;i<outline.size();++i){
        auto p=outline[i];
        shape2d.push_back(p+normalize(outline[(i+outline.size()-1)%outline.size()]-p)*.54);
        shape2d.push_back(p);
        shape2d.push_back(p+normalize(outline[(i+1)%outline.size()]-p)*.54);
    }
    int count=g.front?28:23;
    for(int i=0;i<count;++i){
        auto f=g.station(mix(g.head()+20.,g.foot()-20.,greville(i,count)));
        auto& row=shape.sections.emplace_back();
        for(P p:shape2d)row.push_back(f.at(p.x,p.y));
    }
    return shape;
}
// End caps of this open channel are concave and inclined. Triangulate in
// each cap's plane so an end face never spans the open side of the track.
Solid capForm(const Form& form,int along=2,int around=3){
    auto& net=form.sections;
    Bands columns;
    for(size_t j=0;j<net.front().size();++j){
        Loop col;
        for(auto& row:net)col.push_back(row[j]);
        columns.push_back(openSpline(col,along));
    }
    Net skin;
    Loop before;
    for(size_t i=0;i<columns.front().size();++i){
        Loop p;
        for(auto& col:columns)p.push_back(col[i]);
        auto ring=closedSpline(p,around);
        if(i)for(size_t j=0;j<ring.size();++j){
            size_t k=(j+1)%ring.size();
            skin.quad(before[j],before[k],ring[k],ring[j]);
        }
        if(!i||i+1==columns.front().size()){
            auto origin=ring.front();
            auto u=normalize(ring[ring.size()/2]-origin);
            auto axis=normalize(cross(u,ring[ring.size()/4]-origin));
            V v=cross(axis,u);
            Poly loop;
            double a=0.;
            for(auto q:ring){
                auto r=q-origin;
                loop.push_back({dot(u,r),dot(v,r)});
            }
            for(size_t k=0;k<ring.size();++k)a+=cross(loop[k],loop[(k+1)%ring.size()]);
            if(a<0.)std::reverse(loop.begin(),loop.end());
            auto at=[&](int j){return ring[a<0.?ring.size()-1-size_t(j):size_t(j)];};
            for(auto f:manifold::Triangulate({loop},-1.,false))
                skin.quad(at(f.x),at(f.y),at(f.z),at(f.x),(i==0)!=(a<0.));
        }
        before=std::move(ring);
    }
    return skin.solid(form.label);
}
using profile::Recipe;
void clamp(std::vector<Equipment>& parts,const Runner& g){
    auto make=[&](std::string name,Mat m)->Equipment&{
        return parts.emplace_back(Equipment{g.label()+"carriage "+name,m,g.station(0.).axes(),{},{},{}});
    };
    // Two opposing hooks on each flange, with a groove for the rising wire.
    // All gaps represent rigid assembly clearances. Rubber is uncompressed.
    auto& slide=make("shoe",Black);
    slide.y.extrude(rect(-20.4,-23.,20.4,23.,4.2,5),-15.35,-10.7);
    slide.y.extrude(roundCorners({{-18.,-19.},{0.,-21.},{18.,-19.},{18.,15.},
                 {11.,20.},{-11.,20.},{-18.,15.}},2.4,4),-11.3,-9.1);
    slide.y.pin(13.8,-10.1,-6.52,{},52);
    slide.y.bore(profile::axis(3.6,-16.,-5.),{},40);
    for(double x:{-1.,1.})for(double z:{-12.,12.}){
        double a=20.*x,b=17.44*x;
        slide.y.extrude(rect(a-1.18,z-6.,a+1.18,z+6.,.58,3),-20.9,-12.1);
        slide.y.extrude(rect(b-3.76,z-6.,b+3.76,z+6.,1.,3),-21.32,-19.12);
    }
    slide.y.extrude(rect(-4.4,-21.,4.4,21.,1.65,4),-21.5,-14.45);
    slide.z.bore(profile::axis(1.36,-22.3,22.3),{0.,18.8},32);
    // In the Z-oriented recipe, a positive sketch height points inboard.
    for(double x:{-8.,8.})for(double z:{-14.5,14.5})
        slide.y.bore(profile::axis(2.65,-16.5,-8.2),{x,z},28);
    make("glass bush",Seal).y.turn({{3.35,-6.21},{11.55,-6.21},{12.25,-5.85},
        {12.25,-5.17},{6.95,-5.17},{6.95,.37},{12.15,.37},{12.15,1.19},
        {11.55,1.64},{3.35,1.64}},76);
    make("pressure plate",Graphite).y.turn({{3.35,1.95},{12.3,1.95},{12.3,3.05},
        {10.,3.58},{8.,3.58},{7.25,4.18},{3.35,4.18}},68);
    auto& keeper=make("retainer",Alloy);
    keeper.y.turn({{0.,-14.65},{2.4,-14.65},{3.,-14.05},{3.,4.44},
        {5.82,4.44},{5.82,5.29},{5.2,5.98},{4.4,6.56},{0.,6.56}},56);
    Poly socket;
    for(int i=0;i<6;++i)socket.push_back({2.42*std::cos(i*60*deg),2.42*std::sin(i*60*deg)});
    keeper.y.cut.push_back({profile::Feature::Extrusion,socket,{},4.92,7.2});
}
constexpr double sheaveOffset=15.7;
void sheave(std::vector<Equipment>& parts,const Runner& g,bool top){
    double k=top?1.:-1.;
    auto f=g.station(top?g.head():g.foot());
    double x=g.face()*sheaveOffset;
    auto make=[&](std::string name,Mat m)->Recipe&{
        auto af=f.axes();af[3]+=af[0]*x;
        return parts.emplace_back(Equipment{g.label()+(top?"head ":"foot ")+name,m,af,{},{},{}}).y;
    };
    auto& wheel=make("pulley",Alloy);
    wheel.turn({{3.82,-23.76},{6.96,-23.76},{7.71,-22.3},{7.71,-20.16},
              {12.4,-20.16},{12.4,-22.4},{16.6,-22.4},{17.28,-21.72},
              {17.28,-20.55},{14.66,-19.92},{14.48,-18.8},{14.66,-17.68},
              {17.28,-17.05},{17.28,-15.88},{16.6,-15.2},{12.4,-15.2},
              {12.4,-17.44},{7.71,-17.44},{7.71,-15.2},{6.96,-13.84},{3.82,-13.84}},84);
    for(int i=0;i<6;++i)
        wheel.bore(profile::axis(1.48,-21.,-16.),{10.05*std::cos(i*60.*deg),10.05*std::sin(i*60.*deg)},24);
    auto& pin=make("pulley pivot",Chrome);
    pin.turn({{0.,-29.92},{5.94,-29.92},{6.67,-29.28},{6.67,-28.38},
         {3.42,-28.38},{3.42,-13.44},{6.6,-13.44},{6.6,-12.3},{5.,-11.65},{0.,-11.65}},52);
    pin.bore(profile::axis(1.8,-31.,-11.),{},32);
    auto& seat=make("pulley bracket",Graphite);
    // Formed end bracket laps the rear web of the guide, clear of the shoe.
    Poly foot{{-10.,8.},{3.,10.8},{9.2,7.2},{10.15,-3.8},{3.,-16.},
              {-8.,-30.},{-8.,-35.},{-23.4,-35.},{-23.4,-22.},{-15.8,-4.}};
    for(auto& p:foot){p.x*=g.face();p.y*=k;}
    seat.extrude(roundCorners(foot,2.6,4),-28.,-25.39);
    seat.pin(7.04,-26.,-24.16,{},44);
    seat.bore(profile::axis(3.82,-29.,-23.),{},44);
    seat.bore(profile::axis(2.48,-29.,-24.),{-x,-k*27.5},40);
    seat.bore(profile::axis(3.25,-29.,-23.),{-g.face()*8.1,-k*15.},36);
}
constexpr double coreRadius=22.15;
V drumCentre(bool front){return front?V{1883.,754.,697.}:V{2835.,754.,731.};}
// Work in local cross sections. The head and foot share the same angle
// convention about their axes. Their straight runs have a common tangent.
struct Pulley {
    V centre,x,y,z;
    double angle=0.;
    Pulley(const Runner& g,bool head){
        auto f=g.station(head?g.head():g.foot());
        centre=f.at(g.face()*sheaveOffset,-18.8);
        x=f.along*g.face();
        y=f.out;
        z=f.up*(head?1.:-1.);
    }
    V point(double a)const{return centre+sheaveOffset*(x*std::cos(a)+z*std::sin(a));}
    V tangent()const{return point(angle);}
    void toward(V target){
        V d=target-centre;
        double a=dot(x,d),b=dot(z,d);
        angle=std::atan2(b,a)+std::acos(sheaveOffset/std::hypot(a,b));
    }
    V lead(bool upper,bool front){
        double turn=front?1.:-1.;
        auto c=drumCentre(front)+V{0.,upper?-3.2:3.2,0.};
        V q=c;
        for(int i=0;i<7;++i){
            toward(q);
            V d=tangent()-c;
            double a=std::atan2(d.z,d.x)+(upper?-turn:turn)*std::acos(coreRadius/std::hypot(d.x,d.z));
            q=c+coreRadius*V{std::cos(a),0.,std::sin(a)};
        }
        return q;
    }
};
struct Rope {
    Loop path;
    void straight(V p,V q,V first,V last){
        // Guide lips align the running wire to each pulley for the first
        // twelve millimetres before the offset across the carrier.
        auto u=normalize(q-p);
        auto a=normalize(u-dot(u,first)*first),b=normalize(u-dot(u,last)*last);
        path.insert(path.end(),{p+3.5*a,p+8.*a,p+14.*a,p+23.*a,
                                q-23.*b,q-14.*b,q-8.*b,q-3.5*b});
    }
    void guide(const Runner& g,Pulley head,Pulley foot){
        auto turn=[&](const Pulley& p,bool top){
            int n=22;
            for(int i=0;i<=n;++i){
                double a=double(top?i:n-i)/n;
                path.push_back(p.point(mix(p.angle,180*deg,a)));
            }
        };
        turn(head,true);
        for(int i=1;i<43;++i){
            double t=double(i)/43.;
            double d=mix(g.head(),g.foot(),t*(.32+t*(2.04-1.36*t)));
            path.push_back(g.station(d).at(0.,-18.8));
        }
        turn(foot,false);
    }
    Form strand(bool front)const{
        Form cable{front?"Front door crossed lift cable":"Rear door lift cable",Chrome,{}};
        // A circular periodic section keeps its orientation even at reversals.
        for(size_t i=0;i<path.size();++i){
            V a=normalize(path[std::min(i+1,path.size()-1)]-path[i?i-1:i]);
            V u=normalize(cross(a,V{0.,1.,0.})),v=cross(a,u);
            auto& row=cable.sections.emplace_back();
            for(int j=0;j<8;++j){
                double angle=j*45.*deg;
                row.push_back(path[i]+.817*(u*std::cos(angle)+v*std::sin(angle)));
            }
        }
        return cable;
    }
};
Form reeve(bool front){
    auto a=front?guides[0]:guides[2],b=front?guides[1]:guides[2];
    Pulley first(a,true),last(b,false);
    V start=first.lead(true,front),end=last.lead(false,front);
    Rope loop;
    // Two short reserves wrap the drum in opposite axial lanes.
    auto winding=[&](V at,double turn,double t){
        auto c=drumCentre(front);
        double theta=std::atan2(at.z-c.z,at.x-c.x)+turn*(front?1.:-1.)*t*1.12*360.*deg;
        return c+V{coreRadius*std::cos(theta),(at.y-c.y)*(1.-t*.78),coreRadius*std::sin(theta)};
    };
    for(int i=58;i>=0;--i)loop.path.push_back(winding(start,-1.,i/58.));
    loop.straight(start,first.tangent(),{0.,1.,0.},first.y);
    if(front){
        Pulley lower(a,false),upper(b,true);
        for(int i=0;i<7;++i){lower.toward(upper.tangent());upper.toward(lower.tangent());}
        loop.guide(a,first,lower);
        loop.straight(lower.tangent(),upper.tangent(),lower.y,upper.y);
        loop.guide(b,upper,last);
    }else loop.guide(a,first,last);
    loop.straight(last.tangent(),end,last.y,{0.,1.,0.});
    for(int i=0;i<=58;++i)loop.path.push_back(winding(end,1.,i/58.));
    return loop.strand(front);
}
Form backing(bool front){
    bool rear=!front;
    auto edge=rear?
        Poly{{2527,508},{2551,455},{2613,424},{2725,405},{2924,408},{2985,452},
             {3054,507},{3112,565},{3158,647},{3223,723},{3267,818},{3242,885},
             {3203,925},{3090,918},{3026,949},{2934,912},{2685,930},{2601,873},
             {2576,810},{2557,694}}:
        Poly{{1465,509},{1480,456},{1576,418},{1796,426},{2061,422},{2215,421},
             {2287,469},{2311,574},{2326,768},{2301,858},{2243,911},{1853,918},
             {1780,905},{1690,839},{1607,782},{1495,766},{1465,666}};
    P origin=rear?P{2859.,687.}:P{1881.,665.};
    Bands bands;
    for(auto r:Poly{{.866,732.},{.89,732.6},{.912,737.7},{.926,738.7},{.993,738.7},
                {1.,740.},{.999,741.4},{.991,742.45},{.915,742.45},{.90,741.35},
                {.879,736.65},{.866,735.85}}){
        auto& ring=bands.emplace_back();
        for(auto c:edge){
            P pt=origin+r.x*(c-origin);
            double lower=rear?4.*ease((pt.x-2960.)/180.):0.;
            ring.emplace_back(pt.x,r.y-lower*ease((r.y-736.)/6.45),pt.y);
        }
    }

    return {front?"Front door service cover":"Rear door service cover",Seal,std::move(bands)};
}
void retain(std::vector<Equipment>& parts,const Runner& g){
    for(auto& m:stations(g)){
        auto& f=m.axes;
        auto make=[&](std::string name,Mat mat)->Recipe&{
            auto title=g.label()+m.id+" "+name;
            return parts.emplace_back(Equipment{title,mat,f.axes(),{},{},{}}).y;
        };
        if(m.terminal){
            make("guide rivet",Chrome).turn({{1.13,-29.67},{3.33,-29.67},{4.,-29.1},
                    {4.,-28.35},{2.09,-28.35},{2.09,-22.86},{3.84,-22.86},
                    {3.84,-22.32},{3.25,-22.09},{1.13,-22.09}},48);
            continue;
        }
        // Circular spigot enters the carrier. Clearance for the inboard
        // release lip is reserved even under the pocket insulation.
        double c=(734.-f.centre.y)/f.out.y;
        auto& boss=make("standoff",Graphite);
        double h=(std::sqrt(1.-f.out.y*f.out.y)*8.7+2.24)/f.out.y;
        boss.turn({{2.47,c-1.11},{4.,c-1.11},{4.,c+h},{8.7,c+h},{9.3,c+h+.63},
                 {9.3,c+h+2.9},{7.4,c+h+2.9},{5.3,-28.25},{5.3,-24.93},
                 {2.47,-24.93}},56);
        auto& screw=make("guide fixing",Alloy);
        screw.turn({{0.,c+.2},{1.97,c+.2},{2.09,c+1.2},{2.09,-22.83},
                   {4.22,-22.83},{4.22,-22.28},{3.55,-22.02},{0.,-22.02}},48);
        screw.bore(profile::axis(1.,-23.27,-21.82),{},24);
    }
}
void windingDrive(std::vector<Equipment>& parts,bool front){
    auto d=drumCentre(front);
    std::string id=front?"Front door lift ":"Rear door lift ";
    auto make=[&](std::string name,Mat mat,V delta=V(0.))->Equipment&{
        return parts.emplace_back(Equipment{id+name,mat,{{1.,0.,0.},{0.,1.,0.},{0.,0.,1.},d+delta},{},{},{}});
    };
    // These are packaging solids. There is no rotor, winding force,
    // spring tension, wiring or powered anti-trap simulation.
    auto& drum=make("take-up drum",Black).y;
    drum.turn({{5.38,-7.38},{11.5,-7.38},{12.4,-6.96},{24.35,-6.96},
         {25.28,-6.02},{25.28,-5.27},{24.83,-4.84},{20.68,-4.84},{20.68,4.84},
         {24.83,4.84},{25.28,5.27},{25.28,6.02},{24.35,6.96},{12.4,6.96},
         {11.5,7.38},{5.38,7.38}},96);
    for(int i=0;i<6;++i){
        double angle=i*60.*deg;
        drum.bore(profile::axis(3.16,-8.,8.),{14.55*std::cos(angle),14.55*std::sin(angle)},32);
    }
    make("drive spindle",Chrome).y.turn({{0.,-32.},{4.6,-32.},{5.,-31.4},
        {5.,14.5},{7.4,14.5},{7.4,16.},{6.6,16.84},{0.,16.84}},56);
    auto& cage=make("drum bridge",Graphite).y;
    cage.turn({{5.47,8.05},{26.6,8.05},{27.25,8.7},{27.25,11.22},
               {26.65,11.98},{9.,11.98},{8.,13.4},{5.47,13.4}},76);
    for(P m:mounts(front)){
        auto p=normalize(m),q=P{-p.y,p.x};
        cage.extrude({p*20.+q*8.,p*20.-q*8.,m-q*5.5,m+q*5.5},8.79,11.5);
        cage.pin(5.67,-17.6,12.,m,40);
        cage.bore(profile::axis(2.93,-20.,15.),m,36);
    }
    for(int i=0;i<8;++i){
        double a=(15.+i*45.)*deg;
        V k{std::cos(a),0.,std::sin(a)};
        P t{k.x,k.z},n{-t.y,t.x};
        cage.extrude({t*8.+n*.85,t*8.-n*.85,t*23.5-n*.62,t*23.5+n*.62},11.,13.15);
    }
    auto& gearbox=make("reduction case",Black);
    auto& drive=gearbox.y;
    gearbox.x.bore(profile::axis(3.78,front?-38.:18.,front?-18.:38.),{38.7,0.},36);
    drive.turn({{0.,-51.7},{26.1,-51.7},{29.4,-50.5},{30.6,-47.8},
          {30.6,-31.7},{31.77,-31.7},{31.77,-28.98},{28.2,-28.98},
          {26.4,-23.08},{8.78,-23.08},{8.78,-12.44},{0.,-12.44}},80);
    drive.bore(profile::axis(5.38,-34.,-10.),{},56);
    for(int i=0;i<10;++i){
        double a=(10.+i*36.)*deg;
        P t{std::cos(a),std::sin(a)},n{-t.y,t.x};
        drive.extrude({t*6.+n*.85,t*6.-n*.85,t*26.-n*.7,t*26.+n*.7},-53.32,-50.5);
    }
    drive.pin(8.3,-54.5,-50.,{},40);
    drive.bore(profile::axis(2.8,-56.,-52.),{},32);
    int index=0;
    for(P m:mounts(front)){
        // Indexing by direction keeps the aft fastener inside the card.
        auto p=normalize(m),q=P{-p.y,p.x};
        drive.extrude({p*21.+q*10.,p*21.-q*10.,m-q*6.,m+q*6.},-36.,-27.);
        drive.pin(6.5,-37.4,-23.04,m,44);
        drive.bore(profile::axis(2.93,-55.7,-21.),m,36);
    }
    for(P m:mounts(front)){
        auto& through=make("drum screw "+std::to_string(++index),Chrome,{m.x,0.,m.y}).y;
        through.turn({{0.,-36.43},{2.,-36.43},{2.44,-35.7},{2.44,12.4},{4.4,12.4},
                 {4.4,13.49},{3.97,14.35},{0.,14.35}},40);
        through.bore(profile::axis(1.64,13.,15.),{},28);
    }
    auto& motor=make("motor sleeve",Alloy);
    motor.x.turn({{0.,-120.},{9.,-120.},{11.,-118.},{11.,-114.4},{14.95,-111.7},
           {14.95,-67.8},{15.45,-67.8},{15.45,-64.4},{14.24,-64.4},
           {14.24,-58.5},{0.,-58.5}},52);
    motor.x.bore(profile::axis(3.78,-72.,-56.),{},36);
    motor.frame[3]+=V{0.,-38.7,0.};
    auto orient=[&](Equipment& item){
        if(!front){item.frame[0]*=-1.;item.frame[2]*=-1.;}
    };
    orient(motor);
    auto& neck=make("gearbox neck",Graphite);
    orient(neck);
    neck.x.bore(profile::axis(3.78,-61.,-30.),{38.7,0.},36);
    auto& collar=neck.y;
    collar.extrude(rect(-57.9,-17.77,-33.,17.77,4.75,6),-54.,-25.);
    collar.extrude(rect(-57.,-22.42,-43.9,22.42,3.71,5),-53.,-29.);
    collar.extrude(rect(-36.,-16.,-32.4,16.,.7,4),-53.,-29.);
    auto& stem=make("motor drive",Chrome,{0.,-38.7,0.});
    orient(stem);
    stem.x.turn({{0.,-71.4},{2.85,-71.4},{3.36,-70.85},{3.36,-19.3},{2.9,-18.76},{0.,-18.76}},40);
}
void attachPlate(std::vector<Equipment>& parts,bool front){
    std::string prefix=front?"Front door lift plate ":"Rear door lift plate ";
    int i=0;
    for(auto& a:anchors(front)){
        auto make=[&](std::string name,Mat mat)->Recipe&{
            return parts.emplace_back(Equipment{prefix+name+" "+std::to_string(i),mat,
                {{1.,0.,0.},{0.,1.,0.},{0.,0.,1.},{a.x,0.,a.z}},{},{},{}}).y;
        };
        ++i;
        // Captive collar bridges the varying gap between the moulding
        // and the inner pressing. Sleeve shoulders span the sheet.
        double p=a.edge+.39,q=a.land-.39,r=a.outside+.39;
        auto& nut=make("insert",Chrome);
        nut.turn({{3.07,p},{6.24,p},{6.48,p+.19},{6.48,q-.19},
                  {6.24,q},{3.86,q},{3.86,r},{5.46,r},{5.46,r+1.36},
                  {4.8,r+2.1},{3.07,r+2.1}},44);
        auto& screw=make("bolt",Graphite);
        double t=a.inside-.36;
        screw.turn({{0.,t-4.55},{4.14,t-4.55},{5.,t-3.95},{5.,t-1.32},
                  {6.47,t-1.32},{7.,t-.85},{7.,t},{2.67,t},{2.67,r+1.29},
                  {2.25,r+1.75},{0.,r+1.75}},48);
        Poly key;
        for(int j=0;j<6;++j)key.push_back({2.51*std::cos(j*60.*deg),2.51*std::sin(j*60.*deg)});
        screw.cut.push_back({profile::Feature::Extrusion,key,{},t-5.,t-1.86});
    }
}
struct Port {
    P p;
    double radius;
    bool capped;
};
std::vector<Port> passages(bool front){
    if(front)return {{{1575.,567.},27.4,false},{{1698.,585.},21.6,true},
                     {{2026.,585.},21.6,true},{{2188.,757.},24.1,false}};
    return {{{2668.,557.},47.25,false},{{2886.,641.},21.6,true},{{3054.,768.},20.5,false}};
}
void plugs(std::vector<Equipment>& parts,bool front){
    int n=0;
    for(auto& port:passages(front)){
        std::string name=front?"Front door lift ":"Rear door lift ";
        name+=(port.capped?"access plug ":"cable grommet ")+std::to_string(++n);
        if(!front&&n==1)name="Rear door lift speaker seat";
        auto& p=parts.emplace_back(Equipment{name,Black,{{1.,0.,0.},{0.,1.,0.},{0.,0.,1.},
                                {port.p.x,0.,port.p.y}},{},{},{}}).y;
        auto r=port.radius;
        auto inner=port.capped?0.:r-4.3;
        p.turn({{inner,731.06},{r+1.7,731.06},{r+2.,731.39},{r+2.,731.67},{r-.45,731.67},
                {r-.45,741.08},{r+1.22,741.08},{r+1.22,741.82},{r-.52,743.1},
                {r-2.95,743.1},{r-2.95,736.6},{r-3.85,735.7},{inner,735.7}},84);
        if(port.capped)p.bore(profile::axis(r-4.53,730.,733.41),{},76);
    }
}
} // namespace
profile::Recipe ribbing(bool front){
    profile::Recipe web;
    // Ribs tie the local bosses to the broad polymer web. Retain the
    // recesses around the removable access plugs and the harness feeds.
    auto rib=[&](P a,P b,double t=2.3,double high=744.35){
        P u=normalize(b-a),v=P{-u.y,u.x}*(t*.5);
        web.extrude({a-v,b-v,b+v,a+v},734.26,high);
    };
    auto run=[&](const Poly& edge,double depth){
        for(size_t i=1;i<edge.size();++i)rib(edge[i-1],edge[i],2.32,depth+.037*i);
    };
    if(front){
        run({{1580,510},{1654,488},{1686,522},{1768,751},{1795,803},{1867,831},
             {2140,830},{2212,778},{2210,581},{2178,509},{2017,491},{1973,546}},744.5);
        run({{1638,703},{1754,675},{1872,790},{2018,705},{2106,632},{2188,615}},743.15);
        run({{1604,549},{1667,571},{1814,579},{1905,612},{2035,749},{2108,771},{2157,762}},746.85);
        run({{1872,790},{1834,636},{1872,474}},743.44);
        run({{1767,539},{1844,625},{1919,648},{1986,548},{2177,535}},742.27);
        run({{1576,601},{1569,680},{1684,707},{1758,772}},742.53);
        run({{2140,830},{2099,693},{2055,548},{2017,491}},747.3);
        for(int i=0;i<=4;++i)rib({2091.+i*19.,559.},{2117.+i*19.,614.},1.96,742.64+i*.053);
    }else{
        run({{2643,484},{2742,494},{2903,490},{2958,539},{3108,748},{3125,832},
            {2960,857},{2775,843},{2660,828},{2637,738},{2640,627}},742.8);
        run({{2652,650},{2778,723},{2812,806},{2924,808},{3109,704}},744.08);
        run({{2704,792},{2836,759},{2979,678},{3053,807}},743.95);
        run({{2720,514},{2805,681},{2827,754},{2792,839}},745.91);
        run({{2760,525},{2906,660},{2932,701},{2945,835}},743.64);
        run({{2769,505},{2886,565},{2986,690},{3011,828}},746.47);
        for(int i=0;i<5;++i)rib({2703.+i*23.,621.},{2744.+i*22.,691.},1.97,743.18+i*.071);
    }
    auto d=drumCentre(front);
    for(auto off:mounts(front)){
        P p={d.x+off.x,d.z+off.y};
        web.pin(8.6,734.,742.1,p,48);
        web.bore(profile::axis(6.42,736.04,750.),p,48);
    }
    for(auto& g:guides)if(g.front==front)for(auto& seat:stations(g)){
        if(seat.terminal)continue;
        auto& f=seat.axes;
        auto pivot=f.at(0.,(738.-f.centre.y)/f.out.y);
        P p{pivot.x,pivot.z};
        web.pin(14.74,734.,741.6,p,56);
        web.bore(profile::axis(11.52,735.93,750.),p,56);
    }
    // Form the annular lands after the lattice. Trim the surrounding ribs
    // below each rim so a plug can seat squarely on the lip.
    for(auto& port:passages(front)){
        double r=port.radius;
        web.pin(r+4.36,734.,740.62,port.p,84);
        web.bore({{0.,724.},{r,724.},{r,740.62},{r+2.18,740.62},{r+2.18,751.},{0.,751.}},port.p,84);
    }
    return web;
}
std::vector<Form> tracks(){
    std::vector<Form> out;
    for(auto& g:guides)out.push_back(rail(g));
    for(bool front:{true,false}){
        out.push_back(reeve(front));
        out.push_back(backing(front));
    }
    return out;
}
std::vector<Equipment> fittings(){
    std::vector<Equipment> out;
    for(auto& g:guides){
        clamp(out,g);
        sheave(out,g,false);
        sheave(out,g,true);
        retain(out,g);
    }
    for(bool front:{true,false}){windingDrive(out,front);attachPlate(out,front);plugs(out,front);}
    return out;
}
void install(Model& model){
    constexpr auto evidence="Lift architecture from loose assemblies. Trial paths, fasteners and dimensions unmeasured";
    for(auto& form:tracks()){
        bool plate=form.label.ends_with("service cover");
        auto solid=plate?capForm(form,5,30):capForm(form);
        if(plate){
            auto relief=ribbing(form.label.starts_with("Front"));
            solid=(solid+profile::collect(relief.add))-profile::collect(relief.cut);
        }
        model.both(plate?"Door trim":"Window lifts",form.label,form.finish,openings::pierce(solid,form.label+" R"),Print::Skip,evidence);
    }
    for(auto& p:fittings()){
        auto part=profile::fromAxes(p.x,p.y,p.z,p.label).Transform(p.frame);
        model.both("Window lifts",p.label,p.finish,part,Print::Skip,evidence);
    }
}
Json report(){
    auto xyz=[](V p){return Json{p.x,p.y,p.z};};
    Json data{{"fit_verified",false},{"coordinates","Right side of this model only, X aft, Y right, Z up, mm"},
        {"limits","No drilling, installation, strength or real travel claim. See tools/glass-study."}};
    for(bool front:{true,false}){
        auto& pane=data[front?"front":"rear"];
        const auto& w=front?links::frontGlass:links::rearGlass;
        pane["bend"]={{"x",w.x},{"y",w.y},{"r",w.radius},{"angle_rad",w.angle},{"gradient",w.gradient},
                      {"s_origin_z",1060.},{"stroke",w.arc},{"slide_per_mm",w.slide}};
        for(auto p:sideGlassOutline(front))pane["rim"].push_back(xyz(sideGlassPoint(p)));
        for(auto& a:anchors(front))
            pane["carrier_stack"].push_back({a.x,a.z,a.inside,a.edge,a.land,a.outside});
        for(auto& g:guides)if(g.front==front){
            auto seat=g.station(0.);
            auto label=g.label();
            Json track{{"name",label.substr(0,label.size()-1)},{"unrolled_mm",{g.u,g.s}},
                       {"centre",xyz(seat.centre)},{"out",xyz(seat.out)},{"bore_radius",7.4}};
            for(auto& m:stations(g)){
                auto f=m.axes;
                track["fasteners"].push_back({{"name",m.id},{"bracket",m.terminal},
                        {"axis",xyz(f.out)},{"point",xyz(f.centre)}});
            }
            for(int k=0;k<=100;++k){
                auto f=g.station(k*w.arc/100.);
                track["path"].push_back({{"point",xyz(f.centre)},{"normal",xyz(f.out)},
                    {"along",xyz(f.along)},{"rise",xyz(f.up)}});
            }
            pane["guides"].push_back(std::move(track));
        }
    }
    return data;
}
} // namespace p2::lift
