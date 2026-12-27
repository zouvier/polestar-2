#include "sash_hardware.hpp"
#include "window_lift.hpp"
#include "p2/door_check.hpp"
#include "p2/closures.hpp"
#include "p2/rockers.hpp"
#include "p2/uprights.hpp"
#include "p2/surface.hpp"
#include "p2/linkages.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2 {
namespace {
// XZ perimeter stations. The paired loops follow the leading edge, header,
// trailing edge and belt. All section sizes and station values below are
// estimates from the elevation, open-door photos and donor-shell pictures.
struct Aperture {
    std::string name;
    Poly outer, light;
};
const Aperture frontFrame{
    "Front door",
    {{1383,968},{1391,986},{1450,1030},{1580,1104},{1780,1229},{1940,1316},
     {2025,1350},{2160,1369},{2377,1380},{2543,1385},{2566,1385},
     {2562,1362},{2543,1280},{2512,1139},{2483,1018},{2480,1006},
     {2465,1005},{2230,996},{1950,987},{1625,976},{1446,970},{1393,968}},
    {{1549,996},{1560,1040},{1606,1066},{1658,1096},{1816,1196},{1968,1281},
     {2054,1316},{2157,1334},{2375,1344},{2480,1347},{2506,1347},
     {2499,1326},{2476,1264},{2434,1133},{2400,1037},{2395,1026},
     {2381,1025},{2187,1019},{1958,1010},{1662,1000},{1619,999},{1588,997}}
};
const Aperture rearFrame{
    "Rear door",
    {{2485,1006},{2490,1023},{2515,1132},{2549,1280},{2566,1358},{2571,1385},
     {2589,1385},{2729,1388},{2880,1386},{3068,1381},{3199,1371},{3306,1354},
     {3414,1326},{3480,1296},{3509,1269},{3516,1240},{3516,1186},{3512,1161},
     {3484,1141},{3370,1096},{3280,1060},{3190,1044},{3030,1034},{2751,1021},{2508,1007}},
    {{2594,1033},{2595,1057},{2601,1143},{2611,1271},{2613,1329},{2616,1349},
     {2638,1349},{2752,1350},{2873,1349},{3020,1343},{3168,1331},{3258,1318},
     {3313,1308},{3341,1302},{3363,1296},{3367,1286},{3369,1161},{3367,1145},
     {3357,1137},{3322,1122},{3227,1088},{3095,1060},{2974,1053},{2756,1041},{2621,1034}}
};
const char* estimated="Reconstructed from exterior and donor photos. Thickness and joins unmeasured";

// Retain the section basis of the folded door inner, the bonded
// weatherstrip seat and the B-post clip shelf. The moving pane has a
// separate cylindrical guide. Their separation sizes the daylight return.
constexpr links::Window frontSeat{2449.,775.,1945.,.267,.051,0.,0.};
constexpr links::Window rearSeat{2524.,775.,1945.,.267,-.021,0.,0.};
double seatDepth(P p){
    return mix(frontSeat.breadth(p),rearSeat.breadth(p),ease((p.x-2510.)/75.));
}
// Each pane has its own bent glass profile. Blend between the exposed
// edges only within the intervening black B-pillar trim.
double sideDepth(P p){
    return mix(links::frontGlass.breadth(p),links::rearGlass.breadth(p),ease((p.x-2510.)/75.));
}
V lightPoint(P p,double delta=0){return {p.x,sideDepth(p)+delta,p.y};}
Loop shifted(const Loop& p,double y){
    auto q=p;
    for(auto& v:q)v.y+=y;
    return q;
}
Loop between(const Loop& a,const Loop& b,double t,double y=0.){
    Loop q;
    for(size_t i=0;i<a.size();++i)q.push_back(a[i]+(b[i]-a[i])*t+V{0,y,0});
    return q;
}
// Section loops are joined by curves with identical end points. No
// center fill, even on the paint-facing and cabin-facing flange surfaces.
std::pair<Loop,Loop> innerLimits(const std::string& name,const Loop& outside,const Loop& inside,
                                 double outerDepth,double innerDepth) {
    auto l=shifted(outside,-outerDepth),r=shifted(inside,-innerDepth);
    bool frame=name.find("frame")!=std::string::npos;
    bool front=name.starts_with("Front");
    // The glass runs BEHIND the outer portion of the bottom rail. Taper
    // it to the outboard wipe at the waist. It does not bridge the slot.
    for(size_t i=0;i<l.size();i++){
        auto q=inside[i];
        double at=front?1031.+.044*(q.x-1500.):1070.+.097*(q.x-2540.);
        double f=ease((at+70.-q.z)/60.);
        auto reveal=[&](V a,V b,double minimum,double thickness){
            double low=std::min(a.y-1.55,std::max(a.y-thickness,
                                    (frame?seatDepth:sideDepth)({a.x,a.z})+minimum));
            b.y=mix(b.y,low,f);
            return b;
        };
        l[i]=reveal(outside[i],l[i],frame?7.5:1.8,frame?outerDepth:3.7);
        r[i]=reveal(inside[i],r[i],frame?4.5:1.15,frame?innerDepth:1.6);
    }
    return {l,r};
}
// Keep the edge on the glass side of the metal return. The shoulder
// sits under the post trim. A separate bead rolls over the wiping lip.
std::vector<Patch> glassRun(const std::string& name,const Loop& outside,const Loop& inside,
                            const Loop& shoulder,const Loop& toe){
    auto [l,r]=innerLimits(name,outside,inside,14.,11.);
    auto backOutside=between(l,r,.04),backInside=between(l,r,.94);
    auto a=shifted(outside,-.8),b=shifted(inside,-.8);
    return rolledBand(name,{
        {a,between(outside,shoulder,.74,-.48),shoulder,shifted(between(shoulder,inside,.28),.50),
         between(shoulder,inside,.56),shifted(toe,2.53),shifted(toe,.73),
         shifted(inside,.64),b},
        {b,between(inside,r,.59),r,backInside},
        {backInside,between(l,r,.71),between(l,r,.30),backOutside},
        {backOutside,l,between(outside,l,.5),a}
    });
}
// Four perimeter curves define a common station system for the outer
// appliques, the folded section, its closing sheet and the interior trim.
// Refine them identically before cutting them at the ends of each part.
Loop refineRim(const Loop& a){
    Loop fine;
    size_t n=a.size();
    fine.reserve(n*2);
    for(size_t i=0;i<n;++i){
        V x=a[(i+n-1)%n],y=a[i],z=a[(i+1)%n];
        fine.push_back((x+y*6.+z)/8.);
        fine.push_back((y+z)/2.);
    }
    return fine;
}
// Match a station on the daylight edge to a station on the door hem.
// A constant parameter on the old ruled strip cut diagonally across the
// foot of the B post. The break lines follow the sight lines in the side
// photos. Interpolate monotonically, including across the join at zero.
constexpr int refinement=8;
Loop registerHem(const Loop& curve,bool front){
    static const std::vector<double> a{
        -.57,.65,2.16,3.42,4.07,5.,6.,7.,8.,9.39,11.03,11.57,12.18,13.03,
        13.67,14.15,15.63,17.05,18.,18.79,19.12,19.63};
    static const std::vector<double> b{
        .95,1.42,2.11,2.9,3.63,4.06,5.97,7.10,8.,9.,9.80,10.48,10.98,11.39,
        11.72,12.66,16.80,18.56,19.18,19.66,20.58,21.56,22.47,23.08,24.05};
    const auto& remap=front?a:b;
    int n=int(remap.size()),k=int(curve.size());
    if(n*refinement!=k)throw std::logic_error("Sash stations incomplete");
    auto value=[&](int i){return remap[(i+n)%n]+(i<0?-n:i>=n?n:0);};
    auto slope=[&](int i){
        double l=value(i)-value(i-1),r=value(i+1)-value(i);
        return 2.*l*r/(l+r);
    };
    Loop mapped;
    for(int i=0;i<n;++i)for(int j=0;j<refinement;++j){
        double t=double(j)/refinement;
        double station=mix(value(i),value(i+1),ease(t))
            +t*(1.-t)*((1.-t)*slope(i)-t*slope(i+1));
        double s=refinement*station;
        int p=int(std::floor(s));
        V first=curve[(p+k)%k],second=curve[(p+1+k)%k];
        mapped.push_back(first+(second-first)*(s-p));
    }
    return mapped;
}
struct SashStation {
    V a,b,c,d; // outside and daylight edges on each face
    double land=0.;
    void post(bool front){
        // Flat retainer land behind the gloss pillar trim. Both applique
        // edges converge on one spine without bridging the door gap.
        double along=front?ease((b.x-2280.)/102.):ease((2780.-b.x)/96.);
        land=along*ease((b.z-1034.)/32.)*ease((1344.-b.z)/28.);
        if(land<=0.)return;
        P seam{2483.+.216*(a.z-1016.),a.z};
        double y=(frontSeat.breadth(seam)+rearSeat.breadth(seam))*.5;
        double span=a.y-c.y,light=b.y-d.y;
        double out=land;
        a.y=mix(a.y,y+9.65,out);
        b.y=mix(b.y,(front?frontSeat:rearSeat).breadth({b.x,b.z})+8.5,land);
        c.y=a.y-mix(span,std::max(25.,span),land);
        d.y=b.y-mix(light,std::max(23.5,light),land);
    }
    // Roll the daylight edge down to the guide, leaving the outer
    // sheet return and the tab eyes on their common pillar land.
    double draw(double t) const {
        P p{b.x,b.z};
        double draw=seatDepth(p)-sideDepth(p);
        double rise=ease((b.z-1090.)/100.);
        return draw*rise*ease((depth(1.)-9.)/10.)*ease(t)*(1.-land);
    }
    double width() const{return length(P{b.x-a.x,b.z-a.z});}
    double depth(double t) const{return mix(a.y-c.y,b.y-d.y,t);}
    V point(double t,double inset) const{
        return a+(b-a)*t-V{0,inset,0};
    }
    // The inner garnish stops at the ends of the upper pressing. Reduce
    // its depth at the waist where the window needs the full channel.
    double garnish(double t) const{return std::min(2.35,.41*std::max(0.,depth(t)-4.12));}
    double plate(double t) const{return depth(t)-garnish(t)-1.13;}
};
using SashProfile=std::function<Loop(const SashStation&,bool)>;
using SashRails=std::array<Loop,4>;
// Match the two moving trims in side elevation, keeping the shut open.
// Start with equal lips at the belt. Run the rear lip out towards the
// header so the split rakes aft without uncovering the rear steel edge.
// Only the ends of the adjoining mouldings follow the lips around the
// corners. The glass side and the flat tab seats retain their stations.
double postLip(const SashStation& s,bool front,const Loop& opposite){
    auto it=std::lower_bound(opposite.begin()+1,opposite.end()-1,s.a.z,
        [](V p,double z){return p.z<z;});
    V p=it[-1],d=*it-p;
    if(d.z<=0.)throw std::logic_error("Reversed post edge");
    double slope=d.x/d.z;
    double gap=(p.x+slope*(s.a.z-p.z)-s.a.x)*(front?1.:-1.);
    // Estimated running gap between the moulded faces in elevation.
    constexpr double reveal=2.25;
    // Blend back into the turned ends before the perimeter runs along
    // the roof or waist. Do not extend across the opening at the corner.
    double corner=ease((s.a.z-1018.)/11.)*ease((1376.-s.a.z)/23.)*ease((11.-gap)/4.);
    if(corner==0.||gap<=reveal)return 0.;
    double bias=ease((s.a.z-1028.)/225.);
    double share=front?.5+.5*bias:.5-.5*bias;
    return (front?1.:-1.)*(gap-reveal)*corner*share;
}
std::vector<BodyPanel> splitSash(const std::string& door,bool front,
                                  const SashRails& rails,const SashRails& other){
    auto opposite=clampedInterval(other[0],(front?0:10)*refinement,(front?5:15)*refinement);
    if(!front)std::reverse(opposite.begin(),opposite.end());
    opposite=openSpline(opposite,4);
    std::vector<BodyPanel> parts;
    auto make=[&](std::string label,double start,double finish,double gap,const SashProfile& profile){
        // End setbacks are in mm along the actual curve, since a knot
        // interval can be several times longer on the opposite edge.
        int lo=int(std::lround(start*refinement)),hi=int(std::lround(finish*refinement));
        if(hi<=lo)hi+=int(rails[0].size());
        std::array<Loop,4> seg;
        for(size_t j=0;j<4;++j){
            auto& row=seg[j];
            row=clampedInterval(rails[j],lo,hi);
            // A clamp span can be shorter than the setback at a tight
            // corner. Carry the shift into neighbouring control points so
            // neither trimmed end can turn through its tangent.
            V startPoint=row.front(),endPoint=row.back();
            V fromStart=normalize(row[1]-startPoint),fromEnd=normalize(row[row.size()-2]-endPoint);
            for(auto& pt:row){
                double left=1.-ease(length(pt-startPoint)/9.);
                double right=1.-ease(length(pt-endPoint)/9.);
                pt+=(fromStart*left+fromEnd*right)*(gap*.5);
            }
        }
        auto name=door+" "+label+" R";
        Patch outer{name+" face",{}},inner{name+" back",{}};
        for(size_t j=0;j<seg[0].size();++j){
            SashStation q{seg[0][j],seg[1][j],seg[2][j],seg[3][j]};
            q.post(front);
            outer.poles.push_back(profile(q,false));
            inner.poles.push_back(profile(q,true));
        }
        parts.push_back({name,closeSheet(std::move(outer),std::move(inner))});
    };
    // The broad gap under the crown stays empty. The side walls return
    // towards a separate narrow closing plate. These gauge and section
    // choices are illustrative. No stock gauge or joining method is known.
    auto hat=[front](const SashStation& q,bool back){
        Loop v;
        double w=std::min(.097,1.14/q.width());
        double high=back?2.61:1.61;
        auto shoulder=[&](bool right){
            auto at=[&](double t){return right?1.-t:t;};
            double wall=.008+(back?w:0.);
            double r=back?.45:1.45;
            double edge=q.plate(at(wall))-.27;
            double crown=high+q.draw(at(wall));
            double fillet=std::min((edge-crown)*.42,r);
            Loop pts{q.point(at(wall),edge),q.point(at(wall),mix(edge,crown,.38)),
                     q.point(at(wall),crown+fillet),q.point(at(wall),crown),
                     q.point(at(wall+r/q.width()),crown)};
            if(right)std::reverse(pts.begin(),pts.end());
            v.insert(v.end(),pts.begin(),pts.end());
        };
        shoulder(false);
        double inset=.008+(back?w:0.)+(back?.45:1.45)/q.width();
        // Offset the clip shelf in the metal, leaving the rear of the
        // surrounding stiffener hollow. The returns meet the same rails.
        // At the rear B post the wider trim spans round the eased draw
        // toward its chord. Carry part of that draw into both faces of
        // the pressing under the outer half of the cover. Fade it out
        // over the first header interval, clear of the clip land.
        double relief=front?0.:.28*q.draw(1.)*ease((2638.-q.b.x)/22.);
        for(auto [s,f]:Poly{{.12,0.},{.26,.006},{.32,.08},{.37,.50},{.45,.948},
                            {.51,1.},{.65,1.},{.81,1.},{.89,1.},{.92,.86},{.96,.27}}){
            double t=mix(inset,1.-inset,s);
            double crown=high+q.draw(t)+relief*std::max(0.,s-ease(s));
            v.push_back(q.point(t,crown+8.8*q.land*f));
        }
        shoulder(true);
        return v;
    };
    auto closing=[](const SashStation& q,bool back){
        Loop pts;
        for(double t:{.008,.072,.18,.35,.65,.82,.928,.992})
            pts.push_back(q.point(t,q.plate(t)+(back?1.04:0.)));
        return pts;
    };
    auto lining=[](const SashStation& q,bool back){
        Loop pts;
        for(double t:{.018,.042,.11,.25,.50,.75,.89,.958,.982}){
            double margin=std::max(.025,q.garnish(t));
            double roll=ease((std::abs(t-.5)-.385)/.10);
            pts.push_back(q.point(t,q.depth(t)-margin*(back?.19*roll:.89-.12*roll)));
        }
        return pts;
    };
    double lo=front?20:0,hi=front?15:18;
    make("sash outer pressing",lo,hi,.72,hat);
    make("sash closing plate",lo,hi,.72,closing);
    make("waist outer pressing",hi,lo,.72,hat);
    make("waist closing plate",hi,lo,.72,closing);
    make("sash inner garnish",lo,hi,1.3,lining);
    auto trim=[&](std::string label,double a,double b,double p=0.,double q=1.){
        bool lip=label=="B post applique"||label=="belt moulding"||
                 (front&&label=="header reveal strip");
        make(label,a,b,1.42,[&](const SashStation& s,bool back){
            Loop pts;
            double reach=lip?postLip(s,front,opposite):0.;
            for(double v:{0.,.014,.037,.090,.32,.68,.91,.963,.986,1.}){
                double roll=ease((std::abs(v-.50)-.44)/.06);
                double t=mix(p,q,v);
                double z=back?1.24-.19*roll:.40*roll-.17*std::sin(v*pi);
                pts.push_back(s.point(t,z+s.draw(t)));
            }
            // Extend just the end pole of each face along X. Preserve
            // the depth, height and return thickness of the rolled hem.
            pts.front().x+=reach;
            return pts;
        });
    };
    if(front){
        trim("mirror triangle",lo,3.);
        trim("header reveal strip",3.,10.,0.,.204);
        trim("upper moulding",3.,10.,.221,1.);
        trim("B post applique",10.,hi);
    }else{
        trim("B post applique",lo,5.);
        trim("header reveal strip",5.,13.,0.,.204);
        trim("upper moulding",5.,13.,.221,1.);
        trim("quarter applique",13.,hi);
    }
    trim("belt moulding",hi,lo);
    for(auto& foot:sash::feet(front))parts.push_back(std::move(foot));
    return parts;
}
SashRails frameRails(const Aperture& spec,const Skin& s){
    Project side{s.raw,View::Side};
    Loop outside,inside;
    for(size_t i=0;i<spec.outer.size();++i){
        P p=spec.outer[i],q=spec.light[i];
        // The front and rear skins end just above the nominal belt line.
        // Make room for their folded-over top and the separate belt seal.
        if(&spec==&frontFrame){
            if(i==0||i>=15)p.y+=9.3+2.*ease((p.x-2040.)/320.);
            if(i==0)p.x+=9;
            if(i==1){p.x+=4;p.y+=5;}
            if(i==15){p.x+=2;p.y+=.4;}
        }else{
            if(i==0||i>=18)p.y+=9.6+2.*ease((2850.-p.x)/255.);
            if(i==0)p.x+=2;
            if(i==18){p.x-=3;p.y+=2;}
        }
        auto foot=side.point(p,5.7);
        // The glossy post runs in the glass plane, transitioning at its
        // toe to the reveal atop the door skin.
        if(p.x>=2450&&p.x<=2605&&p.y>1010 && p.y<1386)
            foot.y=mix(foot.y,seatDepth(p)+9.,ease((p.y-1010)/84.));
        outside.push_back(foot);
        double neck=(&spec==&frontFrame)?1040.+.044*(q.x-1500.):1080.+.097*(q.x-2540.);
        double f=ease((neck+52.-q.y)/56.);
        inside.push_back({q.x,seatDepth(q)+6.8+6.*f,q.y});
        outside.back().y=std::max(foot.y,seatDepth(p)+12.*f);
    }
    auto [l,r]=innerLimits(spec.name+" frame",outside,inside,31.,24.);
    SashRails rails{outside,inside,l,r};
    for(auto& curve:rails)for(int i=1;i<refinement;i*=2)curve=refineRim(curve);
    for(int i:{0,2})rails[i]=registerHem(rails[i],&spec==&frontFrame);
    return rails;
}
void glazing(Model& model,const Aperture& spec){
    const bool front=&spec==&frontFrame;
    auto contour=closedSpline(spec.light,refinement);
    Loop gasketOuter,gasketInner,shoulder,toe;
    Poly wipeOuter,wipeInner;
    for(size_t i=0;i<contour.size();i++){
        auto p=contour[i];
        auto a=contour[(i+contour.size()-1)%contour.size()],b=contour[(i+1)%contour.size()];
        auto tang=normalize(normalize(p-a)+normalize(b-p));
        P inward{tang.y,-tang.x};
        gasketOuter.push_back(lightPoint(p+inward*.34,5.9));
        gasketInner.push_back(lightPoint(p+inward*3.9,2.8));
        // Lift the shoulder with the post shelf and ease it back into
        // the guide where the shelf ends. Keep the original inner wall.
        double land=front?ease((p.x-2280.)/102.):ease((2780.-p.x)/96.);
        land*=ease((p.y-1028.)/28.)*ease((1344.-p.y)/28.);
        auto step=lightPoint(p+inward*(.34-.71*land),5.9);
        step.y+=land*(seatDepth(p)-sideDepth(p)+.43);
        shoulder.push_back(step);
        // Retract the bead through the tight bends. Its offset must
        // fall before the inner radius collapses at the front header.
        double curvature=2.*std::abs(cross(normalize(p-a),normalize(b-p)))/length(b-a);
        double roll=1.-ease((curvature-.065)/.105);
        toe.push_back(lightPoint(p+inward*(3.95+1.58*roll),2.8));
        wipeOuter.push_back(p+inward*4.31);
        wipeInner.push_back(p+inward*6.15);
    }
    // A closed profiled rubber channel in the aperture. A small modeling
    // allowance separates the pane, its glass run and the structural frame.
    auto section=glassRun(spec.name+" glass run",gasketOuter,gasketInner,shoulder,toe);
    model.both("Door seals",spec.name+" glass run",Seal,sampleBand(section,1,2),Print::Skip,estimated);
    // An outboard wiping lip projects past the run. It is attached
    // to the sash, leaving the drop pane free to slide behind it.
    // An offset wider than the radius at the tight rear corner of
    // the front sash doubles back. Trim it to its straight inner chord.
    if(front)wipeInner.erase(wipeInner.begin()+79,wipeInner.begin()+83);
    auto profile=prism(wipeOuter,0.,1.)-prism(wipeInner,-1.,3.);
    if(front){
        // Close the triangular land forward of the straight pane guide.
        // The sail remains on the door when the glass is lowered.
        auto n=wipeOuter.size();
        Poly sail;
        for(int j=-22;j<=14;++j)sail.push_back(wipeOuter[(n+j)%n]);
        sail.insert(sail.end(),{{1648.,1079.},{1623.,1050.},{1610.,1028.},{1610.,1006.}});
        profile=profile+prism(sail,0.,1.);
    }
    // Rebuild both faces and their common rim from one UV triangulation.
    // Independently warping refined rim triangles can fold a thin edge.
    auto wipe=drapeRegion(profile,9.,[](P p){return lightPoint(p,.83);},V{0,-1.48,0});
    model.both("Door seals",spec.name+" glass wiper",Seal,wipe,Print::Skip,estimated);
    auto glass=drape(sideGlassOutline(front),15.,[](P p){return lightPoint(p);},{0,4.8,0});
    model.both("Side glass",spec.name+" glass",Glass,openings::pierce(glass,spec.name+" glass R"),Print::Skip,
               "Loose-pane photo study. Curvature, thickness, bore size and installed points unmeasured");
}
// The two return pressings are deliberately open in the middle. A sloping
// reinforcement and the removable cabin-side carrier sit behind this rim.
// No hole pattern, latch position or engineered material section is inferred.
struct Pressing {std::string name;Poly hem,opening;};
const Pressing frontInner{"Front door",
  {{1378,329},{1368,352},{1368,443},{1367,598},{1367,694},{1368,777},{1374,839},
   {1380,895},{1392,932},{1406,950},{1510,957},{1720,965},{1870,972},{1980,977},
   {2078,981},{2150,984},{2215,987},{2284,989},{2372,991},{2438,993},{2442,985},
   {2435,907},{2424,820},{2417,754},{2412,698},{2403,599},{2394,486},{2386,355},
   {2381,338},{2351,335},{2220,335},{2075,333},{1885,332},{1775,331},{1666,331},
   {1610,330},{1520,329},{1414,329}},
  {{1550,481},{1508,510},{1503,563},{1504,600},{1527,617},{1526,651},{1505,666},
   {1511,705},{1527,746},{1573,761},{1662,791},{1730,828},{1800,872},{1848,884},
   {1945,887},{1958,872},{1984,872},{2008,886},{2138,885},{2234,878},{2280,840},
   {2296,763},{2292,707},{2275,679},{2293,648},{2271,585},{2268,549},{2232,482},
   {2181,457},{2120,452},{2088,461},{2053,448},{1889,449},{1850,464},{1793,460},
   {1763,446},{1664,449},{1598,451}}};
const Pressing rearInner{"Rear door",
  {{2431,345},{2426,367},{2432,430},{2440,533},{2451,664},{2462,783},{2475,889},
   {2493,970},{2504,994},{2577,998},{2703,1002},{2785,1007},{2907,1013},{2990,1018},
   {3035,1020},{3091,1024},{3135,1029},{3190,1034},{3250,1042},{3312,1059},{3369,1084},
   {3412,1098},{3432,1063},{3462,980},{3458,912},{3447,847},{3433,789},{3353,745},
   {3292,705},{3236,643},{3185,572},{3152,493},{3137,433},{3131,355},{3120,332},
   {3055,335},{2994,344},{2830,349},{2720,346},{2618,343},{2504,343}},
  {{2605,469},{2566,485},{2556,528},{2572,595},{2577,631},{2603,646},{2592,681},
   {2608,803},{2643,862},{2704,887},{2747,878},{2783,872},{2819,887},{2890,891},
   {2957,886},{2974,875},{2995,895},{3034,910},{3078,884},{3168,891},{3197,878},
   {3223,847},{3229,806},{3200,761},{3177,700},{3126,647},{3113,618},{3088,609},
   {3087,577},{3045,541},{2996,502},{2939,454},{2894,440},{2859,437},{2813,436},
   {2777,437},{2749,441},{2721,441},{2691,438},{2655,443},{2627,453}}};
BodyPanel pressing(const Pressing& p,const Skin& s,const Solid& skin){
    if(p.hem.size()!=p.opening.size())throw std::logic_error("Incomplete pressing control net");
    Project wall{s.raw,View::Side};
    Loop lip,land,edge;
    for(size_t i=0;i<p.hem.size();i++){
        auto a=p.hem[i],b=p.opening[i];
        // Follow the extended skin below the perforated trim landing.
        // Keep the folded lower edge clear of the stationary rocker.
        bool toe=&p==&frontInner?(i==0||i>=28):(i==0||i>=34);
        if(toe){
            double lift=(&p==&frontInner?10.:8.);
            a.y=rockers::split(a.x)+18.6+lift;
        }
        // Set the latch-side draw inward to clear the scallop of the outer skin.
        double scallop=&p==&frontInner?7.5*ease((a.x-2310.)/80.)
                      *ease((a.y-402.)/76.)*ease((692.-a.y)/80.):0.;
        auto rim=wall.point(a,-31.5-scallop);
        // Nest the forward flange against the skin. The draw below it
        // leaves the hinge pin outside the cavity of the moving door.
        bool front=&p==&frontInner;
        double lead=ease(((front?1446.:2551.)-a.x)/55.)*ease((a.y-340.)/68.)
                    *ease((928.-a.y)/90.);
        rim.y+=lead*(front?13.:10.);
        lip.push_back(rim);
        // The perimeter flange turns out to meet the folded skin.
        // Draw it outward most at the latch and skirt. The upper
        // belt stays low to leave room for the moving glass.
        bool trailing=front?(i>=20 && i<=28):(i>=22 && i<=34);
        bool leading=front?i<=8:i<=7;
        bool lower=front?(i>=27||i<2):(i>=33||i<2);
        auto end=a;
        if(leading)end.x-=front?3.5:4.;
        if(lower)end.y-=front?10.:8.;
        if(trailing)end.x+=front?16.5:6.5;
        double side=ease(((front?946.:993.)-a.y)/74.);
        auto first=wall.point(end,-9.8-scallop*.5);
        edge.push_back(rim+(first-rim)*side);
        // Inboard flange around the service opening. Its small draw changes
        // nearer the rear arch and the end of the front hinge pillar.
        double depth=744.+6.*ease((b.y-720.)/180.)-4.*ease((b.x-2970.)/180.);
        land.push_back({b.x,depth,b.y});
    }
    using Profile=std::vector<std::array<double,3>>;
    auto face=[&](const Profile& section){
        Bands result;
        for(auto [ratio,draw,dy]:section){
            auto& row=result.emplace_back();
            for(size_t i=0;i<lip.size();i++){
                V q=lip[i]+(land[i]-lip[i])*ratio;
                q.y=mix(lip[i].y,land[i].y,draw)+dy;
                bool front=&p==&frontInner;
                auto axis=(front?links::frontPin:links::rearPin).at(q.z);
                auto a=p.hem[i];
                double lead=ease(((front?1446.:2551.)-a.x)/55.)*ease((a.y-340.)/68.)
                         *ease((928.-a.y)/90.);
                double set=axis.x+28.+.07*(axis.y-q.y);
                double r=clamp((ratio-.18)/.82);
                double turn=mix(set,land[i].x,r*r*.78+r*.22);
                q.x=mix(q.x,turn,lead*ease(ratio/.205));
                q+=(edge[i]-lip[i])*(1.-ease((ratio-.025)/.25));
                row.push_back(q);
            }
        }
        return result;
    };
    auto outside=face({{0,0,0},{.04,0,-.5},{.11,.01,0},{.16,.06,0},
        {.28,.36,0},{.39,.65,0},{.47,.93,0},{.54,.968,0},{.62,.985,0},{.66,.999,0},
        {.70,1,0},{.74,1,7.6},{.81,1,7.6},{.84,1,.1},{.90,1,0},{.97,1,0},{1.,1.,2}});
    // Preserve the closed cubic rim with uniform knot insertion. The
    // scallop is much narrower than the spacing of the service-hole
    // poles. Fit the hem itself to the body, leaving a modeling gap.
    for(int pass=0;pass<2;pass++){
        for(auto& row:outside){
            Loop fine;
            auto n=row.size();fine.reserve(2*n);
            for(size_t i=0;i<n;i++){
                V a=row[(i+n-1)%n],b=row[i],c=row[(i+1)%n];
                fine.push_back((a+b*6.+c)/8.);
                fine.push_back((b+c)/2.);
            }
            row=std::move(fine);
        }
    }
    const std::array<double,5> draw={5.0,5.5,9.1,14.5,23.};
    for(size_t j=0;j<draw.size();++j)for(auto& pt:outside[j]){
        const bool aftLip=&p==&frontInner&&pt.x>2290.;
        double upper=aftLip?ease((pt.x-2361.)/58.):0.;
        double f=mix(ease((885.-pt.z)/90.),ease((967.-pt.z)/64.),upper);
        if(pt.x>2290.)f=std::max(f,ease((pt.x-2290.)/68.)*ease((880.-pt.z)/40.)*ease((2502.-pt.x)/21.));
        if(f==0.)continue;
        auto hits=skin.RayCast({pt.x,623.,pt.z},{pt.x,979.,pt.z});
        if(hits.empty())continue;
        double surface=std::min_element(hits.begin(),hits.end(),[](auto a,auto b){
            return a.distance<b.distance;
        })->position.y;
        // The lower crease turns back faster than a uniform cubic.
        double easeBack=2.4*ease((pt.z-469.)/68.)*ease((653.-pt.z)/74.);
        double turn=540.+.046*(pt.x-1400.);
        easeBack+=6.*ease((pt.x-2300.)/80.)*ease((2535.-pt.x)/60.)
                     *ease((34.-std::abs(pt.z-turn))/20.);
        easeBack+=3.7*ease((1452.-pt.x)/32.)*ease((42.-std::abs(pt.z-turn))/20.);
        double target=surface-draw[j]-easeBack;
        if(j>1)target=std::min(target,pt.y+1.5);
        pt.y=mix(pt.y,target,f);
    }
    // Estimated lower return beside the B cut. Fold the adjacent lips
    // inward below the chamfer before generating the back and caps.
    constexpr std::array<double,3> returnDepth{0.,.9,4.3};
    // Leave the third rear row untouched. Its cubic support
    // extends into the lower hinge land.
    const size_t rows=&p==&frontInner?returnDepth.size():2;
    for(size_t j=0;j<rows;++j)for(auto& v:outside[j]){
        const double around=ease((v.x-2330.)/50.)*ease((2540.-v.x)/50.);
        const double end=ease((v.z-415.)/50.)*ease((535.-v.z)/46.);
        if(around==0.)continue;
        const double limit=876.3+21.5*(1.-ease((v.z-415.)/45.))
                                  +3.8*ease((v.z-471.)/43.)-returnDepth[j];
        v.y=mix(v.y,std::min(v.y,limit),around*end);
        // Sweep the latch end forward to clear the rear leading return.
        if(&p==&frontInner)v.x-=1.85*around*ease((v.z-418.)/31.)*ease((625.-v.z)/44.);
    }
    // At the belt the inner panel turns towards the cabin, leaving
    // a real channel for the hidden portion of each drop pane.
    for(auto& row:outside)for(auto& v:row){
        // Leave room for the curved outer shoulder behind the pull.
        // Preserve the hinge land and the inboard service opening.
        double aft=ease((v.x-3160.)/208.);
        double range=ease((v.x-2315.)/60.)*ease((v.z-792.)/93.);
        if(range>0.){
            double mount=ease((v.x-2476.)/24.)*ease((2605.-v.x)/31.)*ease((898.-v.z)/37.);
            double offset=(23.+37.*aft)*range*(1.-mount);
            v.y-=offset*ease((v.y-759.)/(114.+26.*aft));
        }
        double s=&p==&frontInner?
             ease((v.x-1426.)/88.)*ease((2432.-v.x)/48.):
             ease((v.x-2520.)/54.)*ease((3402.-v.x)/60.);
        double lim=seatDepth({v.x,v.z})-12.8;
        v.y=mix(v.y,std::min(lim,v.y),s*ease((v.z-745.)/95.));
        if(&p==&frontInner){
            // The trailing flange lands on the skin. Curve the web
            // in front of the swept leading return of the rear door.
            double web=ease((v.x-2350.)/70.)*ease((v.z-698.)/79.)*ease((965.-v.z)/61.);
            v.x-=11.8*web*ease((906.-v.y)/38.);
        }
    }
    auto inside=outside;
    // Turn the front edge into two hinge lands on each door. Blend
    // the thickness direction around the corner into the transverse draw.
    // The pin line is provisional. No survey of the mount exists.
    bool aft=&p==&rearInner;
    for(size_t j=0;j<inside.size();++j)for(size_t k=0;k<inside[j].size();++k){
        auto& pt=outside[j][k];
        auto& next=inside[j][k];
        auto const& line=aft?links::rearPin:links::frontPin;
        V hub=line.at(pt.z);
        double lower=posts::mount(aft,false).pin.z,upper=posts::mount(aft,true).pin.z;
        double z=std::min(std::abs(lower-pt.z),std::abs(upper-pt.z));
        double amount=ease((115.-z)/66.)*ease((147.-(pt.x-hub.x))/70.);
        double q=0.;
        if(j>=3&&j<=6){
            double depths[]{22.5,24.2,24.7,32.5};
            q=amount*(j==6?.45:1.);
            pt.x=mix(pt.x,hub.x+depths[j-3],q);
        }
        if(j>=3&&j<=6){
            auto stay=stays::locate(aft);
            double dist=std::abs(pt.z-stay.origin.z);
            double flat=ease((114.-dist)/49.)*ease((138.-(pt.x-hub.x))/71.);
            double ledge[]{30.9,32.1,32.3,41.};
            double w=flat*(j==6?.34:1.);
            pt.x=mix(pt.x,hub.x+ledge[j-3],w);
            q=mix(q,1.,w);
        }
        next=pt+V{q*1.66,3.2-q*2.5,0.};
    }
    std::reverse(inside.begin(),inside.end());
    auto cap=[](const Loop& a,const Loop& b){return Bands{a,between(a,b,.22),between(a,b,.78),b};};
    auto n=p.name+" inner pressing R";
    return {n,rolledBand(n,{outside,cap(outside.back(),inside.front()),inside,cap(inside.back(),outside.front())})};
}
void innerDetails(Model& m,const Pressing& p){
    bool front=&p==&frontInner;
    auto pair=[&](std::string name,Mat mat,Solid s){m.both("Door structure",p.name+" "+name,mat,s,Print::Skip,estimated);};
    // The reinforcement stays outboard of the glass throughout travel.
    auto a=front?V{1484,838,725}:V{2573,856,745};
    auto b=front?V{2313,860,411}:V{3030,852,446};
    // Inclined reinforcement visible on the two donor pressings. A
    // simplified channel section keeps the edge legible from the inside.
    auto axis=normalize(b-a);
    auto v=normalize(cross(axis,V{0,1,0})),u=cross(axis,v);
    // An open roll-formed channel, swept along its own axis. Keep one
    // perimeter so rounding in rotated GLBs cannot split a coplanar weld.
    auto profile=roundCorners({{-15.,-29.},{8.,-29.},{15.,-23.},{15.,23.},
        {8.,29.},{-15.,29.},{-15.,25.5},{6.,25.5},{11.,21.},{11.,-21.},
        {6.,-25.5},{-15.,-25.5}},2.35,5);
    auto brace=prism(profile,0.,length(b-a)).Transform(manifold::mat3x4{u,v,axis,a});
    pair("inclined channel",Brake,brace);
}
} // namespace

