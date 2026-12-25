#include "p2/hinges.hpp"
#include "door_latch.hpp"
#include "p2/linkages.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>

namespace p2::posts {
namespace {
// A cut left bodyside shows the width changing at the two feet,
// a recessed belt, paired hinge holes and a harness hole per doorway.
// The reverse dies, gauges and coordinates are reconstructions.
struct Station {double z,x,width,in,out,rib,angle=0.;};
using Path=std::vector<Station>;
const Path lowerA{
    {321,1351,119,686,764,4},{329,1352,119,686,766,4},
    {363,1352,116,686,775,4},{407,1351,117,686,780,3},
    {421,1351,117,686,780,3},{428,1351,117,686,784,0},
    {435,1351,117,686,784,0},{459,1350,119,686,784,0},
    {479,1349,120,686,784,0},{489,1348,121,686,784,0},
    {493,1348,121,686,780,2},{532,1347,122,686,779,2},
    {603,1344,124,686,779,2},{673,1340,126,686,778,2},
    {741,1338,134,685,777,2},{751,1338,134,685,781,0},
    {757,1338,134,685,781,0},{782,1336,135,684,781,0},
    {803,1333,136,684,781,0},{812,1332,137,683,781,0},
    {818,1331,138,683,776,2},{848,1325,138,681,774,3},
    {907,1318,132,678,767,3},{941,1316,129,674,761,3},
    {957,1324,126,670,756,2},{967,1328,124,669,753,1}
};
const Path middle{
    {330,2407,178,678,774,3},{338,2409,175,678,775,3},
    {353,2408,166,678,779,3},{373,2410,154,679,778,4},
    {392,2413,137,679,776,4},{401,2414,129,679,776,4},
    {405,2414,127,679,780,0},{414,2415,124,679,780,0},
    {437,2417,118,680,780,0},{460,2419,114,680,780,0},
    {467,2420,112,680,780,0},{472,2420,112,680,776,2},
    {505,2423,110,680,774,2},{572,2430,109,681,774,2},
    {647,2439,109,682,773,2},{720,2446,110,680,772,2},
    {770,2451,110,679,769,2},{777,2451,110,679,769,2},
    {781,2452,110,679,773,0},{789,2453,110,679,773,0},
    {812,2455,110,678,773,0},{835,2457,110,678,773,0},
    {843,2458,110,678,773,0},{848,2459,110,677,768,2},
    {883,2462,111,675,766,3},{923,2468,112,673,761,3},
    {971,2478,110,667,751,3},{1026,2490,111,659,732,4},
    {1112,2510,106,637,700,4},{1210,2531,102,609,669,3},
    {1292,2550,105,586,641,3},{1316,2554,112,576,632,3},
    {1334,2558,124,570,623,2},{1347,2561,144,566,617,1},
    {1354,2564,155,564,612,0}
};
const Rail frontUpright{
    {1340,673,970,95,67,0},{1397,653,991,83,61,17},
    {1480,627,1035,70,59,51},{1614,607,1115,68,57,58},
    {1781,587,1228,65,55,57},{1906,568,1310,65,49,62},
    {1984,557,1336,65,49,76},{2029,558,1350,66,51,86},{2040,558,1356,68,52,90}
};
const Rail rearUpright{
    {3124,724,323,110,99,0},{3126,724,347,108,99,0},
    {3132,725,419,104,96,9},{3176,716,518,92,90,24},
    {3252,711,611,88,84,42},{3337,714,695,87,84,45},
    {3412,712,761,106,82,31},{3453,713,844,116,76,16},
    {3479,708,949,132,73,3},{3471,684,1046,148,72,-7},
    {3454,656,1133,165,71,-22},{3404,630,1211,152,68,-29},
    {3357,600,1261,137,65,-9},{3346,593,1293,130,62,0}
};
const Rail upperSide{
    {2041,558,1356,68,52,90},{2081,559,1363,68,52,90},
    {2234,560,1379,66,51,90},{2431,562,1389,64,50,90},
    {2666,562,1392,64,50,90},{2922,563,1388,64,50,90},
    {3096,563,1378,64,52,90},{3223,563,1362,64,54,90},
    {3326,563,1344,65,56,90},{3384,563,1332,65,56,90},{3406,563,1327,64,56,90}
};
const Rail windscreenTie{
    {2041,-526,1344,52,43,0},{2034,-505,1355,52,43,0},{2019,-374,1373,52,43,0},
    {2013,0,1378,52,43,0},{2019,374,1373,52,43,0},{2034,505,1355,52,43,0},{2041,526,1344,52,43,0}
};
const Rail rearTie{
    {3371,-525,1338,61,54,0},{3374,-491,1345,61,54,0},{3387,-331,1368,62,54,0},
    {3398,0,1370,62,54,0},{3387,331,1368,62,54,0},{3374,491,1345,61,54,0},{3371,525,1338,61,54,0}
};
// Each pressing has its own edge returns and thickness, including
// the narrow opposed flanges along both sides. Leave the ends open.
BodyPanel upright(std::string name,const Path& path,bool outer,bool crossCar=false){
    Patch skin{name,{},false},lining=skin;
    const double t=outer?1.46:1.62;
    double d=outer?1.:-1.;
    for(auto [z,x,w,a,b,r,angle]:path){
        V u{std::cos(angle*deg),0.,-std::sin(angle*deg)};
        auto& outside=skin.poles.emplace_back();
        auto& inside=lining.poles.emplace_back();
        double seam=mix(a,b,.46)+d*(t+.34);
        double crown=outer?b:a;
        double hw=w*.5;
        auto side=[&](double step){
            Loop f,g;
            auto p=[&](double h,double y,double dx,double dy){
                auto map=[&](V pt){return crossCar?V{pt.x,pt.z,pt.y}:pt;};
                V q=V{x,y,z}+u*(step*h);
                f.push_back(map(q));
                g.push_back(map(q-u*(t*step*dx)-V{0.,t*d*dy,0.}));
            };
            if(w<=78.){
                // Narrow upper members carry a smaller hem with a
                // shallow roll. Return to a flat crown above the glass.
                double shoulder=outer?r:1.6;
                p(hw,seam,0,1);p(hw-2.,seam,0,1);p(hw-5.,seam,0,1);
                p(hw-6.2,seam+.39*d,.22,.98);
                p(hw-7.1,seam+1.5*d,.96,.4);
                p(hw-7.4,seam+4.*d,1,.12);
                p(hw-7.7,mix(seam,crown,.45),1,.09);
                p(hw-8.1,mix(seam,crown,.66),1,.1);
                p(hw-8.6,crown-4.7*d,1,.09);
                p(hw-9.3,crown-1.6*d,.72,.6);
                p(hw-11.,crown-.26*d,.41,.96);
                p(hw-12.7,crown,0,1);
                p(hw-14.2,crown,0,1);p(hw-15.2,crown,0,1);
                p(hw-17.,crown-.84*d*shoulder,-.16,.99);
                p(hw-19.,crown-d*shoulder,0,1);
                p((hw-19.)*.70,crown-d*shoulder,0,1);
                p((hw-19.)*.35,crown-d*shoulder,0,1);
            }else{
            p(hw,seam,0,1);p(hw-2.7,seam,0,1);p(hw-6.,seam,0,1);
            p(hw-8.,seam+.46*d,.18,.94);p(hw-9.,seam+1.8*d,.88,.42);
            p(hw-9.5,seam+5.*d,1,.13);
            p(hw-9.7,mix(seam,crown,.42),1,.08);
            p(hw-10.2,mix(seam,crown,.68),1,.10);
            p(hw-11.,crown-d*6.,.99,.12);
            p(hw-11.9,crown-d*2.3,.86,.55);
            p(hw-14.5,crown-.27*d,.41,.93);
            p(hw-17.3,crown,0,1);
            double bead=outer?r:4.6;
            p(hw-20.,crown,0,1);
            p(hw-22.,crown-d*bead*.05,0,1);
            p(hw-24.,crown-d*bead*.88,-.39,.93);
            p(hw-26.,crown-d*bead,0,1);
            p((hw-26.)*.73,crown-d*bead,0,1);
            p((hw-26.)*.34,crown-d*bead,0,1);
            }
            if(step>0){std::reverse(f.begin(),f.end());std::reverse(g.begin(),g.end());}
            outside.insert(outside.end(),f.begin(),f.end());
            inside.insert(inside.end(),g.begin(),g.end());
        };
        side(-1.);side(1.);
        if(outer==crossCar){std::reverse(outside.begin(),outside.end());std::reverse(inside.begin(),inside.end());}
    }
    return {name,closeSheet(skin,lining)};
}
BodyPanel formed(std::string title,const Rail& rail,bool outer,bool crossCar=false){
    Path stations;
    for(auto [x,y,z,w,h,tilt]:rail){
        double c=crossCar?z:y;
        stations.push_back({crossCar?y:z,x,w,c-h*.5,c+h*.5,w<=78.?1.25:2.7,tilt});
    }
    return upright(title,stations,outer,crossCar);
}
// Outer lap and inboard return across the joint. Both stop before
// the clip seats on the moulding, with a relief beside the top seam.
BodyPanel sillLap(int index,bool outer){
    constexpr const char* names[]{"A","B","C"};
    const double x0[]{1351.,2407.,3124.},w0[]{44.,73.,39.};
    const double z0[]{320.35,329.35,322.35},out[]{761.,772.,770.8},in[]{687.,682.6,679.};
    const double reach[]{809.,814.2,807.2};
    const auto start=std::string(names[index])+(outer?" post sill gusset R":" post sill return R");
    Patch a{start,{},false},b{start,{},true};
    double h=z0[index],o=out[index],i=in[index],tip=reach[index]+.85;
    for(double f:{-1.,-.979,-.897,-.777,-.712,-.57,-.24,0.,.24,.57,.712,.777,.897,.979,1.}){
        double edge=ease((std::abs(f)-.694)/.274);
        auto& face=a.poles.emplace_back();auto& back=b.poles.emplace_back();
        double span=w0[index],flare=index==1?14.:index==2?6.:8.;
        auto point=[&](double y,double z,double dy,double dz,double heel){
            double x=x0[index]+f*(span+flare*heel);
            double shift=edge*heel;
            V q{x,y+shift*(outer?.8:-.4),z+shift*2.3};
            face.push_back(q);back.push_back(q-V{0.,dy,dz});
        };
        if(outer){
            point(o,h,1.6,0.,0.);
            point(o+.7,h-(h-316.)*.34,1.56,.25,.05);
            point(o+1.5,316.5,1.45,.67,.21);
            point(778.6,309.3,.91,1.32,.31);
            point(792.2,299.4,.96,1.31,.52);
            point(803.1,288.5,1.24,1.04,.72);
            point(tip-1.,283.5,1.47,.71,.9);
            point(tip,277.3,1.6,.19,.98);
            point(tip,272.,1.6,0.,1.);
            point(tip,263.,1.6,0.,1.);
        }else{
            point(i,h,-1.6,0.,0.);
            point(i,h-.26*(h-315.),-1.6,0.,0.);
            point(i,315.,-1.6,0.,0.);
            point(i,312.,-1.6,0.,.02);
            point(688.8,306.,-1.6,0.,.07);
            point(688.8,302.,-1.6,0.,.23);
            point(688.8,293.,-1.6,0.,.46);
            point(688.8,286.,-1.6,0.,.57);
        }
    }
    return {start,closeSheet(a,b)};
}
bool starts(const std::string& p,const std::string& key){return p==key+" R"||p==key+" L";}
}
const Rail& frontPost(){return frontUpright;}
Mount mount(bool rear,bool upper){
    auto& line=rear?links::rearPin:links::frontPin;
    auto pin=line.at(rear?(upper?812.:436.):(upper?782.:458.));
    auto n=normalize(line.slope),u=normalize(cross(V{0.,1.,0.},n)),v=cross(n,u);
    double x=rear?(upper?2467.:2417.5):(upper?1336.:1350.);
    double y=rear?(upper?773.:780.):(upper?781.:784.);
    return {pin,u,v,n,(x-pin.x)/u.x,(y+.98-pin.y)/v.y,rear?(upper?34.:68.):50.};
}
std::vector<BodyPanel> pressings(){
    std::vector<BodyPanel> all{upright("Hinge post R",lowerA,true),upright("Hinge post inner R",lowerA,false),
            upright("B pillar R",middle,true),upright("B pillar inner R",middle,false),
            formed("C pillar R",rearUpright,true),formed("C pillar inner R",rearUpright,false),
            formed("A pillar R",frontUpright,true),formed("A pillar inner R",frontUpright,false),
            formed("Inner roof rail R",upperSide,false),formed("Roof side channel R",upperSide,true)};
    for(int i=0;i<3;i++)for(bool out:{true,false})all.push_back(sillLap(i,out));
    return all;
}
std::vector<BodyPanel> headers(){
    return {formed("Windscreen header",windscreenTie,true,true),
            formed("Windscreen header base",windscreenTie,false,true),
            formed("Rear roof crossmember",rearTie,true,true),
            formed("Rear roof crossmember base",rearTie,false,true)};
}
double chord(const std::string& part){
    if(part.starts_with("Post transition "))return .032;
    if(part.find(" post sill ")!=std::string::npos)return .033;
    for(auto name:{"Hinge post","Hinge post inner","A pillar","A pillar inner","B pillar",
                   "B pillar inner","C pillar","C pillar inner","Inner roof rail","Roof side channel"})
        if(starts(part,name))return .045;
    for(auto name:{"Windscreen header","Windscreen header base","Rear roof crossmember","Rear roof crossmember base"})
        if(part==name)return .045;
    return 0.;
}
// Model a local C-post reinforcement as one solid with the outer
// pressing. Only the presence of a paired mounting land is visible.
// The joint and the two folded edges are inferred, not weld data.
void strikerReturn(const std::string& part,std::vector<openings::Slot>& list){
    if(!starts(part,"C pillar")&&!starts(part,"Wheel arch jamb"))return;
    auto f=catchFrame(true);
    openings::Plane plane(f[3],f[1]);
    plane.u=f[0];
    plane.v=-f[2];
    if(part.ends_with(" L")){
        plane.origin=mirrorY(plane.origin);
        plane.normal=mirrorY(plane.normal);
    }
    if(starts(part,"Wheel arch jamb")){
        // Rising rocker repair panel 32234134 shows the paired striker
        // apertures. Connect the visible land to the arch in this local
        // section only. Shoulder and hidden turn follow the model gap.
        openings::Plane span(plane.origin,f[2]);
        span.u=f[0];
        span.v=plane.normal;
        Poly land{{.55,-23.},{.55,25.},{1.3,28.},{3.5,30.},{25.,41.},
                  {30.,43.8},{33.,44.04},{33.,43.04},{30.3,42.82},{25.42,40.1},
                  {4.,29.1},{2.2,27.4},{1.55,24.88},{1.55,-23.}};
        list.push_back({span,roundCorners(land,.94,4),-44.,44.});
        // Follow the varying depth to the existing sheet. The last
        // millimetre of this turned edge overlaps its receiving wall.
        Poly end{{31.3,-44.},{43.,-44.},{43.4,-24.},{45.,0.},
                 {47.2,24.},{49.5,44.},{31.3,44.}};
        list.push_back({plane,std::move(end),43.,44.});
        return;
    }
    // 1.6 web with turned edges, captured between the saddle and keeper.
    Poly wall{{11.6,-37.}};
    auto bend=[&](double z,double radius,int from,int to){
        int inc=from<to?1:-1;
        for(int i=from;i!=to+inc;i+=inc)
            wall.push_back(P{6.3,z}+polar(radius,i*pi/16.));
    };
    bend(-34.,3.,24,16);
    bend(34.,3.,16,8);
    wall.push_back({11.6,37.});
    wall.push_back({11.6,35.4});
    bend(34.,1.4,8,16);
    bend(-34.,1.4,16,24);
    wall.push_back({11.6,-35.4});
    list.push_back({plane,std::move(wall),-25.05,17.5});
}
void holes(const std::string& part,std::vector<openings::Hole>& list){
    if(starts(part,"C pillar")){
        auto frame=catchFrame(true);
        bool left=part.ends_with(" L");
        for(double h:{-latch::rearHalfPitch,latch::rearHalfPitch}){
            auto c=frame[3]+frame[0]*4.1+frame[2]*h;
            list.push_back({left?mirrorY(c):c,frame[0],4.62,4.,48});
        }
    }
    if(starts(part,"B pillar")){
        auto frame=catchFrame(false);
        bool left=part.ends_with(" L");
        for(double h:{-latch::frontHalfPitch,latch::frontHalfPitch}){
            auto c=frame[3]+frame[0]*10.+frame[1]*latch::frontScrewY+frame[2]*h;
            list.push_back({left?mirrorY(c):c,left?mirrorY(frame[0]):frame[0],4.62,7.,48});
        }
    }
    if(starts(part,"Front door inner pressing")||starts(part,"Rear door inner pressing")){
        for(bool upper:{false,true}){
            auto basis=mount(part.starts_with("Rear"),upper);
            for(int d:{-1,1}){
                auto p=basis.pin+basis.u*24.5-basis.v*21.+basis.n*(leafHalfPitch*d);
                bool left=part.ends_with(" L");
                list.push_back({left?mirrorY(p):p,left?mirrorY(basis.u):basis.u,5.2,9.,56});
            }
        }
    }
    if(!starts(part,"Hinge post"))return;
    bool left=part.ends_with(" L");
    for(bool upper:{false,true}){
        auto basis=mount(false,upper);
        for(int d:{-1,1}){
            V c=basis.centre(.5*d*basis.pitch);
            list.push_back({left?mirrorY(c):c,left?mirrorY(basis.v):basis.v,6.7,14.,56});
        }
    }
    list.push_back({{1315.,left?-778.:778.,620.},{0.,1.,0.},14.3,18.,64});
}
void slots(const std::string& part,std::vector<openings::Slot>& list){
    if(starts(part,"Wheel arch jamb")){
        // Rectangular openings ahead of circular seats on a stripped
        // return. Width and height are conditional on the pitch.
        auto f=catchFrame(true);
        for(double h:{-latch::rearHalfPitch,latch::rearHalfPitch}){
            auto p=f[3]+f[2]*h;
            openings::Plane plane(part.ends_with(" L")?mirrorY(p):p,f[0]);
            list.push_back({plane,rect(-6.,-7.,6.,7.,1.6,5),-1.,3.});
        }
        return;
    }
    if(!starts(part,"Hinge post")&&!starts(part,"B pillar"))return;
    bool rear=starts(part,"B pillar"),left=part.ends_with(" L");
    // A stepped socket under the round aperture of the front door.
    // A second, nearly rectangular one below the upper rear hinge.
    auto tool=[&](V centre,V axis,const Poly& path){
        openings::Plane frame(left?mirrorY(centre):centre,left?mirrorY(axis):axis);
        list.push_back({frame,path,-16.,16.});
    };
    if(rear){
        for(bool upper:{false,true}){
            auto basis=mount(true,upper);
            for(int d:{-1,1})tool(basis.centre(.5*d*basis.pitch),basis.v,rect(-6.6,-6.6,6.6,6.6,1.3,4));
        }
        tool({2453.,771.,681.},{0.,1.,0.},rect(-14.,-24.,14.,24.,4.6,7));
    }else{
        tool({1360.,777.,549.},{0.,1.,0.},roundCorners({{-10.,-29.},{10.,-29.},{10.,-20.},
             {13.,-20.},{13.,-3.},{11.,-3.},{11.,17.},{8.,17.},{8.,29.},{-8.,29.},
             {-8.,17.},{-11.,17.},{-11.,-3.},{-13.,-3.},{-13.,-20.},{-10.,-20.}},1.4,4));
    }
}
} // namespace p2::posts
