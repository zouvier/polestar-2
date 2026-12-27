#include "screen_drive.hpp"
#include "fascia_retention.hpp"
#include "p2/floor.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include "p2/linkages.hpp"
#include "hood_hardware.hpp"
#include "bonnet_catch.hpp"
#include <algorithm>
#include <cmath>

namespace p2 {
namespace {
// The current UK storage drawing distinguishes the shallow shelf and the
// deeper bin (15/32 cm fore-aft, 57/80 cm across, 9/23 cm wall callouts).
// Those are cross-market reference extents. US MY24 divider, draft, radii,
// attachment points and all installed positions are reconstructed.
constexpr double storageZ=625.;
double rimHeight(double x){return 807.+.15*(x-326.);}
struct VesselRow {
    P lip,shelf,bed,deck;
};
const VesselRow half[]{
    {{326,0},{335,0},{363,0},{204,0}},
    {{326,114},{335,112},{363,95},{204,158}},
    {{326,191},{335,183},{364,151},{206,253}},
    {{328,221},{338,209},{374,187},{213,338}},
    {{338,244},{351,238},{389,216},{223,410}},
    {{376,300},{394,291},{413,251},{245,487}},
    {{424,359},{441,341},{449,284},{315,575}},
    {{472,392},{485,376},{482,307},{387,646}},
    {{529,402},{530,392},{526,315},{511,696}},
    {{595,404},{581,386},{568,313},{675,713}},
    {{649,396},{617,371},{601,300},{812,722}},
    {{708,365},{641,333},{621,271},{991,726}},
    {{765,315},{646,282},{627,232},{1096,706}},
    {{791,273},{646,231},{627,188},{1131,612}},
    {{796,221},{646,182},{627,144},{1139,462}},
    {{796,126},{646,112},{627,91},{1141,220}},
    {{796,0},{646,0},{627,0},{1141,0}}
};
struct Tray{
    Poly lip,bed,ledge,deck;
    Tray(){
        auto add=[&](size_t i,double s){
            auto append=[&](Poly& p,P q){p.emplace_back(q.x,s*q.y);};
            append(lip,half[i].lip);append(ledge,half[i].shelf);
            append(bed,half[i].bed);append(deck,half[i].deck);
        };
        for(size_t i=0;i<std::size(half);i++)add(i,1.);
        for(size_t i=std::size(half)-2;i>0;--i)add(i,-1.);
    }
    static P normal(const Poly& p,size_t i){
        auto n=p.size();
        P t=normalize(normalize(p[(i+1)%n]-p[i])+normalize(p[i]-p[(i+n-1)%n]));
        return {-t.y,t.x};
    }
    Loop band(double radial,double drop)const{
        Loop p;
        for(size_t i=0;i<lip.size();i++){
            auto q=lip[i]+normal(lip,i)*radial;
            p.emplace_back(q.x,q.y,rimHeight(q.x)-drop);
        }
        return p;
    }
};
Loop between(const Loop& a,const Loop& b,double t){
    Loop line;
    for(size_t i=0;i<a.size();++i)line.push_back(a[i]+(b[i]-a[i])*t);
    return line;
}
// Turn each quadrant of the periodic wall into one edge of an
// inscribed quadrilateral. A single four-sided patch ending directly
// on a smooth oval would have collinear tangents at all four corners.
void cap(std::vector<Patch>& faces,size_t start,bool last){
    auto name=last?"Floor outside":"Floor inside";
    auto edge=[&](size_t side,size_t i){
        auto& p=faces[start+side].poles[i];
        return last?p.back():p.front();
    };
    const size_t n=faces[start].poles.size();
    V centre{0.,0.,0.};
    for(size_t k=0;k<4;++k)centre+=edge(k,0)*.25;
    auto corner=[&](size_t k){return centre+(edge(k%4,0)-centre)*.55;};
    auto inner=[&](size_t k,size_t i){
        double t=greville(int(i),int(n));
        return corner(k)*(1.-t)+corner(k+1)*t;
    };
    for(size_t k=0;k<4;++k){
        Patch quad{name,{},!last};
        for(size_t i=0;i<n;++i){
            auto a=edge(k,i),b=inner(k,i);
            quad.poles.push_back({a,(a*2.+b)/3.,(a+b*2.)/3.,b});
        }
        faces.push_back(std::move(quad));
    }
    Patch core{name,{},!last};
    for(size_t i=0;i<n;++i){
        auto& row=core.poles.emplace_back();
        for(size_t j=0;j<n;++j){
            double v=greville(int(j),int(n));
            row.push_back(i==0?inner(3,n-1-j):i==n-1?inner(1,j):
                          inner(0,i)*(1.-v)+inner(2,n-1-i)*v);
        }
    }
    faces.push_back(std::move(core));
}
BodyPanel vessel(const Tray& t){
    const std::string title="Front storage bin";
    auto wall=[&](bool outer){
        double h=outer?6.:0.;
        Bands rows(14);
        for(size_t i=0;i<t.lip.size();i++){
            P rim=t.lip[i]+t.normal(t.lip,i)*h;
            P foot=t.bed[i]+t.normal(t.bed,i)*h;
            P step=t.ledge[i]+t.normal(t.ledge,i)*h;
            auto put=[&](int j,P p,double z){rows[j].emplace_back(p.x,p.y,z);};
            double bottom=storageZ-h;
            double top=rimHeight(rim.x);
            double shelf=723.+57.*ease((rim.x-500.)/227.)-h;
            put(0,foot-t.normal(t.bed,i)*9.,bottom);
            put(1,foot,bottom);
            put(2,foot+t.normal(t.bed,i)*4.,bottom+7.);
            put(3,foot+(step-foot)*.32,bottom+37.);
            put(4,step+(foot-step)*.10,shelf-24.);
            put(5,step,shelf-9.);
            put(6,step+(rim-step)*.045,shelf-5.);
            put(7,step+(rim-step)*.11,shelf-3.);
            put(8,step+(rim-step)*.82,shelf+2.);
            put(9,step+(rim-step)*.93,shelf+5.);
            put(10,step+(rim-step)*.956,shelf+13.);
            put(11,step+(rim-step)*.98,top-28.);
            put(12,rim,top-9.);
            put(13,rim,top-3.);
        }
        return rows;
    };
    auto inside=wall(false),outside=wall(true);
    std::reverse(outside.begin(),outside.end());
    auto faces=rolledBand(title,{inside,{inside.back(),t.band(0.,.3),
                          t.band(6.,.3),outside.front()},outside});
    cap(faces,0,false);cap(faces,8,true);
    return {title,std::move(faces)};
}
BodyPanel surround(const Tray& tray){
    std::string name="Front compartment surround";
    Loop deck;
    for(auto p:tray.deck){
        double ridge=13.*ease((p.x-811.)/145.);
        double chamfer=26.*ease((p.y*p.y-285000.)/160000.)*ease((724.-p.x)/338.);
        deck.emplace_back(p.x,p.y,rimHeight(p.x)-9.+ridge-chamfer);
    }
    auto a=tray.band(9.,9.),b=tray.band(16.,8.),c=tray.band(27.,8.);
    auto shoulder=between(c,deck,.6);
    for(auto& v:shoulder)v.z+=5.;
    Bands surface{a,b,c,shoulder,between(c,deck,.90),deck};
    auto reverse=surface;
    for(auto& line:reverse)for(auto& v:line)v.z-=5.2;
    std::reverse(reverse.begin(),reverse.end());
    auto bridge=[](const Loop& a,const Loop& b){return Bands{a,between(a,b,.3),between(a,b,.7),b};};
    return {name,rolledBand(name,{surface,bridge(surface.back(),reverse.front()),
                                  reverse,bridge(reverse.back(),surface.front())})};
}
// Separate molded service shrouds between the apron and bin. The outer
// lip sweeps up under the fender. Small offsets leave a visible joint.
std::vector<BodyPanel> servicePanels(){
    std::vector<BodyPanel> result;
    Patch p{"Front side service shroud R",{},false};
    struct Row {double x,y,far,z,drop;};
    for(auto v:std::vector<Row>{{294,488,593,754,12},{298,492,629,755,8},
            {322,518,664,755,6},{355,550,708,758,4},{405,587,765,764,1},
            {450,624,812,772,0},{514,652,820,794,7},{593,663,828,817,5},
            {680,670,830,837,9},{800,680,831,856,10},{863,681,827,868,13},
            {899,680,821,875,13},{921,680,806,878,14},{933,679,760,881,14},
            {955,678,758,885,16},{975,678,756,892,16},{1052,648,755,907,16},
            {1095,575,762,913,12},{1130,533,762,918,9},{1151,510,762,923,8}}){
        auto& r=p.poles.emplace_back();
        for(auto q:Poly{{0.,0.},{.15,0.},{.32,0.},{.43,8.},{.54,12.},
                {.65,15.},{.72,15.},{.75,7.},{.79,4.},{.92,4.},{.96,11.},{1.,12.}})
             r.emplace_back(v.x,mix(v.y,v.far,q.x),v.z+q.y-v.drop*q.x);
    }
    result.push_back({p.name,closeSheet(p,V{0.,0.,-3.4})});
    p.name.back()='L';
    for(auto& row:p.poles)for(auto& q:row)q=mirrorY(q);
    p.flip=true;
    result.push_back({p.name,closeSheet(p,V{0.,0.,-3.4})});
    auto mirrored=[&](Patch patch,double thickness){
        result.push_back({patch.name,closeSheet(patch,V{0.,0.,-thickness})});
        patch.name.back()='L';
        for(auto& row:patch.poles)for(auto& q:row)q=mirrorY(q);
        patch.flip=!patch.flip;
        result.push_back({patch.name,closeSheet(patch,V{0.,0.,-thickness})});
    };
    // Narrow outboard edge of the slot over the hinge shoe.
    Patch lip{"Hinge slot rim R",{},false};
    for(auto p:Loop{{942,827,881},{964,826,884},{995,824,892},
            {1063,822,902},{1103,817,913},{1131,816,919},{1151,815,923}}){
        auto& r=lip.poles.emplace_back();
        for(P q:Poly{{0.,0.},{.12,3.},{.22,5.},{.58,6.},{.88,6.},{1.,-.5}})
            r.emplace_back(p.x,mix(805.,p.y,q.x),p.z+q.y);
    }
    mirrored(lip,3.2);
    // Raised corner pieces close the sight line into the lamp housings.
    // Each has a shoulder, a flat flange and a turn down at the lamp end.
    Patch wing{"Lamp access shield R",{},false};
    for(auto a:std::vector<Row>{{164,511,599,764,5},{178,514,627,766,6},
              {193,518,650,767,7},{224,522,679,767,11},{250,534,709,767,11},
              {282,561,739,769,17},{312,596,765,771,19},{343,638,787,775,20},
              {385,677,802,780,18},{411,694,812,784,15},{437,709,820,788,16},
              {472,749,831,800,15},{501,776,819,811,12},{508,788,805,812,10}}){
        auto& row=wing.poles.emplace_back();
        for(auto b:Poly{{0.,-2.},{.03,1.},{.15,2.},{.33,3.},{.54,3.},
                  {.72,2.},{.8,3.},{.85,7.},{.94,8.},{.99,7.},{1.,3.}})
            row.emplace_back(a.x,mix(a.y,a.far,b.x),a.z+b.y+b.x*a.drop);
    }
    mirrored(wing,3.2);
    // Carry the aft edge over the post transition, then under the glass.
    // The inboard step tucks below the centre cowl beside the spindle.
    // Reconstructed sight lines only. No seal, drain or fit dimensions.
    Patch cheek{"Cowl corner cover R",{},false};
    for(auto a:std::vector<Row>{{1096,621,648,941,3},{1101,621,685,942,7},
                {1139,621,719,951,9},{1168,621,746,951,11},
                {1197,613,749,954,21},{1229,612,758,961,29},
                {1236,614,761,961,33},{1243,615.1,763,961,34},
                {1249,611.5,774,961,34},{1252,610,782,962,33}}){
        auto& row=cheek.poles.emplace_back();
        for(auto b:Poly{{0.,0.},{.05,1.},{.18,2.},{.37,2.},{.43,3.},
                 {.58,0.},{.63,-1.},{.67,-2.},{.70,-3.},{.73,-3.},{.78,-2.},
                 {.82,-1.},{.88,0.},{.95,1.},{1.,-4.}}){
            double y=mix(a.y,std::min(758.,a.far),b.x)+std::max(0.,a.far-758.)*ease((b.x-.88)/.12);
            double turn=ease((y-668.)/60.);
            double rise=ease((a.x-1197.-24.*turn)/(42.-21.*turn));
            double reach=ease((a.x-1237.)/15.)*ease((736.-y)/22.);
            double step=965.8+6.5*ease((a.x-1228.)/14.)+3.*reach;
            double crown=982.5-1.4*sqr((y-694.)/70.)+1.2*reach;
            double lip=mix(step,crown,ease((y-621.)/16.));
            double z=mix(a.z+b.y-b.x*a.drop,lip,rise*ease((751.-y)/15.));
            row.emplace_back(a.x+reach*(47.+13.*turn),y,z);
        }
    }
    mirrored(cheek,3.3);
    Patch brow{"Upper radiator shroud",{},false};
    for(int i=-28;i<=28;i++){
        auto& row=brow.poles.emplace_back();
        double t=i/28.,u=t*t,h=759.-37.*u;
        for(auto q:Poly{{0,0},{.12,9},{.24,11},{.71,11},{.85,7},{1,6}}){
            row.emplace_back(mix(122.+61.*u,226.+69.*u,q.x),t*615.,h+q.y-24.*u*ease((q.x-.24)/.61));
        }
    }
    result.push_back({brow.name,closeSheet(brow,V{0.,0.,-3.1})});
    Patch cowl{"Lower windscreen cowl",{},false};
    for(int i=-30;i<=30;i++){
        auto& row=cowl.poles.emplace_back();
        double y=i*20.6,u=y*y/(691.*691.);
        for(auto q:Loop{{1096.,0.,944.},{1117.,45.,951.},{1123.,107.,962.},
                       {1125.,140.,978.},{1128.,152.,980.},{1145.,165.,983.},{1176.,172.,985.}}){
            row.emplace_back(q.x+q.y*u,y,q.z-(q.z-962.)*.18*u);
        }
    }
    result.push_back({cowl.name,closeSheet(cowl,V{0.,0.,-3.9})});
    return result;
}
void bonnetHardware(Model& m){
    bonnet::install(m);
    bonnetCatch::install(m);
}
void trunkDetails(Model& m){
    auto add=[&](std::string label,Mat mat,Solid part){
        m.add("Front compartment",label,mat,part,Print::Skip,
            "Under-hood detail reconstructed from photos. No hardware or hole locations");
    };
    // North American photos show a vertical partition, a soft repair case
    // at the right, and a shallow tool shelf beyond the main pocket.
    auto divider=sectionPrism(roundCorners({{367,628},{618,628},{634,690},
                 {638,776},{342,776},{342,725}},9.),72.,86.);
    add("Bin partition",Sill,divider);
    add("Repair pouch",Seal,ovalBox({491,-88,667},{169,247,80},21.));
    Loop track;
    for(auto p:rect(410,-207,572,31,18.))track.emplace_back(p.x,p.y,702.5);
    add("Repair pouch welt",Black,tube(track,2.25,8,true));
    auto tool=roundedPlate(rect(671,-214,751,221,17),791.,817.,8.);
    auto slot=prism(rect(692,-160,732,163,11),803.,25.);
    add("Upper shelf tray",WheelWell,tool-slot);
    add("Shelf handle",Graphite,roundedPlate(roundCorners({{686,-68},{733,-68},{729,-28},
         {729,45},{740,74},{689,74},{700,45},{701,-31}},10),818.,831.,1.7));
    // A separate cowl, side service panels, cap and safety catch.
    auto slope=[](Solid s){
        return s.Warp([](V& p){p.z+=rimHeight(p.x)-7.;});
    };
    auto cowl=roundedPlate(rect(897.,-568.,1101.,568.,35.),10.5,17.5,3.4);
    std::vector<Solid> vents;
    for(int i=-1;i<2;++i){
        for(int j=0;j<18;j++)for(int k=0;k<6;k++){
            double x=972.+k*15.;
            double y=(i+1)*223.-442.+j*11.7+5.85*(k%2);
            vents.push_back(prism(ellipse({x,y},{7.,4.65},6),7.,16.));
        }
    }
    add("Cowl service cover",Seal,slope(cowl-unite(vents)));
    Loop strip;
    for(int i=-32;i<=32;i++){
        double y=i*17.;
        strip.emplace_back(930.+20.*sqr(y/544.),y,rimHeight(930.+20.*sqr(y/544.))+17.5);
    }
    add("Cowl bead",Black,tube(strip,5.,16));
    auto bottle=slope(roundedPlate(ellipse({468.,515.},{38.,41.},38),7.,35.,5.5));
    auto capCover=slope(roundedPlate(ellipse({468.,515.},{36.,39.},38),36.,46.,3.));
    add("Filler neck",Black,bottle);
    add("Blue washer cap",Washer,capCover);
    add("Hood release tab",Gold,slope(roundedPlate(roundCorners(
          {{228,-365},{244,-349},{267,-339},{276,-365},{249,-380}},9.),8.,19.,1.6)));
}
void inletStudy(Model& m){
    // Looking in through the physical flap aperture. The five recesses
    // only convey the appearance of the US connector. There is no
    // dimensioned plug, contact specification or insertion envelope.
    auto install=[&](const std::string& id,Mat mat,Solid solid){
        m.add("Charging",id,mat,solid.Translate({flapDX,7.,flapDZ}).Transform(links::inletFrame()),Print::Skip,
              "Visual US charging inlet. Connector interface and electrical clearances unknown");
    };
    Poly q=closedSpline(Poly{{3580,867},{3580,844},{3596,837},{3651,836},{3729,836},
         {3766,840},{3795,873},{3839,932},{3846,957},{3835,978},{3812,984},
         {3710,982},{3613,981},{3583,979},{3576,949}},5);
    auto taper=[&](double scale,double depth,double vertical=0.){
        Loop ring;
        for(auto p:q)ring.emplace_back(3697+(p.x-3697)*scale,
                  -depth+.057*(p.y-905),910.+(p.y-910.)*(vertical>0.?vertical:scale));
        return ring;
    };
    // The dark surround continues behind the quarter edge in open views.
    // Estimate the flared return. The overlap and section are unmeasured.
    auto shell=loftRings({taper(.92,793.),taper(.965,802.),taper(1.03,882.),
                         taper(1.055,888.,1.105),taper(1.115,894.,1.26),
                         taper(1.12,898.,1.28),taper(1.11,901.,1.26),
                         taper(1.04,898.,1.08),taper(.99,895.),taper(.91,895.),
                         taper(.89,892.),taper(.865,880.),taper(.84,819.),
                         taper(.82,811.),taper(.78,809.)});
    // The hinge travels through a slot in the front wall of the bucket.
    auto slot=ovalBox({3582,-860,908},{72,92,44},6.);
    install("Inlet bucket",Seal,shell-slot);
    // The photographed details sit farther aft within the opening.
    // Trial offset for the whole static insert, including the catch.
    auto add=[&](const std::string& name,Mat mat,Solid relief){
        install(name,mat,relief.Translate({10.,0.,0.}));
    };
    auto cover=[&](Poly outline,double low,double high,double rad){
        return roundedPlate(outline,low,high,rad).Rotate(90,0,0);
    };
    // MY24 US photos constrain the visible proportions within the bucket.
    // Keep the original hinge and moving lid. Depth, trim section and
    // scale are illustrative. Only a blind visual relief is represented.
    auto mask=rect(3629.5,859,3724.5,966.5,22.,8);
    auto flange=cover(rect(3626,856,3728,969.5,25.,8),815.,873.,3.)
                 -cover(mask,828.,882.,1.);
    add("Inlet base",Sill,flange);
    auto bead=cover(rect(3626,856,3728,969.5,25.,8),873.8,879.,2.4)
               -cover(rect(3631,861,3723,964.5,20.,8),870.,885.,2.);
    add("Inlet perimeter lip",Seal,bead);
    add("Socket shield",Sensor,cover(rect(3631,860,3722,965,21.,8),829.,835.,2.));
    // Recess the existing decorative motifs together behind the trim.
    // Preserve the stylized inserts and their blind floors.
    auto motif=[&](const std::string& name,Mat mat,Solid shape){
        add(name,mat,shape.Translate({0.,11.,0.}));
    };
    constexpr double x=3674.,z=920.,low=z-39.;
    auto ring=[&](double r,double lo,double hi){return cylinderY(r,-hi,-lo,x,z,80);};
    auto dc=rect(x-29.5,low-17.,x+29.5,low+17.,16.75,8);
    auto boss=cover(dc,846.5,864.,1.35)
            +cover(roundCorners({{3646,880},{3702,880},{3685,962},{3663,962}},4.),846.5,853.,.86)
            +ring(22.2,846.5,864.);
    motif("Connector rim",Black,boss-ring(20.,849.,870.)
          -cover(rect(x-27.5,low-15.,x+27.5,low+15.,14.75,8),849.,870.,1.6));
    auto sockets=ring(15.7,849.6,860.);
    std::vector<Solid> holes;
    int index=0;
    for(auto p:Poly{{-6,5.6},{6,5.6},{-9.2,-4},{9.2,-4},{0,-8.8}}){
        double radius=p.y>0?4.6:(p.x?3.3:4.4);
        holes.push_back(cylinderY(radius,-865.,-851.,x+p.x,z+p.y,36));
        std::string n=std::to_string(++index);
        // Individual recessed inserts. Taper the lip and leave the
        // centre open to a dark floor on each of the five recesses.
        double q=radius-.38,b=q*.65;
        auto socket=mirror(revolved({{0.,851.45},{q,851.45},{q,858.},
                   {q-.26,858.45},{b+.29,858.45},{b,857.8},
                   {b,853.},{0.,853.}},44));
        motif("AC contact insert "+n,WheelWell,socket.Translate({x+p.x,0.,z+p.y}));
        motif("AC contact face "+n,Graphite,
            cylinderY(std::min(1.13,b-.42),-857.,-853.6,x+p.x,z+p.y,32));
    }
    motif("Connector face",Brake,sockets-unite(holes));
    auto lower=cover(rect(3653,low-10.75,3695,low+10.75,10.5,8),849.6,860.,1.3);
    for(double dx:{-10.7,10.7}){
        lower=lower-cylinderY(8.3,-864.,-851.,x+dx,low,48);
        auto socket=mirror(revolved({{0.,851.42},{7.87,851.42},{7.87,858.8},
                {7.44,859.32},{5.65,859.32},{5.2,858.7},{5.2,852.5},{0.,852.5}},60));
        motif(dx<0?"DC sleeve fore":"DC sleeve aft",WheelWell,socket.Translate({x+dx,0.,low}));
        motif(dx<0?"DC insert fore":"DC insert aft",Chrome,
            cylinderY(2.5,-855.,-853.,x+dx,low,32));
    }
    motif("DC recess",Brake,lower);
    // Broad raised band with daylight beneath. The loose cap views
    // show the fore tether and curved shoulders. The back stays solid.
    auto cap=cover(rect(3643,low-17.5,3705,low+17.5,17.,8),864.55,875.,3.8);
    auto band=roundedPlate(rect(3644,-889,3704,-869.,8.,8),low-8.5,low+8.5,1.55)
              -prism(rect(3648,-885.,3700,-872.,5.,8),low-10.,20.);
    motif("Lower protective cap",Seal,cap+band);
    std::vector<V> leash{{3642.6,-876.6,low},{3638,-878.,low+1.},{3636,-876.,low+6.},
          {3635.7,-872.,low+13.},{3636,-865.,low+20.},{3637,-857.,low+24.},
          {3637.5,-846.7,low+25.}};
    motif("Cap tether",Sill,tube(leash,1.32,14));
    motif("Status window",Led,cover(rect(3708,903,3712.5,930,2.),846.8,860.,1.15));
    constexpr double buttonX=3751.5,buttonZ=946.;
    // Sloping shoulder above the fixed catch. Its upper blend stops at
    // the existing bucket. The visible edge and button relief are estimates.
    auto shoulder=roundCorners({{3729.5,968.},{3752,967.},{3778,963.},{3775.,944.},
                          {3769.,932.},{3760.,931.},{3755.,921.},{3741.,928.},
                          {3733.,938.},{3729.5,950.}},5.);
    add("Release base",Sill,cover(shoulder,816.,869.,2.3)
          -cylinderY(14.15,-871.,-865.,buttonX,buttonZ,60));
    add("Release button",Graphite,cylinderY(13.5,-870.,-865.5,buttonX,buttonZ,60));
    auto plug=cover(rect(-2.5,-.75,2.5,2.8,1.1),859.35,859.94,.16);
    for(double u:{-1.45,1.45})plug=plug+box({u,-859.6,3.35},{.62,.4,2.25});
    auto wire=tube({{0,-859.6,-.6},{0,-859.6,-1.8},{.75,-859.6,-2.55},
                    {3.,-859.6,-2.55},{4.,-859.6,-3.4}},.32,12);
    add("Release marking",Alloy,(plug+wire).Rotate(0,-52,0).Translate({buttonX,-11.,buttonZ}));
    add("Flap catch socket",Sill,cover(rect(3761,905,3786,930,7.),816.,858.,4.));
    auto plunger=revolved({{0,858.5},{8,858.5},{8,862},{5.85,862.4},{5.85,864.8},
             {7.3,865.3},{7.3,868.4},{5.85,868.9},{5.85,871.6},{7,872.1},{7,875.2},
             {5.85,875.7},{5.85,878.3},{6.8,878.8},{6.8,882},{5.4,882.5},
             {5.4,889.},{4.1,891.},{1.55,891.},{1.55,885.},{0,885.}},48);
    add("Flap latch plunger",Seal,mirror(plunger).Translate({3773.,0.,917.5}));
    // The hinge centre lies ahead of the opening, under the quarter.
    // A recessed swing arm passes around the edge before the painted
    // panel turns over it. The loop and socket depths are inferred.
    auto mounted=[&](std::string name,Mat mat,Solid solid,bool moving){
        m.add(moving?"Flap carrier":"Charging",name,mat,solid.Transform(links::inletFrame()),Print::Skip,
              "Estimated charge flap hardware. Retention, pocket and pin geometry unmeasured");
    };
    auto p=links::portFixture;
    auto pin=[&](double r,double a,double b){
        return Solid::Cylinder(b-a,r,r,{36}).Translate(p+V{0.,0.,a});
    };
    auto root=ovalBox({3530.,-877.,936.},{10.,20.,74.},4.);
    for(double dz:{-34.,22.}){
        auto leaf=prism(roundCorners({{3553,-904},{3544,-902},{3526,-887},
                         {3527,-867},{3536,-869},{3556,-891}},4.),p.z+dz,12.);
        root=root+leaf+pin(9.,dz,dz+12.);
    }
    mounted("Flap hinge bracket",Seal,root-pin(4.,-37.,37.),false);
    mounted("Flap hinge shaft",Graphite,pin(3.5,-35.,35.),false);
    auto path=openSpline(Poly{{3549,-896},{3545,-873},{3545,-850},{3554,-840},
             {3583,-838},{3602,-843},{3611,-858},{3615,-886},{3625,-895.6}},5);
    auto arm=prism(stroke(path,7.5),919.,34.)+pin(8.,-18.4,18.4);
    mounted("Inlet swing arm",Sill,arm-pin(4.,-23.,23.),true);
    auto back=closedSpline(Poly{{3601,915},{3605,891},{3613,884},{3641,882},
        {3721,882},{3755,883},{3779,908},{3821,968},{3829,985},{3816,991},
        {3736,990},{3646,989},{3611,988},{3601,977}},6);
    auto base=cover(back,899.,907.,3.4);
    auto tilt=[](V& a){a.y+=.0045*sqr(std::max(0.,a.z-951.));};
    mounted("Inlet lid backing",Graphite,base.RefineToLength(9.).Warp(tilt),true);
    mounted("Inlet lid pad",Seal,cover(rect(3632,890,3738,982,29.),878.,897.,8.)
                .RefineToLength(10.).Warp(tilt),true);
}
} // namespace

std::vector<std::pair<std::string,Poly>> deckLimits(){
    return {{"Front compartment surround",rect(614.,-791.,1215.,791.)},
            {"Bin front moulding",rect(141.,-245.,611.,245.)},
            {"Bin shoulder cover R",rect(141.,248.,611.,791.)},
            {"Bin shoulder cover L",rect(141.,-791.,611.,-248.)}};
}
std::vector<Poly> deckHoles(){
    std::vector<Poly> list;
    list.push_back(rect(253.,-373.,273.,-350.,4.2,6));
    for(double y:{-425.,425.})list.push_back(rect(286.,y-39.,420.,y+39.,18.));
    return list;
}
std::vector<BodyPanel> compartmentPatches(const Skin&){
    Tray tray;
    auto parts=servicePanels();
    for(auto p:{vessel(tray),surround(tray),cabin::floor()})parts.push_back(std::move(p));
    return parts;
}
void addCompartments(Model& m,const Skin& s){
    for(auto& p:compartmentPatches(s)){
        bool front=p.name!="Passenger floor pan";
        auto solid=front?sampleBand(p.faces,6,6):adaptiveBand(p.faces,.14);
        if(p.name=="Passenger floor pan"||p.name=="Upper radiator shroud"
           ||p.name.starts_with("Front side service shroud "))solid=openings::pierce(solid,p.name);
        if(p.name=="Lower windscreen cowl")wipe::seals(m,solid);
        for(auto hole:wipe::ports(p.name))
            solid=solid-Solid::Cylinder(115.,hole.radius,hole.radius,{64}).Translate(hole.center);
        if(p.name=="Lower windscreen cowl")solid=solid.WithPrecision(2.5e-6).RemoveDegenerates();
        if(p.name=="Front compartment surround"){
            for(auto& shape:deckHoles())solid=solid-prism(shape,670.,188.);
            for(auto& [name,boundary]:deckLimits()){
                auto cover=solid^prism(boundary,682.,366.);
                if(name==p.name)cover=cover.WithPrecision(2.5e-6).RemoveDegenerates();
                if(name=="Bin front moulding")cover=openings::pierce(cover,name);
                m.add("Front compartment",name,Sill,cover,Print::Skip,
                    "Removable front covers separated at estimated mould lines from compartment photos");
                if(name==p.name||name=="Bin front moulding")continue;
                for(int sign:{-1,1})for(P point:Poly{{250.,274.},{254.,387.},{334.,537.}}){
                    if(!name.ends_with(sign>0?" R":" L"))continue;
                    double x=point.x,y=sign*point.y;
                    auto q=surfacePoint(cover,{x,y,960.},{x,y,711.});
                    V u=surfacePoint(cover,{x+2.,y,960.},{x+2.,y,711.})-q;
                    V v=surfacePoint(cover,{x,y+2.,960.},{x,y+2.,711.})-q;
                    auto normal=normalize(cross(u,v));
                    u=normalize(u);v=normalize(cross(normal,u));
                    manifold::mat3x4 t{u,v,normal,q};
                    auto pin=revolved({{0,.9},{8.8,.9},{8.8,2.},{7.3,3.3},{4.4,3.3},
                            {4.4,2.},{3.7,2.},{3.7,3.3},{0,3.3}},28).Rotate(90.);
                    std::string label="Deck clip "+std::to_string(int(point.y))+(sign>0?" R":" L");
                    m.add("Front compartment",label,Graphite,pin.Transform(t),Print::Skip,
                          "Fastener head only. No hole datum or stem dimension");
                }
            }
            continue;
        }
        m.add(front?"Front compartment":"Aperture supports",p.name,
              front?(p.name=="Front storage bin"?Fabric:Sill):Graphite,solid,
              Print::Skip,"Illustrative compartment sheet. Installed position and clearances unknown");
    }
    Tray tray;
    trunkDetails(m);inletStudy(m);bonnetHardware(m);
    fascia::install(m);
    m.add("Front compartment","Bin perimeter seal",Seal,tube(closedSpline(tray.band(15.4,-.7),6),6.8,12,true));
}
} // namespace p2
