#include "p2/scuttle.hpp"
#include "p2/surface.hpp"
#include "p2/wheelhouses.hpp"
#include <algorithm>
#include <cmath>

namespace p2::scuttle {
namespace {
double rise(double t,double a,double b){return ease((t-a)/(b-a));}
double land(double t,double a,double b,double c,double d){return rise(t,a,b)*rise(t,d,c);}
double rib(double t,double half){return ease(1.-std::abs(t)/half);}
double threshold(double y){return 489.+43.*rise(std::abs(y),394.,48.);}
double upper(double y){return 839.-12.*sqr(y/625.);}
double foot(double y){return 1176.+4.5*rise(std::abs(y),386.,482.);}
double wt(double z){return 527.+46.*rise(z,591.,699.)+51.*rise(z,699.,823.);}

// Looking aft at a stripped shell, the stepped transverse rail rises
// over the centre. Above it sit three different openings and an offset
// round stamping. The uninterrupted area between them is quite shallow.
BodyPanel dash(){
    Patch p{"Front bulkhead",{},false};
    for(int j=0;j<=34;++j){
        auto& row=p.poles.emplace_back();
        double t=j/34.;
        double half=wt(mix(490.,827.,t));
        for(int i=-48;i<=48;++i){
            double y=half*i/48.,a=std::abs(y);
            double z=mix(threshold(y),upper(y),t);
            double side=rise(a,423.,555.);
            double floor=land(t,.012,.17,.88,1.);
            double x=foot(y)-12.*rise(z,510.,732.)+4.*rise(z,782.,837.);
            double hole=std::hypot(y+272.,z-699.);
            double step=std::hypot((y+448.)*.94,(z-623.)*.76);
            double boss=std::hypot(y-442.,z-747.);
            x+=floor*(
                17.*side+3.8*rib(z-563.+.18*a,24.)
               -9.2*rise(hole,93.,66.)-5.1*rib(hole-87.,15.)
               +10.*rise(step,84.,57.)-6.3*rib(step-67.,21.)
               +6.*rise(boss,62.,38.)-4.2*rib(boss-42.,18.)
               -8.1*land(y,-91.,-69.,71.,96.)*land(z,554.,580.,732.,762.)
               -5.9*rib(a-139.+.18*(z-675.),18.)*land(z,538.,576.,701.,743.)
               -4.7*rib(y+155.+.73*(z-748.),21.)*land(z,654.,695.,760.,785.)
               -4.1*rib(y-185.-.84*(z-702.),21.)*land(z,628.,650.,799.,832.)
               +8.6*land(y,191.,230.,296.,326.)*land(z,554.,579.,792.,818.)
               -5.7*rib(y-235.,17.)-4.1*rib(y-271.,16.)
               -5.1*rib(z-794.+.06*y,16.)*land(y,-398.,-369.,11.,73.)
               -4.4*rib(z-555.-.12*y,15.)*land(y,-87.,-36.,329.,371.));
            row.emplace_back(x,y,z);
        }
    }
    return {p.name,closeSheet(p,{2.05,0.,0.})};
}

// The toe panels stop at the separate floor edge. A raised centre part
// changes section across the tunnel rather than spanning the footwells.
BodyPanel toe(int s){
    std::string name=s==0?"Front tunnel closing":s>0?"Toe board R":"Toe board L";
    Patch p{name,{},false};
    const int count=s==0?28:41;
    for(int j=0;j<=25;++j){
        auto& row=p.poles.emplace_back();
        double t=j/25.;
        double wall=land(t,.018,.152,.75,.955);
        double w=130.-27.*rise(t,.1,.86);
        double far=520.+7.*rise(t,.29,.91);
        for(int i=0;i<=count;++i){
            double u=i/double(count);
            double y=s==0?mix(-w,w,u):s*mix(w+2.2,far,s<0?1.-u:u);
            double k=std::abs(y);
            double z=mix(225.5,threshold(y)-1.85,t);
            double x=mix(1168.8,foot(y),ease(t));
            x+=7.4*land(t,.048,.17,.56,.905);
            double field=wall*land(u,.0,.12,.86,1.);
            if(s==0){
                x-=field*(17.*rise(k,101.,60.)+6.*rib(k-61.,18.)
                      -5.*rib(z-381.,22.)-3.2*rib(y,13.));
            }else{
                x+=field*(2.5*rise(k,264.,396.)+3.8*rib(k-237.-.21*(z-394.),17.)
                      -4.9*rib(k-283.-.14*(z-394.),23.)-7.2*rib(k-451.,28.)
                      -6.4*rib(k-181.,19.)-3.7*rib(z-313.,16.)*rise(k,458.,384.));
            }
            row.emplace_back(x,y,z);
        }
    }
    return {p.name,closeSheet(p,{2.04,0.,0.})};
}

BodyPanel rail(){
    Patch p{"Front dash crossmember",{},false},q{p.name+" back",{},false};
    for(int i=-38;i<=38;++i){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        double y=13.*i,k=std::abs(y);
        double z=threshold(y),w=rise(k,293.,408.);
        double x=1166.+2.7*w-12.4*rise(k,143.,77.);
        double depth=60.-25.*w-5.4*rib(k-360.,38.);
        double height=91.+20.*rise(k,272.,423.);
        auto add=[&](double X,double Z,double u,double v){
            a.emplace_back(x+X,y,z+Z);
            b.emplace_back(x+X+u,y,z+Z+v);
        };
        add(0.,27.,-2.4,0.);
        add(0.,14.,-2.4,0.);
        add(-.8,8.,-2.4,.46);
        add(-3.4,5.,-1.15,2.14);
        add(-7.1,4.2,0.,2.45);
        add(-.44*depth,4.2,0.,2.45);
        add(-depth+8.,4.,0.,2.45);
        add(-depth+2.,2.3,-1.29,2.07);
        add(-depth,-1.,-2.29,1.);
        add(-depth,-8.,-2.4,0.);
        for(double t:{.128,.182,.235,.285,.32,.46,.59,.68,.715,.767,.819,.87})
            add(-depth+5.6*(rib(t-.234,.079)+rib(t-.767,.079)),-height*t,-2.4,0.);
        add(-depth,-height+7.,-2.4,0.);
        add(-depth+.3,-height+3.3,-2.29,-.81);
        add(-depth+2.8,-height+1.1,-1.6,-1.79);
        add(-depth+7.,-height,-.5,-2.37);
        add(-.45*depth,-height,0.,-2.4);
        add(-8.,-height,0.,-2.4);
        add(-3.,-height-1.,-1.24,-2.13);
        add(-.41,-height-4.4,-2.3,-.58);
        add(0.,-height-9.,-2.4,0.);
        add(0.,-height-21.,-2.4,0.);
    }
    return {p.name,closeSheet(p,q)};
}
// Gutter under the lower windscreen. The two drain openings belong to
// the floor of the trough. Service panels remain outside this pressing.
BodyPanel trough(){
    Patch p{"Scuttle water channel",{},false},q{p.name+" back",{},false};
    for(int i=-42;i<=42;i++){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        double y=i*16.3,k=std::abs(y),arch=sqr(k/684.6);
        double z=upper(y)+1.9+.8*rib(k-190.,35.);
        double x=1148.+3.2*arch;
        double riseBack=926.+5.2*arch-z;
        double front=55.+5.*arch+6.*land(k,236.,284.,378.,401.);
        double bead=2.9*rib(k-193.,32.)+3.5*rib(k-427.,35.);
        auto add=[&](double X,double Z,double dx,double dz){
            a.emplace_back(x+X,y,z+Z);b.emplace_back(x+X+dx,y,z+Z+dz);
        };
        add(12.,front,-.12,-2.);
        add(5.,front,0.,-2.);
        add(1.,front-.9,1.17,-1.68);
        add(.15,front-4.,1.99,-.34);
        add(0.,front-7.,2.,0.);
        for(double u:{.81,.62,.48,.35,.22})add(bead*rib(u-.48,.31),front*u,2.,0.);
        add(.3,6.,1.99,.26);
        add(1.65,2.,1.46,1.43);
        add(5.,.1,.26,1.99);
        add(13.,0.,0.,2.);
        add(22.,0.,0.,2.);
        add(38.,.2,0.,2.);
        add(57.,.8,0.,2.);
        add(69.,2.2,-.56,1.92);
        add(73.,6.3,-1.81,.84);
        add(74.,13.,-2.,.21);
        for(double u:{.23,.38,.56,.77,.86}){
            double crown=4.2*land(k,73.,93.,492.,511.)*rib(u-.56,.25);
            add(74.+4.1*u-crown,riseBack*u,-2.,0.);
        }
        add(78.,riseBack-7.,-2.,0.);
        add(79.,riseBack-2.9,-1.84,.84);
        add(82.,riseBack-.26,-.72,1.89);
        add(88.,riseBack,0.,2.);
        add(98.,riseBack,0.,2.);
    }
    return {p.name,closeSheet(p,q)};
}

// Forward shelf spans the space between the apron webs. A local step
// turns its leading edge down, including the two pressed saddles.
BodyPanel shelf(){
    Patch p{"Scuttle forward shelf",{},false},q{p.name+" under",{},false};
    for(int i=-33;i<=33;++i){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        double y=i*12.68,k=std::abs(y);
        double z=849.5+14.*sqr(y/418.);
        double x=1032.+71.*sqr(k/418.)-7.*rise(k,163.,100.);
        double web=12.+21.*rib(k-160.,42.);
        double width=1144.9-x;
        auto add=[&](double X,double Z,double dx,double dz){
            a.emplace_back(x+X,y,z+Z);
            b.emplace_back(x+X+dx,y,z+Z+dz);
        };
        add(0.,-web,1.92,0.);
        add(0.,-web*.67,1.92,0.);
        add(.29,-4.,1.89,-.37);
        add(1.85,-1.17,1.29,-1.48);
        add(4.3,-.2,.38,-1.92);
        add(7.,0.,0.,-1.91);
        for(double t:{.19,.24,.3,.36,.48,.59,.72,.78,.83}){
            double arc=3.6*rise(k,387.,300.)*(rib(t-.29,.077)+rib(t-.695,.087));
            add(width*t,arc+3.6*t,0.,-1.91);
        }
        add(width-5.,3.8,.31,-1.91);
        add(width-2.,4.4,1.13,-1.55);
        add(width-.3,8.6,1.91,-.38);
        add(width,14.,1.92,0.);
        add(width,23.,1.92,0.);
    }
    return {p.name,closeSheet(p,q)};
}
// Transition from the toe board at the tunnel to the rear edge of the
// front wheel tub. Its outside edge turns up beside the lower A-post.
// The upper section recedes to leave room for the dash end cap.
BodyPanel corner(){
    Patch p{"Toe corner R",{},false};
    const Poly curve{{0.,0.},{4.,4.},{9.,12.},{14.,23.},{19.,36.},
        {24.,45.},{32.,54.},{41.,62.},{52.,68.},{65.,71.},{78.,73.},
        {89.,74.},{107.,76.},{121.,78.},{134.,80.},{143.,81.},{146.,81.}};
    for(double z:{224.,237.,254.,267.,285.,309.,337.,359.,389.,405.,419.,433.,
        454.,465.,476.,493.,512.,541.,561.,587.,605.,624.,648.,660.,671.,
        692.,714.,728.,752.,770.,791.,803.,815.,823.}){
        auto& row=p.poles.emplace_back();
        double from=522.+7.7*rise(z,239.,491.)+(wt(z)-527.);
        double high=rise(z,490.,702.);
        double outer=669.9;
        for(auto c:curve){
            double t=c.x/146.;
            double y=mix(from,outer,t);
            double start=1170.+12.*land(z,226.,287.,405.,502.);
            double x=start+c.y+9.*rise(z,405.,228.)*rise(t,0.,.29);
            x-=rise(t,0.,.31)*(9.*rise(z,347.,401.)+32.*rise(z,409.,525.)+
                                                 16.*rise(z,512.,636.));
            x+=rise(t,.22,.48)*(
                  9.6*land(z,421.,467.,521.,552.)
                 -4.4*land(z,302.,329.,351.,368.)*rib(y-609.,28.));
            double k=rise(t,.52,.86);
            double top=mix(1175.,1214.+29.*k,ease(t)*.82+.18*rise(t,.01,.4));
            x=mix(x,top,high);
            x+=land(t,.01,.19,.9,.995)*(
                4.7*rib(z-444.-.22*(y-551.),17.)-2.4*rib(z-314.,17.)
               +4.*land(z,496.,527.,634.,659.)*land(y,539.,563.,591.,613.)
               +3.4*rib(y-581.-.2*(z-464.),21.)*land(z,517.,547.,755.,784.));
            row.emplace_back(x,y,z);
        }
    }
    return {p.name,closeSheet(p,{2.15,0.,0.})};
}
// Small platform where the toe stamping turns into the flat floor.
// The skirt follows the wheelhouse. Its back flange laps under the pan.
BodyPanel ledge(){
    Patch p{"Toe extension R",{},false},q{p.name+" inside",{},false};
    for(auto c:Poly{{522.6,1186.},{525.,1190.},{529.,1196.},{533.,1203.},
            {537.,1214.},{541.,1224.},{545.,1233.},{549.,1239.},{553.,1245.},
            {557.,1249.},{562.,1254.},{566.,1257.},{575.,1261.},{586.,1264.},
            {596.,1266.},{613.,1268.},{625.,1269.},{639.,1271.},{655.,1273.},
            {665.,1275.},{669.5,1275.}}){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        double y=c.x,x=c.y;
        double h=244.+60.*rise(y,522.,555.)+4.*rise(y,574.,616.);
        double end=1297.+37.*rise(y,540.,644.);
        auto add=[&](double X,double z,double dx,double dz){
            a.emplace_back(X,y,z);b.emplace_back(X+dx,y,z+dz);
        };
        add(x-8.,225.1,1.88,-.1);
        add(x-7.,235.,1.88,-.1);
        add(x-2.,mix(235.,h,.48),1.88,-.31);
        add(x,h-5.,1.92,-.35);
        add(x+1.,h-1.8,1.32,-1.39);
        add(x+4.5,h-.32,.41,-1.83);
        add(x+9.,h,0.,-1.91);
        for(double r:{.19,.27,.38,.48,.56,.72,.85,.94,1.}){
            double X=mix(x,end,r);
            double z=std::min(mix(h,307.,ease(r)),236.+70.*rise(X,1205.,1283.));
            z-=2.8*rib(y-580.,17.)*rib(r-.53,.42);
            add(X,z,0.,-1.91);
        }
    }
    return {p.name,closeSheet(p,q)};
}
} // namespace

std::vector<BodyPanel> pressings(){
    auto foot=corner(),heel=ledge();
    return {dash(),toe(-1),toe(0),toe(1),rail(),trough(),shelf(),foot,housing::opposite(foot),
            heel,housing::opposite(heel)};
}
void ports(const std::string& name,std::vector<openings::Slot>& holes){
    auto hole=[&](double y,double z,Poly outline){
        holes.push_back({openings::Plane{{1152.,y,z},{1.,0.,0.}},std::move(outline),-115.,123.});
    };
    auto disk=[&](double y,double z,double r){
        hole(y,z,ellipse({},{r,r},r>10.?64:32));
    };
    auto vertical=[&](double x,double y,Poly p){
        holes.push_back({openings::Plane{{x,y,868.},{0.,0.,1.}},std::move(p),-69.,71.});
    };
    if(name=="Scuttle water channel"){
        for(double s:{-1.,1.}){
            vertical(1183.,622.*s,ellipse({},{15.8,15.8},56));
            vertical(1189.,548.*s,ellipse({},{5.5,5.5},36));
            for(double y:{57.,238.,409.,520.,634.})
                holes.push_back({openings::Plane{{1226.,y*s,893.},{1.,0.,0.}},
                                 ellipse({},{3.8,3.8},32),-16.,14.});
        }
    }
    if(name=="Scuttle forward shelf"){
        vertical(1088.,201.,rect(-22.,-86.,22.,86.,13.,7));
        for(double s:{-1.,1.}){
            for(double y:{40.,87.,198.,302.,339.})
                vertical(1119.,y*s,ellipse({},{4.2,4.2},32));
            vertical(1107.,s*369.,ellipse({},{6.2,6.2},40));
            disk(158.*s,835.,5.8);
        }
    }
    if(name=="Front bulkhead"){
        hole(0.,654.,roundCorners({{-58.,-53.},{-58.,21.},{-10.,52.},{15.,58.},
            {57.,58.},{57.,-61.},{-47.,-61.}},15.,7));
        disk(-272.,699.,40.5);
        for(double s:{-1.,1.})disk(-272.+s*pushPin.x,699.+s*pushPin.y,5.1);
        hole(-448.,623.,roundCorners({{-37.,-14.},{-24.,30.},{-10.,46.},
            {11.,46.},{26.,30.},{35.,-10.},{31.,-29.},{15.,-40.},
            {-10.,-41.},{-31.,-31.}},11.,6));
        // Reference air-inlet aperture. Orientation from the early
        // loose case, no MY24 aperture or gasket dimensions available.
        hole(291.5,765.,rect(-114.5,-33.,114.5,33.,12.,7));
        disk(358.,598.,10.3);
        disk(443.,746.,5.7);
        for(double y:{-207.,-153.,-109.,92.,169.,277.,327.})
            disk(y,upper(y)-23.,4.9);
        hole(-551.,751.,rect(-25.,-35.,25.,35.,20.,7));
    }
    if(name=="Front dash crossmember"){
        for(double s:{-1.,1.}){
            for(double y:{110.,253.,278.,374.,418.,454.,474.}){
                disk(s*y,threshold(y)-46.3-8.*rise(y,314.,414.),y==374.?8.7:5.25);
            }
            for(double y:{312.,366.,402.}){
                disk(s*y,threshold(y)-80.2,4.1);
            }
            disk(345.*s,threshold(345.)-34.,5.35);
        }
    }
}
void add(Model& m){
    addModules(m);
    for(auto& p:pressings())
        m.add("Aperture supports",p.name,Paint,
            openings::pierce(adaptiveBand(p.faces,.097),p.name),Print::Skip,
            "Unmeasured bulkhead study from loose part and body photographs");
}
} // namespace p2::scuttle
