#include "aperture.hpp"
#include "roof_return.hpp"
#include "p2/uprights.hpp"
#include "p2/sills.hpp"
#include "front_axle.hpp"
#include "rear_axle.hpp"
#include "p2/scuttle.hpp"
#include "p2/entry.hpp"
#include "p2/impact.hpp"
#include "p2/carrier.hpp"
#include "p2/wheelhouses.hpp"
#include "p2/floor.hpp"
#include "p2/rear_wall.hpp"
#include "p2/headlining.hpp"
#include "p2/openings.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>

namespace p2 {
namespace {
// Reconstructed carriers behind the photographed door apertures. Each one
// has its own formed cross section and a continuous bore. These are visible
// packaging references. They contain no fastener, weld or crash information.
using posts::Section;
using posts::Rail;
Loop cut(const Section& s,double inset,bool crossCar){
    auto frame=Poly{{-.94,-.96},{-.76,-1},{.72,-1},{.94,-.96},{1,-.77},
        {1,-.34},{1,.20},{.90,.30},{.89,.47},{.82,.89},{.62,.99},{.23,1},
        {-.24,1},{-.62,.99},{-.82,.89},{-.89,.47},{-.90,.30},{-1,.20},{-1,-.34},{-1,-.77}};
    Loop poles;
    auto u=V{std::cos(s.rake*deg),0,-std::sin(s.rake*deg)};
    auto v=crossCar?V{0,0,1}:V{0,1,0};
    for(auto q:frame)poles.push_back(V{s.x,s.y,s.z}+u*((s.width*.5-inset)*q.x)+v*((s.depth*.5-inset)*q.y));
    return poles;
}
BodyPanel channel(std::string name,const Rail& sections,bool crossCar=false){
    Bands outside,inside;
    for(auto& s:sections){
        outside.push_back(cut(s,0.,crossCar));inside.push_back(cut(s,3.1,crossCar));
    }
    std::reverse(inside.begin(),inside.end());
    auto edge=[](const Loop& a,const Loop& b){
        Loop c,d;
        for(size_t i=0;i<a.size();i++){
            c.push_back(a[i]+(b[i]-a[i])/3.);d.push_back(a[i]+(b[i]-a[i])*(2./3));
        }
        return Bands{a,c,d,b};
    };
    auto faces=rolledBand(name,{outside,edge(outside.back(),inside.front()),inside,edge(inside.back(),outside.front())});
    return {name,std::move(faces)};
}
// Fold from the trailing edge of the opening to the wheel-arch
// moulding. The short step sits behind the movable door and ends at
// the forward edge of the quarter panel. X is measured at each height.
BodyPanel archStep(){
    struct Section{double z,foot,edge,y,heel;};
    std::vector<Section> stages{
        {287,3149,3184,883,823},{296,3148,3184,884,823},{319,3148,3184,885,822},
        {345,3148,3184,886,791},{409,3154,3188,881,778},
        {467,3165,3201,881,772},{528,3180,3227,883,769},{590,3208,3265,887,767},
        {650,3244,3317,890,762},{708,3300,3394,888,764},{743,3360,3441,889,766},
        {766,3384,3444,888,762},{813,3415,3455,871,759},{870,3418,3466,847,757},
        {926,3414,3463,826,751},{981,3431,3462,800,747},
        {1015,3438,3452,776,741},{1052,3432,3438,751,727}};
    Patch inner{"Jamb",{},false},outer=inner;
    for(auto [z,x,edge,y,heel]:stages){
        auto& a=outer.poles.emplace_back();auto& b=inner.poles.emplace_back();
        // The last return narrows to 6 mm. Fade the inner S bend
        // into a single shoulder so the thickness direction never
        // reverses across the small top flange.
        constexpr double tipX[]{0.,.012,.034,.088,.181,.203,.35,.393,.43,.47,.55,.66,.80,1.};
        double roll=ease((z-937.)/86.);
        int index=0;
        for(auto q:Poly{{.0,.0},{.04,.085},{.06,.16},{.32,.23},{.62,.29},
            {.69,.345},{.74,.655},{.64,.76},{.43,.81},{.33,.865},{.30,.975},
            {.41,1.},{.65,1.},{1.,1.}}){
            double upper=ease((z-728.)/56.)*ease((989.-z)/98.);
            double bend=tipX[index++];
            q.x=mix(q.x,bend,roll);
            double lip=upper*ease((q.y-.15)/.58);
            auto p=V{mix(x,edge,mix(q.x,.896+.104*bend,lip)),mix(heel,y,q.y),z};
            // Step the shoulder inboard of the wheel lip for the
            // sloping striker. Its fastener locations are unmeasured.
            p.x+=29.*ease((p.z-520.)/89.)*ease((766.-p.z)/87.)*ease((838.-p.y)/45.);
            a.push_back(p);
            double turn=mix(ease((q.y-.91)/.09),ease((q.y-.53)/.47),roll);
            turn=mix(turn,ease((q.y-.918)/.082),upper);
            b.push_back(p+V{2.6*(1.-turn),-2.6*turn,0.});
        }
    }
    return {"Wheel arch jamb R",closeSheet(outer,inner)};
}
// Narrow sheet between the weatherstrip and the formed roof members.
// The seal bed follows the shut face below. Two extra ordinates pick up
// the turned-under edge of the outer skin, fitted in the same spline basis.
// They are construction dimensions of this model, not a mounting survey.
struct CrownSection {double x,lip,bottom,rail,top,hemY,hemZ;};
using Crown=std::vector<CrownSection>;
BodyPanel reveal(std::string name,const Crown& profile) {
    Patch web{name,{},false},back{name+" inside",{},false};
    for(auto [x,y,z,rail,top,hemY,hemZ]:profile){
        auto& a=web.poles.emplace_back();
        auto& b=back.poles.emplace_back();
        auto pole=[&](double u,double h,double dy,double dz){
            a.push_back({x,u,h});
            b.push_back({x,u+dy,h+dz});
        };
        const double saddle=ease((x-2460.)/40.)*ease((2652.-x)/48.);
        const double corner=ease((x-3250.)/46.);
        auto land=[&](double v,double h){
            v+=saddle*std::max(0.,618.+.38*(1355.-h)-v);
            v+=corner*std::max(0.,630.+.34*(1295.-h)-v);
            return v;
        };
        for(auto w:Poly{{0,0},{.004,.021},{.09,.046},{.43,.104},{.72,.155},
            {.97,.24},{1,.38},{1,.78}}){
            double h=mix(z,top,w.y);
            pole(land(mix(y,rail,w.x),h),h,2.4,0.);
        }
        // Continue the pressing behind the outer hem. The transverse
        // draw turns with the bend to keep a thin, hollow section.
        double v=land(rail,mix(top,hemZ,ease((x-3318.)/46.)));
        // The inside leg passes under the hem, leaving assembly clearance.
        double h=hemZ+2.05;
        double shoulder=x>3350.?std::max(1337.50,h):h;
        double lateral=hemY-v;
        double r=std::min(4.,lateral*.30);
        double stop=std::max(a.back().z+.7,shoulder-r-3.);
        pole(mix(v,a.back().y,.19),stop,2.18,0.);
        pole(v,shoulder-r,1.85,0.);
        pole(v,shoulder-.22,1.46,-1.18);
        pole(v+r,shoulder,0.,-1.58);
        pole(mix(v,hemY,.57),mix(shoulder,h,.42),0.,-1.51);
        double tip=ease((x-1400.)/78.)*ease((3425.-x)/170.);
        pole(hemY-3.51,h,0.,-1.43);
        pole(hemY-1.82,h+.32,.51,-1.23);
        pole(hemY-.32,h+1.42,.95,-.91);
        pole(hemY+.23+1.41*tip,h+2.08+2.63*tip,1.04,-.67);
    }
    return {name,closeSheet(std::move(web),std::move(back))};
}
const Crown frontReveal{
    {1394,712,925,708,989,769.949,983.553},
    {1409,712,932,706,998,740.329,1002.895},
    {1420,710,942,702,1008,738.707,1010.401},
    {1450,701,963,694,1024,710.211,1034.63},
    {1500,687,996,680,1054,691.191,1062.887},
    {1555,674,1028,662,1086,676.089,1094.145},
    {1630,657,1072,650,1132,663.016,1140.002},
    {1712,642,1115,638,1183,653.44,1191.688},
    {1790,630,1177,626,1234,646.743,1240.807},
    {1870,618,1229,612,1280,643.286,1281.64},
    {1930,611,1266,603,1311,636.322,1316.025},
    {2004,604,1299,598,1337,629.746,1347.256},
    {2068,602,1315,598,1352,627.967,1360.953},
    {2114,602,1321,598,1363,628.982,1366.016},
    {2130,602,1323,598,1366,627.932,1369.099}
};
const Crown mainReveal{
    {2130.85,602,1323,598,1366,628.019,1369.075},
    {2155,602,1327,598,1369,628.149,1371.776},
    {2240,602,1331,598,1371,629.204,1377.607},
    {2340,602,1336,598,1376,628.949,1383.457},
    {2400,602,1335,598,1378,629.701,1384.725},
    {2454,604,1325,598,1380,629.55,1386.489},
    {2476,613,1306,606,1380,629.598,1386.907},
    {2490,624,1308,613,1380,629.502,1387.357},
    {2520,637,1321,615,1381,629.478,1387.979},
    {2560,639,1326,615,1381,629.515,1388.63},
    {2603,630,1299,614,1381,629.393,1389.262},
    {2621,627,1284,612,1381,629.269,1389.523},
    {2630,620,1303,608,1381,629.279,1389.617},
    {2652,606,1329,602,1382,629.113,1389.959},
    {2700,602,1339,599,1382,629.037,1390.489},
    {2800,600,1338,598,1382,629.091,1389.612},
    {2890,600,1337,598,1380,629.275,1388.379},
    {3040,602,1328,599,1377,627.859,1384.627},
    {3125,603,1319,600,1367,628.59,1379.383},
    {3200,605,1301,602,1359,629.298,1374.097},
    {3240,609,1287,606,1352,631.31,1368.368},
    {3268,613,1264,608,1344,633.233,1364.063},
    {3295,633,1250,609,1337,634.902,1359.964},
    {3318,643,1256,609,1331,637.304,1355.137},
    {3356,648,1266,610,1320,642.877,1344.961},
    {3400,642,1276,609,1309,648.034,1333.945},
    {3414,639,1281,610,1307,650.056,1329.146}
};
// Individual jamb plates leave the box sections hollow. Each column
// is a small bent flange finishing behind the roll at the edge of the
// opening. Stations are in vehicle coordinates (not locating datums).
struct JambSection {double z,left,right,y,crown;};
using Jamb=std::vector<JambSection>;
BodyPanel jamb(std::string name,const Jamb& profile){
    Patch skin{name,{},false};
    for(auto [z,l,r,y,h]:profile){
        auto& row=skin.poles.emplace_back();
        double d=std::min(.235,12./(r-l));
        for(auto a:Poly{{0.,0.},{d*.27,.09},{d*.42,.78},{d,.965},{.34,1.},{.62,1.},
                        {1.-d,.96},{1.-d*.32,.8},{1.-d*.17,.17},{1.,.08}}){
            double b=y+h*a.y;
            if(name.starts_with("B ")){
                double w=ease((z-984.)/123.);
                b-=w*(23.*(1.-a.y)+3.4*a.y);
            }
            if(name.starts_with("C "))b+=13.*ease((945.-z)/72.);
            row.push_back({mix(l,r,a.x),b,z});
        }
    }
    return {name,closeSheet(skin,{0.,2.25,0.})};
}
const Jamb centreFacing{
    {324,2285,2523,668,-10},{341,2290,2522,669,-9},{357,2311,2520,669,-9},
    {400,2340,2496,669,-9},{466,2353,2497,672,-10},{571,2365,2503,673,-8},
    {722,2381,2514,673,-9},{902,2403,2530,670,-8},{983,2419,2548,659,-7},
    {1052,2433,2563,645,-8},{1109,2443,2577,629,-7},{1174,2454,2595,609,-8},
    {1264,2469,2616,582,-9},{1298,2472,2632,572,-8},{1317,2468,2643,559,-7},
    {1330,2453,2668,549,-8},{1334,2448,2677,548,-8}
};
const Jamb hingeFacing{
    {315,1360,1480,677,-10},{340,1359,1465,677,-10},{361,1358,1429,680,-9},
    {391,1356,1423,679,-9},{471,1353,1420,680,-9},{707,1349,1419,677,-9},
    {832,1343,1411,674,-10},{900,1340,1415,668,-10},{949,1340,1426,651,-10},
    {972,1346,1448,630,-8},{984,1356,1469,614,-9},{995,1371,1486,606,-8}
};
// The upper quarter steps forward behind the black point of the door.
// At the belt it narrows into the returned edge of the wheel arch jamb.
const Jamb cFacing{
    {787,3335,3398,741,9},{823,3356,3407,742,9},{879,3380,3408,736,12},
    {931,3384,3415,733,12},{990,3386,3414,729,9},{1047,3376,3415,725,6},
    {1057,3376,3425,725,6},{1066,3373,3466,724,6},{1080,3367,3491,722,7},
    {1110,3359,3502,713,8},{1155,3341,3524,697,7},{1190,3320,3537,678,7},
    {1230,3289,3540,665,5},{1266,3262,3535,652,4},{1297,3254,3518,644,3},
    {1320,3252,3490,632,4},{1334,3257,3438,621,4}
};
const Jamb archFacing{
    {317,3037,3086,672,-7},{345,3032,3091,671,-8},{364,3031,3104,670,-9},
    {417,3064,3130,666,-9},{510,3103,3173,661,-9},{616,3168,3244,655,-9},
    {690,3233,3320,651,-7},{762,3304,3390,659,-9},{793,3328,3405,663,-8},
    {820,3345,3412,664,-7}
};
BodyPanel quarterTurn(){
    struct Station {double z,x,y,far,tip;};
    Patch rail{"Quarter",{},false};
    for(auto [z,x,y,far,tip]:std::vector<Station>{
        {762,3440,891,3456,894},{780,3441,891,3466,894},
        {830,3456,873,3478,876},{877,3463,852,3486,853},
        {925,3469,833,3489,835},{949,3470,824,3494,825},
        {966,3470,814,3496,816},{986,3469,803,3496,806},
        {1005,3460,790,3492,796},{1034,3449,767,3487,776},
        {1054,3444,760,3484,770},{1063,3432,748,3481,758},
        {1079,3422,739,3472,746},{1093,3409,735,3463,741},
        {1112,3401,729,3458,741}}){
        auto& row=rail.poles.emplace_back();
        for(auto w:Poly{{0.,0.},{.095,.025},{.16,.06},{.34,.61},{.4,.81},{.51,.89},
                        {.6,.97},{.79,.96},{.92,.98},{1.,1.}})
            row.push_back({mix(x,far,w.x),mix(y,tip,w.y),z});
    }
    return {"Quarter jamb facing R",closeSheet(rail,{0.,2.,0.})};
}
BodyPanel threshold(bool back){
    // The sill has its own tread plate on the inboard side. The thin
    // rising web underneath it turns up at the foot of each post.
    Poly heights=back?Poly{{2491,369},{2510,364},{2544,351},{2600,345},
                  {2695,342},{2850,340},{2965,339},{3005,342},{3030,352},{3051,379},{3069,396}}:
                      Poly{{1426,365},{1438,361},{1461,345},{1511,337},
                  {1645,334},{1840,335},{2050,337},{2202,341},{2254,346},
                  {2290,355},{2310,370},{2323,380}};
    Patch s{"Threshold",{},false};
    for(auto [x,z]:heights){
        auto& row=s.poles.emplace_back();
        for(auto w:Poly{{0.,0.},{.08,.5},{.29,1.},{.58,1.},{.72,.53},
                         {.80,.16},{.85,.16},{.94,.72},{1.,.98}})
            row.push_back({x,685.+1.9*w.y-4.25*ease((1468.-x)/28.),mix(307.,z,w.x)});
    }
    return {back?"Rear sill facing R":"Front sill facing R",closeSheet(s,{0.,1.9,0.})};
}

} // namespace
std::vector<BodyPanel> overhead::postTrim(){
    // Wrap the cabin side, top and bottom of the individual A-post.
    // Preserve the narrow bond space on the glass side of the pressing.
    auto rail=[](double offset){
        Patch surface{"A pillar lining R",{},false};
        for(auto& station:posts::frontPost()){
            auto ring=cut(station,0.,false);
            for(int i=-6;i<=6;++i){
                double end=ease((station.x-1840.)/165.);
                double room=i<=0||i>=3?1.:i==1?2.:3.;
                int k=(i+20)%20;
                ring[k]=cut(station,-offset*mix(room,1.,end),false)[k];
            }
            surface.poles.push_back(clampedInterval(ring,-5,4));
        }
        return surface;
    };
    BodyPanel side{"A pillar lining R",closeSheet(rail(1.44),rail(.56))};
    std::vector<BodyPanel> out{side};
    side.name.back()='L';
    for(auto& p:side.faces){
        for(auto& row:p.poles)for(auto& v:row)v=mirrorY(v);
        p.flip=!p.flip;
    }
    out.push_back(side);
    return out;
}
std::vector<BodyPanel> structurePatches(const Skin&){
    std::vector<BodyPanel> panels;
    auto mirrorPair=[&](BodyPanel panel){
        panels.push_back(panel);
        panel.name.back()='L';
        for(auto& face:panel.faces){
            face.flip=!face.flip;
            for(auto& row:face.poles)for(auto& p:row)p=mirrorY(p);
        }
        panels.push_back(std::move(panel));
    };
    mirrorPair(reveal("A pillar facing R",frontReveal));
    mirrorPair(reveal("Roof rail facing R",mainReveal));
    for(auto& plate:roofside::doublers())mirrorPair(std::move(plate));
    mirrorPair(jamb("A jamb facing R",hingeFacing));
    mirrorPair(jamb("B jamb facing R",centreFacing));
    mirrorPair(jamb("C jamb facing R",cFacing));
    mirrorPair(jamb("Arch jamb facing R",archFacing));
    mirrorPair(quarterTurn());
    mirrorPair(threshold(false));
    mirrorPair(threshold(true));
    mirrorPair(sills::outer());
    mirrorPair(sills::inner());
    for(auto& piece:posts::pressings())mirrorPair(std::move(piece));
    for(auto& piece:posts::joints())mirrorPair(std::move(piece));
    mirrorPair(archStep());
    for(auto& piece:posts::headers())panels.push_back(std::move(piece));
    return panels;
}
// Installed behind the removable covers. Each transverse profile, end
// box and longitudinal carrier is a separate hollow section. Shapes come
// from packaging and donor views alone. There is no dimensional evidence
// for the bracket bores, material schedule, crush geometry or welds.
std::vector<BodyPanel> endRails(){
    std::vector<BodyPanel> result;
    auto pair=[&](std::string name,Rail path){
        auto frame=channel(name+" R",path);
        result.push_back(frame);
        frame.name.back()='L';
        for(auto& face:frame.faces){
            face.flip=!face.flip;
            for(auto& row:face.poles)for(auto& q:row)q=mirrorY(q);
        }
        result.push_back(std::move(frame));
    };
    pair("Front side member",{{390,532,479,108,109,90},{414,528,479,108,111,90},
            {451,507,479,106,115,90},{498,465,479,107,119,90},
            {550,455,479,108,121,90},{610,461,480,112,126,90},{814,465,489,110,128,90},
            {923,468,494,106,120,90},{1029,459,480,114,122,90},{1109,446,437,143,117,90},
            {1129,442,421,148,115,90}});
    // Upper strip and the lamp carriers under the removable
    // service cassettes. Their ends remain separate for section inspection.
    for(auto& p:carrier::pressings())result.push_back(std::move(p));
    for(auto& p:housing::stays())result.push_back(std::move(p));
    // The crash-box plates stand outside the closing panel. The side
    // rails remain open inside it. The removable bar has its own section.
    pair("Rear extension box",{{4361,486,426,91,97,90},{4368,486,426,93,94,90},
            {4385,486,425,90,88,90},{4394,486,424,82,79,90},{4401,486,423,85,86,90},
            {4411,486,422,90,89,90},{4432,486,421,91,88,90},{4440,486,421,90,87,90}});
    pair("Rear rail kick-up",{{3078,602,305,83,83,90},{3115,595,309,88,87,90},
            {3154,587,332,86,86,90},{3195,566,381,89,84,90},{3247,511,431,97,88,90},
            {3300,469,455,102,93,90},{3347,460,463,115,104,90},{3364,460,467,115,106,90}});
    pair("Rear side member",{{3369,460,467,114,106,90},{3443,460,480,112,106,90},
            {3572,461,493,111,110,90},{3713,467,496,115,112,90},{3893,479,499,112,109,90},
            {4047,502,488,112,104,90},{4122,501,476,116,109,90},{4211,492,454,115,111,90},
            {4258,489,439,113,112,90},{4312,486,428,112,113,90},{4347,486,426,112,113,90}});
    return result;
}
// Independent front and rear cradles in vehicle coordinates.
std::vector<BodyPanel> cradlePatches(){
    auto parts=frontCarrier();
    for(auto& part:rearCarrier())parts.push_back(std::move(part));
    return parts;
}
void addStructure(Model& model,const Skin& skin){
    scuttle::add(model);
    sills::add(model);
    aperture::add(model);entry::add(model);addHatchFrame(model);cabin::addDeck(model);rear::add(model);impact::add(model);carrier::add(model);
    // Garnish over the C-pillar return, visible through the rear pane.
    // Follow the actual jamb section instead of spanning the glass.
    auto bed=jamb("C jamb facing R",cFacing).faces.front();
    Patch trim{"C pillar garnish",{},false};
    for(int i=0;i<40;i++){
        auto& row=trim.poles.emplace_back();
        for(int j=0;j<19;j++){
            double u=mix(8.8,13.54,greville(i,40));
            double v=mix(.005,3.62,greville(j,19));
            V p=bed.at(u,v);
            p.y+=6.2;
            row.push_back(p);
        }
    }
    model.both("Jambs",trim.name,Seal,sampleBand(closeSheet(trim,V{0.,-2.32,0.}),3,3),
               Print::Skip,"Aperture finish and extent estimated from the side view");
    const auto cause="Estimated aperture support. No structural or mounting data";
    for(auto& part:cradlePatches()){
        bool rear=part.name.starts_with("Rear ");
        model.add("Subframes",part.name,rear?Chrome:Graphite,
                  rear?aft::mesh(part):foreAxle::mesh(part),Print::Skip,
                  rear?"Estimated rear casting sections. No verified mounting positions":
                       foreAxle::datum);
    }
    for(auto& part:endRails()){
        // Shallow features graze the height sections. The extra samples
        // keep the projected outlines close to the underlying splines.
        const double chord=part.name=="Front upper tie bar"?.007:
             part.name.starts_with("Front headlamp bridge ")?.010:
             part.name.starts_with("Front upper rail web ")?.015:.085;
        model.add("End supports",part.name,Graphite,openings::pierce(adaptiveBand(part.faces,chord),part.name),Print::Skip,
             "Inferred hollow package. No mounting geometry, load capacity or crash information");
    }
    roofside::install(model);
    for(auto& carrier:structurePatches(skin)){
        double tolerance=std::max(sills::chord(carrier.name),posts::chord(carrier.name));
        if(roofside::isWall(carrier.name))
            tolerance=.038;
        model.add("Aperture supports",carrier.name,Paint,
                  openings::pierce(tolerance>0.?adaptiveBand(carrier.faces,tolerance):sampleBand(carrier.faces,3,7),carrier.name),Print::Skip,cause);
    }
}
} // namespace p2