Mat sashFinish(const std::string& part){
    auto has=[&](std::string_view key){return part.find(key)!=std::string::npos;};
    return has("sash foot")?Paint:has("pressing")||has("closing plate")?Graphite:
           has("reveal strip")?Seal:has("garnish")?Cabin:Black;
}
std::vector<BodyPanel> upperFramePatches(const Skin& skin) {
    std::vector<BodyPanel> result;
    auto front=frameRails(frontFrame,skin),rear=frameRails(rearFrame,skin);
    for(bool lead:{true,false}){
        auto side=splitSash(lead?frontFrame.name:rearFrame.name,lead,lead?front:rear,lead?rear:front);
        for(auto& right:side){
            result.push_back(right);
            right.name.back()='L';
            for(auto& f:right.faces){
                for(auto& row:f.poles)for(auto& p:row)p=mirrorY(p);
                f.flip=!f.flip;
            }
            result.push_back(std::move(right));
        }
    }
    return result;
}
std::vector<BodyPanel> innerDoorPatches(const Skin& skin){
    std::vector<BodyPanel> result;
    for(auto& panel:doorPressingDatums(skin)){
        if(panel.name!="Front door R"&&panel.name!="Rear door R")continue;
        auto& spec=panel.name=="Rear door R"?rearInner:frontInner;
        auto door=pressing(spec,skin,adaptiveBand(panel.faces,.039));
        result.push_back(door);
        door.name.back()='L';
        for(auto& f:door.faces){
            for(auto& row:f.poles)for(auto& p:row)p=mirrorY(p);
            f.flip=!f.flip;
        }
        result.push_back(std::move(door));
    }
    return result;
}
Poly sideGlassOutline(bool front){
    const auto& spec=front?frontFrame:rearFrame;
    auto rim=closedSpline(spec.light,8);
    Poly path;
    // Follow the gasket above the belt. Below it the front has two low
    // lobes and the rear a swept cutback. Blend the recovered edges
    // into the trial aperture, with relief inside each end channel.
    for(size_t i=front?13:8;i<=(front?13u:17u)*8u;i++){
        P p=rim[i],t=normalize(normalize(p-rim[i-1])+normalize(rim[i+1]-p));
        path.push_back(p+P{t.y,-t.x}*4.8);
    }
    // Remove redundant collinear edge samples before tessellation.
    // Bending a thin, almost flat triangle and then quantising to float
    // can otherwise turn its normal inside out at the A-post.
    for(size_t i=1;i+1<path.size();){
        auto line=path[i+1]-path[i-1];
        if(std::abs(cross(line,path[i]-path[i-1]))<.018*length(line))
            path.erase(path.begin()+i);
        else ++i;
    }
    auto bottom=front?Poly{{2385,1012},{2376,976},{2370,962},{2257,890},
        {2143,794},{2118,790},{2076,803},{2024,822},{1962,832},{1905,825},
        {1851,805},{1814,785},{1780,789},{1741,802},{1734,813},{1727,852},
        {1711,881},{1681,915},{1630,934},{1582,935},{1576,939},{1587,1011}}:
        Poly{{3359,1111},{3352,1077},{3336,1060},{3262,1022},{3225,1016},
        {3159,1002},{3097,970},{3032,913},{2997,859},{2977,820},{2960,816},
        {2902,826},{2880,839},{2825,874},{2743,913},{2651,947},{2593,969},
        {2588,977},{2594,1012}};
    bottom.insert(bottom.begin(),path.back());bottom.push_back(path.front());
    auto lower=openSpline(bottom,5);
    path.insert(path.end(),lower.begin()+1,lower.end()-1);
    return path;
}
V sideGlassPoint(P xz){return lightPoint(xz);}
V sideGlassNormal(V p){
    auto grad=[&](double dx,double dz){
        return .5*(sideDepth({p.x+dx,p.z+dz})-sideDepth({p.x-dx,p.z-dz}));
    };
    return normalize(V{-grad(1,0),p.y>0?1.:-1.,-grad(0,1)});
}
static void installFrames(Model& model,const std::vector<BodyPanel>& frames){
    for(auto& part:frames)
        model.add("Door frames",part.name,sashFinish(part.name),sash::sheet(adaptiveBand(part.faces,.032),part.name),Print::Skip,estimated);
    sash::install(model);
    lift::install(model);
    for(auto* spec:{&frontFrame,&rearFrame})glazing(model,*spec);
}
void addDoorSashes(Model& model,const Skin& skin){
    installFrames(model,upperFramePatches(skin));
}
void addClosures(Model& model,const Skin& skin){
    auto frames=upperFramePatches(skin),inners=innerDoorPatches(skin);
    installFrames(model,frames);
    for(auto& part:doorWeatherstrips(inners,frames)){
        bool tape=part.name.find("tape")!=std::string::npos;
        model.add("Door seals",part.name,tape?Sill:Seal,sampleBand(part.faces,2,2),Print::Skip,
            "Bonded loop on the moving door. Shape, section and compressed heights inferred");
    }
    for(auto& part:shutFaces(inners,frames))
        model.add("Aperture supports",part.name,Paint,sampleBand(part.faces,3,3),Print::Skip,
            "Estimated fixed jamb return. Splits, seal clearance and attachment to the body unverified");
    for(auto& part:inners)
        model.add("Door structure",part.name,Paint,openings::pierce(adaptiveBand(part.faces,.032),part.name),Print::Skip,estimated);
    for(auto* spec:{&frontInner,&rearInner})innerDetails(model,*spec);
    addDoorHardware(model);
}
} // namespace p2
