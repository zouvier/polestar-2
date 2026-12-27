#include "gate_hardware.hpp"
#include "rear_retention.hpp"
#include "tail_catch.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include "p2/linkages.hpp"
#include <algorithm>

namespace p2 {
namespace {
// Inboard and outboard boundaries of the liftback opening. The ends of
// each side meet the latch ledge and the upper closeout as separate
// stampings. These points and the returns are packaging estimates.
struct Lip { V bulb,outer;double tilt; };
const std::vector<Lip> returnPath{
    // The lower bulb follows the finished lip. A rise of about 107
    // above the load deck and a 952 wide lower opening are earlier
    // LRDM reference dimensions, not surveyed MY24 hardpoints.
    {{4433,382,766},{4490,400,692},0},
    {{4429,418,767},{4481,466,694},0},
    {{4420,456,773},{4472,553,697},0},
    {{4412,482,792},{4452,614,712},0},
    {{4408,484,823},{4441,642,753},3},
    {{4401,484,863},{4440,623,816},10},
    {{4383,488,917},{4430,622,913},22},
    {{4362,496,979},{4410,629,983},43},
    {{4316,486,1009},{4351,655,1038},68},
    {{4200,469,1038},{4226,668,1067},73},
    {{4105,443,1078},{4110,664,1100},73},
    {{4023,423,1109},{4024,660,1134},73},
    {{3930,412,1148},{3930,654,1169},73},
    {{3817,404,1193},{3817,649,1202},73},
    {{3702,399,1232},{3701,640,1238},75},
    {{3586,396,1270},{3572,635,1277},77},
    {{3536,390,1286},{3512,611,1301},79},
    {{3493,380,1297},{3464,564,1322},84},
    {{3460,365,1302},{3423,503,1339},87},
    {{3449,334,1306},{3419,435,1343},90}
};
BodyPanel bridge(std::string name,const std::vector<Lip>& rows){
    Patch skin{name,{},false},reverse{name,{},false};
    for(auto [at,edge,tilt]:rows){
        V n{std::cos(tilt*deg),0.,std::sin(tilt*deg)};
        double heel=ease((564.-std::abs(at.y))/137.)*ease((805.-at.z)/65.);
        double head=ease((548.-std::abs(at.y))/108.)*ease((at.z-1240.)/53.);
        V lip=at-12.*n-V{12.*head,0.,10.*heel};
        auto& a=skin.poles.emplace_back();
        auto& b=reverse.poles.emplace_back();
        for(auto q:Poly{{0,0},{.09,0},{.18,-1.8},{.26,-4.5},{.48,-5.1},{.79,-2.1},{.94,0},{1,0}}){
            V v=lip+(edge-lip)*q.x+n*q.y;
            a.push_back(v);
            b.push_back(v-3.8*n);
        }
    }
    return {name,closeSheet(skin,reverse)};
}
std::vector<Lip> bar(bool top){
    std::vector<Lip> rows;
    for(int j=-6;j<=6;j++){
        double t=j/6.;
        if(top)rows.push_back({{3459.-10.*t*t,331.*t,1321.-14.*t*t},
                             {3426.-7.*t*t,432.*t,1352.-9.*t*t},90.});
        else rows.push_back({{4458.-25.*t*t,379.*t,766.},
                            {4520.-30.*t*t,397.*t,686.+6.*t*t},0.});
    }
    return rows;
}
void loadingTrim(Model& m){
    Loop border;
    auto half=[&](V p){if(std::abs(p.y)>1.e-6)border.push_back(p);};
    for(auto p:bar(false))if(p.bulb.y>=0)border.push_back(p.bulb);
    for(size_t i=1;i+1<returnPath.size();++i)border.push_back(returnPath[i].bulb);
    auto top=bar(true);
    for(int j=12;j>=6;--j)border.push_back(top[j].bulb);
    for(int j=int(border.size())-2;j>=1;--j)half(mirrorY(border[j]));
    m.add("Jambs","Tailgate opening seal",Seal,tube(closedSpline(border,7),8.,16,true),
          Print::Skip,"Photographic outline. Rubber profile and compression unknown");
    // Cargo trim masks the lamp pockets and follows the wheel housings.
    auto panel=[&](std::string label,Bands rows,V offset){
        Patch p{label,std::move(rows),false};
        m.both("Cargo",label,Sill,sampleBand(closeSheet(p,offset),6,6),Print::Skip,
               "Trim reconstruction. No lamp or hatch fixing coordinates");
    };
    auto make=[](std::initializer_list<std::pair<V,V>> lines){
        Bands surface;
        for(auto [a,b]:lines)
            surface.push_back({a,a+(b-a)*.08,a+(b-a)*.27,a+(b-a)*.67,a+(b-a)*.92,b});
        return surface;
    };
    panel("Upper cargo trim",make({
        {{3456,540,1080},{3458,561,1084}},{{3487,541,1081},{3491,562,1087}},
        {{3530,540,1081},{3536,556,1102}},{{3613,541,1082},{3629,551,1122}},
        {{3742,538,1082},{3743,548,1135}},{{3877,544,1082},{3875,560,1139}},
        {{3950,546,1080},{3953,582,1109}},{{3970,555,1078},{3981,581,1095}}
    }),{0,3.2,0});
}
// The black covers over the lamp pockets are removable from the body
// channels. Use the actual curved channel to lay out the trim rather than
// closing the whole tail with a second surface.
BodyPanel accessCover(){
    auto channel=bridge("Jamb",returnPath).faces.front();
    Patch top{"Lamp pocket trim R",{},false},back{"Flange",{},false};
    for(int i=0;i<=40;i++){
        auto& outer=top.poles.emplace_back();
        auto& inner=back.poles.emplace_back();
        for(int j=0;j<=18;j++){
            double t=i/40.,v=j/18.;
            double lo=3.29-.42*v+.34*std::pow(1-v,6);
            double hi=7.54+.29*v-.64*std::pow(v,10);
            double a=mix(lo,hi,t),b=(.068+.865*v)*channel.spansV();
            auto p=channel.at(a,b);
            auto u0=channel.at(a+.005,b)-channel.at(a-.005,b);
            auto v0=channel.at(a,b+.005)-channel.at(a,b-.005);
            auto normal=normalize(cross(v0,u0));
            double fold=ease(t/.065)*ease((1.-t)/.067)*ease(v/.27)*ease((1.-v)/.16);
            double lift=4.8+2.75*fold+2.2*ease((t-.41)/.17);
            p+=aftTrim::pocket(p+normal*lift,t);
            // Continue the garnish over the two slotted channel edges.
            // The outboard lip stays inside the stationary lens return.
            V cap=p+normal*lift;
            double span=std::clamp(624.0-cap.y,0.,14.)*ease((v-.81)/.19)
                        *ease((cap.z-792.)/45.)*ease((1009.-cap.z)/31.);
            // Carry the dark removable cover behind the upper end of the
            // split where the fixed lamp carrier turns away from the jamb.
            double wing=8.6*ease((cap.z-940.)/29.)*ease((1009.-cap.z)/21.);
            p+=V{.62,1.,0.}*span+V{0.,wing*ease((v-.81)/.19),0.};
            outer.push_back(p+normal*lift);
            inner.push_back(p+normal*(lift-2.8));
        }
        // The fixed lens return leaves the quarter support visible in
        // the split. Fold the removable trim behind that return, then
        // out toward the carrier. Lip profile and thickness estimated.
        // Subdivide only the last chord, retaining both end stations
        // outside the lamp and leaving the rivet land untouched.
        auto face=outer.back(),liner=inner.back();
        outer.pop_back();
        inner.pop_back();
        auto a=outer.back(),b=inner.back();
        double z=face.z;
        double web=ease((z-793.)/18.)*ease((968.-z)/23.);
        double sweep=ease((z-790.)/14.)*ease((972.-z)/10.);
        double crest=face.x+5.*ease((844.-z)/27.);
        double fold=std::min(4427.,face.x-5.)+14.55*ease((858.-z)/32.)+.75*ease((818.-z)/12.);
        // Thin the turn where it passes the lower channel window.
        double tip=ease((z-813.)/13.)*ease((851.-z)/12.);
        double root=625.+5.5*ease((z-944.)/16.);
        double reach=632.9+1.6*ease((869.-z)/38.);
        auto turn=[&](double u,V at,V offset){
            auto f=a+(face-a)*u,g=b+(liner-b)*u;
            outer.push_back(f+(at-f)*web);
            g.y-=1.65*sweep;
            inner.push_back(g+(at+offset-g)*web);
        };
        turn(.80,{crest,root,z},{-2.2,-1.2,-.2});
        turn(.85,{mix(crest,fold,.48),root,z},{-.8,-1.1,-.1});
        turn(.90,{fold,root,z},{-1.4+.8*tip,-1.1+.3*tip,0});
        turn(.95,{fold,root+.1+1.9*web,z},{-1.6+.42*tip,0,0});
        turn(1.,{fold,mix(root+.3,reach,web),z},{-1.6+.42*tip,0,0});
    }
    return {top.name,closeSheet(top,back)};
}
BodyPanel liftbackLiner(){
    Patch top{"Liftback trim panel",{},false},inner{"Underside",{},false};
    // Side and centre return into the shelf below the glass. The broad
    // moulded closeout covers the service windows in the separate pressing.
    for(auto p:Loop{{4457,430,793},{4459,437,801},{4455,449,826},
          {4436,454,864},{4432,452,896},{4430,447,920},{4426,434,978},
          {4412,428,1012},{4380,409,1045},{4338,396,1062},{4287,386,1076},
          {4260,371,1080},{4255,368,1080}}){
        auto& a=top.poles.emplace_back();auto& b=inner.poles.emplace_back();
        double tilt=ease((p.z-956.)/126.)*pi*.5;
        V n{std::cos(tilt),0,std::sin(tilt)};
        for(int k=-26;k<=26;++k){
            double t=k/26.,u=std::abs(t);
            double ridge=11.*ease((u-.76)/.21);
            V q{p.x-26.*t*t,p.y*t,p.z-13.*t*t};
            q+=n*(ridge-5.*ease((.71-u)/.10)*ease((p.z-838.)/50.));
            a.push_back(q);
            b.push_back(q+4.*n);
        }
    }
    return {top.name,closeSheet(top,inner)};
}
BodyPanel gateBrow(){
    Patch p{"Liftback upper window trim",{},false};
    for(auto a:Loop{{3475,506,1341},{3489,511,1321},{3509,519,1309},
                     {3536,531,1307},{3579,534,1309},{3603,534,1314},{3615,531,1323}}){
        auto& row=p.poles.emplace_back();
        for(int k=-24;k<=24;k++){
            double t=k/24.;
            double pocket=ease((95.-std::abs(a.y*std::abs(t)-341.))/40.)*ease((3581.-a.x)/106.);
            row.emplace_back(a.x+33.*pocket,a.y*t,a.z-13.*t*t-8.*ease((std::abs(t)-.83)/.17)-10.*pocket);
        }
    }
    return {p.name,closeSheet(p,{0.,0.,4.1})};
}
BodyPanel gateRiser(){
    Patch p{"Liftback side window trim R",{},false};
    struct Row{double x,near,far,h;};
    for(auto r:std::vector<Row>{{3618,466,534,1294},{3640,462,532,1285},
         {3704,469,525,1264},{3800,475,526,1230},{3925,491,535,1183},
         {4010,492,541,1152},{4119,498,548,1116},{4190,492,544,1083},
         {4216,467,535,1075},{4234,401,517,1064},{4245,378,509,1060}}){
        auto& row=p.poles.emplace_back();
        for(auto q:Poly{{0,10},{.028,6},{.09,1},{.19,-1},{.29,-1.3},
                {.54,-1.1},{.83,0},{.95,6},{1,11}})
            row.emplace_back(r.x,mix(r.near,r.far,q.x),r.h+q.y);
    }
    return {p.name,closeSheet(p,{0.,0.,3.4})};
}
void jambDetails(Model& m){
    auto note="Hatch finishing detail. Dimensions and pivot hardware unverified";
    auto fix=[&](std::string n,Mat color,Solid part){
        m.add("Closure trim","Liftback "+n,color,part,Print::Skip,note);
    };
    auto upper=roundedPlate(roundCorners({{3618,-214},{3650,-219},{3711,-187},{3733,-157},
                          {3736,0},{3733,157},{3711,187},{3650,219},{3618,214}},11.),0,26.,8.);
    fix("stop lamp trim",Sill,upper.Warp([](V& p){
        p.z+=1294.-.151*(p.x-3619.)-2.3*sqr(p.y/219.);
    }));
    auto pull=roundedPlate(rect(-62.,-15.,62.,15.,11.),0,13.,4.)-
              roundedPlate(rect(-56.,-11.,56.,11.,9.),3.,18.,3.);
    tailCatch::install(m);
    auto station=[](Solid part,double y){
        // The inner surface faces the vehicle nose when closed.
        return part.Rotate(90.,0.,-90.).Translate({4445.,y,818.});
    };
    for(int side:{-1,1})fix(side<0?"pull L":"pull R",Seal,station(pull,212.*side).Translate({-8.5,0,0}));
    auto pad=roundedPlate(rect(-41.,-14.,41.,14.,8.),-1.,4.,1.8);
    fix("switch bezel",Sill,station(pad,-82.));
    for(int k:{-1,1})
        fix(k<0?"close switch":"lock switch",Graphite,station(
            roundedPlate(rect(-17.,-10.,17.,10.,5.),4.6,9.,1.7),-82.+k*19.));

    auto cover=sectionPrism(roundCorners({{3409,1298},{3416,1299},{3440,1307},
             {3447,1310},{3450,1332},{3413,1344},{3408,1327}},7.),550.,588.);
    m.both("Jambs","Gate pocket return",Paint,cover,Print::Skip,note);
    auto grommet=revolved({{0,0},{15.5,0},{16.,2.5},{16.,5.},{12.,6.},{11.5,10.},{10.,12.},
                            {11.,14.},{10.,19.},{8.,20.},{0,20.}},36);
    m.both("Jambs","Tailgate rubber stop",Seal,
        grommet.Rotate(90.,35.).Translate({4458.,507.,734.}),Print::Skip,"Visible buffers only");
    // Close out the trim beside the seatbacks, leaving the centre load
    // door and cargo wells unobstructed.
    m.both("Cargo","Seatback side edging",Fabric,sectionPrism(roundCorners(
        {{3360,668},{3382,668},{3382,1070},{3330,1064},{3341,884}},10.),480.,494.),
        Print::Skip,"Estimated side padding");
}
} // namespace
std::vector<BodyPanel> hatchTrimPatches(){
    auto right=accessCover(),left=right;
    left.name.back()='L';
    for(auto& face:left.faces){
        face.flip=!face.flip;
        for(auto& row:face.poles)for(auto& p:row)p=mirrorY(p);
    }
    auto riser=gateRiser(),other=riser;
    other.name.back()='L';
    for(auto& face:other.faces){
        face.flip=!face.flip;
        for(auto& row:face.poles)for(auto& p:row)p=mirrorY(p);
    }
    return {std::move(right),std::move(left),liftbackLiner(),gateBrow(),std::move(riser),std::move(other)};
}
std::vector<BodyPanel> hatchAperture(){
    auto right=bridge("Tailgate channel R",returnPath),left=right;
    left.name.back()='L';
    for(auto& face:left.faces){
        face.flip=!face.flip;
        for(auto& row:face.poles)for(auto& p:row)p=mirrorY(p);
    }
    return {right,left,bridge("Tailgate latch ledge",bar(false)),bridge("Tailgate top ledge",bar(true))};
}
void addHatchFrame(Model& m){
    for(auto& p:hatchAperture()){
        // Preserve the spline poles. Resolve the compound channel
        // around the two oblique bores with finer sampling.
        int count=p.name.starts_with("Tailgate channel ")?12:6;
        m.add("Aperture supports",p.name,Paint,openings::pierce(sampleBand(p.faces,count,count),p.name),
              Print::Skip,"Liftback jamb study. No hinge or latch datums");
    }
    for(auto& p:hatchTrimPatches()){
        bool liner=p.name.starts_with("Liftback");
        auto sheet=sampleBand(p.faces,5,5);
        m.add(liner?"Closure trim":"Jambs",p.name,Sill,(liner&&p.name!="Liftback trim panel")?sheet:openings::pierce(sheet,p.name),
              Print::Skip,"Reconstructed closeout. Clips and mounting faces unknown");
    }
    loadingTrim(m);gate::install(m);jambDetails(m);
    aftTrim::install(m);
}
} // namespace p2
