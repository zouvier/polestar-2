#include "p2/model.hpp"
#include <algorithm>
#include <stdexcept>

namespace p2 {
namespace {
// Design poles in mm, NOT measurements. The MY24 technical drawing p.29
// and the Performance elevation on fleet p.57 set the profiles. Sections
// between the orthogonal projections are estimates. See docs/SOURCES.md.
struct Station {
    double x, crown, rail, half, floor, skirt, rub, swage, door;
};
// X is at the centreline. The longitudinal parameter bends around the ends.
// Rail = outer shoulder. Rub = top of lower cladding. Door controls concavity.
constexpr Station stations[] = {
  {  26,  752,780,857,242,253,331,476,0},
  {  37,  766,794,864,229,245,327,476,0},
  {  91,  804,813,880,205,233,321,476,0},
  { 193,  855,838,900,177,223,317,476,0},
  { 345,  916,864,913,151,218,313,476,0},
  { 500,  954,881,921,146,211,310,475,0},
  { 675,  976,897,921,146,205,307,473,0},
  { 860, 1003,908,922,146,201,308,470,0},
  {1030, 1028,919,921,146,199,310,465,0},
  {1110, 1034,928,919,146,199,311,462,0},
  {1172, 1017,936,913,147,197,315,458,0},
  {1224, 1035,941,906,148,195,316,455,.18},
  {1360, 1121,948,899,149,191,317,450,.64},
  {1540, 1227,954,899,150,189,319,456,1},
  {1750, 1343,961,900,151,187,320,466,1},
  {1900, 1403,967,901,152,186,322,470,1},
  {2050, 1437,971,903,153,186,323,474,1},
  {2250, 1453,978,904,154,186,324,480,1},
  {2420, 1460,984,905,155,186,325,484,1},
  {2650, 1463,992,905,156,187,328,493,1},
  {2850, 1462,999,904,157,188,334,500,1},
  {3000, 1459,1004,902,158,189,338,504,1},
  {3150, 1451,1010,901,159,191,337,501,.98},
  {3280, 1438,1015,902,160,193,330,483,.88},
  {3420, 1420,1020,912,161,196,302,435,.51},
  {3550, 1383,1025,920,161,199,286,408,.07},
  {3650, 1347,1028,922,161,202,284,406,0},
  {3770, 1308,1031,924,161,212,287,416,0},
  {3940, 1246,1035,924,180,233,307,440,0},
  {4100, 1189,1038,921,230,264,339,465,0},
  {4250, 1138,1041,862,282,298,374,491,0},
  {4350, 1117,1045,837,320,323,397,509,0},
  {4440, 1100,1047,816,349,350,419,523,0},
  {4502, 1098,1050,810,364,369,434,535,0},
  {4525, 1100,1051,809,369,376,441,540,0},
  {4531, 1102,1053,809,370,379,446,545,0}
};
// Half-width distribution at the bonnet, greenhouse and tail.
constexpr double crossT[]={0,.204,.425,.567,.638,.67,.698,.721,.749,.782,.831,.890,.922,.948,.968,.988,1};
constexpr double sweep[]={0,.002,.024,.058,.091,.113,.137,.161,.192,.238,.330,.485,.615,.736,.820,.936,1};
constexpr int W=std::size(crossT);
constexpr int H=18;
constexpr double topDelta[]={0,0,-3,-8,-14,-20,-26,-35,-53,-101,-214,-334,-391,-410,-416,-422,-449};
constexpr double bonnet[]={0,0,.035,.109,.155,.177,.194,.204,.230,.284,.365,.47,.55,.62,.70,.85,1};
constexpr double sillX[]={0,0,0,.01,.06,.19,.36,.56,.7,.81,.89,.925,.944,.96,.97,.982,.995,1};
constexpr double noseX[]={6,4,0,0,25,34,18,2,0,0,0,2,17,31,31,28,26,26};
constexpr double rearX[]={4568,4570,4574,4584,4578,4544,4541,4560,4598,4606,4606,4606,4605,4534,4528,4536,4535,4531};
constexpr double noseZ[]={242,248,257,268,289,322,348,374,408,443,495,529,557,585,653,716,745,752};
constexpr double rearZ[]={370,380,400,434,477,526,559,593,625,658,685,705,719,752,828,942,1035,1102};
constexpr double noseY[]={.93,.94,.95,.96,.963,.967,.970,.973,.979,.984,.988,.991,.994,.998,1,1,1,1};
constexpr double rearY[]={.918,.93,.96,.977,.99,1,1,1,1,1,1,1,1,.99,.985,.98,.99,1};

// Roll the shoulder inward below the rising rear belt trim. Reference
// profiles are only relative to the front door on three other cars.
double shoulder(double x){return ease((x-2290.)/1040.)*ease((3565.-x)/404.);}
double shoulderTip(double x){return ease((x-3090.)/381.)*ease((3565.-x)/404.);}
std::vector<V> topRow(const Station& s) {
    std::vector<V> row;
    double h=s.crown-s.rail;
    double cab=ease((s.x-1120)/650)*ease((4460-s.x)/680);
    double frontSweep=293*std::exp(-(s.x-26)/470);
    double rearSweep=254*std::exp((s.x-4531)/390);
    double sw=frontSweep-rearSweep;
    double railW=s.half-46-14*cab;
    for(int j=0;j<W;++j){
        double t=crossT[j];
        double f=sweep[j];
        double x=s.x+sw*f+frontSweep*.69*f*sqr(1-f);
        // A windscreen that wraps into the A pillars, with less rake at
        // the backlight. Keep X monotonically increasing along each strip.
        double corner=t*t*t;
        x+=corner*(174*std::exp(-sqr((s.x-1410)/505))-78*std::exp(-sqr((s.x-3920)/440)));
        double edge=s.rail;
        double hood=s.crown-h*bonnet[j];
        // Two facet lines share the centre of the hood at the nose
        // and turn outward towards the cowl. Keep the lamp and rail
        // edge stations fixed at the ends of the net.
        if(j>1&&j<12&&s.x<1350.){
            double lift=ease((s.x-65.)/165.)*ease((1298.-s.x)/189.);
            double bend=-.099+.072*clamp((s.x-135.)/775.)+.172*ease((s.x-837.)/375.);
            double w=j<=7?(t-crossT[1])/(crossT[7]-crossT[1]):
                             (crossT[12]-t)/(crossT[12]-crossT[7]);
            t+=bend*lift*w;
            constexpr double crease[]={0,-.4,-1.1,.8,9.8,13.8,8.,1.9,-3.,-4.5};
            hood+=lift*crease[j-2];
        }
        double roof=s.crown+topDelta[j]*(h/449.);
        // Extra tuck at the windscreen sides and rear quarter.
        double z=mix(hood,roof,cab);
        if(j==W-1)z=edge;
        if(j==0)x=s.x;
        const double taper=ease((j-11.)/5.);
        double section=shoulder(x)*taper,tip=shoulderTip(x)*taper;
        row.emplace_back(x,t*railW-8.4*section-11.*tip,z-27.*section-8.*tip);
    }
    return row;
}
double smoothDoor(double x){return ease((x-970.)/365.)*ease((3680.-x)/465.);}
std::vector<V> flank(const Station& s,V corner) {
    double k=s.door, w=s.half, b=s.skirt, r=s.rub, l=s.swage, e=s.rail;
    // Sharpen the return at the front of the lower door scallop. The
    // stylised elevation shows the crease rising toward the rear wheel.
    double scallop=smoothDoor(s.x);
    l+=scallop*(86.+18.*ease((s.x-1700.)/1200.));
    double midX=corner.x, off=midX-s.x;
    double xs=off>0 ? off*1.06:off*.86;
    double zs[H]={b,b+3,b+15,b+43,r-14,r-4,r+1,r+16,mix(r,l,.53),l-15,l-2,l+4,
                   mix(l,e,.43),e-89,e-48,e-29,e-11,e};
    double ys[H]={w-88,w-69,w-42,w-31,w-26,w-24,w-23,w-25,w-22-14*k,
                  w-19-27*k,w-17-15*k,w-15-7*k,w-6-3*k,w,w-2,w-7,corner.y+24,corner.y};
    double reveal=s.x<=1360?0.:s.x<2750?1.:1.-ease((s.x-2750.)/568.);
    double aim=0;
    if(s.x==1110)aim=1250;
    if(s.x==1172)aim=1305;
    if(s.x==1224)aim=1345;
    if(s.x==1360)aim=1375;
    if(s.x==1540)aim=1410;
    if(s.x==1750)aim=1530;
    ys[7]+=k*1.7-reveal*2.7;
    ys[8]+=14.*k-18.*reveal;
    ys[9]+=27.*k-35.*reveal;
    ys[10]+=15.*(k-reveal);
    ys[11]+=7.*(k-reveal);
    // The pre-test left-side profiles in NHTSA 14215, 14216 and
    // 15802 independently show the lower return standing proud of the
    // waist at the B pillar. Use their shape to guide the lateral poles.
    // None of those vehicles supplies an absolute MY24 mounting datum.
    double belly=ease((s.x-1065.)/930.)*ease((3420.-s.x)/650.);
    double flank=ease((s.x-1060.)/443.)*ease((3425.-s.x)/344.);
    const double grow[H]={0.,4.,8.,12.,18.,22.,24.,26.,23.,18.,11.,7.,5.,4.5,3.5,1.5,0.,0.};
    const double form[H]={0.,0.,0.,2.,3.,4.,6.,7.,8.,7.,6.,5.,3.,0.,0.,0.,0.,0.};
    for(int i=0;i<H;i++)ys[i]+=flank*grow[i]+belly*form[i];
    std::vector<V> out;
    for(int i=0;i<H;i++) {
        double x=s.x+mix(xs,off,sillX[i]);
        if(aim>0.)x=mix(x,aim,ease((i-5.)/2.)*ease((13.-i)/2.));
        // Blend the sill into the moulded front and rear valences.
        double tuck=(1-k)*((s.x<880)?-9:7);
        x+=tuck*std::sin(sillX[i]*pi);
        double drop=e-corner.z;
        out.emplace_back(x,ys[i]-6.*shoulder(x)*ease((i-12.)/3.)*ease((16.-i)),
                         zs[i]-drop*ease((i-11.)/4.));
    }
    out.back()=corner;
    return out;
}
std::vector<V> floorRow(const Station& s,V side){
    std::vector<V> row;
    for(int i=0;i<W;i++){
        double t=crossT[i];
        double fall=ease((t-.78)/.22);
        row.emplace_back(mix(s.x,side.x,sweep[i]),side.y*t,mix(s.floor,side.z,fall));
    }
    row.back()=side;
    return row;
}
Patch endCap(std::string name,const std::vector<V>& lower,const std::vector<V>& upper,
             const std::vector<V>& edge,bool front) {
    Patch p{name,{},front};
    for(int i=0;i<W;++i){
        std::vector<V> col;
        double t=crossT[i],f=sweep[i];
        for(int j=0;j<H;++j){
            double x=front?noseX[j]:rearX[j],z=front?noseZ[j]:rearZ[j];
            double y=t*upper.back().y*(front?noseY[j]:rearY[j]);
            double rise=ease((t-.65)/.35);
            // The front arches sweep rearward, the tail has a broad, almost
            // planar centre. Blend the armature into the corner rail.
            x=mix(x,edge[j].x,front?f+.91*f*(1-f):f);
            y=mix(y,t*edge[j].y,rise);
            z=mix(z,edge[j].z,.27*t*t+.73*rise);
            if(!front && j>=7 && j<=12) x-=std::sin(pi*t)*f*18;
            if(i==W-1)col.push_back(edge[j]);
            else if(j==0)col.push_back(lower[i]);
            else if(j==H-1)col.push_back(upper[i]);
            else col.emplace_back(x,y,z);
        }
        p.poles.push_back(col);
    }
    return p;
}
} // namespace
std::vector<Patch> makePatches(){
    Patch top{"Upper",{},false}, side{"Flank",{},true}, bottom{"Floor",{},true};
    for(auto s:stations){
        auto upper=topRow(s);
        auto lateral=flank(s,upper.back());
        auto floor=floorRow(s,lateral.front());
        top.poles.push_back(upper);side.poles.push_back(lateral);bottom.poles.push_back(floor);
    }
    Patch front=endCap("Nose",bottom.poles.front(),top.poles.front(),side.poles.front(),true);
    Patch tail=endCap("Tail",bottom.poles.back(),top.poles.back(),side.poles.back(),false);
    std::vector<Patch> out;
    for(Patch p:{top,side,bottom,front,tail}){
        out.push_back(p);out.back().name+=" R";
        for(auto& row:p.poles)for(auto& v:row)v=mirrorY(v);
        p.name+=" L";p.flip=!p.flip;out.push_back(p);
    }
    return out;
}
Skin buildSkin(int subdiv){
    if(subdiv!=0&&(subdiv<2||subdiv>12))throw std::invalid_argument("Sampling must be between 2 and 12 per knot interval");
    Skin result;
    result.patches=makePatches();
    // The ten patches share three families of knot lines. Choose a common
    // grid per family so that no T-junctions are introduced at patch seams.
    // For the design STL, increase density where a span bows or is long.
    // Midpoint estimates guide tessellation. They are not error bounds.
    enum Family {Longitudinal,Transverse,Height};
    auto kinds=[](size_t panel){
        if(panel<6)return std::pair{Longitudinal,panel/2==1?Height:Transverse};
        return std::pair{Transverse,Height};
    };
    std::array<std::vector<int>,3> counts;
    for(size_t k=0;k<result.patches.size();k++){
        auto& p=result.patches[k];
        auto [fu,fv]=kinds(k);
        auto sample=[&](bool u,Family family,int spans,int other){
            auto& steps=counts[family];
            steps.resize(spans,subdiv?subdiv:7);
            if(subdiv)return;
            for(int i=0;i<spans;i++)for(int j=0;j<=other*2;j++){
                auto at=[&](double t){return u?p.at(i+t,j*.5):p.at(j*.5,i+t);};
                V a=at(0),b=at(.5),c=at(1);
                double arc=length(c-a);
                double sag=length(cross(c-a,b-a))/std::max(arc,1.e-12);
                int n=int(std::ceil(std::max(arc/12.,std::sqrt(sag/.012))));
                steps[i]=std::max(steps[i],std::min(n,32));
            }
        };
        sample(true,fu,p.spansU(),p.spansV());
        sample(false,fv,p.spansV(),p.spansU());
    }
    std::array<std::vector<double>,3> grid;
    for(size_t i=0;i<3;i++){
        for(size_t k=0;k<counts[i].size();k++)
            for(int j=0;j<counts[i][k];j++)
                grid[i].push_back(subdiv?(k*subdiv+j)/double(subdiv):k+double(j)/counts[i][k]);
        grid[i].push_back(double(counts[i].size()));
    }
    Net mesh;
    for(size_t k=0;k<result.patches.size();k++){
        auto& p=result.patches[k];
        auto [fu,fv]=kinds(k);
        std::vector<V> prev;
        for(double u:grid[fu]){
            std::vector<V> cur;
            for(double v:grid[fv]){
                size_t j=cur.size();
                cur.push_back(p.at(u,v));
                if(!prev.empty()&&j)mesh.quad(prev[j-1],cur[j-1],cur[j],prev[j],p.flip);
            }
            prev=std::move(cur);
        }
    }
    result.raw=mesh.solid("Primary body patches");
    std::vector<Solid> cutters;
    for(double x:{Car::front,Car::rear}) {
        double r=Car::opening(x);
        // Inner liners are unknown. The pockets stop at |Y|=570 and are
        // open to the floor, giving the wheel its own independent solid.
        for(int side:{-1,1}){
            double a=side>0?570:-1170;
            auto cap=cylinderY(r,a,a+600,x,Car::centerZ,subdiv?192:640);
            auto leg=box({x,a+300,Car::centerZ-265},{2*r,600,530});
            cutters.push_back(cap+leg);
        }
    }
    result.cut=checked(result.raw-unite(cutters),"Wheel openings");
    return result;
}
Solid referenceEnvelope(){
    auto s=buildSkin(0).cut.WithPrecision(2e-7).RemoveDegenerates();
    if(s.Genus()!=0||s.Decompose().size()!=1)throw std::runtime_error("Unexpected reference envelope topology");
    return checked(s,"High-resolution envelope");
}
} // namespace p2
