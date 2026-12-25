#include "screen_drive.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>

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
            }
            if(roof){
                // Reduce the penultimate row pullback to retain a smooth
                // slope up to the antenna bridge. The Z adjustment follows
                // the local fall of the roof, including the side taper.
                double dx=panoRearX(t)-(3336.-27.*t2);
                double influence=j==9?1.:j==8?.72:j==7?.18:0.;
                x+=dx*influence;
                h-=dx*influence*(j==9?.126:.101);
            }
            if(rear){
                // The backlight has radiused corners and bows in plan.
                double turn=0.;
                if(j<=1)turn=j==0?46.:19.;
                if(j>=g.rails.size()-2)turn=j+1==g.rails.size()?-49.:-18.;
                x=a.x+(d-turn)*t2+turn*r;
                h+=.36*turn*(t2-r);
            }
            double margin=g.name==windshield.name?(j+1==g.rails.size()?2.:7.):0.;
            row.push_back({x,t*(roof?panoHalfSpan(x):a.breadth-margin),h});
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
void gasket(Model& m,const Patch& panel,const GlassNet& net){
    std::vector<Loop> rings;
    for(int i=0;i<4;i++)for(int j=0;j<96;j++){
        double t=j/96.;
        P o=i==0?P{t,0}:i==1?P{1,t}:i==2?P{1.-t,1}:P{0,1.-t};
        P d{o.x-.5,o.y-.5};
        auto p=at(panel,o);
        auto inside=at(panel,o-d*.01);
        V extension=(p-inside)/length(p-inside);
        extension.z=0;
        Loop profile;
        for(auto q:rect(1.6,-net.depth-2.,3.35,-1.5,.75,3))
            profile.push_back(p+extension*q.x+V{0,0,q.y});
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
void stopLamp(Model& model){
    // A detached 31698088 assembly shows a clear bar, a black edge and
    // a broad hood under the glass. The dimensions here are inferred.
    auto add=[&](std::string name,Mat mat,Solid s){
        model.add("Tail lamps","Liftback high stop "+name,mat,s,Print::Skip,
                  "Visual approximation of third lamp. No fastener datums");
    };
    auto across=[](const Poly& section,double width){
        std::vector<Loop> rings;
        for(int k=-26;k<=26;k++){
            auto& r=rings.emplace_back();
            double t=k/26.;
            for(auto p:section)r.emplace_back(p.x-3.*t*t,t*width,p.y-1.7*t*t);
        }
        return loftRings(rings);
    };
    auto shade=roundCorners({{3619,-218},{3646,-216},{3716,-191},{3726,-166},
            {3728,0},{3726,166},{3716,191},{3646,216},{3619,218}},12.,6);
    auto height=[](P p){return V{p.x,p.y,1326.-.141*(p.x-3619.)-1.8*sqr(p.y/218.)};};
    auto lip=drape(shade,13.,height,{0,0,4.8});
    auto base=across(roundCorners({{3620,1349},{3630,1349},{3632,1329},
                      {3644,1329},{3644,1323},{3620,1324}},2.),211.);
    add("hood",Seal,lip+base);
    add("lens",Lamp,across(roundCorners({{3633,1349},{3643,1346},{3646,1331},
                 {3635,1331}},1.8),185.));
    // Recessed light guide and an upper mounting rail are separate from
    // the lens. Hardware is omitted where it is not visible.
    add("light guide",DarkRed,across(roundCorners({{3631,1348},{3632,1348},
                     {3633.7,1332},{3632.7,1332}},.35),181.));
}
} // namespace
std::vector<BodyPanel> aerialPatches(){
    // Cross sections normal to X give a broad flared skirt, ridged top
    // and tightly rounded tail. The two parts follow the bow of the roof.
    Patch cap{"Roof antenna",{},false},base{"Base",{},false},seat{"Roof antenna gasket",{},false};
    struct Fin{double x,width,base,top;};
    for(auto a:std::vector<Fin>{{3274,2,1442,1445},{3276,8,1441.7,1447},
          {3281,14.5,1441,1451},{3290,21,1440,1456},{3300,26,1438.7,1461},
          {3312,30,1437.4,1466},{3325,34,1435.8,1470},{3340,37,1433.7,1472.4},
          {3360,39,1430.9,1473},{3370,39.7,1429.35,1473},{3380,40,1427.7,1473},{3402,39.5,1423.8,1473},
          {3420,38.5,1420,1472.4},{3433,36,1417.4,1471},{3441,31,1415.8,1468.1},
          {3446,24,1414.7,1464},{3449,17,1414,1458.7},{3451,11,1413.7,1448.8},
          {3452,6,1413.5,1436},{3452.6,2,1413.35,1425}}){
        auto& shoe=seat.poles.emplace_back();
        auto& cover=cap.poles.emplace_back();
        auto& underside=base.poles.emplace_back();
        for(double u:{-.99,-.78,.78,.99})shoe.emplace_back(a.x,u*a.width,a.base-.52);
        auto profile=Poly{{-1.,0.},{-.998,.048},{-.936,.122},{-.84,.16},{-.729,.199},
            {-.61,.27},{-.51,.387},{-.42,.553},{-.33,.764},{-.25,.888},{-.16,.962},
            {-.098,.994},{-.055,1.},{-.025,1.},{0,1.}};
        for(auto p:profile)cover.emplace_back(a.x,p.x*a.width,mix(a.base+.92,a.top,p.y));
        for(int j=int(profile.size())-2;j>=0;j--)cover.push_back(mirrorY(cover[j]));
        for(auto p:cover)underside.emplace_back(p.x,p.y,a.base);
    }
    return {{cap.name,closeSheet(cap,base)},{seat.name,closeSheet(seat,V{0.,0.,-1.68})}};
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
    stopLamp(model);
    for(int i=0;i<13;i++){
        Loop line;
        for(int j=0;j<=56;j++)line.push_back(at(rear,{mix(.066,.934,j/56.),.207+.056*i},-5.38));
        model.add("Greenhouse","Rear glass heater track "+std::to_string(i+1),Graphite,tube(line,.32,6));
    }
    for(auto& piece:aerialPatches()){
        bool cap=piece.name=="Roof antenna";
        model.add("Body",piece.name,cap?Paint:Black,sampleBand(piece.faces,6,6),
           cap?Print::Add:Print::Skip,"Top Z constrained. Footprint and profile estimated");
    }
}
} // namespace p2
