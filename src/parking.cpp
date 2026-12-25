#include "parking.hpp"
#include "p2/surface.hpp"

namespace p2::assist {
namespace {
using openings::Plane;
// The lower four on the removed MY24 US bumper have the sockets at the
// bottom. The two outer mouldings have them facing into the bumper. This
// is an estimated casting envelope and a three-contact layout, no pinout.
Plane clocked(Plane f,bool flank){
    if(flank){
        double sign=f.origin.y>0?1.:-1.;
        auto a=f.u;
        f.u=f.v*(-sign);f.v=a*sign;
    }
    return f;
}
Solid roundBody(Poly path,int steps=64){return revolved(path,steps).Rotate(90.);}
Solid rectPost(double x,double y,double w,double h,double r,double lo,double hi){
    return prism(rect(x-w*.5,y-h*.5,x+w*.5,y+h*.5,r,6),lo,hi-lo);
}
constexpr double outlet=-17.45;
constexpr double lead=-36.05;
constexpr double boot=-30.4;
constexpr double pitch=3.82;
V dock(const Plane& f,double delta=0.){
    return f.at({0.,boot-delta},lead);
}
} // namespace
void parking(Model& model,const openings::Sensor& feature,const Solid& cover){
    const auto& name=feature.name;
    const bool front=name.starts_with("Front flank ");
    const bool flank=front||name.starts_with("Rear flank");
    auto f=clocked(feature.frame,flank&&!front);
    if(front){
        // Keep the opposing catches vertical and the branch toward
        // the nose on both sides. openings::Plane mirrors U in front.
        const auto aft=f.u*(f.origin.y>0.?1.:-1.);
        f.u=f.v;f.v=aft;
    }
    f.origin=surfacePoint(cover,f.origin+32.*f.normal,f.origin-32.*f.normal);
    auto add=[&](const std::string& tag,Mat m,Solid s){
        model.add(front?"Front bumper":"Rear bumper",name.substr(0,name.size()-2)+" sensor "+tag+name.substr(name.size()-2),m,
                  s.Transform(f.matrix()),Print::Skip,
                  front?"Loose front receiver and parking unit. Shared proxy plug and catches, depth and angle estimated. No calibration.":
                  "MY24 removed bumper, loose 31680784 and 39794998 photographs. Socket, holder and cable paths estimated. No pinout or calibration.");
    };
    add("face",flank?Paint:Graphite,roundBody({{0,-4.8},{8.03,-4.8},{8.03,.8},{7.4,1.28},{0,1.28}}));
    add("ring",Seal,roundBody({{8.52,-5.6},{10.34,-5.6},{10.34,.48},{9.9,1.14},{9.,1.14},{8.52,.65}}));
    // A fitted flange against the inner face and a slotted tubular
    // holder. The moulded tabs on the unit engage opposing windows.
    auto xy=rectPost(0,0,front?44.:37.,front?32.:31.,6.,0.,1.)-Solid::Cylinder(3.,11.22,11.22,{64}).Translate({0,0,-1.});
    auto flange=drapeRegion(xy,2.7,[&](P p){
        auto a=f.at(p,-16.),b=f.at(p,12.);
        return V{p.x,p.y,dot(surfacePoint(cover,a,b)-f.origin,f.normal)-.51};
    },{0,0,3.22});
    auto clamp=roundBody({{11.,-19.9},{12.45,-19.9},{12.9,-18.7},{12.9,-9.},
                {13.55,-7.1},{13.55,-5.86},{11.,-5.86}});
    auto notch=box({0.,-11.2,-16.},{16.4,16.,15.});
    auto eyes=box({0.,0.,-15.35},{37.,5.46,5.38});
    if(front){
        auto receiver=(flange+clamp)-notch-eyes;
        // The two windowed tongues on the loose receiver are relieved
        // at their sides. Keep the heel and fitted pad continuous.
        for(double hand:{-1.,1.})for(double edge:{-1.,1.})
            receiver=receiver-box({hand*11.,edge*5.,-15.85},{9.,1.5,11.});
        // TJ 36987 identifies a drain. Position and size illustrative.
        receiver=receiver-box({-15.,0.,-9.3},{12.,3.6,3.9});
        add("sleeve",Sill,receiver);
    }else add("sleeve",Sill,(flange+clamp)-notch-eyes);
    auto barrel=roundBody({{0,-24.1},{10.43,-24.1},{10.43,-8.3},
                            {10.3,-6.06},{8.,-6.06},{8.,-5.25},{0,-5.25}});
    auto ears=box({0.,0.,-15.4},{29.,3.72,3.48});
    auto block=rectPost(0.,0.,24.3,20.55,4.8,-29.7,-20.65);
    auto key=rectPost(0.,-.5,19.4,23.9,3.6,-29.63,-21.93);
    auto neck=rectPost(0.,-11.4,13.2,9.,1.32,-29.18,-21.16);
    auto receptacle=rectPost(0.,outlet,18.6,10.46,4.85,-32.6,-19.17);
    auto mouth=rectPost(0.,outlet,15.93,7.9,3.75,-33.6,-22.08);
    auto housing=unite({barrel,ears,block,key,neck,receptacle})-mouth;
    for(int i=-1;i<=1;i++){
        housing=housing-rectPost(i*pitch,outlet,.93,1.51,.18,-24.3,-20.1);
        add("contact "+std::to_string(i+2),Chrome,
            rectPost(i*pitch,outlet,.58,1.18,.1,-30.36,-20.5));
    }
    add("body",Black,housing);
    // Rear cables exit below the overmould. Clock the front ones toward the nose.
    // Keep a separate removable shell, crimp cavities and three wire tails.
    auto tongue=rectPost(0.,outlet,15.27,7.16,3.32,-34.6,-23.8);
    auto back=rectPost(0.,outlet-.8,19.42,12.73,4.15,-39.4,-33.11);
    auto elbow=rectPost(0.,-22.39,13.3,6.64,1.35,-39.24,-33.22);
    auto socket=unite({tongue,back,elbow});
    for(int i=-1;i<=1;i++){
        auto c=P{i*pitch,outlet};
        socket=socket-rectPost(c.x,c.y,1.36,1.87,.28,-31.72,-23.35);
        auto wire=Solid::Cylinder(4.66,.88,.88,{24}).Rotate(-90.);
        add("wire "+std::to_string(i+2),i==0?Washer:Seal,wire.Translate({i*3.27,-30.57,lead}));
    }
    add("plug",Graphite,socket);
    auto gland=rectPost(0.,lead,13.46,7.08,3.4,26.,-boot).Rotate(90.);
    for(int i=-1;i<=1;i++){
        auto tunnel=Solid::Cylinder(6.,1.09,1.09,{32}).Rotate(-90.);
        gland=gland-tunnel.Translate({i*3.27,-31.,lead});
    }
    add("gland",Seal,gland);
    if(front){
        // Only the local lead past the first harness restraint.
        // The rest of the network and handed splits are unresolved.
        const double side=f.origin.y>0.?1.:-1.;
        Loop path{dock(f,.67),dock(f,3.),dock(f,8.)};
        // Estimated U saddle on a fitted pad, on the inside of the
        // return beside the side intake. Leave its inboard mouth open.
        Plane seat{{330.,side*851.4,543.},{-.6,side*.8,0.}};
        seat.u={0.,0.,1.};seat.v={.8,side*.6,0.};
        auto pad=drapeRegion(rectPost(0.,0.,19.,13.,2.8,0.,1.),2.,[&](P p){
            auto a=seat.at(p,-10.),b=seat.at(p,10.);
            return V{p.x,p.y,dot(surfacePoint(cover,a,b)-seat.origin,seat.normal)-.55};
        },{0.,0.,2.55});
        constexpr double depth=-24.;
        auto bore=Solid::Cylinder(12.,3.98,3.98,{48}).Translate({0.,0.,-1.});
        auto hoop=(Solid::Cylinder(9.6,5.68,5.68,{48})-bore).Rotate(90.).Translate({0.,4.8,depth});
        hoop=hoop-box({0.,0.,depth-4.6},{5.8,12.,6.});
        auto web=rectPost(0.,0.,3.8,9.4,1.,depth+4.5,-2.);
        model.add("Front bumper","Front flank sensor saddle"+name.substr(name.size()-2),
                  Sill,(pad+web+hoop).Transform(seat.matrix()),Print::Skip,
                  "Illustrative cable restraint. Pad shape, depth and fastening unknown.");
        path.push_back({376.,side*846.,524.});
        path.push_back({362.,side*843.6,539.});
        for(double t:{10.,5.,0.,-5.,-10.})path.push_back(seat.at({0.,t},depth));
        for(auto p:Loop{{328.,816.,543.},{318.,804.2,543.},{308.,794.1,543.},
                        {299.,782.1,541.6}}){
            p.y*=side;path.push_back(p);
        }
        model.add("Front bumper","Front flank sensor harness"+name.substr(name.size()-2),Seal,
                  tube(openSpline(path,6),3.4,16),Print::Skip,
                  "Approximate side branch to upper corner clip. Trunk and concealed connections omitted.");
    }
}
void rearLeads(Model& m){
    // The loom bridges the two sensor rows. Origins below are the
    // projections of these axes on the reference mouldings. Keep them
    // independent of the order in which body panels are manufactured.
    for(double side:{-1.,1.}){
        auto poses=openings::locations("Lower rear valance");
        auto corners=openings::locations("Rear bumper cover");
        auto socket=[&](const openings::Sensor& p,V centre,bool turn){
            Plane f=p.frame;
            centre.y*=side;
            f.origin=centre;
            return clocked(f,turn);
        };
        size_t h=side>0.?0:1;
        auto inner=socket(poses.at(h),{4567.411,311.741,390.072},false);
        auto outer=socket(poses.at(2+h),{4532.322,571.248,386.204},false);
        auto wing=socket(corners.at(h),{4083.957,848.892,536.008},true);
        auto run=[&](std::string label,const Plane& from,Loop path,const Plane& to){
            for(auto& q:path)q.y*=side;
            path.insert(path.begin(),{dock(from,.62),dock(from,3.15),dock(from,6.4)});
            path.insert(path.end(),{dock(to,7.65),dock(to,3.25),dock(to,.62)});
            auto leadPath=tube(openSpline(path,6),3.4,16);
            m.add("Rear bumper","Rear "+label+" harness"+(side>0.?" R":" L"),Seal,
                  leadPath,Print::Skip,"Approximate loom envelope. Conductor paths and pin assignment unknown.");
        };
        run("parking",inner,{{4525.,315.,350.2},{4519.,340.,354.2},{4510.,413.,352.},
                      {4496.,495.,350.},{4496.,517.,350.},{4496.,533.,350.},
                      {4496.,543.,349.4}},outer);
        Loop branch{dock(wing,.62),dock(wing,3.25),dock(wing,7.)};
        for(auto p:Loop{{4140,793,537},{4182,774,536},{4241,745,534},
                 {4310,727,539},{4360,699,532},{4392,661,504},{4411,632,437},
                 {4448,607,353},{4482,565,350.},{4484,541,350.},{4484,526,350.},{4484,520,350.}}){
            p.y*=side;branch.push_back(p);
        }
        m.add("Rear bumper",std::string("Rear side harness")+(side>0.?" R":" L"),
              Seal,tube(openSpline(branch,6),4.52,16),Print::Skip,
              "Rear corner loom layout from loose bumper. Ends at the branch near the outboard lower transducer.");
        // Split and trunk run alongside one another inside a short
        // overmould. A blind socket takes the branch from the wing.
        auto clip=rectPost(4490.,350.,24.7,13.45,6.,-536.,-515.);
        auto bore=[](double x,double r,double length){
            return Solid::Cylinder(length,r,r,{40}).Translate({x,350.,-538.});
        };
        auto grip=(clip-bore(4496.,3.79,25.)-bore(4484.,4.93,18.8)).Rotate(90.);
        m.add("Rear bumper",std::string("Rear harness branch sleeve")+(side>0.?" R":" L"),
              Graphite,side>0.?grip:mirror(grip),Print::Skip,
              "Two-path restraint in the harness study. Junction geometry and precise location unknown.");
    }
}
} // namespace p2::assist
