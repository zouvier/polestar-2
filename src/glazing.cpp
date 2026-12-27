#include "optic_details.hpp"
#include "roof_plan.hpp"
#include "screen_drive.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2 {
namespace {
struct Row { double x,h,cornerX,breadth,cornerH; };
struct GlassNet {
    std::string name;
    Mat type;
    double depth,sideBand,startBand,finishBand;
    std::vector<Row> rails;
};
// These are smooth windshield/backlight curves fitted between the edge
// stations. A cab sheet is allowed to bridge the reference body. Copying
// bonnet ridges into the glass introduces an unphysical reflection kink.
const GlassNet windshield{
    "Windscreen",Glass,5.4,.023,.144,.062,
    {{1118,993,1285,698,993},{1162,1006,1327,691,1006},
     {1250,1062,1410,683,1037},{1394,1146,1534,668,1098},
     {1546,1234,1666,652,1179},{1694,1321,1797,631,1285},
     {1754,1350,1857,622,1324},{1809,1370,1915,613,1357},
     {1850,1385,1959,604,1376}}};
const GlassNet panorama{
    "Plus panoramic glass",Sky,6.4,.069,.057,.083,
    {{2032,1433,2099,586,1411},{2088,1443,2143,586,1417},
     {2187,1454,2224,586,1424},{2380,1461,2407,582,1432},
     {2600,1465,2617,574,1440},{2800,1465,2801,566,1444},
     {3028,1461,3012,556,1440},{3154,1454,3139,553,1435},
     {3260,1444,3240,551,1426},{3336,1433,3309,551,1420}}};
const GlassNet backlight{
    "Heated rear glass",Glass,5.,.063,.064,.066,
    {{3571,1379,3601,571,1346},{3612,1366,3637,574,1333},
     {3699,1338,3705,583,1307},{3802,1303,3781,593,1284},
     {3914,1262,3881,604,1242},{4053,1211,4013,616,1190},
     {4172,1169,4118,627,1147},{4231,1148,4157,631,1130},
     {4257,1140,4176,633,1121}}};
Patch sheet(const GlassNet& g){
    Patch p{g.name,{},false};
    const bool rear=g.name==backlight.name,roof=g.name==panorama.name;
    constexpr int count=43;
    for(int i=0;i<count;++i){
        auto& row=p.poles.emplace_back();
        double t=2.*greville(i,count)-1.,t2=t*t,t4=t2*t2,r=std::pow(t2,10);
        for(size_t j=0;j<g.rails.size();j++){
            const auto& a=g.rails[j];
            double d=a.cornerX-a.x;
            double x=mix(a.x,a.cornerX,t2);
            double h=mix(a.h,a.cornerH,.63*t2+.37*t4);
            if(g.name==windshield.name){
                // The corner of the lower seal sits further up the
                // cowl than the centre, leaving room for the wiper post.
                x+=t2*(j==0?15.:j==1?9.:j==2?4.:0.);
                // Remove the hollow between the lower sweep and the rising
                // shoulders. Neither the perimeter nor the parked blades
                // depend on this interior row of the cubic net.
                if(j==4)h+=42.*t2*(1.-t4)*ease((std::abs(t)-.25)/.5);
            }
            if(roof){
                // Reduce the penultimate row pullback to retain a smooth
                // slope up to the antenna bridge. The Z adjustment follows
                // the local fall of the roof, including the side taper.
                double dx=panoRearX(t)-(3336.-27.*t2);
                double influence=j==9?1.:j==8?.72:j==7?.18:0.;
                x+=dx*influence;
                h-=dx*influence*(j==9?.126:.101);
                // Bow the centre into the rear bridge without moving the
                // antenna notch, rolled edges or lateral aperture in plan.
                double crown=5.4*std::exp(-sqr((a.x-2790.)/332.));
                // Set the broad centre down between the two header lands.
                // Keep their end tangents, glass depth and the side seats.
                crown-=2.6*ease((a.x-2088.)/320.)*ease((3260.-a.x)/300.);
                h+=crown*(1.-t2)-1.45*t4*ease((a.x-2500.)/285.);
                double bridge=3.8*std::pow(1.-t2,3);
                h-=bridge*(j==9?1.:j==8?1.67:j==7?.24:0.);
            }
            if(rear){
                // The backlight has radiused corners and bows in plan.
                double turn=0.;
                if(j<=1)turn=j==0?46.:19.;
                if(j>=g.rails.size()-2)turn=j+1==g.rails.size()?-49.:-18.;
                x=a.x+(d-turn)*t2+turn*r;
                h+=.36*turn*(t2-r);
                // Crown the heated area down the centre. Keep the corner
                // radii, perimeter and the liftback aperture unchanged.
                double u=(a.x-g.rails.front().x)/(g.rails.back().x-g.rails.front().x);
                h+=28.*sqr(u)*(1.-u)*std::pow(1.-t2,14);
            }
            double margin=g.name==windshield.name?(j+1==g.rails.size()?2.:7.):0.;
            double y=t*(roof?panoHalfSpan(x):a.breadth-margin);
            row.push_back({x,roof?roofplan::shift(y,roofplan::draws.at(j).y):y,h});
        }
    }
    return p;
}
V at(const Patch& pane,P uv,double lift=0.){
    auto p=pane.at(clamp(uv.x)*pane.spansU(),clamp(uv.y)*pane.spansV());
    p.z+=lift;
    return p;
}
// Front ceramic mask. Proportions inferred from Glavista 8849AGACMVZ
// exterior/interior photographs and a 2024 US 31688222 donor. Coordinates
// below use lateral share and rise along each local chord, not spline v.
// Neither the mask nor its clear windows are glass tooling dimensions.
P screenUV(const Patch& pane,P p){
    V a=at(pane,{p.x,0}),d=at(pane,{p.x,1})-a;
    double lo=0,hi=1,goal=p.y*dot(d,d);
    for(int j=0;j<18;j++){
        double v=(lo+hi)*.5;
        if(dot(at(pane,{p.x,v})-a,d)<goal)lo=v;else hi=v;
    }
    return {p.x,(lo+hi)*.5};
}
void windscreenBorder(const Patch& pane,std::vector<Loop>& rings,int across){
    using Pair=std::pair<P,P>;
    std::vector<Pair> half;
    auto edge=[&](P a,P b,int n,P p,P q,P r,P s){
        for(int i=0;i<n;i++){
            double t=double(i)/n,k=1.-t;
            half.emplace_back(a*k+b*t,p*(k*k*k)+q*(3.*k*k*t)+r*(3.*k*t*t)+s*(t*t*t));
        }
    };
    const double sill=windshield.startBand,side=1.-windshield.sideBand,top=1.-windshield.finishBand;
    // From the scuttle centre around one post to the centre of the header.
    // Round the lower sightline more broadly than the two upper corners.
    edge({.5,0},{.92,0},56, {.5,sill},{.64,sill},{.78,sill},{.92,sill});
    edge({.92,0},{1,0},18, {.92,sill},{.946,sill},{.956,.159},{.963,.204});
    edge({1,0},{1,1},96, {.963,.204},{.986,.357},{.978,.640},{side,.875});
    edge({1,1},{.93,1},12, {side,.875},{side,.916},{.961,top},{.926,top});
    edge({.93,1},{.615,1},42, {.926,top},{.822,top},{.718,top},{.614,top});
    edge({.615,1},{.593,1},8, {.614,top},{.600,top},{.595,.932},{.592,.913});
    edge({.593,1},{.576,1},10, {.592,.913},{.587,.877},{.582,.841},{.576,.804});
    edge({.576,1},{.53,1},12, {.576,.804},{.568,.753},{.558,.734},{.530,.734});
    edge({.53,1},{.5,1},5, {.530,.734},{.52,.734},{.51,.734},{.5,.734});
    half.emplace_back(P{.5,1},P{.5,.734});
    // Keep the display mask on the cabin side of this pane. The small
    // stand-off and layer depth are numerical separations only.
    const double back=-windshield.depth-.20;
    auto strip=[&](P o,P p){
        P inner=screenUV(pane,p);
        auto& row=rings.emplace_back();
        for(int j=0;j<=across;j++)row.push_back(at(pane,o+(inner-o)*(double(j)/across),back));
    };
    for(auto [o,p]:half)strip(o,p);
    for(size_t i=half.size()-2;i>0;--i){
        auto [o,p]=half[i];
        strip({1.-o.x,o.y},{1.-p.x,p.y});
    }
}
Solid windscreenWindows(const Patch& pane,Solid mask){
    // Clear regions through the ceramic only. Preserve the continuous pane.
    V origin=at(pane,{.5,1}),down=normalize(at(pane,{.5,0})-origin);
    V right{0,1,0},out=cross(right,down);
    auto cut=[&](const Poly& p){
        return prism(p,-80.,160.).Warp([&](V& v){v=origin+right*v.x+down*v.y+out*v.z;});
    };
    auto camera=roundCorners({{-19,144},{19,144},{69,196},{-69,196}},8.,6);
    mask=mask-cut(camera)-cut(ellipse({-44,92},{17,17},36));
    // Small identification window near the lower left corner follows the bow.
    Poly slot;
    for(P uv:rect(.023,.079,.063,.097,.003,5)){
        V p=at(pane,uv);
        slot.emplace_back(p.x,p.y);
    }
    double lo=low(mask).z-1.,hi=high(mask).z+1.;
    return mask-prism(slot,lo,hi-lo);
}
// A narrow ceramic border on the actual pane. Geometric opening through the
// border prevents the black surround from masking the entire visible cabin.
Solid frit(const Patch& pane,const GlassNet& g){
    Net n;
    constexpr int around=96;
    const bool front=g.name==windshield.name;
    const int across=front?16:6;
    auto perimeter=[&](int i){
        double t=(i%around)/double(around);
        switch(i/around){case 0:return P{t,0};case 1:return P{1,t};case 2:return P{1.-t,1};default:return P{0,1.-t};}
    };
    std::vector<Loop> rings;
    if(front)windscreenBorder(pane,rings,across);
    else for(int i=0;i<around*4;i++){
        P o=perimeter(i);
        P a=o*2.-P(1.);
        double norm=std::pow(std::pow(a.x,20.)+std::pow(a.y,20.),.05);
        a=a/norm;
        P inner{.5+a.x*(.5-g.sideBand),mix(g.startBand,1.-g.finishBand,.5+.5*a.y)};
        auto& row=rings.emplace_back();
        for(int k=0;k<=across;k++)row.push_back(at(pane,o+(inner-o)*(double(k)/across),.97));
    }
    V thickness{0,0,front ? .16 : .34};
    for(size_t i=0;i<rings.size();i++){
        auto& a=rings[i];auto& b=rings[(i+1)%rings.size()];
        for(int j=0;j<across;++j){
            n.quad(a[j],b[j],b[j+1],a[j+1]);
            n.quad(a[j]-thickness,b[j]-thickness,b[j+1]-thickness,a[j+1]-thickness,true);
        }
        n.quad(b.front(),a.front(),a.front()-thickness,b.front()-thickness);
        n.quad(a.back(),b.back(),b.back()-thickness,a.back()-thickness);
    }
    auto mask=n.solid("Perimeter frit");
    return front?windscreenWindows(pane,mask):mask;
}
// One continuous stepped section. The nose remains in the reveal. The
// short inside lip turns under the glass and the outer foot goes below
// the folded paint edge. At the front side-channel crown the fixed
// returns constrain the section. Pull the foot in before raising it.
// The deeper aft corners clear the header lap. The forward foot
// rises toward the inner rail and tucks beneath the leading panel.
// All profile and allowance dimensions are reconstruction estimates.
Loop panoramaBead(V p,V extension,double depth) {
    const double arch=ease((p.x-2215.)/33.)*ease((2390.-p.x)/40.);
    const double narrow=ease((p.x-2170.)/42.)*ease((2440.-p.x)/48.);
    const double corners=ease((std::abs(p.y)-420.)/80.)*
        (ease((2200.-p.x)/110.)+ease((p.x-3190.)/118.));
    // Follow the widening underside of the rail behind the last
    // turn. Only the buried foot grows, leaving the crown in place.
    const double rear=ease((p.x-3270.)/32.)*ease((std::abs(p.y)-487.)/18.);
    const double reach=mix(12.5+6.5*corners,6.1,narrow)+4.25*rear;
    const double front=ease((2130.-p.x)/32.)*ease((582.-std::abs(p.y))/22.);
    const double drop=15.8+corners*(2.1+2.3*ease((p.x-3200.)/104.));
    const double seat=mix(mix(drop,14.8,front),9.4,arch);
    const double toe=seat+mix(2.6,2.,arch+front);
    const double rise=.95*front*ease((std::abs(p.y)-510.)/34.);
    constexpr double wall=5.66;
    constexpr int steps=3,arc=steps+1;
    Poly section{{.96,-1.5},{.96,-depth-1.8},{-4.,-depth-1.8},
        {-4.,-depth-4.},{1.4,-depth-4.},{1.8,-toe+rise},{reach,-toe},
        {reach,-seat},{4.75,-seat+.75*rise},{wall,-6.7}};

    // Above the forward channel the foot cannot pass between the two
    // returns. Turn the shoulder over the painted roll instead. The
    // crown leads the outward taper to keep both ends clear of paint.
    // This is an estimated free section with no compression model.
    const size_t shoulder=section.size()*arc;
    const double lap=ease((p.x-2090.)/6.)*ease((2488.-p.x)/62.);
    const double bend=ease((2140.-p.x)/41.);
    if(lap>0.){
        const double crown=ease((p.x-2089.)/3.)*ease((2493.-p.x)/29.);
        const double land=mix(-3.5,-2.+1.78*ease((p.x-2160.)/238.)+2.15*bend,crown);
        const double edge=mix(wall,12.5+4.*bend,lap);
        const double sweep=std::min(1.,(edge-wall)/4.8);
        const double heel=mix(-3.5,land,clamp((edge-wall)/2.5));
        section.insert(section.end(),{{wall,-3.5},{wall+2.35*sweep,heel},
            {edge,heel-.18*lap},{edge,heel+1.7},{wall+2.6*sweep,heel+2.},{wall-1.4*sweep,-1.5}});
    }else section.emplace_back(wall,-1.5);
    auto path=roundCorners(section,.7,steps);
    // End the five extra turns on the existing wall. The loft shares
    // coincident vertices so the other sections keep their exact edges.
    if(lap==0.){
        const auto root=path[shoulder];
        path.insert(path.begin()+shoulder,5*arc,root);
    }
    Loop profile;
    for(size_t i=0;i<path.size();++i){
        auto q=path[i];
        auto point=p+extension*q.x+V{0.,0.,q.y};
        if(i>=shoulder&&q.x>wall){
            // Sweep forward into the corner where the leading panel
            // meets the rail, then turn down with the outer roll.
            point.x-=1.12*bend*(q.x-wall);
            point.z-=2.6*bend*ease((std::abs(point.y)-589.)/10.);
        }
        profile.push_back(point);
    }
    return profile;
}
// Turn a short rib under the windscreen foot. It sweeps inward at the
// upper post and flares only below the underside of the rail. Estimated
// free rubber section, in body mm. Keep the outside bead and glass seat.
void postReturn(Loop& profile,V p,bool side){
    constexpr size_t toe=14;
    const V root=profile.at(toe);
    const double hand=std::copysign(1.,p.y);
    const double t=side?clamp((p.x-1881.)/22.)*ease((1935.-p.x)/12.):0.;
    const double flare=mix(9.75,10.,ease((p.x-1886.)/17.))*ease((1919.-p.x)/12.);
    const double inset=2.5*ease((p.x-1910.)/10.);
    // Lateral offset and depth fraction. Both sides share the main
    // stations through the turn. Weld inactive stations to the old toe.
    constexpr std::array<P,19> roll{{
        {-4.4,0.},{-4.,.03},{-3.8,.12},{-3.72,.25},{-3.65,.40},
        {-3.55,.55},{-3.4,.72},{-3.22,.90},{-2.92,.97},{-2.4,1.},
        {-1.5,1.},{-.99,.97},{-.7,.90},{-.55,.72},{-.45,.55},
        {-.36,.40},{-.31,.25},{-.25,.12},{-.15,.03}}};
    // Open the inner wall below the shoulder to follow the bend
    // into the header. Keep the outboard edge short of the fold.
    const double heel=ease((p.x-1909.)/10.);
    const double depth=17.+.5*ease((1903.-p.x)/10.)+1.5*ease((p.x-1903.)/6.)
                       +.5*heel*ease((1928.-p.x)/6.);
    const double bend=9.-.8*ease((1909.-p.x)/10.);
    std::array<V,roll.size()> rib;
    for(size_t i=0;i<roll.size();++i){
        const double down=roll[i].y*depth;
        double offset=flare*ease((down-2.)/bend)-inset;
        offset+=heel*(i<10?-7.*ease((down-1.)/9.):.5*ease((down-8.)/10.));
        rib[i]=root+V{0.,hand*(roll[i].x+offset)*t,-down*t};
    }
    profile.insert(profile.begin()+toe,rib.begin(),rib.end());
}
// Estimated free section of the moving rear window seal, in body mm.
// The visible bead stays seated. Its shank carries a rounded foot below
// the glass edge and folded sheet where the inner pressing runs out.
void rearGlassFoot(Loop& profile,V p,V extension,bool side){
    const double weight=side?ease((p.x-3878.)/20.)*ease((4176.-p.x)/6.9):0.;
    if(weight==0.)return;
    if(profile.size()!=16)throw std::logic_error("Unexpected backlight seal section");
    const double in=ease((p.x-3945.)/22.);
    const double out=ease((p.x-3894.)/13.)*(1.-.98*ease((p.x-4167.)/3.));
    const double hand=std::copysign(1.,p.y);
    const double rake=.08*ease((p.x-4141.)/29.);
    auto point=[&](double outward,double down){
        const double x=2.45*extension.x+rake*(down-6.25);
        return p+V{x,hand*outward,-down-.44*x};
    };
    // Follow the taper in the hem. Leave the outer end clear as the
    // window and seal lift away from the pressing together.
    const double width=5.84-.70*ease((p.x-3958.)/162.)-.15*ease((3958.-p.x)/60.)
        +.07*ease((p.x-4133.)/32.);
    const double left=1.60-4.65*in,right=3.35+(width-3.35+.18*extension.x)*out;
    // Keep both shoulders of the original rounded rectangle. Only
    // the six samples between them swing down into the return.
    const std::array<V,6> foot{
        point(1.6,15.35),point(left,15.98),point(left+.17,17.60),
        point(right-.17,17.60),point(right,15.98),point(3.28,15.35)};
    for(size_t j=0;j<foot.size();++j)
        profile[9+j]+=(foot[j]-profile[9+j])*weight;
}
void gasket(Model& m,const Patch& panel,const GlassNet& net){
    std::vector<Loop> rings;
    // Short chords around the swept rear corners keep the inside of
    // the seal clear of the curved glass in the full-size mesh.
    int count=net.name==panorama.name?192:net.name==backlight.name?160:96;
    for(int i=0;i<4;i++)for(int j=0;j<count;j++){
        double t=double(j)/count;
        P o=i==0?P{t,0}:i==1?P{1,t}:i==2?P{1.-t,1}:P{0,1.-t};
        P d{o.x-.5,o.y-.5};
        auto p=at(panel,o);
        auto inside=at(panel,o-d*.01);
        V extension=(p-inside)/length(p-inside);
        extension.z=0;
        if(net.name==panorama.name){
            rings.push_back(panoramaBead(p,extension,net.depth));
            continue;
        }
        Loop profile;
        // The two lower screen corners turn up under the foot of the
        // fixed covers. Keep the lower bead and wiper channels in place.
        bool screen=net.name==windshield.name;
        double lip=screen?
            22.*ease((1480.-p.x)/195.)*ease((std::abs(p.y)-642.)/34.):0.;
        // Widen only where the header and fixed roof leave room for a
        // fuller section. Stop short of the notch and the folded seams.
        double seat=screen?.55*ease((p.x-1760.)/80.)*ease((568.-std::abs(p.y))/100.):0.;
        const auto section=rect(1.6-.64*seat,-net.depth-2.,3.35+2.31*seat,-1.5+lip,.75,3);
        for(auto q:section)
            profile.push_back(p+extension*q.x+V{0,0,q.y});
        if(screen&&(i==1||i==3)){
            // Sweep the glass-side toe under the ceramic. Follow the
            // flare of the fixed cover, dropping the short outer lip
            // into the channel before the two upper corners. Estimated
            // rubber section only. Keep both cross-car beads unchanged.
            const double w=ease((p.x-1300.)/16.)*ease((1959.-p.x)/7.);
            const double shoulder=ease((p.x-1795.)/94.);
            const double rise=ease((p.x-1338.)/26.)*ease((1770.-p.x)/75.);
            const double taper=ease((p.x-1450.)/120.);
            // Start the foot at the cowl turn. Follow the higher cover
            // first, then spread into the wider part of the rail channel.
            const double turn=ease((p.x-1420.)/40.)*ease((1543.-p.x)/30.);
            const double heel=ease((p.x-1370.)/32.)*ease((1437.-p.x)/25.);
            const double width=3.19+1.24*rise*taper+4.25*shoulder+1.43*ease((p.x-1930.)/21.)
                +turn*(.24+.33*ease((1494.-p.x)/19.));
            const double h=lip-1.5+(3.21-.17*taper)*rise-3.6*ease((p.x-1880.)/66.)
                +.84*heel+.37*turn*ease((p.x-1436.)/30.);
            const double bed=-net.depth-1.66;
            const Poly edge{{width,h-.64},{width-.08,h-.32},{width-.29,h-.10},{width-.68,h},
                {1.81,h},{1.44,h-.09},{1.19,h-.29},{1.12,h-.66},
                {1.12,bed+.54},{.77,bed+.09},{-3.3,bed},{-3.71,bed-.44},
                {-3.71,bed-1.88},{-3.14,bed-2.34},{width-.99,bed-2.34},{width-.54,bed-1.72}};
            if(profile.size()!=edge.size())throw std::logic_error("Unexpected screen bead section");
            for(size_t j=0;j<profile.size();++j){
                auto q=edge.at(j);
                profile[j]+=(p+V{0.,i==1?q.x:-q.x,q.y}-profile[j])*w;
            }
        }
        if(screen)postReturn(profile,p,i==1||i==3);
        if(net.name==backlight.name)rearGlassFoot(profile,p,extension,i==1||i==3);
        rings.push_back(profile);
    }
    m.add("Glazing seals",net.name+" seal",Seal,loftRings(rings,false));
}
// Park study on the LHD glass. The passenger axis is displaced to
// the left of the centreline as seen in the open-bonnet photographs.
V wiperPivot(const Patch& g,bool driver){
    V start=at(g,{driver?.064:.485,0.});
    if(driver)return {start.x-10.4,start.y,start.z+19.5};
    return {1111.65,-86.,1004.5};
}
struct StopMesh {
    Model& model;
    void add(std::string name,Mat mat,Solid s){
        model.add("Tail lamps","Liftback high stop "+name,mat,s,Print::Skip,
                  "Visual approximation of third lamp. No fastener datums");
    }
    void hood(std::string name,Mat mat,const Poly& shade,V depth,const Bands& base){
        auto lip=drape(shade,13.,optic::hoodTop,depth);
        add(name,mat,lip+loftRings(base));
    }
    void bar(std::string name,Mat mat,const Bands& sections){add(name,mat,loftRings(sections));}
};
// Project the tape onto the rear header. Invert its plan coordinates on
// the actual tensor surface, including the turn near either end of the fin.
double roofHeight(P q){
    const auto& sheet=roofplan::antennaSeat();
    q.y=std::abs(q.y);
    double u=3.,v=mix(2.,sheet.spansV()-2.,clamp((q.x-3274.)/179.));
    for(int i=0;i<12;i++){
        V p=sheet.at(u,v);
        P error=q-P{p.x,p.y};
        if(length(error)<1.e-7)return p.z;
        auto partial=[&](double a,double b){
            V d=(sheet.at(a,b)-p)*1000.;
            return P{d.x,d.y};
        };
        P du=partial(u+.001,v),dv=partial(u,v+.001);
        double jac=cross(du,dv);
        if(std::abs(jac)<.001)break;
        u=std::clamp(u+cross(error,dv)/jac,0.,sheet.spansU()-.001);
        v=std::clamp(v+cross(du,error)/jac,0.,sheet.spansV()-.001);
    }
    throw std::logic_error("Roof antenna lost the rear header seat");
}
// A single open-centred perimeter strip below the painted cover. The
// section, registration and small numerical separations are estimates.
// No electronics, antenna cut-out, screw pattern or bond is inferred.
BodyPanel antennaTape(const Loop& shoulder){
    const std::string name="Roof antenna gasket";
    auto edge=openSpline(shoulder,2),land=openSpline(shoulder,36);
    // Tighten both end turns without extending the painted points.
    edge.insert(edge.begin(),edge.front());
    edge.push_back(edge.back());
    auto height=[&](double x){
        auto b=std::lower_bound(land.begin()+1,land.end()-1,x,[](V v,double t){return v.x<t;});
        auto a=b-1;
        return mix(a->z,b->z,(x-a->x)/(b->x-a->x));
    };
    auto ring=[&](double inset,bool upper,double offset=0.){
        Loop rail;
        for(size_t i=0;i<edge.size();++i){
            V p=edge[i];
            double nose=ease((3306.-p.x)/32.),heel=ease((p.x-3420.)/32.6);
            double skirt=upper?-.12:-.35;
            double x=p.x+(skirt+6.6*inset)*nose-(skirt+6.*inset)*heel;
            double y=(i==0||i+1==edge.size())?0.:p.y*(.905-.18*inset);
            if(upper)y*=.33+.67*ease((p.y-2.)/16.);
            double z=upper?height(x)-.135:roofHeight({x,y})+.006;
            rail.emplace_back(x,y,z+offset);
        }
        for(int i=int(edge.size())-2;i>0;--i)rail.push_back(mirrorY(rail[i]));
        // A periodic cubic averages adjacent poles. Compensate for the
        // local chord sag at the same XY point, especially on the heel.
        if(!upper){
            const auto n=rail.size();
            Loop poles=rail;
            for(size_t i=0;i<n;++i){
                V v=(rail[(i+n-1)%n]+rail[i]*4.+rail[(i+1)%n])/6.;
                poles[i].z+=roofHeight({v.x,v.y})+.006+offset-v.z;
            }
            return poles;
        }
        return rail;
    };
    auto outer=ring(0.,true,-.27),inner=ring(1.,true,-.27);
    return {name,rolledBand(name,{
        {outer,ring(0.,true),ring(.12,true),ring(.88,true),ring(1.,true),inner},
        {inner,ring(1.,false,.28),ring(1.,false),ring(.94,false),ring(.76,false),
         ring(.58,false),ring(.40,false),ring(.24,false),ring(.11,false),ring(.035,false),
         ring(0.,false),ring(0.,false,.28),outer}
    })};
}
} // namespace
std::vector<BodyPanel> aerialPatches(){
    // Cross sections normal to X give a broad flared skirt, ridged top
    // and tightly rounded tail. The two parts follow the bow of the roof.
    Patch cap{"Roof antenna",{},false},base{"Base",{},false};
    Loop shoulder;
    struct Fin{double x,width,base,top;};
    for(auto a:std::vector<Fin>{{3274,2,1442,1445},{3276,8,1441.7,1447},
          {3281,14.5,1441,1451},{3290,21,1440,1456},{3300,26,1438.7,1461},
          {3312,30,1437.4,1466},{3325,34,1435.8,1470},{3340,37,1433.7,1472.4},
          {3360,39,1430.9,1473},{3370,39.7,1429.35,1473},{3380,40,1427.7,1473},{3402,39.5,1423.8,1473},
          {3420,38.5,1420,1472.4},{3433,36,1417.4,1471},{3441,31,1415.8,1468.1},
          {3446,24,1414.7,1464},{3449,17,1414,1458.7},{3451,11,1413.7,1448.8},
          {3452,6,1413.5,1436},{3452.6,2,1413.35,1425}}){
        shoulder.emplace_back(a.x,a.width,a.base);
        auto& cover=cap.poles.emplace_back();
        auto& underside=base.poles.emplace_back();
        auto profile=Poly{{-1.,0.},{-.998,.048},{-.936,.122},{-.84,.16},{-.729,.199},
            {-.61,.27},{-.51,.387},{-.42,.553},{-.33,.764},{-.25,.888},{-.16,.962},
            {-.098,.994},{-.055,1.},{-.025,1.},{0,1.}};
        for(auto p:profile)cover.emplace_back(a.x,p.x*a.width,mix(a.base+.92,a.top,p.y));
        for(int j=int(profile.size())-2;j>=0;j--)cover.push_back(mirrorY(cover[j]));
        // A rolled toe outside the tape and a relieved centre leave a
        // wide land under each shoulder. Retain the original top ridge.
        for(auto p:cover){
            double f=std::abs(p.y)/a.width;
            double toe=.93*ease((f-.943)/.052);
            double recess=.74*ease((.71-f)/.38);
            underside.emplace_back(p.x,p.y,a.base+recess-toe);
        }
    }
    return {{cap.name,closeSheet(cap,base)},antennaTape(shoulder)};
}
std::array<V,2> wiperPivots(){
    auto g=sheet(windshield);
    return {wiperPivot(g,true),wiperPivot(g,false)};
}
std::vector<BodyPanel> glazingPatches(const Skin& skin){
    std::vector<BodyPanel> parts;
    for(auto* g:{&windshield,&panorama,&backlight})
        parts.push_back({g->name,closeSheet(sheet(*g),V{0,0,-g->depth})});
    for(auto& p:pillarAppliques(skin))parts.push_back(std::move(p));
    return parts;
}
void addGlazing(Model& model,const Skin& skin){
    auto panels=glazingPatches(skin);
    size_t index=0;
    for(auto* g:{&windshield,&panorama,&backlight}){
        auto& part=panels[index++];
        model.add("Greenhouse",part.name,g->type,sampleBand(part.faces,6,6),Print::Skip,
            "Three individual fitted panes. Edge coordinates and thickness estimates");
        model.add("Glazing seals",part.name+" frit",Black,frit(part.faces.front(),*g),Print::Skip,
            g==&windshield?"Glavista 8849AGACMVZ and 2024 donor photo proportions. Approximate interior mask, openings and display thickness":"Reconstruction");
        gasket(model,part.faces.front(),*g);
    }
    for(;index<panels.size();++index){
        const auto& part=panels[index];
        model.add("Glazing seals",part.name,Black,sampleBand(part.faces,3,3),Print::Skip,
                  "Trial applique from exterior photos. Separate finish layer with assumed depth");
    }
    const auto face=sheet(windshield);
    wipe::install(model,face);
    // Keep the estimated backer behind both viewing windows, including
    // the flared lower edge of the camera aperture. No sensor internals.
    Poly base{{.423,.976},{.425,.900},{.437,.780},{.445,.757},{.47,.748},
              {.53,.748},{.555,.757},{.563,.780},{.575,.900},{.577,.976}};
    for(auto& p:base)p=screenUV(face,p);
    V rise=normalize(at(face,{.5,1})-at(face,{.5,0}));
    V depth=cross(rise,V{0,1,0})*23.;
    auto cluster=drape(roundCorners(base,.006),.016,[&](P uv){return at(face,uv,-6.);},depth);
    model.add("Greenhouse","Upper sensor cluster",Sensor,cluster,Print::Skip,
        "Approximate housing under ceramic apertures. No optical alignment or mounting data");
    // The last entry can be a pillar trim. Keep heater tracks tied to the glass.
    const auto rear=sheet(backlight);
    StopMesh stop{model};
    optic::highStop(stop);
    for(int i=0;i<13;i++){
        Loop line;
        for(int j=0;j<=56;j++)line.push_back(at(rear,{mix(.066,.934,j/56.),.207+.056*i},-5.38));
        model.add("Greenhouse","Rear glass heater track "+std::to_string(i+1),Graphite,tube(line,.32,6));
    }
    for(auto& piece:aerialPatches()){
        bool cap=piece.name=="Roof antenna";
        model.add("Body",piece.name,cap?Paint:Black,sampleBand(piece.faces,6,6),
           cap?Print::Add:Print::Skip,"Estimated cover and perimeter tape. Height constrained. No attachment or fit data");
    }
}
} // namespace p2
