#include "parking.hpp"
#include "plate_light.hpp"
#include "rear_valance.hpp"
#include "chin.hpp"
#include "p2/rim.hpp"
#include "front_sections.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <stdexcept>
#include "p2/openings.hpp"

namespace p2 {
namespace {
using rim::Rail;
using rim::Opening;
BodyPanel duct(const Skin& skin){
    Project nose{skin.raw,View::Nose};
    std::string name="Lower grille duct";
    // The opening is cut through the bumper. A separate, hollow grille
    // terminates at the diagonal returns either side of the cooling slot.
    Poly p;
    for(int i=0;i<=80;++i)p.emplace_back(mix(-551.,551.,i/80.),305.6);
    for(P q:Poly{{559,305.6},{562,306},{560,309},{542,325},{520,346},
                 {512,352},{510,357},{510,370},{510,385},{509,389},{506,389}})
        p.push_back(q);
    for(int i=0;i<=80;++i)p.emplace_back(mix(493.,-493.,i/80.),389.);
    for(P q:Poly{{-506,389},{-509,389},{-510,385},{-510,370},{-510,357},{-512,352},
                 {-520,346},{-542,325},{-560,309},{-562,306},{-559,305.6}})p.push_back(q);
    Loop rim,throat,deep,flange;
    for(size_t i=0;i<p.size();i++){
        auto q=p[i];
        P inner{q.x*.984,347.3+(q.y-347.3)*.905};
        auto a=nose.point(q,-2.3),b=nose.point(inner,-1.8);
        double settle=2.1*ease((std::abs(q.x)-496.)/48.)*ease((346.-q.y)/22.);
        a.z+=p2::nose::centerLift(q.y)+settle;b.z+=p2::nose::centerLift(inner.y)+settle;
        rim.push_back(a);throat.push_back(b);
        flange.emplace_back(150.+.05*std::abs(q.x),q.x,q.y);
        deep.emplace_back(150.+.05*std::abs(inner.x),inner.x,inner.y);
    }
    auto walls=[](const Loop& a,const Loop& b,bool duct=false){
        Loop x,y;
        for(size_t i=0;i<a.size();i++){
            x.push_back(a[i]+(b[i]-a[i])*.13);
            y.push_back(b[i]+(a[i]-b[i])*.13);
            if(duct){
                // The upper lip stays over the three fins before it
                // rolls down to meet the smaller radiator chute. The
                // lower wall has to clear the full return of the painted
                // bumper before dropping to the chute. A steeper ramp
                // can intersect the return between coarse mesh rows.
                bool inlet=a[i].x<b[i].x;
                double z=mix(a[i].z,b[i].z,.5);
                double s=ease((z-331.)/42.);
                x.back().z=mix(a[i].z,b[i].z,inlet?.112*(1.-s):.70*s);
                y.back().z=mix(a[i].z,b[i].z,inlet?1.-.70*s:.888+.112*s);
            }
        }
        return Bands{a,x,y,b};
    };
    return {name,rolledBand(name,{walls(rim,throat),walls(throat,deep,true),
                  walls(deep,flange),walls(flange,rim,true)})};
}
BodyPanel fog(const Loop& intake){
    if(intake.size()!=1204)throw std::logic_error("Check fog and intake edges");
    Loop outline(intake.begin()+154,intake.begin()+438);
    Opening reveal(outline,0,128,193,-1,{-.76,.65,0},322.);
    auto pocket=reveal.fit("Fog bezel R",76,26,5.7,5.25,-2.6);
    for(size_t i=0;i<pocket.poles.size();i++){
        auto& row=pocket.poles[i];
        double u=greville(int(i),int(pocket.poles.size()));
        for(size_t j=0;j<row.size();j++){
            double v=greville(int(j),int(row.size()));
            double draw=ease((u-.55)/.19)*ease((.97-u)/.095)*
                        ease((v-.08)/.20)*ease((.81-v)/.23);
            row[j]-=reveal.outward*(draw*21.);
        }
    }
    // The sensor strip flares on the inside of the bezel. Stop the
    // return short of the lamp pocket and leave both optical seats unchanged.
    const auto start=pocket.poles.front();
    auto back=pocket;
    back.name+=" inside";
    for(int i=0;i<int(back.poles.size());++i){
        auto& row=back.poles[i];
        double u=greville(i,int(back.poles.size()));
        double span=1.-ease(u/.12);
        double flare=3.9*(1.-ease((u-.50)/.12));
        for(int j=0;j<int(row.size());++j){
            double v=greville(j,int(row.size()));
            // Follow the grille duct at its outboard wall without bridging the joint.
            double pull=span*(start[j].y-513.25);
            pocket.poles[i][j]-=V{.52*pull,pull,0.};
            row[j]-=reveal.outward*3.6;
            row[j]-=V{.52*pull,pull-1.8*span,0.};
            row[j].z+=flare*(ease((v-.75)/.25)-ease((.25-v)/.25));
        }
    }
    return {pocket.name,closeSheet(pocket,back)};
}
BodyPanel blade(const Skin& skin,int i){
    Project nose{skin.raw,View::Nose};
    auto label="Intake louvre "+std::to_string(i+1);
    Patch p{label,{},false};
    double z=317.25+19.75*i;
    double half=std::array<double,3>{518.,499.,489.}[i];
    for(int j=0;j<=77;j++){
        double t=2.*greville(j,78)-1.;
        auto& row=p.poles.emplace_back();
        for(auto d:Poly{{0.,0.},{.36,1.4},{2.,1.9},{12.,2.5},{31.,3.1},{42.,3.6}}){
            double y=t*half;
            auto point=nose.point({y,z},-6.7);
            point.z+=d.y+p2::nose::centerLift(z);
            point.x+=d.x;
            row.push_back(point);
        }
    }
    return {label,closeSheet(p,{0,0,-3.25})};
}
// Intersect two ruled strips with a continuous parameter in plan view.
// Near the corners use both X and Y so the chart can round the rear.
double station(V p){return std::abs(p.y)+.5*std::max(0.,4520.-p.x);}
V lookup(const Loop& rail,double x){
    auto last=std::upper_bound(rail.begin(),rail.end(),x,
                              [](double t,V p){return t<station(p);});
    if(last==rail.begin())return rail.front();
    if(last==rail.end())return rail.back();
    V a=*(last-1),b=*last;
    return a+(b-a)*((x-station(a))/(station(b)-station(a)));
}
constexpr double rearSpan=1140.;
// A loose 31663658 trim shows a single skin from the licence recess,
// past the towing cover and the four lower sensors, onto the underside.
// Continue the clamped rows all the way round to each wheel opening.
BodyPanel joined(BodyPanel& lip,const Loop& rim){
    if(rim.size()!=549)throw std::logic_error("Check rear bumper profile");
    Loop high(rim.begin()+274,rim.end());
    std::vector<Bands> lines;
    for(int j:{0,1}){
        auto& grid=lip.faces[j].poles;
        auto& rail=lines.emplace_back();
        for(size_t i=0;i<grid.front().size();++i){
            Loop q;
            for(auto& line:grid)q.push_back(line[i]);
            Loop values=openSpline(q,8);
            rail.emplace_back(values.begin()+values.size()/2,values.end());
        }
    }
    Patch outer{lip.name,{},false},inner{lip.name+" inside",{},false};
    auto& base=lines[0][0];
    auto section=[&](double t,size_t j,size_t k){
        auto& curve=lines[j][k];
        auto it=std::upper_bound(base.begin(),base.end(),t,[](double x,V y){return x<station(y);});
        if(it==base.begin())return curve.front();
        if(it==base.end())return curve.back();
        size_t b=size_t(it-base.begin()),a=b-1;
        double d=(t-station(base[a]))/(station(base[b])-station(base[a]));
        return curve[a]+(curve[b]-curve[a])*d;
    };
    // Lower forward edge of the valance seen from below. This is a
    // broad horizontal flange with a cut-back between the two arches.
    // Its extent and drop are reconstructed, as are the two tab lands.
    const Loop shelf{{4321,0,295},{4321,295,295},{4318,410,295},{4304,497,292},
          {4276,562,286},{4232,610,276},{4179,639,268},{4127,659,257},
          {4074,681,246},{4023,702,236},{4006,720,231},{3999,742,228}};
    const std::array<double,12> stops{0,300,435,536,613,685,755,825,901,999,1073,1140};
    auto edge=[&](double t){
        size_t j=std::min<size_t>(stops.size()-2,
                 std::upper_bound(stops.begin(),stops.end(),t)-stops.begin()-1);
        return shelf[j]+(shelf[j+1]-shelf[j])*((t-stops[j])/(stops[j+1]-stops[j]));
    };
    for(int i=0;i<241;i++){
        double k=2.*greville(i,241)-1.;
        double t=rearSpan*std::abs(k);
        auto b=section(t,0,0),a=lookup(high,t);
        double yside=std::copysign(1.,k);
        auto handed=[&](V q){q.y*=yside;return q;};
        a.z-=3.5+3.1*ease((580.-t)/62.)*ease((t-408.)/40.);
        double blend=ease((t-1045.)/56.);
        a.x=mix(a.x,b.x,blend);a.y=mix(a.y,b.y,blend);
        auto& front=outer.poles.emplace_back();
        auto& stem=inner.poles.emplace_back();
        const auto last=lines.front().size()-1;
        const V edgePoint=edge(t);
        for(double f:{1.,.96,.91,.86,.82,.79,.76,.73,.70,.67,.64,.58,.49,.35,.13}){
            V outside=section(t,0,last),inside=section(t,1,last);
            front.push_back(handed(outside+(edgePoint-outside)*f));
            stem.push_back(handed(inside+(edgePoint+V{0,0,3.9}-inside)*f));
        }
        for(size_t j=lines[0].size();j-->0;){
            front.push_back(handed(section(t,0,j)));
            stem.push_back(handed(section(t,1,j)));
        }
        V n=normalize(b-section(t,1,0));
        // On the return, follow the same plane as the antenna module.
        // Draw the corner up to the parking belt, leaving the sensor
        // seats and the shield land fixed. Keep both sides of the wall.
        for(size_t j=0;j<front.size();++j){
            double weight=std::clamp((373.-front[j].z)/78.,0.,1.);
            double step=weight*valance::ramp(front[j].x);
            step+=valance::wing(front[j].x,front[j].y)*ease((371.-60.*ease((4022.-front[j].x)/14.)-front[j].z)/66.);
            front[j].z+=step;
            stem[j].z+=step;
        }
        for(auto q:Poly{{.032,.15},{.054,-.45},{.079,-1.6},{.118,-2.1},{.16,-2.6},
               {.21,-2.7},{.34,-2.7},{.57,-2.7},{.78,-3.},{.835,-3.8},
               {.875,-4.9},{.95,-4.2},{.984,-3.4},{1,-2.7}}){
            double v=q.x;
            V p=b+(a-b)*v+n*q.y;
            double tray=ease((447.-t)/122.)*mix(ease(v/.143),1.,ease((307.-t)/141.))*ease((1.-v)/.109);
            p.x=mix(p.x,4542.-.053*(p.z-464.),tray);
            front.push_back(handed(p));
            stem.push_back(handed(p-n*3.8));
        }
    }
    return {outer.name,closeSheet(outer,inner)};
}
BodyPanel chinTrim(){
    // Follow the visible shoulder back into a recessed floor. The last
    // column closes the stepped cheeks. The middle is pierced in both
    // output paths and receives an independent five-channel insert.
    Patch p{"Chin inset",{},false};
    const Loop contour{{486.,251.1,-11.},{500.,251.7,-10.8},{512.,254.9,-8.9},
        {519.,258.3,-5.4},{524.9,261.8,3.3},{529.2,264.9,11.6},
        {535.5,270.2,12.3},{560.8,292.2,12.5},{566.,297.,10.8},
        {569.,299.7,6.9},{572.,302.1,5.1}};
    const int count=110;
    for(int i=0;i<count;i++){
        auto& line=p.poles.emplace_back();
        double t=2.*greville(i,count)-1.;
        for(auto d:contour){
            double y=t*d.x;
            double edge=ease((std::abs(y)-d.x+32.)/31.);
            line.emplace_back(nose::chinX(y)+d.z-edge*std::max(0.,d.z+1.5),y,d.y);
        }
    }
    return {p.name,closeSheet(p,{3.4,0,0})};
}
BodyPanel chinInlet(){
    Patch p{"Chin inlet",{},false};
    for(int i=0;i<44;i++){
        auto& line=p.poles.emplace_back();
        double y=336.45*(greville(i,44)*2.-1.);
        for(double z:{259.4,262.1,277.8,291.9,294.65})
            line.emplace_back(nose::chinX(y)+15.8,y,z);
    }
    return {p.name,closeSheet(p,{44.,0,0})};
}
std::vector<BodyPanel> inserts(const Skin& s,const FasciaOpenings& e){
    std::vector<BodyPanel> parts;
    parts.push_back(duct(s));
    parts.push_back(chinTrim());
    parts.push_back(chinInlet());
    rim::pair(parts,fog(e.intake));
    for(int i=0;i<3;++i)parts.push_back(blade(s,i));
    return parts;
}
// Sample full diameters in the original insert charts. This follows
// the local surface when the intake moves, without changing the discs.
constexpr P outerCentre{121.,372.7};
constexpr double outerRadius=8.5,outerFace=2.7,outerDepth=.49;
rim::Face bezelFace(const Patch& surface,bool left=false){
    return {surface,normalize(V{-.76,left?-.65:.65,0}),320.,[](double z){return z+33.;}};
}
openings::Hole seatBore(P c,double radius,double bore,int sides,const auto& point){
    P u{radius,0.},v{0.,radius};
    V a=point(c+u)-point(c-u),b=point(c+v)-point(c-v);
    return {point(c),normalize(cross(b,a)),bore,10.,sides};
}
Solid piercedSeat(const Solid& host,const openings::Hole& h){
    openings::Plane axis{h.origin,h.axis};
    auto tool=Solid::Cylinder(2.*h.halfLength,h.radius,h.radius,{h.segments})
                 .Translate({0.,0.,-h.halfLength}).Transform(axis.matrix()).AsOriginal();
    auto mesh=(host-tool).GetMeshGL64();
    // Each cut crosses one thin sheet. A fan along either lip produces
    // slivers when the curved trim narrows to a few float units. Join
    // the same lip vertices across the wall in increasing azimuth.
    for(size_t k=0;k<mesh.NumRun();++k)if(mesh.runOriginalID[k]==uint32_t(tool.OriginalID())){
        size_t first=mesh.runIndex[k],last=mesh.runIndex[k+1];
        std::map<uint64_t,P> polar;
        double lo=h.halfLength,hi=-lo;
        for(size_t j=first;j<last;++j){
            auto id=mesh.triVerts[j];
            V v=mesh.GetVertPos(id)-h.origin;
            double z=dot(v,h.axis);
            polar[id]={std::atan2(dot(v,cross(h.axis,axis.u)),dot(v,axis.u)),z};
            lo=std::min(lo,z);hi=std::max(hi,z);
        }
        std::vector<std::pair<double,uint64_t>> order;
        for(auto [id,p]:polar)order.emplace_back(p.x,id);
        std::sort(order.begin(),order.end());
        auto side=[&](uint64_t id){return polar.at(id).y>(lo+hi)*.5;};
        uint64_t lip[2]={mesh.NumVert(),mesh.NumVert()};
        for(auto [t,id]:order)lip[side(id)]=id;
        if(lip[0]==mesh.NumVert()||lip[1]==mesh.NumVert()||3*order.size()!=last-first)
            throw std::logic_error("Check parking seat lips");
        for(auto [t,id]:order){
            mesh.triVerts[first++]=lip[0];
            mesh.triVerts[first++]=lip[1];
            mesh.triVerts[first++]=id;
            lip[side(id)]=id;
        }
        return Solid(mesh);
    }
    throw std::logic_error("Missing parking bore wall");
}
void fogOptics(Model& m,const Patch& surface,const openings::Hole& hole){
    auto face=bezelFace(surface);
    auto add=[&](std::string id,Mat material,Poly outline,double h,double d){
        m.both("Front bumper",id,material,face.piece(outline,h,d,4.7));
    };
    // The lamp fills the gap between two tapering vanes. Read the
    // station along the curved pocket, not as a lateral dimension.
    add("Corner optic surround",Sensor,rect(249.,361.,316.,414.,12.),4.2,3.1);
    add("Fog reflector",Chrome,rect(254.,364.,314.,411.,17.),8.,2.3);
    add("Fog lamp",Lamp,rect(257.,366.,312.,409.,17.),10.,.95);
    add("Fog projector",Reflect,ellipse({285.,387.5},{20.,17.}),11.8,.77);
    add("Projector cutoff",Alloy,rect(262.,391.,305.,394.5,1.4),13.4,.64);
    for(bool top:{false,true}){
        double z=top?415.:352.;
        double lean=top?-3.9:1.8;
        add(top?"Upper fog vane":"Lower fog vane",Graphite,
            {{219,z+2.-lean},{279,z+1.},{317,z+lean},{317,z+10.+lean},
             {279.,z+10.},{233,z+7.-lean}},14.,7.2);
        add(top?"Upper vane edge":"Lower vane edge",Chrome,
            {{228,z+3.-lean},{276,z+2.},{314,z+2.4+lean},{313,z+4.4+lean},
             {277,z+3.9},{243,z+5.4-lean}},15.45,.9);
    }
    std::vector<Solid> ribs;
    for(int i=0;i<7;i++){
        double u=255.+8.9*i;
        double z=431.+(u-249.)*1.28;
        ribs.push_back(face.piece({{u,423.},{u+2.,423.},{u+5.,z},{u+3.,z}},3.9,2.6,6.));
    }
    ribs.push_back(face.piece(rect(254.,422.1,313.,424.2,.71),2.64,1.3,4.));
    m.both("Front bumper","Air curtain ribs",Graphite,unite(ribs));
    auto ring=face.piece(ellipse(outerCentre,{10.5,10.5}),1.96,1.45,4.7);
    m.both("Front bumper","Corner sensor ring",Seal,piercedSeat(ring,hole),Print::Skip,
           "Illustrative sensor seat. Bore and section estimated.");
    add("Corner sensor",Sensor,ellipse(outerCentre,{outerRadius,outerRadius}),outerFace,outerDepth);
}
openings::Hole inlet(Model& m,const Skin& skin){
    Project nose{skin.raw,View::Nose};
    auto add=[&](std::string id,Mat mat,Solid s){
        m.add("Front bumper",id,mat,s,Print::Skip,
              "Air inlet study. Retainer and internal parts unmeasured");
    };
    std::vector<Solid> posts,fins;
    for(int i=-3;i<=3;++i){
        double y=i*133.;
        for(auto seg:{P{322,332.8},P{342,352.2},P{361.5,383.}}){
            posts.push_back(nose.badge(rect(y-2.1,seg.x,y+2.1,seg.y),-17.,24.,5.));
            // Each of the three forward tongues stops at the back
            // of its own louvre. A recessed spine joins them.
            double reach=80.+.00016*y*y;
            double z=(seg.x+seg.y)*.5;
            double x=nose.point({y,z},-38.2).x;
            posts.push_back(box({(x+reach+1.6)/2.,y,z},{reach+1.6-x,2.75,4.}));
            if(seg.x==342.)posts.push_back(box({reach,y,349.},{3.55,4.1,48.}));
        }
    }
    posts.push_back(drape(rect(-402.,345.4,402.,348.6,1.),18.,
        [](P p){return V{81.2+.00016*sqr(p.x),p.x,p.y};},{2.65,0.,0.}));
    auto raise=[](Solid s){return s.Warp([](V& p){
        double roll=(1.2+5.1*ease((p.x-33.)/74.))*ease((p.z-370.)/13.);
        p.z+=p2::nose::centerLift(p.z)-roll;
    });};
    // Form each rib before joining it. Warping the cut triangulation
    // after the union can invert a thin face on a tongue's flat side.
    for(auto& rib:posts)rib=raise(rib);
    add("Intake baffles",Black,unite(posts));
    for(int i=-30;i<=30;i++)
        fins.push_back(box({165.,i*15.,349.},{10.4,2.8,69.}));
    for(double z:{314.,379.})fins.push_back(box({165.,0.,z},{5.6,904.,2.45}));
    add("Recessed cooling fins",WheelWell,unite(fins));
    // Through-flow is open into the dedicated radiator inlet chute.
    constexpr P centre{356.,372.9};
    constexpr double radius=8.9,height=-2.3;
    V rise{0.,0.,p2::nose::barRise};
    // Stagger the cutter vertices away from the carrier's narrow trim triangles.
    auto hole=seatBore(centre,radius,6.25,56,[&](P p){return nose.point(p,height)+rise;});
    auto carrier=nose.badge(roundCorners({{331,361.8},{475,362.3},{449,383.1},{332,383.4}},3),-4.3,3.,7.);
    m.both("Front bumper","Inner sensor carrier",Graphite,piercedSeat(carrier.Translate(rise),hole),
           Print::Skip,"Illustrative sensor carrier. Bore and section estimated.");
    m.both("Front bumper","Inner parking sensor",Black,
           nose.badge(ellipse(centre,{radius,radius}),height,1.5,4.).Translate(rise));
    return hole;
}
void rearElectrics(Model& m){
    // Loose US rear fascia viewed from the body side. The long antenna
    // frame has an offset diagonal, a controller and three cable entries.
    // Keep those volumes for a local packaging study behind the valance.
    auto add=[&](std::string label,Mat mat,Solid s){
        m.add("Rear bumper",label,mat,valance::locate(s),Print::Skip,
              "Rear bumper electric equipment illustrated by topology. Mounts, service space and sensor fields unknown");
    };
    auto carve=[](Poly p){
        return prism(roundCorners(p,8.),297.,13.);
    };
    auto frame=roundedPlate(rect(4383.,-374.,4515.,348.,8.),300.7,304.9,1.1);
    frame=frame-carve({{4413.,-24.},{4495.,-71.},{4495.,271.},{4413.,271.}})
               -carve({{4413.,-161.},{4495.,-161.},{4495.,-92.},{4413.,-45.}});
    std::vector<Solid> rail{frame};
    for(auto loc:valance::clips){
        V p{loc.x,loc.y,295.};
        // Narrow tongue passes through each rectangular cut. Its base
        // and foot stop on opposite sides with a little assembly play.
        rail.push_back(box(p+V{.0,0.,2.},{11.4,27.,10.1}));
        rail.push_back(prism(rect(p.x-11.2,p.y-21.,p.x+11.2,p.y+21.,2.4),291.9,2.35));
        auto q=prism(rect(p.x-5.7,p.y-13.9,p.x+5.7,p.y+13.9,1.5),290.7,1.9);
        auto plate=q-box(p+V{1.,0.,-3.},{6.7,21.,3.});
        rail.push_back(plate);
    }
    auto carrier=unite(rail);
    for(auto loc:valance::clips){
        V p{loc.x,loc.y,295.};
        carrier=carrier-box(p+V{0.,0.,4.},{5.35,18.9,21.});
    }
    add("Kick sensor frame",Sill,carrier);
    auto frameEdge=roundedPlate(rect(4387.,-349.,4400.,326.,5.),305.6,310.1,1.);
    add("Kick antenna",Black,frameEdge);
    auto base=ovalBox({4470.,-271.,308.64},{63.,131.,4.7},1.94);
    auto cover=ovalBox({4471.,-271.,317.8},{51.,95.,12.1},2.2);
    auto rim=prism(rect(4445.,-320.,4497.,-222.,4.),322.,3.65)
                 -prism(rect(4448.,-317.,4494.,-225.,2.),321.,7.);
    std::vector<Solid> module{cover,rim};
    for(int k=-1;k<=1;k++)
        module.push_back(ovalBox({4446.,-271.+27.*k,318.8},{22.,23.,14.},2.1));
    add("Kick sensor base",Black,base);
    add("Kick sensor controller",Graphite,unite(module));
    for(int k=-1;k<=1;k++){
        double y=-271.+27.*k;
        auto plug=ovalBox({4425.5,y,318.8},{17.5,17.,11.5},1.7);
        plug=plug+ovalBox({4424.,y,325.4},{12.,12.,3.1},1.1);
        add("Kick sensor plug "+std::to_string(k+2),Seal,plug);
    }
    add("Kick antenna lead",Black,tube(openSpline({{4415,-244,319},{4411,-244,319},
          {4410,-238,315},{4407,-229,312},{4405,-222,312}},5),3.1,14));
    add("Kick controller lead",Seal,tube(openSpline({{4415,-271,319},{4411,-271,319},
          {4407,-277,313},{4406,-306,312},{4406,-331,314},{4396,-351,316},
          {4412,-360,319},{4450,-359,326},{4466,-363,328},{4480,-373,326}},6),4.15,14));
    add("Kick signal lead",Black,tube(openSpline({{4415,-298,319},{4409,-299,319},
          {4416,-316,318},{4425,-339,319},{4432,-344,316},{4436,-344,312}},6),3.3,14));
    assist::rearLeads(m);
}
// Local plate coordinates. Use the four existing raised lands of the
// H carrier. Only its two centre studs go through the bumper. Keep the
// slot adjustment in the plate independent of the smaller screw pilot.
Solid plateSeat(Solid bar,P centre,double face){
    auto land=prism(rect(centre.x-12.8,centre.y-7.6,centre.x+12.8,centre.y+7.6,2.4),3.,face-3.);
    // Smooth tapered entrance and exit. The represented shank is
    // radius 2.9. No thread geometry or physical grip is implied.
    auto bore=revolved({{0.,1.},{3.53,1.},{3.53,2.},{3.20,2.42},
                        {3.20,face-.5},{3.60,face},{3.60,14.},{0.,14.}},56).Rotate(90.);
    return (bar+land)-bore.Translate({centre.x,centre.y,0.});
}
} // namespace
// The US carrier is a separate H-shaped metal part. Derive the
// blank from the nominal North American 12 by 6 inch design field.
// Slot sizes, shell holes and the mounting transform are trial values.
void plateLight::addPlate(Model& m){
    auto at= openings::plate();
    auto local=[&](std::string name,Mat mat,Solid part){
        m.add("Rear bumper",name,mat,part.Transform(at.matrix()),Print::Skip,
             "US plate study. Nominal plate reference, carrier and fascia interfaces require measurement");
    };
    auto post=[](double radius,double start,double end,P pos){
        return Solid::Cylinder(end-start,radius,radius,{40}).Translate({pos.x,pos.y,start});
    };
    // An integral low flange leaves the drive and crown unchanged.
    // Use the original profile on the separate light cassette.
    auto screw=[&](P pos,double base,double reach,double flange=0.){
        Poly profile{{0.,-reach},{2.53,-reach},{2.9,-reach+.7},{2.9,0.}};
        if(flange>0.)profile.insert(profile.end(),{{flange,0.},{flange,.75},{flange-.22,1.},{5.5,1.}});
        else profile.push_back({5.5,0.});
        profile.insert(profile.end(),{{5.5,1.65},{4.6,2.9},{2.97,3.5},{0.,3.5}});
        auto part=revolved(profile,36).Rotate(90.);
        Poly key;
        for(int i=0;i<48;i++)key.push_back(polar(2.2+.33*std::cos(i*pi/4.),i*pi/24.));
        return (part-prism(key,1.28,3.)).Translate({pos.x,pos.y,base});
    };
    // Estimated opposing lands. Leave a small numerical gap between
    // independently exported faces, including both sides of the fascia.
    constexpr double gap=.02,back=13.3,front=14.6;
    auto carrier=prism(rect(-101.4,-9.6,101.4,9.6,2.5),2.,2.9);
    auto blank=roundedPlate(rect(-152.4,-76.2,152.4,76.2,7.2),back,front,.38);
    auto bead=prism(rect(-149.,-72.8,149.,72.8,5.),14.4,.77)
              -prism(rect(-147.1,-70.9,147.1,70.9,4.),14.,2.);
    for(double side:{-1.,1.}){
        double u=88.9*side;
        auto bar=prism(rect(u-12.8,-70.,u+12.8,70.,2.),2.,2.9);
        // Local foot on the H bar. The only body holes are at V=0.
        bar=bar+post(8.,gap,3.,{u,0.});
        for(double v:{-29.,-21.,17.,25.})bar=bar-post(2.9,0.,6.,{u,v});
        for(double sign:{-1.,1.}){
            P c{u,63.5*sign};
            bar=plateSeat(bar,c,back-gap);
            // Scallop only the added bead. Keep the original slot and
            // web clear for the flange at the limits of its adjustment.
            bead=bead-prism(rect(u-11.4,c.y-8.6,u+11.4,c.y+8.6,7.3,12),14.,2.);
            blank=blank-prism(rect(u-6.9,c.y-4.1,u+6.9,c.y+4.1,3.1),12.,5.);
            local(std::string("Plate ")+(sign>0?"upper":"lower")+" screw"+(side>0?" R":" L"),
                    Graphite,screw(c,front+gap,13.6,7.2));
        }
        carrier=(carrier+bar)-post(3.8,0.,6.,{u,0.});
        auto sign=side>0?" R":" L";
        local(std::string("Plate carrier stud")+sign,Brake,screw({u,0.},4.9+gap,18.,6.6));
        // A smooth pilot locates the separate backing socket in the
        // existing opening. Expansion, threads and retention are unknown.
        constexpr double shoulder=-3.8-gap;
        auto socket=post(8.,-13.8,shoulder,{u,0.})+post(4.4,shoulder-.5,-.45,{u,0.});
        local(std::string("Plate carrier socket")+sign,Black,socket-post(3.2,-15.,0.,{u,0.}));
    }
    local("Plate carrier",Chrome,carrier);
    local("Plate insert",Graphite,blank+bead);
    at=openings::reversing();
    auto bar=prism(rect(-111.,-16.4,175.,16.4,4.9),3.6,3.5)
              +prism(rect(-104.,-10.4,168.,10.4,3.),-18.,23.);
    bar=bar-prism(rect(-73.,-6.9,73.,6.9,3.1),3.,9.);
    Model seats;
    for(double y:{-91.,91.,154.}){
        // Keep the visible floor of the well. Raise only the land
        // inside the projected perimeter of the unchanged head.
        bar=bar-post(6.,.15,9.,{y,0.})+post(5.44,0.,.82,{y,0.})-post(3.47,-22.,9.,{y,0.});
        auto bridge=seat(bar,y);
        seats.add("Rear bumper","Plate light bridge "+std::to_string(int(y)),Black,
                  bridge.Transform(at.matrix()),Print::Skip,
                  "Estimated bridge behind the valance opening. Smooth pilot, retention unknown");
        local("Plate light screw "+std::to_string(int(y)),Brake,screw({y,0.},.85,13.));
    }
    m.add("Rear bumper","Plate light cassette",Black,bar.Transform(at.matrix()),Print::Skip,
          "Plate light study. Estimated head seats and pads at the original valance window");
    local("Plate light lens",Lamp,prism(rect(-72.,-6.,72.,6.,2.),3.7,3.8));
    for(double side:{-1.,1.})
        local(std::string("Plate light optic")+(side>0?" R":" L"),Chrome,
              prism(rect(side*56.-10.,-4.7,side*56.+10.,4.7,1.6),8.,.6));
    auto bezel=roundedPlate(rect(107.,-13.4,138.,13.4,7.),7.7,16.1,2.6)
               -post(9.2,10.4,18.,{122.5,1.});
    local("Rear camera bezel",Seal,bezel);
    local("Hatch camera",Lamp,ellipsoid({122.5,1.,14.14},{8.38,8.38,3.2},40));
    local("Rear camera aperture",Reflect,ellipsoid({122.5,1.,17.55},{4.2,4.2,.19},32));
    m.append(seats);
}
namespace {
void rearTrim(Model& m,const Patch& back){
    rearElectrics(m);
    rim::Face reflector{back,normalize(V{.7,.715,0}),2.*rearSpan};
    // The cover and lower moulding overlap on a stepped interior
    // ledge, open at the ends. Leave a recess for the light cassette.
    Patch flange{"Rear valance shoulder",{},false},inner{flange.name+" inner",{},false};
    for(int i=0;i<187;i++){
        double a=2.*greville(i,187)-1.,span=1034.*a;
        double u=back.spansU()*(.5+.5*span/rearSpan);
        V p=back.at(u,back.spansV());
        V tang=normalize(back.at(u+.12,back.spansV())-back.at(u-.12,back.spansV()));
        V n=normalize(V{tang.y,-tang.x,0.});
        double y=std::abs(span),lamp=ease((260.-y)/64.);
        // Across the recess the rail pulls straight forward. A section
        // normal to the ramp would migrate sideways into the sloping wall.
        n=normalize(V{1.,0.,0.}+(n-V{1.,0.,0.})*ease((y-416.)/133.));
        // Tuck the rib inboard where the flat licence shelf turns
        // upwards into the diagonal reflector return.
        double off=18.25+46.*lamp+5.5*ease((y-322.)/35.)*ease((423.-y)/47.);
        auto& outer=flange.poles.emplace_back();
        auto& under=inner.poles.emplace_back();
        for(auto w:Loop{{0,-4,2.2},{.1,3,2.2},{.39,11,2.},
                      {.54,13,1.78},{.73,14,.68},{1.,14,0.}}){
            auto q=p-(off-10.*w.x)*n+V{0,0,w.y+5.*lamp};
            outer.push_back(q);under.push_back(q-n*w.z+V{0,0,std::sqrt(2.25*2.25-w.z*w.z)});
        }
    }
    m.add("Rear bumper","Valance seam rail",Sill,sampleBand(closeSheet(flange,inner),3,3),
          Print::Skip,"Upper valance support with camera clearance. Section inferred");
    auto pod=[&](std::string label,Mat mat,Loop columns,double h,double d){
        for(auto& q:columns){
            q.x+=rearSpan;
            q.y+=valance::cornerRise;
            q.z+=valance::cornerRise;
        }
        auto part=reflector.ribbon(columns,h,d,5.);
        if(label=="Reflector bezel"){
            std::vector<Solid> fittings{part};
            for(auto& slot:openings::slots("Lower rear valance")){
                auto& f=slot.frame;
                if(f.origin.y<0||std::abs(f.normal.z)>.01)continue;
                auto n=f.normal,q=f.origin;
                auto p=surfacePoint(part,q-n*24.,q+n*24.);
                double end=dot(n,p-q);
                auto tab=rect(-10.,-1.22,10.,1.22,.45,3);
                fittings.push_back(drape(tab,3.5,[&](P u){
                    auto pt=f.at(u,0.);
                    return surfacePoint(part,pt-n*24.,pt+n*24.)+1.12*n;
                },n*18.55));
                fittings.push_back(prism(rect(-7.,-2.6,7.,2.6,.84,3),end-18.,3.7).Transform(f.matrix()));
            }
            part=unite(fittings);
            if(part.Decompose().size()!=1)throw std::runtime_error("Check reflector fingers");
        }
        m.both("Rear bumper",label,mat,part);
    };
    pod("Reflector bezel",Black,{{455,426,431},{472,425,456},{491,424,488},
          {561,426,491},{708,426,495},{756,425,492},{817,422,481},
          {905,416,461},{953,414,444},{983,412,417}},4.8,3.5);
    pod("Rear reflex lens",DarkRed,{{594,481,485},{616,437,488},{639,435,490},{706,432,490},
          {747,431,487},{805,430,479},{879,424,459},{932,421,435}},
          7.9,2.5);
    std::vector<Solid> cells;
    for(int j=0;j<21;j++){
        double x=rearSpan+620.+8.57*j;
        double z=455.+valance::cornerRise-6.*ease((x-rearSpan-725.)/79.);
        cells.push_back(reflector.piece(rect(x,z,x+2.,z+16.),8.8,.57,6.));
    }
    double rib=455.+valance::cornerRise;
    cells.push_back(reflector.ribbon({{rearSpan+619.,rib,rib+16.},{rearSpan+723.,rib,rib+16.},
          {rearSpan+796.,rib-6.,rib+10.}},8.35,.258,5.));
    m.both("Rear bumper","Reflex ribs",DarkRed,unite(cells));
    plateLight::addPlate(m);
}
} // namespace
BodyPanel rearApron(BodyPanel lower,const Loop& rim){return joined(lower,rim);}
void addRearTrim(Model& m,const Patch& back){rearTrim(m,back);}
std::vector<BodyPanel> insertPatches(const Skin& skin){
    return inserts(skin,fasciaOpenings(skin));
}
openings::Hole assist::cornerBore(const Patch& surface,bool left){
    auto face=bezelFace(surface,left);
    auto hole=seatBore(outerCentre,outerRadius,7.,48,[&](P p){return face.point(p,outerFace-outerDepth*.5);});
    if(left)hole.axis=-hole.axis;
    return hole;
}
void addInserts(Model& m,const Skin& skin){
    auto inner=inlet(m,skin);
    for(auto& p:insertPatches(skin)){
        auto solid=p.name=="Lower grille duct"?adaptiveBand(p.faces,.024):sampleBand(p.faces,3,3);
        const bool bezel=p.name.starts_with("Fog bezel ");
        if(bezel){
            bool left=p.name.ends_with(" L");
            auto corner=assist::cornerBore(p.faces.front(),left);
            solid=piercedSeat(solid,corner);
            if(!left){
                fogOptics(m,p.faces.front(),corner);
                assist::frontLeads(m,inner,corner);
            }
        }
        if(p.name.starts_with("Chin "))solid=openings::pierce(solid,p.name);
        m.add("Front bumper",p.name,
            p.name.starts_with("Intake")?Graphite:p.name=="Chin inlet"?WheelWell:Black,solid,Print::Skip,
            bezel?"Illustrative fog bezel. Sensor bore and section estimated.":
                  "Insert fitted to the reconstructed bumper cutout. Shape estimated");
    }
}
} // namespace p2
