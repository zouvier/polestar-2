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
// Optional front layout (SJ 1001860P, PDF p. 95, printed 94/146).
// The wiring sheet gives connectivity only. GR-472677 distinguishes a
// transverse inner outlet from the return on the corner unit. GR-473410
// suggests a cross-car run with side drops, without locating the joints.
// All routing, sizes and restraints below are illustrative estimates.
constexpr V flankApproach{308.,794.1,543.},flankEnd{299.,782.1,541.6};

// SJ 1001860P p.95 names a Front_Bumper to Body transition (94/512).
// GR-473410 is a whole loom, GR-269951 a family of housings. Neither
// locates this joint. The left side, +X mating axis and support are
// estimates using clear space and two existing holes in the model.
void frontTransfer(Model& m,const Loop& span,double cable){
    using Frame=manifold::mat3x4;
    const V X{1.,0.,0.},Y{0.,1.,0.},Z{0.,0.,1.};
    const std::string note="Estimated 94/512 interface, optional layout on SJ 1001860P p. 95. "
        "Left side, attachment, dimensions and travel estimated. Mated for display. No pinout, fit or part assignment.";
    auto bumper=[&](std::string label,Mat mat,Solid s){
        m.add("Front bumper","Parking transfer "+label,mat,s,Print::Skip,note);
    };
    auto body=[&](std::string label,Mat mat,Solid s){
        m.add("End supports","Front extension parking "+label+" L",mat,s,Print::Skip,note+
            " Body lead stops ahead of the beam foot. Continuation unknown.");
    };
    auto bore=[](double a,double b){
        return Solid::Cylinder(b-a,5.08,5.08,{48}).Translate({0.,0.,a});
    };

    // Open trough under the left return. The wire is not perforated.
    // Local +X follows the cable in plan. The upper rim slopes with it.
    const V tap=span.at(21),t=span.at(22)-span.at(20);
    auto along=normalize(V{t.x,t.y,0.});
    Frame foot{along,cross(Z,along),Z,tap};
    auto crown=[](V& p){p.z-=.71*p.x;};
    auto trough=rectPost(0.,0.,14.,14.,2.,-12.4,.1).Warp(crown);
    auto throat=roundBody({{0.,-25.5},{6.15,-25.5},{6.8,-24.85},{6.8,-14.5},
                           {7.1,-13.},{7.1,-7.6},{0.,-7.6}},48);
    auto through=tube(Loop(span.begin()+15,span.begin()+28),5.16,32);
    auto mouth=box({0.,0.,7.},{21.,10.4,15.}).Warp(crown);
    auto branch=(trough+throat-bore(-26.,-14.)).Transform(foot)-through-mouth.Transform(foot);
    bumper("takeoff",Graphite,branch);

    // One quarter turn below the lower cleat, tangent at both ends.
    constexpr double radius=60.,height=365.;
    const double lane=tap.y;
    V centre{tap.x+radius,lane,height+radius};
    Loop run{tap-Z*14.52};
    for(int i=0;i<=32;++i){
        double a=i*pi/64.;
        run.push_back(centre-V{std::cos(a),0.,std::sin(a)}*radius);
    }
    run.push_back({254.78,lane,height});
    bumper("lead",Seal,tube(run,cable,24));

    // Local coordinates are transverse, vertical, then axial (vehicle X).
    // A shoulder limits insertion before the nose bottoms. Offset key
    // above, slotted tongue with a ramp and a keeper window below.
    Frame joint{Y,Z,X,{0.,lane,height}};
    auto shell=[](double w,double h,double r,double a,double b){
        return rectPost(0.,0.,w,h,r,a,b);
    };
    auto plug=shell(35.,22.,5.4,256.,267.54)+shell(27.,14.,3.5,267.,281.8)
        +rectPost(-7.,7.4,3.7,2.6,.6,267.,280.5)
        +roundBody({{0.,245.},{6.2,245.},{6.8,245.6},{6.8,251.},{8.5,256.5},{0.,256.5}},48);
    plug=plug-bore(244.,255.3)-box({0.,-4.05,275.},{8.,2.6,14.8});
    for(double side:{-1.,1.})plug=plug-box({side*3.45,-6.,275.},{1.1,5.,14.8});
    auto catchRamp=sectionPrism({{274.5,-6.7},{274.5,-8.95},{276.,-8.95},{279.4,-6.7}},-2.9,2.9)
        .Transform({Z,-X,Y,V{0.}});
    plug=plug-box({0.,-6.,281.4},{8.,5.,2.2})+catchRamp;
    bumper("shell",Sill,plug.Transform(joint));
    auto socket=shell(34.,22.,5.5,268.,295.)+shell(37.,25.,6.,280.4,283.)
        +shell(37.,25.,6.,293.,295.5)
        +roundBody({{0.,294.},{8.5,294.},{6.8,300.},{6.8,306.8},{6.2,307.4},{0.,307.4}},48);
    socket=socket-shell(28.,15.,4.,267.,282.8)-rectPost(-7.,7.85,4.8,2.8,.8,267.,282.)
        -rectPost(0.,-9.,7.4,6.,.6,274.,279.95)-bore(296.,309.);
    body("socket",Black,socket.Transform(joint));

    // Two J hooks catch the forward lips of existing holes in the
    // underside of the left extension. A short aft shift frees both.
    auto hook=[](double x,double y,double r){
        auto section=roundCorners({{1.4-r,431.},{.15,431.},{.15,438.2},
                                  {-.78-r,438.2},{-.78-r,436.2},{1.4-r,436.2}},.36,5);
        auto pad=rectPost(x,y,2.*r+6.,2.*r+6.,4.,428.,431.5);
        return pad+sectionPrism(section,y-2.15,y+2.15).Translate({x,0.,0.});
    };
    auto arm=[&](double x,double y,double end){
        auto spine=roundCorners({{y+4.,429.5},{y-4.,429.5},
                 {y-4.,412.},{lane-3.,386.},{lane-3.,end},{lane+3.,end},
                 {lane+3.,382.},{y+4.,408.}},1.7,5);
        return prism(spine,x-3.,6.).Transform({Y,Z,X,V{0.}});
    };
    auto cradle=shell(40.2,28.2,8.6,283.5,292.5)-shell(35.,23.,6.,282.,294.)
        -box({0.,-14.,288.},{28.2,12.,12.});
    auto bracket=hook(279.,-562.,6.2)+arm(288.,-562.,377.5);
    body("holder",Graphite,bracket+cradle.Transform(joint));
    auto loop=roundBody({{5.06,313.},{7.25,313.},{7.25,325.},{5.06,325.}},48)
        -box({0.,-6.,319.},{6.9,7.,14.});
    auto arch=hook(340.,-561.,10.1)+arm(319.,-561.,371.)
        +box({326.,-561.,429.5},{18.,8.,3.});
    body("guide",Sill,loop.Transform(joint)+arch);
    body("lead",Seal,tube({{296.52,lane,height},{333.,lane,height}},cable,24));


}
} // namespace
void frontLeads(Model& m,const openings::Hole& in,const openings::Hole& out){
    using Frame=manifold::mat3x4;
    const V Z{0.,0.,1.};
    constexpr double branch=3.4,trunk=4.52;
    const std::string basis="Illustrative front parking loom. Estimated route, sockets and dimensions. "
                            "SJ 1001860P p. 95 shows six optional sensor positions. No pinout, part assignment or fit verification.";
    auto pair=[&](const std::string& tag,Mat mat,const Solid& s){
        m.both("Front bumper",tag,mat,s,Print::Skip,basis);
    };
    auto cyl=[](double r,double a,double b){
        return Solid::Cylinder(b-a,r,r,{40}).Translate({0.,0.,a});
    };
    // Local +Z follows the cable. Reuse the flank mouth and tongue
    // sections, with blind recesses and no inferred terminals.
    auto outletSet=[&](const std::string& name,Solid foot,Frame frame,V offset){
        auto post=[](double w,double h,double r,double a,double b){
            return rectPost(0.,0.,w,h,r,a,b);
        };
        auto shell=post(18.6,10.46,4.85,-13.43,0.)-post(15.93,7.9,3.75,-10.52,1.);
        auto plug=post(15.27,7.16,3.32,-9.,1.)+post(19.42,12.73,4.15,.51,6.8)
                 +post(11.2,8.4,4.,6.5,9.1).Translate(offset);
        auto relief=cyl(4.4,9.52,15.9)+cyl(5.05,9.7,11.2)+cyl(4.8,12.4,13.65);
        pair(name+" parking socket",Black,foot+shell.Transform(frame));
        pair(name+" parking plug",Graphite,plug.Transform(frame));
        pair(name+" parking boot",Sill,relief.Translate(offset).Transform(frame));
        return frame[3]+frame[2]*16.36+frame[0]*offset.x+frame[1]*offset.y;
    };
    // A stepped barrel is integral with each socket. The shoulder
    // remains behind the support. The nose passes through it and
    // stops just shy of the existing sensor face. All sizes estimated.
    auto barrel=[](const openings::Hole& hole,double r,double back,double seat,double tip){
        double land=hole.radius-.45;
        return roundBody({{0.,-back},{r,-back},{r,-seat},{land,-seat},
                          {land,-tip-.3},{land-.3,-tip},{0.,-tip}},40);
    };
    Plane inner{in.origin,in.axis};
    auto h=normalize(cross(inner.u,Z));
    V neck=inner.origin+h*17.3-Z*.6;
    Frame across{h,Z,inner.u,neck+inner.u*17.45};
    auto foot=barrel(in,6.85,10.1,5.94,2.06).Transform(inner.matrix());
    auto web=rectPost(-5.,.3,11.6,8.1,1.8,-21.,-13.2).Transform(across);
    // Dogleg at the boot to pass between the carrier and the Y399 rib.
    auto a=outletSet("Inner",foot+web,across,{-4.8,-1.95,0.});
    Plane corner{out.origin,out.axis};
    auto axis=-corner.normal;
    Frame back{corner.v,corner.u,axis,corner.origin+axis*32.6+corner.u*17.45};
    auto base=barrel(out,8.45,22.5,7.18,.56)+cyl(10.43,-20.3,-10.2)
             +rectPost(7.5,0.,18.4,15.6,2.2,-21.7,-16.8);
    auto b=outletSet("Corner",base.Transform(corner.matrix()),back,V{0.});

    // One branch sleeve per side. These are mechanical envelopes only.
    // No splice positions or body-side feed location have been established.
    V j{212.,673.,480.},u=normalize(V{1.,1.,0.}),w=cross(u,Z);
    Frame split{u,Z,w,j};
    auto hub=rectPost(0.,0.,40.,20.,5.,-8.,8.);
    auto bore=[&](double r,double lo,double hi){return cyl(r+.47,lo,hi);};
    hub=hub-bore(trunk,-21.,-13.).Rotate(0.,90.)
           -bore(branch,13.,21.).Rotate(0.,90.);
    for(double x:{-8.,8.})hub=hub-bore(branch,2.,12.).Rotate(90.).Translate({x,0.,0.});
    auto stem=rectPost(0.,0.,9.,5.,1.5,-31.,-6.);
    auto pad=rectPost(0.,0.,19.,14.,2.8,-32.25,-30.25);
    pair("Parking loom junction",Graphite,(hub+stem+pad).Transform(split));

    auto arm=[&](const std::string& tag,const Loop& points){
        pair(tag,Seal,tube(openSpline(points,8),branch,16));
    };
    auto i=j-u*8.,c=j+u*8.;
    // Follow the carrier, clear the top louvre and turn through the
    // open gap between the aft duct lip and the radiator inlet chute.
    arm("Inner parking lead",{a,a+inner.u*4.,{43.35,399.,395.35},{45.,407.,395.4},{50.,419.,395.4},
        {62.,428.,394.5},{79.,434.,394.},{97.,440.,394.},{115.,446.,394.},
        {132.,455.,380.7},{149.,470.,381.95},{160.5,488.,381.65},{172.,496.25,380.1},
        {182.8,498.35,381.35},{195.6,510.,385.},{198.2,528.5,390.},{194.,560.,399.},
        {184.,595.,407.},{186.,625.,422.},{197.8,651.5,433.5},i-Z*29.4,i-Z*15.2,i-Z*2.49});
    arm("Corner parking lead",{b,b+axis*10.,{220.7,607.7,415.},{248.9,613.5,420.},
        {261.3,642.4,427.1},{235.6,675.,431.2},c-Z*31.2,c-Z*14.,c-Z*2.49});
    const V end=flankEnd,d=normalize(end-flankApproach);
    arm("Flank parking extension",{end+d*.48,end+d*5.,{291.1,773.3,540.9},{280.2,767.8,540.},
        {263.,756.,535.},{259.6,734.9,518.},{256.1,717.3,499.6},{244.4,705.4,486.},
        j+u*35.,j+u*23.,j+u*13.49});
    Plane seam{end,d};
    pair("Flank parking ferrule",Graphite,(cyl(5.08,-5.,5.)-cyl(4.08,-6.,6.)).Transform(seam.matrix()));

    // Drop below the reinforcement ends. One continuous tube across Y0.
    Loop span{{45.,14.,529.},{45.,48.,529.},{46.,124.,531.},
        {51.52,240.,522.},{55.,280.,522.},{58.48,320.,522.},{60.,357.,494.},
        {61.,397.,464.},{65.,428.,458.},
        {73.575,465.,460.},{82.,490.,460.},{90.425,515.,460.},
        {94.,545.,455.},{98.,565.,444.},{108.,585.,438.},{119.,601.,439.},
        {137.,614.,445.},{160.,625.,467.},j-u*50.,j-u*30.,j-u*13.49};
    Loop crossCar;
    for(auto p=span.rbegin();p!=span.rend();++p)crossCar.push_back(mirrorY(*p));
    crossCar.insert(crossCar.end(),span.begin(),span.end());
    const auto line=openSpline(crossCar,8);
    m.add("Front bumper","Parking loom crossover",Seal,tube(line,trunk,18),
          Print::Skip,basis);
    // Open cable saddles. Standoffs follow section depths measured
    // from the centreline to the cover return or duct wall.
    auto guide=[&](V o,V along,double r,double reach,double slope=0.,V up={0.,0.,1.}){
        V t=normalize(along);
        auto ring=cyl(r+2.2,-5.,5.)-bore(r,-6.,6.)-box({-r-2.,0.,0.},{6.,1.6*r,12.});
        auto post=box({(r+reach)/2.,0.,0.},{reach-r-1.8,4.,9.});
        auto land=rectPost(0.,0.,15.,13.,2.8,reach-2.,reach).Rotate(0.,90.);
        if(slope!=0.)land=land.Warp([=](V& p){p.x-=slope*p.y;});
        return (ring+post+land).Transform(Frame{cross(up,t),up,t,o});
    };
    m.add("Front bumper","Parking loom centre saddle",Sill,guide({45.,0.,529.},{0.,1.,0.},trunk,35.35,.41),
          Print::Skip,basis);
    pair("Parking loom inner saddle",Sill,guide({55.,280.,522.},{.087,1.,0.},trunk,36.8,.23));
    pair("Parking loom outer saddle",Sill,guide({82.,490.,460.},{.337,1.,0.},trunk,29.3));
    // Turn this guide onto the duct ceiling behind the inner carrier.
    pair("Inner parking duct saddle",Sill,
         guide({97.,440.,394.},{3.,1.,0.},branch,9.35,0.,normalize(V{1.,-3.,0.})));
    frontTransfer(m,line,trunk);
}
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
        // Preserve the original short lead, saddle and end plane.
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
        for(auto p:Loop{{328.,816.,543.},{318.,804.2,543.},flankApproach,flankEnd}){
            p.y*=side;path.push_back(p);
        }
        model.add("Front bumper","Front flank sensor harness"+name.substr(name.size()-2),Seal,
                  tube(openSpline(path,6),3.4,16),Print::Skip,
                  "Illustrative side branch to the parking loom ferrule. Estimated geometry and route.");
    }
}
} // namespace p2::assist

#include "rear_parking_loom.hpp"

namespace p2::assist {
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
    rear_parking_loom::append(m);
}
} // namespace p2::assist
