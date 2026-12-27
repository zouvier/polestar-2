#include "rear_valance.hpp"
#include "p2/closures.hpp"
#include "front_sections.hpp"
#include "chin_corner.hpp"
#include "p2/openings.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2 {
namespace {
// Roughly equal arc-length stations along the lower painted bumper edge.
// They come from the cut bumper surfaces, so the dark valances can come
// away in one piece. Their lower returns are inferred from photographs.
const Poly frontRun{
    {19.83,0},{20.25,44.07},{21.01,88.13},{22.19,132.18},{23.88,176.21},
    {26.21,220.22},{29.32,264.17},{33.34,308.06},{38.34,351.84},
    {44.73,395.44},{53.37,438.64},{65.28,481.05},{82.02,521.78},
    {103.08,560.48},{126.3,597.92},{153.13,632.85},{182.83,665.4},
    {214.41,696.12},{247.56,725.15},{282.2,752.38},{314.72,782.02},
    {322.8,793.6},{330.4,805.5},{338.6,818.1},{344.8,826.5},
    {351.1,833.5},{357.9,839.7},{365.1,844.8},{372.9,849.5},
    {381.7,853.5},{391.4,857.4},{402.1,861.1},{415.5,865.2},
    {433.5,870.1},{453.16,874.5}
};
// Plan at the inner edge of the undertray lap. The visible cheek
// tightens more than the hidden return can follow along its normals.
// Stations start at x=314.72 on frontRun. Preserve the tray screw land
// and fan the return out through the bend into the wheel opening.
const Poly toe{
    {351.44,751.19},{358.7,763.2},{364.6,773.4},{368.8,781.2},
    {371.4,786.6},{373.6,790.4},{375.5,794.2},{377.8,798.},
    {381.,802.1},{386.,806.9},{393.2,811.5},{403.2,815.5},
    {416.5,819.9},{434.,825.},{453.16,829.5}
};
const Poly rearRun{
    {4575.82,0},{4575.53,50.14},{4575,100.27},{4574.15,150.4},
    {4572.9,200.53},{4571.11,250.63},{4568.69,300.71},{4565.51,350.75},
    {4561.05,400.69},{4554.32,450.36},{4543.46,499.28},{4527.53,546.81},
    {4506.94,592.48},{4480.23,634.86},{4448.52,673.67},{4411.14,706.96},
    {4369.99,735.61},{4326.8,760.98},{4281.15,781.47},{4232.88,794.98},
    {4184.5,808.06},{4136.95,823.95},{4090.05,841.68},{4043.72,860.83},{3996.76,878.38}
};
struct Step {
    double rise, out, atWheel, wheelOut;
};
using Steps=std::vector<Step>;
// Cross sections run down the visible surface and turn into the car on
// the bottom flange. The inside follows the fold rather than extending
// to a plane through the car.
const Steps chin{
    {282,-1.5,282,-2.},{280,1.,280,0.},{276.5,3.,277.5,1.},
    {269,4.,275,.1},{251,8.,266,.4},{246,12.,256,.5},
    {244,15.,250,.9},{239,17.,246,1.3},{236.5,17.2,244,1.5},
    {235,16.,242,1.1},{234,12.,236,.1},{229,5.,216,-3.},
    {221,-13.,191,-10.},{217,-29.,181,-15.},
    {216,-37.,180,-23.},{216,-55.,180,-45.}
};
const Steps apron{
    {406.,4.,376.,2.4},{398.,5.,370.,1.9},{386.,5.8,360.,1.45},
    {362.,6.6,338.,.95},{354.,6.7,318.,.4},{349.,6.4,306.,0.},
    {347.,5.9,300.,-.5},{345.,2.5,297.,-1.15},{343.,.2,294.,-1.4},
    {341.,0.,290.,-1.7},{332.,-.5,280.,-1.9},{317.,-.9,262.,-2.5},
    {306.,-1.1,249.,-3.},{301.,-1.6,246.,-3.5},{298.,-4.,238.,-6.},
    {296.,-11.,229.,-10.},{295.,-27.,222.,-20.},{295.,-42.,220.,-30.},
    {295.,-57.,220.,-47.}
};
// Turn both tips into the wheelhouse. The outer and reverse skins
// change direction as a pair. Keep the first screw in its original
// liner trough and carry the old 2.9 mm capture land on this part.
void lipEnd(Patch& wall,Patch& back){
    struct End {double x,y,top,dx,dy,base;};
    constexpr End end[]{
        {409.,875.4,318.65,0.,-3.8,409.},
        {415.,877.4,323.45,0.,-3.8,415.},
        {419.,880.,326.5,0.,-3.8,418.75},
        {421.5,883.8,328.2,0.,-3.8,421.5},
        {423.5,886.7,331.5,0.,-3.8,424.},
        {425.5,887.6,337.9,0.,-3.8,426.25},
        {429.,888.4,339.4,0.,-3.8,429.5},
        {433.,889.,339.4,0.,-3.8,433.5},
        {445.,891.,339.4,0.,-3.8,438.},
        {452.,891.7,339.4,0.,-3.8,442.},
        {456.2,892.,339.4,-1.25,-3.8,445.},
        {459.85,890.,339.4,-2.9,-2.2,447.5},
        {459.85,886.,339.4,-2.9,0.,449.5},
        {459.85,870.,339.4,-2.9,0.,451.},
        {459.85,854.,339.4,-2.9,0.,452.},
        {459.85,849.,339.4,-2.9,0.,453.16}};
    // Each end key also specifies a longitudinal station on the old
    // underside. Interpolate that rail separately from the return.
    auto ends=[&](Patch& field,bool inside){
        auto& rows=field.poles;
        Bands tip(rows.end()-4,rows.end());
        rows.erase(rows.end()-3,rows.end());
        rows.erase(rows.begin(),rows.begin()+3);
        for(auto a:end){
            size_t i=a.base<=tip[1].back().x?0:a.base<=tip[2].back().x?1:2;
            auto& lo=tip[i];auto& hi=tip[i+1];
            double u=(a.base-lo.back().x)/(hi.back().x-lo.back().x);
            Loop row;
            for(int j=0;j<16;++j){
                V v=lo[j]+(hi[j]-lo[j])*u;
                if(j<12){
                    constexpr double t[]{1.,.979,.935,.816,.521,.315,.21,.139,.105,.074,.012,-.2};
                    double z=mix(236.,a.top,t[j]);
                    double sweep=ease((a.y-854.)/27.);
                    double y=a.y+mix(.046*(z-345.),.085*(z-a.top+4.)-
                            1.42*ease((2.-j)/2.)+1.45*ease((j-5.)/2.),sweep);
                    V to{a.x,y,z};
                    if(inside)to+=V{a.dx,a.dy,0.};
                    double blend=ease((12.-j)/2.3);
                    v+=(to-v)*blend;
                }
                row.push_back(v);
            }
            rows.push_back(row);
            for(auto& v:row)v.y=-v.y;
            rows.insert(rows.begin(),std::move(row));
        }
    };
    ends(wall,false);
    ends(back,true);
}
// A diagonal fold dies into the top of a narrow horizontal return.
// Preserve the centre section, its snaps and the lower screw shelf.
void cheekFold(Loop& outer,Loop& inner,P p,P normal){
    if(p.x<=216.||p.x>403.)return;
    // Outboard offset from the plan of the lower lap at the turned
    // paint edge. No inferred clearance is a tooling dimension.
    static const Poly shoulder{{214.,0.},{247.,.65},{282.,1.7},{315.,3.4},
        {323.,3.},{331.,2.9},{339.,4.4},{345.,6.3},{351.,7.6},
        {358.,8.1},{366.,9.3},{375.,10.8},{391.,12.2},{403.,12.1}};
    auto hi=std::lower_bound(shoulder.begin(),shoulder.end(),p.x,[](P s,double x){return s.x<x;});
    double depth=mix(hi[-1].y,hi->y,(p.x-hi[-1].x)/(hi->x-hi[-1].x));
    const V z{0.,0.,1.},n{-normal.x,-normal.y,0.};
    // Register on the upper shoulder. The resulting height is set
    // separately by the local V profile.
    V at=outer.front();
    at+=(V{p.x,p.y,0.}-n*(depth-1.084)-at)*ease((p.x-217.)/80.);
    double station=clamp((p.x-322.)/64.);
    double h=nose::paintBreak(p.x)-2.9;
    double zc=mix(h-8.5,258.,station);
    double step=2.9*ease((389.-p.x)/39.);
    double up=1.55-.06*(h-zc);
    double t=1.-station;
    double heel=mix(-2.25,6.9,ease((395.-p.x)/84.));
    double toe=ease((386.-p.x)/28.);
    double blade=ease((303.-p.x)/63.);
    struct Pair {double rise,delta,back;};
    Pair path[]{
        {h,0,0},{mix(h-2.,zc,.15),1.25-.03*(h-zc),.1},
        {zc,up-blade,1.75*toe},{zc-5.,up-step,2.2*toe},
        {251.+32.*t,up-.985*step,0.},{249.+21.*t,up-.83*step,-1.5*toe},
        {247.5+10.5*t,up-.48*step,-2.7*toe},{245.3+4.7*t,heel-.9,-1.7*toe},
        {243.4+3.6*t,heel,-.5*toe},{240.+1.75*t,heel-.8,0.},{237.,.56*heel,0.}};
    for(size_t j=0;j<11;++j){
        auto e=path[j];
        auto v=at-n*e.delta;
        v.z=e.rise;
        double gain=j<2?1.:ease((p.x-209.)/49.);
        outer[j]+=(v-outer[j])*gain;
        inner[j]+=(v+n*3.8+z*e.back-inner[j])*gain;
    }
}
// Return along the paint hem, offset to clear the inward roll. The
// other three edge walls have a straight section on matching spans.
void lipLand(Patch& wall,Patch& back){
    for(size_t i=0;i<wall.poles.size();++i){
        const auto& outer=wall.poles[i];
        auto& inner=back.poles[i];
        V p=outer[0];
        double f=ease((p.x-209.)/36.)*ease((429.-p.x)/6.);
        if(f==0.)continue;
        inner[0].z-=3.2*f;
        inner[1].z-=2.22*f;
    }
}
void lapEdges(std::vector<Patch>& faces){
    // closeSheet lists the outer and inner walls first and the upper
    // cut next. Use Greville points on the three straight sides so the
    // increase in V spans preserves the original ruled geometry.
    if(faces.size()!=6)throw std::logic_error("Unexpected lower lip edge set");
    constexpr int last=10;
    for(size_t k=2;k<6;++k)for(auto& row:faces[k].poles){
        V p=row.front(),q=row.back();
        double f=(k==2)?ease((p.x-246.)/37.)*ease((422.-p.x)/10.):0.;
        V n=f==0.?V{0.,0.,0.}:normalize(V{q.x-p.x,q.y-p.y,0.}),z{0.,0.,1.};
        double lift=.55+5.45*ease((p.x-235.)/50.)*ease((419.-p.x)/5.);
        double dx=1.3*ease((p.x-400.)/12.);
        V end{dx,0.,0.};
        V path[]{p,p+n*.45,p+n*3.1,p+n*15.7,p+n*16.2+z*.35,
                 p+n*16.2+z*lift,p+n*19.5+z*lift+end,p+n*19.5-z*3.+end,
                 p+n*18.-z*3.2+end,p+n*5.8-z*3.2,q};
        row.clear();
        for(int j=0;j<=last;++j){
            V v=p+(q-p)*greville(j,last+1);
            row.push_back(j==last?q:v+(path[j]-v)*f);
        }
    }
}
BodyPanel fascia(bool front) {
    const auto& half=front?frontRun:rearRun;
    const auto& section=front?chin:apron;
    if(front && (section.size()!=16 || half.size()<5))
        throw std::logic_error("Unexpected lower lip control net");
    std::string name=front?"Lower front lip":"Lower rear valance";
    Patch outer{name,{},false},inner{name+" inside",{},false};
    Poly plan;
    for(size_t i=half.size()-1;i>0;--i)plan.emplace_back(half[i].x,-half[i].y);
    plan.insert(plan.end(),half.begin(),half.end());
    for(size_t i=0;i<plan.size();i++){
        P p=plan[i];
        P tang=normalize(plan[std::min(i+1,plan.size()-1)]-plan[i?i-1:0]);
        P normal=P{tang.y,-tang.x}*(front?-1.:1.);
        // At each arch the section is cut almost parallel to the local
        // wheel face. Reduce the fore-aft sweep of this short end flange.
        double straight=ease((std::abs(p.y)-811.)/56.);
        normal.x*=1.-straight;
        normal=normalize(normal);
        double heel=ease(front?(p.x-70.)/382.:(4470.-p.x)/478.);
        auto& outside=outer.poles.emplace_back();
        auto& inside=inner.poles.emplace_back();
        for(size_t j=0;j<section.size();j++){
            auto q=section[j];
            double z=mix(q.rise,q.atWheel,heel);
            double d=mix(q.out,q.wheelOut,heel);
            double t=double(j);
            double skirt=front?ease((t-12.)/2.):ease((t-11.75)/3.5);
            if(front){
                // A concave cheek breaks against a narrow diagonal
                // return before the wheel, with a folded leading edge.
                double level=ease((t-.58)/1.72)*ease((7.25-t)/1.8);
                double crease=340.+.84*(279.-z);
                double cheek=ease((p.x-84.)/57.)*ease((crease-p.x+5.)/15.);
                // Let the rolled lip carry forward through the cheek.
                // The centre eyes and the underside lap retain their depth.
                double crest=ease((t-.58)/1.72)*ease((7.-t)/2.7);
                d+=mix(-6.1*level,4.4*crest,cheek)*ease((390.-p.x)/37.);
                d+=2.8*ease((p.x-204.)/180.)*ease((447.-p.x)/56.)*ease((t-4.)/3.)*ease((11.-t)/3.);
            }else{
                // The shallow channel carries all four rear transducers.
                // It feathers into a diagonal recess behind each arch.
                double shoulder=ease((p.x-4132.+1.14*(z-318.))/93.)*ease((4530.-p.x)/102.);
                d-=8.4*shoulder*ease((t-.3)/2.6)*ease((7.5-t)/2.);
                d-=25.*ease((t-16.)/2.)*ease((p.x-4435.)/90.);
                double fold=ease((4535.-p.x)/53.);
                z+=fold*ease((t-8.)/8.)*10.;
                // Form the sensor belt above the unchanged underside,
                // fading the draw into the wheelhouse and its keepers.
                // The North American licence carrier sits down in the
                // recess. End the central shelf below its bottom screws.
                double gain=ease((p.x-4000.)/163.);
                double rise=mix(valance::cornerRise,valance::beltRise,ease(t/4.));
                z+=gain*rise*ease((15.5-t)/6.5);
            }
            if(front)z+=nose::lipRise*ease((383.-p.x)/64.)*ease((10.8-t)/5.8);
            P outsideXY=p+normal*d;
            if(front&&p.x>300.){
                if(t<2.)z-=1.75*ease((p.x-292.)/26.)*ease((364.-p.x)/26.)*ease((2.-t)/2.);
                if(j>11){
                    auto station=i<half.size()-1?i:plan.size()-1-i;
                    P land=toe.at(toe.size()-1-station);
                    land.y=std::copysign(land.y,p.y);
                    double breadth=std::abs(section.back().out*(1.-heel)+section.back().wheelOut*heel);
                    outsideXY=p+(land-p)*(-d/breadth);
                    z-=1.28*ease((p.x-313.)/18.)*ease((388.-p.x)/38.)*ease((t-11.)/2.);
                }
            }
            if(front)z-=nose::returnDrop(outsideXY.x)*ease((t-9.)/4.5);
            V point{outsideXY.x,outsideXY.y,z};
            if(!front){
                point.x+=valance::draw(point.y)*ease((15.7-t)/6.6);
                double shelf=ease((307.-std::abs(p.y))/141.)*ease((13.5-t)/10.);
                point.x=mix(point.x,4542.53+15.67*ease(t/6.),shelf);
            }
            outside.push_back(point);
            double thick=3.8-2.9*skirt;
            inside.push_back(point+V{-normal.x*thick,-normal.y*thick,3.9*skirt});
        }
        if(front)cheekFold(outside,inside,p,normal);
    }
    if(front){lipEnd(outer,inner);lipLand(outer,inner);}
    auto faces=closeSheet(std::move(outer),std::move(inner));
    if(front)lapEdges(faces);
    return {name,std::move(faces)};
}
} // namespace
std::vector<BodyPanel> fasciaPatches(const Skin& s){
    return {fascia(true),rearApron(fascia(false),fasciaOpenings(s).diffuser)};
}
void addFascias(Model& m,const Skin& skin){
    for(const auto& part:fasciaPatches(skin)){
        bool rear=part.name=="Lower rear valance";
        if(rear)addRearTrim(m,part.faces.front());
        auto solid=rear?adaptiveBand(part.faces,.044):sampleBand(part.faces,3,3);
        m.add("Cladding",part.name,Sill,openings::finish(m,part.name,solid),Print::Skip,
              "Individual lower bumper moulding with a rolled return. Section estimated");
    }
}
} // namespace p2
