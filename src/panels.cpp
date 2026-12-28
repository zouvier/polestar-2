#include "roof_plan.hpp"
#include "rear_valance.hpp"
#include "fascia_retention.hpp"
#include "bonnet_form.hpp"
#include "p2/mirrors.hpp"
#include "front_sections.hpp"
#include "chin_corner.hpp"
#include "lamp_shelf.hpp"
#include "p2/pulls.hpp"
#include "p2/rockers.hpp"
#include "p2/panels.hpp"
#include "p2/openings.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2 {
namespace aftTrim { double loadingInset(double y); }

// Estimated from the fleet plan view and the detached glass. Follow the
// notch around the antenna with both the pane and the rolled rear surround.
double panoRearX(double t){
    return 3336.-27.*sqr(t)-78.*(1.-ease((std::abs(t)-.145)/.34));
}
double panoHalfSpan(double x){return 586.-35.*ease((x-2180.)/1130.);}
double roofRailY(double x){
    return mix(705.,593.,clamp((x-1390.)/680.)) + panoHalfSpan(x)-586.;
}
// The cross-car face turns under the spoiler. The lower trunk bar
// and upper lamp bays sit in the same press line as the centre badge.
// Positive offsets go into the car. The draw is inferred from MY24 photos.
double liftbackRelief(double y,double z){
    double edge=ease((617.-std::abs(y))/90.);
    double fold=13.*ease((z-857.)/38.)+19.*ease((z-884.)/88.);
    double rise=1.-ease((z-998.)/26.);
    // A shallow break runs into the two inner light points. Maintain a
    // short, nearly planar facet under the sharp trailing lip.
    double shelf=5.8*ease((z-908.)/45.)*ease((1014.-z)/18.);
    return edge*(fold-shelf)*rise;
}
std::array<Poly,3> panelDoorCuts(){
    return {Poly{{1356,296},{1356,387},{1355,536},{1355,680},{1357,775},{1361,826},
                 {1362,873},{1365,911},{1374,941},{1390,964},{1397,976}},
            Poly{{2407,309},{2413,402},{2424,532},{2438,673},{2450,789},
                 {2462,894},{2472,955},{2484,1005},{2487,1018}},
            Poly{{3427,719},{3434,760},{3448,821},{3465,896},{3478,976},{3480,997},
                 {3481,1017},{3476,1047},{3455,1080},{3437,1115},{3434,1124}}};
}
Poly panelRocker(){
    Poly lip;
    for(int i=0;i<=100;i++){
        double t=i/100.;
        // Trace the top of the dark moulding through the shallow rise
        // and fall in the MY24 Performance side drawing, separate from
        // the lower folded steel hem concealed beneath the trim.
        double z=353.+24.5*t+8.*ease((t-.29)/.38)-39.*ease((t-.65)/.38);
        lip.push_back({mix(1267,3187,t),z});
    }
    return lip;
}
Poly panelWindowSurround(){
    return {{1366,967},{1410,1007},{1580,1102},{1780,1228},{1940,1313},{2025,1348},
       {2140,1367},{2400,1382},{2700,1386},{2960,1383},{3120,1376},{3255,1360},{3390,1333},
       {3470,1297},{3510,1262},{3515,1164},{3482,1142},{3280,1060},{3190,1044},{3030,1034},{2200,996}};
}

namespace {
// Layout coordinates are on the same cubic knots as the reference envelope.
// Continue a flank across its top rail onto the bonnet / roof, and past
// either end around the bumper. No ray through a sharp corner changes chart.
using Path=std::vector<V>;
constexpr double gap=4.5; // gap and all return dimensions are illustrative mm
constexpr double halfGap=gap*.5;
constexpr double rail=15, centre=29;
constexpr double start=0, last=33;

struct Basis {
    int k;
    std::array<double,4> weight;
    Basis(int spans,double t) {
        t=std::clamp(t,0.,double(spans));
        k=std::min(int(t),spans-1);
        // Clamped uniform cubic. Local evaluation also keeps dense curved
        // returns independent of the number of remote stations on a face.
        weight={1,0,0,0};
        for(int n=1;n<=3;++n){
            double save=0;
            for(int j=0;j<n;++j){
                double a=std::max(0,k+1-n+j),b=std::min(spans,k+1+j);
                double f=weight[j]/(b-a);
                weight[j]=save+(b-t)*f;
                save=(t-a)*f;
            }
            weight[n]=save;
        }
    }
    V apply(const Path& p)const{
        return p[k]*weight[0]+p[k+1]*weight[1]+p[k+2]*weight[2]+p[k+3]*weight[3];
    }
};
V sample(const Patch& patch,double u,double v){
    Basis a(patch.spansU(),u),b(patch.spansV(),v);
    V p(0.);
    for(int i=0;i<4;++i)p+=b.apply(patch.poles[a.k+i])*a.weight[i];
    return p;
}
template<class F> double solve(double lo,double hi,double value,F f) {
    double a=f(lo), b=f(hi);
    if(value<=a)return lo;
    if(value>=b)return hi;
    for(int k=0;k<46;++k){
        double u=mix(lo,hi,std::clamp((value-a)/(b-a),.22,.78)), y=f(u);
        if(std::abs(y-value)<1.e-10)return u;
        if(y<value){lo=u;a=y;}else{hi=u;b=y;}
    }
    return mix(lo,hi,(value-a)/(b-a));
}
double ordinate(const Poly& p,double t,int axis=0) {
    auto i=std::upper_bound(p.begin(),p.end(),t,[&](double x,P v){return x<v[axis];});
    if(i==p.end())return p.back()[1-axis];
    if(i==p.begin())return p.front()[1-axis];
    auto a=i[-1], b=*i;
    return mix(a[1-axis],b[1-axis],(t-a[axis])/(b[axis]-a[axis]));
}
// A common rising tangent through the two swage presstools. In the
// registered US and EU side views the upper break rises about 90 mm
// across the two door leaves. It fades out ahead of the rear flare.
double swageZ(double x){return 543.4+.0525*(x-1400.);}
// Cross sections through the lower pressing. A short, almost vertical
// fold beneath the front handle flows into a rising belt of negative
// curvature. The second crease turns down towards the rear arch.
double lowerFacet(V p) {
    double x=p.x,z=p.z;
    if(x<1353.||x>3172.||z<344.||z>721.)return p.y;
    // Longitudinal design curves in plan, photographed against the
    // adjacent highlights. The lower witness levels in the three pole
    // reports also constrain the depth of this presswork.
    static const Poly valley=openSpline(Poly{{1353,895},{1416,890.1},{1465,884.4},
         {1610,878.4},{1794,879.8},{1930,881.6},{2190,882.2},{2400,881.4},
         {2580,880.1},{2745,879.2},{2860,879.7},{2940,882.7},{3050,890.3},
         {3112,898.2},{3172,901.3}},20);
    static const Poly shoulder=openSpline(Poly{{1353,900.7},{1428,893.15},{1510,890.8},
         {1720,888.8},{1950,888.5},{2190,887.8},{2350,888.2},{2510,889.2},
         {2780,888.7},{2890,890.4},{3000,893.2},{3100,896.6},{3172,900.}},20);
    double peak=swageZ(x);
    double foot=387.+.075*(x-1400.)-160.*ease((x-2580.)/566.);
    double fore=ease((x-1393.-.018*(peak-z))/(28.+.10*std::max(0.,peak-z)));
    double fade=ease((x-1353.)/29.)*ease((3172.-x)/128.)*ease((z-344.)/31.);
    double t=clamp((x-1410.)/1690.);
    double base=898.3+8.5*std::sin(.89*pi*t)+t;
    double ridge=base-7.8*ease((x-1400.)/800.)+4.3*ease((x-2420.)/545.);
    double sill=mix(base,ridge,clamp((z-352.)/std::max(20.,foot-352.)));
    // Radius into the shadow beneath the upper fold. Carry the trough
    // past the centre shut line, easing it into the rear arch.
    double cap=ordinate(shoulder,x);
    double trough=ordinate(valley,x);
    double low=std::min(peak-19.,535.+10.75*ease((x-1990.)/476.));
    double k=clamp((z-foot)/(low-foot));
    double height=std::max(0.,z-low);
    double y=mix(ridge,trough,k+.49*k*k*(1.-k));
    y+=.058*height*ease(height/22.);
    y=mix(sill,y,ease((z-foot+6.)/12.));
    double f=ease((x-1540.)/317.)*ease((2360.-x)/428.);
    double crest=ease((x-1870.)/410.)*ease((2800.-x)/303.);
    double wall=cap+.045*(z-peak)+crest*(.92+1.9*ease((z-peak)/43.));
    wall+=.92*f*ease((peak+42.-z)/37.);
    double exit=ease((x-2720.)/336.);
    double lift=ease((z-peak+13.35+5.55*f+12.*exit)/(19.+39.*exit));
    y=mix(y,wall,lift);
    y=mix(y,p.y,ease((z-peak-6.)/81.));
    return mix(p.y,mix(sill,y,fore),fade*ease((peak+91.-z)/32.));
}
// The highlight of the folded shoulder runs above both pull recesses.
// Keep the shallow metal below that line separate from the much steeper
// slope of the turned upper edge. This is estimated transverse shaping.
struct Waist {
    double t,f,centre,crease,trim;
    explicit Waist(double x):t((x-2265.)/968.),f(ease(t)),centre(925.+25.*t),
        crease(centre+44.+12.*f+26.*ease((x-3230.)/288.)-27.4*ease((x-3540.)/616.)),
        trim(989.+2.2*t+38.*f+27.*ease((x-3170.)/410.)){}
};
// Common shoulder below the split belt. The broad y curve through the
// window-sill stations follows relative readings from three test vehicles.
// The sharp turn above the grip is separate from the changing lower slope.
double shoulderFold(V p,double lift=0.,double stop=0.){
    if(p.z<617.||p.z>1140.||p.x<1575.||p.x>=4053.||p.y<600.)return p.y;
    double x=p.x,z=p.z;
    auto [t,f,centre,height,trim]=Waist(x);
    double hip=ease((x-2870.)/640.);
    double a=sqr((x-2510.)*.001);
    double control=844.-15.5*a-5.*sqr(a)+2.9*ease((2750.-x)/432.)+17.8*ease((x-3640.)/446.);
    // The upper tape centres, arch and charge aperture are independent
    // checks on the turn into the return. Blend through the rear handle.
    control+=4.05*ease((x-2620.)/566.)*ease((3810.-x)/210.)
            -3.65*ease((x-3610.)/145.)*ease((3970.-x)/151.);
    double slope=.45+.113*hip;
    double base=901.-10.2*ease((x-2460.)/385.)+26.*ease((x-2850.)/580.);
    double span=245.-52.*ease((x-3170.)/352.);
    double curve=(span*slope+control-base)/(span*span);
    auto depth=[&](double h){return control+(985.-h)*(slope-curve*(985.-h));};
    height+=lift;
    double y=depth(z);
    if(z>height){
        double release=z-height;
        double aft=ease((x-3475.)/188.);
        double nose=.75+.28*hip+1.21*aft;
        double rate=.32-.118*hip-.066*aft;
        double fold=(.75+.28*hip-rate)*15.;
        double depthAtTurn=mix(fold,7.8-2.8*ease((x-3670.)/238.),ease((x-3477.)/122.));
        if(lift>0.){
            // Keep the original asymptote. Ease the turn just enough to
            // retain material through the trailing roll of the front leaf.
            depthAtTurn+=depth(height)-depth(height-lift)+lift*rate;
            nose-=.04*(lift/15.)*(1.-hip);
            if(!(stop>height&&depthAtTurn>0.))throw std::runtime_error("No room for door shoulder");
        }
        double radius=depthAtTurn/(nose-rate);
        double fair=ease((x-3470.)/208.);
        rate+=fair*(.038+.076*ease((x-3700.)/214.)+.0000091*release*release);
        y=depth(height)-release*rate-(nose-rate)*radius*std::tanh(release/radius);
        if(lift>0.){
            // Join to the old section at the bottom of the retained lip.
            // Match depth and tangent. The unlifted radius is 15 here,
            // entirely ahead of the fixed quarter's change of section.
            const double H=stop-height,t=release/H;
            const double a=std::tanh((H+lift)/15.),b=std::tanh(H/radius);
            const double dy=depth(height-lift)-(H+lift)*rate-fold*a
                         -(depth(height)-H*rate-depthAtTurn*b);
            const double ds=(nose-rate)*(1.-b*b)-fold/15.*(1.-a*a);
            y+=t*t*((3.-2.*t)*dy+(t-1.)*H*ds);
        }
    }
    double foot=705.+75.*ease((x-3020.)/480.);
    double blend=ease((x-1575.)/462.)*ease((4053.-x)/198.)*
        ease((z-foot)/(127.-71.*hip))*ease((1140.-z)/(83.-20.*ease((x-3480.)/169.)));
    double crown=8.8*ease((x-3160.)/253.)*ease((3620.-x)/206.);
    double rim=ease((z-617.)/127.)*ease((899.-z)/89.);
    // Keep the stamped shoe under the arch clips. The outboard reading
    // on the wheel moulding must not be applied under the plastic.
    double outside=std::hypot(x-Car::rear,z-Car::centerZ)-Car::opening(Car::rear)-Car::flare(Car::rear);
    return mix(p.y,y,blend)+crown*rim*ease((outside+6.)/22.);
}
V pressingLine(V p){
    p.y=shoulderFold(p);
    // Independent MY22 and MY25 side tests show the rear door drawing
    // in over its first third and standing proud again ahead of the
    // arch. Preserve the leading return, lower facet and handle land.
    if(p.x>2450. && p.x<3410. && p.z>406. && p.z<870. && p.y>790.){
        double hollow=ease((p.x-2450.)/226.)*ease((3084.-p.x)/179.);
        double haunch=ease((p.x-2950.)/306.)*ease((3410.-p.x)/194.);
        double depth=5.1+1.95*ease((p.z-535.)/123.);
        double rise=ease((p.z-406.)/133.)*ease((870.-p.z)/158.);
        p.y+=rise*(14.8*haunch-depth*hollow);
    }
    p.y=lowerFacet(p);
    if(p.z<397.||p.z>918.||p.y<790.)return p;
    double axle=p.x<2200.?Car::front:Car::rear;
    double d=std::hypot(p.x-axle,p.z-Car::centerZ)
            -Car::opening(axle)-Car::flare(axle);
    if(axle==Car::rear&&d>4.&&d<209.){
        // A narrow painted eyebrow continues from the plastic moulding.
        // Ease its depth through the rear door, then roll into the convex
        // shoulder. Keep the lip under the moulding on its own station.
        double x=p.x,z=p.z;
        double w=ease((z-397.)/120.)*ease((877.-z)/64.)*
                 ease((x-2980.)/99.)*ease((4000.-x)/120.);
        double up=ease((z-557.)/241.);
        double q=std::max(0.,z-776.);
        double bulge=906.6+10.2*up+4.4*ease((x-3340.)/244.)-q*(.18+.0025*q);
        double balance=ease((d-7.)/28.)*ease((179.-d)/118.);
        double peak=2.55*ease((d-5.)/38.)-6.7*ease((d-45.)/34.);
        double side=1.-.58*ease((x-3330.)/231.);
        double gain=mix(.67,.37,ease((x-3370.)/150.))*balance*ease((x-3120.)/116.);
        double base=1.8*ease((594.-z)/90.)*ease((x-3002.)/83.)*ease((d-17.)/53.);
        p.y+=w*(gain*(bulge-p.y)+(base+peak*side)*ease((206.-d)/110.));
        return p;
    }
    if(d<6.||d>170.)return p;
    double h=ease((p.z-440.)/130.)*ease((918.-p.z)/69.)
             *ease((p.x-344.)/115.)*ease((4140.-p.x)/118.);
    // Roll the metal back rapidly outside the broad raised land.
    // The flare itself stays on the original lip.
    p.y+=h*(2.1*ease((d-6.)/43.)-8.0*ease((d-43.)/22.))*mix(1.,.13,ease((p.z-760.)/69.)*ease((p.x-3190.)/300.))*ease((170.-d)/104.);
    return p;
}
// Keep a single roll over the front arch. Continue that section across
// the diagonal bumper cut, easing back to the original lamp and clip lands.
V wingSection(V p,double weight=1.){
    auto form=pressingLine(p);
    double d=std::hypot(p.x-Car::front,p.z-Car::centerZ)
             -Car::opening(Car::front)-Car::flare(Car::front);
    form.y=mix(form.y,p.y,weight*.76*ease((p.z-626.)/114.)*ease((d-7.)/30.));
    return form;
}
struct Loft {
    const std::vector<Patch>& patches;
    SeamTarget target;
    explicit Loft(const Skin& s,SeamTarget mode=SeamTarget::Assembly):patches(s.patches),target(mode) {
        if(patches.size()!=10||patches[0].spansU()!=last||
           patches[0].spansV()!=centre-rail||patches[2].spansV()!=rail)
            throw std::runtime_error("Body panel chart and reference knots differ");
    }
    V raw(double u,double v)const{
        if(u<start)return sample(patches[6],14+u,v);
        if(u>last)return sample(patches[8],14+last-u,v);
        if(v>rail)return sample(patches[0],u,centre-v);
        return sample(patches[2],u,v);
    }
    V at(double u,double v)const{
        V p=raw(u,v);
        if(target==SeamTarget::PrintBlank||p.z<793.||p.y<720.||p.x<3590.)return p;
        // Carry the outboard shoulder through the wrap of the lamp and
        // the small panel above the lens. Protect the inboard hatch edge.
        double r=p.y-745.;
        double high=r>22.?r:sqr(r+22.)/88.;
        if(r<=-22.)return p;
        double edge=793.+32.*ease((p.x-3880.)/269.);
        double t=clamp((p.z-edge)/(1037.-edge));
        double k=t+.98*t*t*(1.-t);
        double enter=clamp((p.z-edge)/26.);
        p.y-=.728*high*k*(1.-std::pow(1.-enter,3))*ease((p.x-3590.)/313.);
        return p;
    }
    double along(double x,double v)const{
        return solve(start,last,x,[&](double u){return at(u,v).x;});
    }
    V row(double x,double v)const{
        V p=at(along(x,v),v);
        if(target==SeamTarget::PrintBlank)return p;
        if(x>540.&&x<826.&&p.z>626.)
            return wingSection(p,ease((p.x-540.)/62.)*ease((826.-p.x)/92.));
        return pressingLine(p);
    }
    double height(double x,double z)const{
        return solve(0,24,z,[&](double v){return row(x,v).z;});
    }
    V side(double x,double z)const{return row(x,height(x,z));}
    double breadth(double x,double y)const{
        return solve(0,14,y,[&](double v){return row(x,centre-v).y;});
    }
    V above(double x,double y)const{return row(x,centre-breadth(x,y));}
    V end(double u,double z)const{
        return at(u,solve(0,rail,z,[&](double v){return at(u,v).z;}));
    }
    double tailU(double y,double z)const{
        return last+14-solve(0,14,y,[&](double t){return end(last+14-t,z).y;});
    }
};

// Build the outside from a connected array of rectangular patches. Free
// borders become turned edges. Shared borders stay internal, including the
// transitions around an opening. Native CAD sews the exact same poles.
using Key=std::array<long long,3>;
Key key(V p){return {llround(p.x*1.e6),llround(p.y*1.e6),llround(p.z*1.e6)};}
struct Side {
    size_t patch;
    int edge;
    bool reverse;
};
using Boundary=std::map<std::pair<Key,Key>,std::vector<Side>>;
Path border(const Patch& face,int edge) {
    const auto& a=face.poles;
    Path out;
    if(edge%2==0)for(const auto& p:a)out.push_back(edge==0?p.front():p.back());
    else out=edge==1?a.back():a.front();
    if(edge>=2)std::reverse(out.begin(),out.end());
    return out;
}
Boundary uses(const std::vector<Patch>& data){
    Boundary m;
    for(size_t i=0;i<data.size();i++)for(int j=0;j<4;j++){
        auto p=border(data[i],j);
        auto a=key(p.front()),b=key(p.back());
        if(a==b)throw std::runtime_error("Collapsed panel edge on "+data[i].name);
        m[std::minmax(a,b)].push_back({i,j,b<a});
    }
    return m;
}
void orient(BodyPanel& panel) {
    auto& list=panel.faces;
    std::vector<std::vector<std::pair<size_t,bool>>> adjacent(list.size());
    for(const auto& [k,pair]:uses(list)){
        if(pair.size()!=2)throw std::runtime_error("Open or branched edge in "+panel.name+" at "+
            std::to_string(k.first[0]/1.e6)+", "+std::to_string(k.first[1]/1.e6)+", "+
            std::to_string(k.first[2]/1.e6));
        for(int j:{0,1}){
            auto a=pair[j],b=pair[1-j];
            adjacent[a.patch].push_back({b.patch,a.reverse==b.reverse});
        }
    }
    std::vector<size_t> stack={0};
    std::vector<bool> seen(list.size());
    seen[0]=true;
    for(size_t k=0;k<stack.size();k++){
        auto i=stack[k];
        for(auto [j,flip]:adjacent[i]){
            bool reverse=flip!=list[i].flip;
            if(!seen[j]){
                list[j].flip=reverse;
                seen[j]=true;
                stack.push_back(j);
            }else if(list[j].flip!=reverse)throw std::runtime_error("Nonorientable "+panel.name);
        }
    }
    if(stack.size()!=list.size())throw std::runtime_error("Disconnected faces in "+panel.name);
}

V blend(V a,V b,double t){return a+(b-a)*t;}
// A shallow backing face follows the working surface. On a rolled shoulder
// the direction turns with the surface. Coordinates depend only on the pole,
// so both sides of every internal junction use the same closing vector.
V inset(V p){
    double left=p.y<0?-1.:1.,y=std::abs(p.y);
    double f=ease((580-p.x)/400.),r=ease((p.x-3960)/420.);
    double end=std::max(f,r);
    double heading=end*ease((935-y)/225.)*pi*.5;
    double side=std::cos(heading);
    double lift=ease((p.z-1030)/200.);
    double hood=ease((1510-p.x)/200.)*ease((p.z-690)/125.);
    double deck=ease((p.x-3460)/380.)*ease((p.z-995)/105.);
    double cap=std::max({lift,hood,deck})*ease((927-y)/125.);
    double angle=cap*pi*.5;
    // Taper the draught at the two sharp turn-unders at bonnet and hatch.
    double nose=ease((130-p.x)/110.)*ease((p.z-689)/70.);
    double lip=ease((p.x-4420)/100.)*ease((p.z-1015)/60.);
    angle*=1.-.48*std::max(nose,lip);
    return V{(r>f?-1.:1.)*std::sin(heading)*std::cos(angle),
             -left*side*std::cos(angle),-std::sin(angle)};
}
#include "formed_edges.hpp"
struct Sheet {
    std::vector<Patch> faces;
    double depth=14, roll=2.65;
    bool roofRail=false;
    double aftRelief=0.;
    std::function<V(V)> draw=inset;
    std::function<double(V)> ledge=[](V){return 0.;};
    std::function<double(V)> rollScale=[](V){return 1.;};
    // Keep the stations next to a cut close to the lip. With a tight first
    // bend and two transition poles the outside dies into a real return.
    static double station(int i,int n) {
        if(i==0)return 0;
        if(i==1)return .065/n;
        if(i==2)return .30/n;
        if(i>n+1)return 1-station(n+4-i,n);
        return (i-2.)/n;
    }
    template<class F> void add(int nu,int nv,F point,bool reflect=false) {
        Patch p{"Skin "+std::to_string(faces.size()+1),{},false};
        for(int i=0;i<=nu+4;++i){
            auto& row=p.poles.emplace_back();
            for(int j=0;j<=nv+4;++j)
                row.push_back(point(station(i,nu),station(j,nv)));
        }
        faces.push_back(p);
        if(reflect){
            for(auto& row:p.poles)for(auto& v:row)v=mirrorY(v);
            faces.push_back(std::move(p));
        }
    }
    BodyPanel close(std::string name) const{
        BodyPanel result{name,faces};
        auto& all=result.faces;
        std::map<Key,double> edgeDepth,fold;
        // The cut edge turns inward. Behind the roll the sheet returns to
        // its thin field instead of filling the whole depth of the fold.
        // The same rule at a shared junction avoids cracks across patches.
        // These draw-direction allowances are design assumptions, not OE gauges.
        const double gauge=name.find("bumper")!=std::string::npos?3.15:
                           name.starts_with("Nose")||name.starts_with("Charge")?2.45:1.18;
        std::vector<Side> rims;
        for(auto& [k,list]:uses(faces)){
            if(list.size()==2){
                auto a=border(faces[list[0].patch],list[0].edge);
                auto b=border(faces[list[1].patch],list[1].edge);
                if(list[0].reverse!=list[1].reverse)std::reverse(b.begin(),b.end());
                if(a.size()!=b.size())throw std::runtime_error(name+" edge counts differ");
                for(size_t j=0;j<a.size();j++)if(length(a[j]-b[j])>1.e-7)
                    throw std::runtime_error(name+" surface boundary mismatch");
                continue;
            }
            if(list.size()!=1)throw std::runtime_error("Multiple edge in "+name);
            auto a=list.front();
            rims.push_back(a);
            auto& m=faces[a.patch].poles;
            for(size_t i=0;i<m.size();i++)for(size_t j=0;j<m[i].size();j++){
                size_t d=std::array<size_t,4>{j,m.size()-1-i,m[i].size()-1-j,i}[a.edge];
                if(d>=2)continue;
                auto& turn=fold[key(m[i][j])];
                turn=std::max(turn,d==0?1.:.93);
                auto& amount=edgeDepth[key(m[i][j])];
                amount=std::max(amount,d==0?roll:.15*roll);
            }
        }
        for(size_t i=0;i<faces.size();i++){
            auto back=faces[i];
            back.name="Inner "+std::to_string(i+1);
            for(size_t j=0;j<back.poles.size();j++)for(size_t k=0;k<back.poles[j].size();k++){
                auto& p=back.poles[j][k];
                auto d=draw(p);
                double thickness=depth;
                // Fold the two trailing hems back toward their own doors.
                // A deep radial return here would block the next door.
                double aft=name.starts_with("Front fender")?ease((p.x-1280.)/46.):
                           name.starts_with("Front door")?ease((p.x-2290.)/88.):0.;
                if(aft>0.){
                    double hem=name.starts_with("Front door")?-.345:-.43;
                    d=normalize(blend(d,normalize(V{hem,-1.,0.}),aft*(name.starts_with("Front fender")?ease((952.-p.z)/28.):1.)));
                    // The rear cladding sweeps past the folded end of the
                    // front door. Relieve only the inside tip under the trim.
                    double tip=aftRelief*ease((p.z-332.)/24.)*ease((398.-p.z)/23.);
                    thickness=mix(depth,7.-tip,aft);
                }
                if(roofRail){
                    double reveal=ease((p.z-950.)/95.)*ease((3575.-p.x)/88.);
                    thickness=mix(depth,10.,reveal);
                    // Turn under the roof rather than directly down through
                    // the moving top rail of the adjacent door frame.
                    double lateral=reveal*ease((p.y-622.)/22.);
                    d=normalize(blend(d,normalize(V{0,-1,-.32}),lateral));
                }
                if(auto it=edgeDepth.find(key(p));it!=edgeDepth.end())
                    all[i].poles[j][k]+=rollScale(p)*it->second*d;
                if(auto it=fold.find(key(p));it!=fold.end())thickness=mix(gauge,thickness+ledge(p),it->second);
                else thickness=gauge;
                p+=thickness*d;
            }
            all.push_back(std::move(back));
        }
        ReturnField field(faces,rims,all,gauge);
        for(auto edge:rims){
            auto original=border(faces[edge.patch],edge.edge);
            auto a=border(all[edge.patch],edge.edge),b=border(all[faces.size()+edge.patch],edge.edge);
            Patch wall{"Return",{},false};
            for(size_t i=0;i<a.size();i++)
                wall.poles.push_back(field.row(a[i],b[i],original[i]));
            all.push_back(std::move(wall));
        }
        // Inverse projections converge from opposite charts at a corner.
        // Use one common floating-point pole on their common boundary.
        std::map<Key,V> shared;
        for(auto& f:all){
            auto& m=f.poles;
            for(size_t i=0;i<m.size();++i)for(size_t j=0;j<m[i].size();++j){
                if(i&&j&&i+1<m.size()&&j+1<m[i].size())continue;
                auto& p=m[i][j];
                p=shared.emplace(key(p),p).first->second;
            }
        }
        orient(result);
        return result;
    }
};
void twin(std::vector<BodyPanel>& dest,const Sheet& sheet,const std::string& name,
          void (*finish)(BodyPanel&)=nullptr){
    auto p=sheet.close(name+" R");
    if(finish)finish(p);
    dest.push_back(p);
    p.name=name+" L";
    for(auto& face:p.faces)for(auto& row:face.poles)for(auto& v:row)v=mirrorY(v);
    dest.push_back(std::move(p));
}

const Poly rocker=panelRocker();
const auto posts=panelDoorCuts();
const Poly belt={{1366,967},{2200,996},{3030,1034},{3190,1044},{3280,1060},{3482,1142}};
double post(int i,double z) {return ordinate(posts.at(i),z,1);}
// The steel wing extends behind the tongue on the wheel moulding.
double sill(double x){return rockers::split(x)+16.;}
double glassEdge(double x){return ordinate(belt,x)+8;}
double wheelX(double centreX,double z,double sign){
    double r=Car::opening(centreX)+3;
    return centreX+sign*std::sqrt(std::max(0.,sqr(r)-sqr(std::max(0.,z-Car::centerZ))));
}
double doorEdge(int i,double z,double offset){
    double x=post(i,z)+offset;
    if(i!=2||z>=790.)return x;
    // The door swings past an arch moulding mounted on the car. End
    // the movable sheet just ahead of the OUTSIDE of the flare.
    double r=Car::opening(Car::rear)+Car::flare(Car::rear)+3.2;
    double arc=Car::rear-std::sqrt(sqr(r)-sqr(std::max(0.,z-Car::centerZ)));
    return std::min(x,arc);
}
// Share the leading door's fall with the back of the wing. The same
// pitch on both sides lets the hollow cross the cut before the rib.
double cheekPitch(double h){
    return .018*ease((h+71.)/54.)*ease((58.-h)/52.);
}
// Outer pressings only. These are estimated Y ordinates in vehicle mm.
// Keep the hem boundary, opening masks, pull lands and common swage.
void drawLeaf(V& p,bool rear,double fore){
    double x=p.x,z=p.z;
    if(!rear){
        double u=x-fore;
        if(u<=0.||u>=75.||z<=358.||z>=650.)return;
        // The short cheek inherits the wing's hollow, then the vertical
        // fold frames the lower swage. Do not run the sill up to the wing.
        static const Poly cheek=openSpline(Poly{{360,893.4},{394,893.5},{442,894.2},
            {486,892.8},{511,890.45},{528,888.3},{551,889.1},{587,893.2},
            {629,897.3},{661,900.6}},16);
        double y=ordinate(cheek,z);
        double ramp=3.3-5.7*ease((z-569.)/66.);
        double lead=.81*(1.-ease(u/22.))*ease((z-471.)/50.)*ease((635.-z)/71.);
        double edge=ease(u/4.)*ease((75.-u)/45.);
        double field=ease((z-364.)/73.)*ease((650.-z)/39.);
        p.y=mix(p.y,y+ramp*ease((u-12.)/32.)+lead,field*edge);
        // Ease the sill into the short cheek. Carry the wing's hollow
        // up to the swage, stopping short of the upright rib and hem.
        const double h=z-swageZ(x);
        const double heel=(.10*u+.22)*ease((z-358.)/18.)*ease((412.-z)/45.);
        const double hollow=.33+.033*u-.64*ease((h+5.)/88.);
        const double rise=ease((h+71.)/54.)*ease((106.-h)/40.);
        p.y-=(heel+rise*hollow-u*cheekPitch(h))*ease((u-1.)/2.7)*ease((41.-u)/29.);
        return;
    }
    if(x<=2880.||x>=3450.||z<=550.||z>=882.)return;
    // Shallow hollow ahead of the flare. Relative lab rows support the
    // direction, but differ by trim, load and registration.
    auto bell=[](double a){return sqr(std::max(0.,1.-a*a));};
    p.y-=1.38*bell((x-3044.)/160.)*bell((z-705.)/113.);
    // Bring the visible arch return inward along its radius. Retain the
    // lower land, separate rolled edge and rise into the grip recess.
    double d=std::hypot(x-Car::rear,z-Car::centerZ)
              -Car::opening(Car::rear)-Car::flare(Car::rear);
    double end=ease((3430.+.18*(z-780.)-x)/63.);
    double shift=ease((d-45.)/34.)-ease((d-38.)/33.);
    p.y+=end*ease((x-3170.)/101.)*6.2*shift;
    if(x<=3220.||z<=705.)return;
    // Loft a shallow, crowned arch into a Hermite shoulder that rolls
    // down to the existing field below the handle. Avoid a second rib.
    double u=x-3240., h=766.+.078*u;
    double t=(z-h)/(880.-h);
    double y=910.7+.025*u;
    double slope=.355+.00064*u;
    double top=shoulderFold({x,900.,880.});
    double shoulder=y+(top-y)*t*t*(3.-2.*t)+slope*(880.-h)*t*t*(1.-t);
    double arc=918.05+.016*(x-3370.)-.000073*sqr(x-3370.)
             -.00084*sqr(std::max(0.,z-759.))+.074*(d-36.);
    double w=ease((x-3220.)/89.)*ease((z-705.)/38.)*ease((880.-z)/34.);
    // The forward part of the arch has more height to blend into the
    // shoulder. Keep a single roll as the two crowns converge.
    double run=ease((3420.-x)/130.);
    double target=mix(arc,shoulder,ease((d-32.+10.*run)/(35.+54.*run)));
    p.y=mix(p.y,target,w*end*ease((d-11.)/19.));
}
// Upper crease on the outer pressings only. Keep the waist extrusion,
// pull lands and both ends of the waist on the original datums. The
// rise is an estimate from the projected painted strip and grip crowns.
void liftFold(V& p,const Loft& s,bool rear,double k){
    if(k<=94.||k>=111.)return;
    const double x=p.x;
    const double rise=(15.+2.*ease((x-2500.)/666.))*ease((x-1650.)/397.)*ease((3440.-x)/210.);
    if(rise==0.)return;
    auto w=Waist(x);
    double top=glassEdge(x)-(rear?0.:.5);
    // Move rows 95..110 together. Compact the release against row 111,
    // leaving the lip, grip seat and separate inner pressing in place.
    double stop=mix(std::min(w.trim,top-9.),top,7./13.);
    double share=k<97.? (k-94.)/3. : k<=99.? 1. :
        clamp((stop-p.z)/(stop-w.crease-1.));
    double z=p.z+rise*share;
    // Follow the B cut on both edges, keeping the reveal and its rake.
    double dx=(post(1,z)-post(1,p.z))*ease((218.-std::abs(x-post(1,p.z)))/194.);
    p=s.side(x+dx,z);
    p.y+=shoulderFold(p,rise,stop)-shoulderFold(p);
}
// Small lateral corrections at the outer skin's control rows. The same
// seams are cut in X/Z, with the separate inner pressings left as drawn.
double sideBell(double t){return sqr(std::max(0.,1.-t*t));}
void fairSide(V& p,bool rear){
    const double x=p.x,z=p.z;
    if(rear){
        // Bring the last two widely spaced rows above the flare into
        // the quarter. Ease the short turn into the arch independently.
        if(x>3340.&&z>760.&&z<855.){
            const double roll=1.31*sideBell((z-812.)/19.)+.23*sideBell((z-791.)/14.)
                             -.52*sideBell((z-835.)/18.);
            p.y+=ease((x-3340.)/90.)*roll-.67*ease((x-3380.)/49.)*sideBell((z-774.)/10.5);
        }
        return;
    }
    // Pick up the wing's upper turn at the leading cut. Spread the
    // lower change in crown under the mirror, clear of the mirror seat.
    p.y+=ease((1470.-x)/80.)*sideBell((z-940.)/9.);
    const double u=(x-1710.)/330.,v=(z-785.)/128.;
    p.y+=(2.9+4.8*v+u*(1.+2.*v))*sideBell(u)*sideBell(v);
}

// Draw both outer skins together before turning their returns. Keep the
// separate inner pressing and the fixed ends at the sill and cowl. The
// rake and depth are estimates from the side and front three-quarter views.
void frontShut(Sheet& sheet){
    for(auto& row:sheet.faces.front().poles)for(auto& p:row){
        const double x=p.x,z=p.z;
        if(z<=445.||z>=934.||x<=1160.||x>=1550.)continue;
        const double fore=1306.-146.*ease((z-430.)/315.);
        const double across=ease((x-fore)/(1335.-fore));
        const double lower=across*ease((1480.-x)/100.)*ease((z-445.)/75.)*ease((810.-z)/225.);
        const double upper=across*ease((1550.-x)/175.)*ease((z-810.)/84.)*ease((934.-z)/40.);
        p.x+=1.5*upper-lower;
        p.y+=1.75*lower-2.*upper;
    }
}

// One estimated release on both sides of the C cut. Keep the crease,
// then ease into the original depth and tangent below the quarter window.
void quarterRelease(V& p,const Loft& s){
    const double x=p.x;
    if(x<=3440.||x>=3880.||p.z>=1140.)return;
    const double h=Waist(x).crease,t=p.z-h;
    const double end=1110.+30.*ease((x-3440.)/118.),H=end-h;
    if(t<=0.||t>=H)return;
    const double y=shoulderFold({x,p.y,h}),tail=s.side(x,end).y;
    const double slope=.5*(s.side(x,end-1.).y-s.side(x,end+1.).y);
    const double aft=ease((x-3480.)/135.),turn=8.8-2.75*aft;
    const double d=.21,nose=.94,a=std::tanh(nose*H/turn);
    const double q=t/H,dy=tail-y+H*d+turn*a,ds=d+nose*(1.-a*a)-slope;
    const double target=y-turn*std::tanh(nose*t/turn)-t*d+
        q*q*((3.-2.*q)*dy+(q-1.)*H*ds);
    p.y=mix(p.y,target,ease((x-3440.)/96.)*ease((3880.-x)/125.));
}

// Work on the exposed lips only. Keep the shared layout for the inner
// pressings, the pierced lands and the rocker. Both sides of a cut use
// one estimated rake. The panel behind the cut has the leading edge.
void doorReveal(Sheet& sheet,int cut,bool leading){
    auto weight=[cut](V p){
        // Start above the rocker or wheel arch and fade before the belt.
        // Narrow the central reveal above the trim. Leave a little
        // extra swing room at the bottom of the trailing return.
        const double low=cut==2?770.:(cut==1?421.:430.);
        const double high=cut==0?949.:(cut==1?1008.:1055.);
        if(p.z<=low||p.z>=high)return 0.;
        const double across=ease((42.-std::abs(p.x-post(cut,p.z)))/32.);
        const double rise=cut==2?31.:(cut==1?8.:71.);
        const double fall=cut==0?44.:(cut==1?42.:39.);
        const double clearance=cut==1?1.-.027*ease((501.-p.z)/45.):1.;
        return clearance*across*ease((p.z-low)/rise)*ease((high-p.z)/fall);
    };
    // A compact roll on each lip. Keep the trailing return shallow
    // where the next leaf swings inward, leaving the gauge unchanged.
    const double roll=cut==1?.78:.64;
    sheet.rollScale=[prior=sheet.rollScale,weight,roll](V p){
        return prior(p)-roll*weight(p);
    };
    if(!leading&&cut!=2)
        sheet.ledge=[weight,cut](V p){return -(cut?3.85:3.4)*weight(p);};
    for(auto& f:sheet.faces)for(auto& row:f.poles)for(auto& p:row){
        const double w=weight(p);
        if(w==0.)continue;
        const double z=p.z;
        if(cut==0){
            const double rake=1.35*ease((z-615.)/187.)+3.4*ease((z-800.)/117.);
            p.x+=w*(rake+(leading?-.92:1.45));
            if(!leading)p.y-=.21*w*ease((z-580.)/112.);
        }else if(cut==1){
            const double rake=2.*sideBell((z-540.)/177.)*ease((z-416.)/27.)-.54*sideBell((z-790.)/112.)
                              +3.55*ease((z-846.)/135.);
            // Preserve travel at the bottom of the return as the
            // rear door tip enters the front flange's swept region.
            const double travel=.024*ease((z-424.)/12.)*ease((531.-z)/75.);
            p.x+=w*(rake+(leading?-1.+travel:1.41-travel));
        }else{
            const double rake=2.05-1.42*sideBell((z-883.)/128.);
            p.x+=w*(rake+(leading?-1.12:1.12));
            if(leading)p.y-=.23*w*sideBell((z-866.)/21.);
        }
    }
}

// Shared estimates in vehicle mm. The upper shoulder and the lower
// break rise independently, then both soften before the wheel opening.
double doorCrownZ(double x){
    const double drop=3.+.022*(x-1400.);
    return swageZ(x)-drop*ease((x-1380.)/130.)*ease((2980.-x)/260.);
}
double doorLandZ(double x){
    return 424.+2.*ease((x-1910.)/495.)-3.*ease((x-2650.)/245.);
}
double doorTroughZ(double x){
    return 444.+.023*(x-1470.)-44.*ease((x-2530.)/420.);
}

// Work before rolling the rims so each return and backing follows
// the outer chord. Keep the inner pressing's reference loft separate.
void lowerDoorBand(Patch& face){
    auto& net=face.poles;
    for(size_t j=0;j<net.front().size();++j){
        // Tighten the row spacing near the bottom of the centre
        // reveal without drawing material out of the pierced land.
        const double atPost=ease((net[28][j].x-2240.)/120.)*ease((2500.-net[28][j].x)/48.);
        for(int k:{29,28})net[k][j]=blend(net[k][j],net[k-1][j],.36*atPost);
        // Pick up the existing sill at station 26. The rows rise ahead
        // of the arch, so take the ramp back to station 24 there.
        const V toe=blend(net[28][j],net[26][j],ease((net[28][j].x-2520.)/193.));
        // Read the existing shoulder before changing any pole. Sample
        // fixed heights so differences in row spacing across the central
        // cut cannot introduce a step in the estimated tangent.
        auto at=[&](double z){
            size_t high=48;
            while(high+1<net.size()&&net[high][j].z<z)++high;
            const V a=net[high-1][j],b=net[high][j];
            return mix(a.y,b.y,(z-a.z)/(b.z-a.z));
        };
        const double shoulderY=at(724.),tangent=(at(748.)-at(700.))/48.;
        const V sill=net[25][j],lip=net[26][j];
        const double entry=(lip.y-sill.y)/(lip.z-sill.z);
        for(auto& row:net){
            auto& p=row[j];
            const double x=p.x,z=p.z;
            if(x<=1380.||x>=3130.||z>=720.)continue;
            const double peak=doorCrownZ(x),low=doorTroughZ(x);
            const double run=ease((x-1910.)/495.);
            // Leave every span supporting the clip lands alone. Start
            // the forward ramp earlier, but fair it into those same rows.
            const double land=doorLandZ(x);
            if(z<=land)continue;
            const double foot=land-7.*(1.-run);
            const double heel=ease((x-2490.)/370.);
            const double valley=874.35+10.55*run-3.2*heel+.9*ease((1740.-x)/253.);
            // Keep the crown inside the sweep past the front inner flange.
            const double crown=valley+(.104+.014*(1.-run))*(peak-low)+8.*ease((1550.-x)/145.)
                                -4.6*ease((x-2540.)/335.);

            // One straight chord between the two turns. Set the lower
            // ramp slope at the crease, then relax it towards the arch.
            // A short oblique face limits the draw at the front.
            const double t=clamp((z-foot)/(low-foot));
            // Ease out of the sill under the power marking. Carry
            // that draw into the upper end of the oblique return.
            const double slope=.46+.26*(1.-run)+.20*heel
                              +.14*ease((1810.-x)/160.);
            const double offset=valley-toe.y+slope*(low-foot);
            const double ramp=mix(toe.y,valley,t)+offset*t*(1.-t)*(1.-.9*heel);
            const double plane=mix(valley,crown,(z-low)/(peak-low));
            const double stop=892.2+.024*(z-peak)-.157*std::max(0.,x-1408.);
            const double inset=std::max(z<low?ramp:plane,stop);
            const double top=crown+(.010-.002*run+.008*heel)*(z-peak);

            // Relax both breaks into a shallow section before the arch.
            const double tail=888.+8.*ease((x-2850.)/247.);
            // Continue the sill tangent into the disappearing return.
            // Ease out the extra slope over the first 24 mm of rise.
            auto release=[&](double h){
                const double m=(tail-toe.y)/(650.-foot);
                const double t=h-foot;
                const double runout=(entry-m)*t*std::exp(-t/24.);
                const double exit=toe.y+m*t+runout*ease((x-2720.)/173.);
                // Carry a shallow plane farther aft. Feed it from the
                // same sill point as the main fold so the highlight can
                // lose depth without a second break along the foot.
                const double line=888.6+.015*(std::max(h,low)-450.);
                const double facet=mix(toe.y,line,clamp((h-foot)/(low-foot)));
                return mix(facet,exit,ease((x-2875.)/175.));
            };
            const double fade=ease((x-2640.)/330.);
            const double y=mix(z<peak?inset:top,release(z),fade);
            const double along=ease((x-1380.)/34.)*ease((3130.-x)/105.);
            // The first row over the marking is closer to the land.
            // Complete the blend there before the short ramp turns.
            const double leadIn=7.-4.8*ease((1880.-x)/170.);
            const double band=ease((z-land)/leadIn)*ease((720.-z)/(711.-swageZ(x)+10.*run));
            p.y=mix(p.y,y,along*band);
            // Carry the crown into the existing shoulder, easing back
            // into the parent surface below the pull pockets.
            const double carry=ease((x-1435.)/140.)*ease((3020.-x)/185.);
            if(z>=peak&&carry>0.){
                const double rise=724.-peak,s=(z-peak)/rise;
                const double start=mix(crown,release(peak),fade);
                const double lead=.90*(shoulderY-start)/rise;
                const double shoulder=mix(start,shoulderY,ease(s))
                                      +s*(1.-s)*rise*mix(lead,-tangent,s);
                p.y=mix(p.y,shoulder,carry*ease((720.-z)/34.));
            }
        }
    }
}

// A lateral draw alone thins the foot of each steep ramp. Offset
// the existing back net along the bisector of the two adjoining planes.
// Its projection onto either unit normal is the original field draw.
// Blend back to the straight draw before the cut, crown and clip lands.
void followDoorRamp(BodyPanel& panel){
    const auto& net=panel.faces.front().poles;
    auto& back=panel.faces[1].poles;
    for(size_t i=1;i+1<net.size();++i)for(size_t j=1;j+1<net[i].size();++j){
        const V p=net[i][j];
        // Carry the front offset through the hollow. Ease it out on
        // the shallower section, clear of the trailing hem at X2290.
        const double forward=ease((p.x-1390.)/25.)*ease((2275.-p.x)/60.);
        const double aft=ease((p.x-2540.)/130.)*ease((3030.-p.x)/100.);
        const double fade=ease((doorTroughZ(p.x)+20.-p.z)/16.);
        const double weight=(forward+aft)*fade;
        if(weight==0.||p.z<=doorLandZ(p.x))continue;
        const V across=net[i][j+1]-net[i][j-1];
        const V a=normalize(cross(across,p-net[i-1][j]));
        const V b=normalize(cross(across,net[i+1][j]-p));
        V& q=back[i][j];
        const double draw=length(q-p);
        V offset=(a+b)*(draw/(1.+dot(a,b)));
        // At the first free pole the lower neighbour still draws sideways.
        // Restore its missing normal component with the 1:4 ratio of
        // neighbour to centre weights at a uniform cubic knot.
        const V prev=net[i-1][j];
        if(prev.z<=doorLandZ(prev.x))offset+=.25*(draw-dot(a,q-p))*a;
        q=blend(q,p+offset,weight);
    }
}

void doors(std::vector<BodyPanel>& result,const Loft& s,bool finish) {
    for(int i:{0,1}){
        Sheet shell;
        if(finish&&!i)shell.aftRelief=.65;
        // Follow the native cross-car rows through the shoulder and rising
        // lower swage. The returns at the waist vanish beneath the seal.
        // Keep a complete row of poles on the break above the grips so
        // the specular edge remains fair across the rise at the rear door.
        constexpr int vertical=117;
        double turn=(s.height(3446.,771.)-3.8)/12.2;
        auto initial=[&](double k){
            double t=k/107.;
            if(i)t-=.78*(t-turn)*ease((.127-std::abs(t-turn))/.089);
            return t;
        };
        auto level=[&](double x,double t){
            double k=t*vertical;
            double a=initial(std::min(69.,k));
            double v=mix(3.8,16.,a);
            // The wide perforated bead is part of the door stamping.
            // The lower trim conceals it down to the folded hem.
            if(a<.20)v+=(s.height(x,rockers::split(x)+14.)-3.8)*ease(1.-a/.20);
            if(k<=69.){
                // Keep the crease at the same spline station on each leaf,
                // including the steep return below its visible highlight.
                // Resume the original rows before the arch and belt line.
                if(k<=24.||k>=60.||x>=3225.)return v;
                const bool formed=finish&&x>1380.&&x<3100.;
                if(!formed&&k<=28.)return v;
                if(k<=27.&&(!i||x<=2510.))return v;
                if(k<=25.&&x<=2710.)return v;
                double peak=swageZ(x);
                if(finish&&k<52.)peak=mix(doorCrownZ(x),peak,ease((k-48.)/4.));
                auto heightAt=[&](double n){return s.row(x,mix(3.8,16.,initial(n))).z;};
                double z;
                if(k<=41.){
                    z=k<=28.?heightAt(k):mix(heightAt(28.),peak-23.,(k-28.)/13.);
                    if(formed){
                        // Match the turn at row 33 on both leaves.
                        // Introduce the extra rows only aft of the cut,
                        // where the falling crease approaches the sill.
                        auto ramp=[&](double first){
                            if(k<=first)return heightAt(k);
                            const double base=heightAt(first);
                            const double low=std::max(base+7.,doorTroughZ(x));
                            const double down=(k-first)/(33.-first),up=(k-33.)/8.;
                            return k<=33.?mix(base,low,down*(.8+.2*down))
                                         :mix(low,peak-23.,up*(1.22-.22*up));
                        };
                        const double aft=mix(ramp(25.),ramp(24.),ease((x-2710.)/130.));
                        const double station=mix(ramp(27.),aft,ease((x-2510.)/183.));
                        z=mix(z,station,ease((x-1380.)/60.)*ease((3100.-x)/118.));
                    }
                }else if(k<=51.)z=mix(peak-23.,peak+14.,(k-41.)/10.);
                else z=mix(peak+14.,heightAt(60.),(k-51.)/9.);
                return mix(v,s.height(x,z),ease((3225.-x)/131.));
            }
            double top=glassEdge(x)-(i?0.:.5);
            auto w=Waist(x);
            double trim=std::min(w.trim,top-9.);
            double z;
            if(k<=75.)z=mix(s.row(x,v).z,w.centre-30.,(k-69.)/6.);
            else if(k<=93.)z=mix(w.centre-30.,w.centre+25.,(k-75.)/18.);
            else if(k<=97.)z=mix(w.centre+25.,w.crease-1.,(k-93.)/4.);
            else if(k<=99.)z=w.crease+k-98.;
            else if(k<=104.)z=mix(w.crease+1.,trim,(k-99.)/5.);
            else z=mix(trim,top,(k-104.)/13.);
            return s.height(x,z);
        };
        auto edge=[&](int n,double t,double offset){
            double a=posts[n].front().x;
            return solve(a-(n==2?300:80),a+130,0.,[&](double x){
                return x-doorEdge(n,s.row(x,level(x,t)).z,offset);
            });
        };
        double at=-1,fore=0,aft=0;
        auto surface=[&](double t,double u){
            if(t!=at){
                at=t;
                fore=edge(i,t,halfGap);
                aft=edge(i+1,t,-halfGap);
            }
            // More stations across the pull for the integral finger recess.
            double x=mix(fore,aft,u+.114*std::sin(u*pi));
            auto p=s.row(x,level(x,t));
            // Set the two rows of lower clip seats back from the visible
            // skin. The punched area is a recessed ledge beneath the
            // trim, bounded by the rolled edges at the ends of the door.
            if(p.z<402.){
                double drop=ordinate(rocker,x)-p.z;
                double along=ease((x-fore-4.)/33.)*ease((aft-x-4.)/33.);
                double step=ease((drop-1.8)/14.);
                double bead=ease((drop-26.)/8.)*ease((58.-drop)/8.);
                p.y-=(6.15+1.85*bead)*along*step;
            }
            if(finish){
                drawLeaf(p,i!=0,fore);
                liftFold(p,s,i!=0,t*vertical);
                if(i)quarterRelease(p,s);
                fairSide(p,i!=0);
            }
            return pulls::draw(i?p:mirrors::pad(p),!i);
        };
        shell.add(vertical,117,surface);
        if(finish){
            lowerDoorBand(shell.faces.front());
            if(!i)frontShut(shell);
            doorReveal(shell,i,true);
            doorReveal(shell,i+1,false);
        }
        twin(result,shell,i?"Rear door":"Front door",finish?followDoorRamp:nullptr);
    }
}

// The bonnet shuts on the shoulder, outboard of the raised crown line.
// Keep the cut over the lamp on the same surface as the lamp recess.
struct Fore {
    const Loft& s;
    static constexpr double wingAngle=1.89, junction=594, lampZ=846;
    static constexpr double archR=Car::opening(Car::front)+3;
    static constexpr double cutOffset=halfGap+.45;
    double cowl(double y)const{
        return 1111+164*sqr(y/714.)+48*ease((y-705)/130.);
    }
    double nose(double b)const{
        static const Poly leading={{0,.075},{2,.075},{4,.085},{5,.094},{6,.17},
                         {8,.45},{9.5,.78},{10.5,.975},{11.5,1.126},{12.75,1.32}};
        return ordinate(leading,b);
    }
    double rim(double u,double off=0)const{
        // The outer band widens toward the screen. Scale the return
        // by its local slope to hold the opening through the shoulder.
        double unit=17.+7.*ease((u-2.85)/6.55);
        return 12.68+.34*ease((u-1.3)/8.)+off/unit;
    }
    // A fixed brow carries the star. Its back edge intersects the lamp
    // sweep, while the moving hood continues above the lamp to the wing.
    // Fit the plan arc to the overhead view without moving the
    // outer cut away from the lamp corner in the side views.
    static double brow(double y){return 149.+58.*sqr(y/700.);}
    double atBrow(double b,double dx)const{
        return solve(0.,4.,dx,[&](double u){
            V p=s.at(u,centre-b);
            return p.x-brow(p.y);
        });
    }
    double corner(double dx)const{
        return solve(8.,11.,dx,[&](double b){
            V p=s.at(nose(b),centre-b);
            return p.x-brow(p.y);
        });
    }
    double aft(double b)const{
        return solve(7,11,0.,[&](double u){
            V p=s.at(u,centre-b);
            return p.x-cowl(p.y);
        });
    }
    V sideLine(double t,double off=0)const{
        double a=nose(rim(1.3,off)),b=aft(rim(10,off));
        double u=mix(a,b,t);
        return s.at(u,centre-rim(u,off));
    }
    P arc(double a)const{return P{Car::front,Car::centerZ}+polar(archR,a);}
    P joint(double f,double dz)const{
        auto a=arc(wingAngle);
        return {mix(junction,a.x,f),mix(lampZ,a.y,f)+dz};
    }
    void bonnet(std::vector<BodyPanel>& dest)const{
        Sheet cover,header;
        cover.depth=header.depth=11.5;
        // Taper the roll as the two rims approach the narrow lamp tip.
        header.rollScale=[](V p){return 1.-.84*ease((std::abs(p.y)-655.)/47.);};
        const double width=rim(1.3,-halfGap);
        const double tip=corner(halfGap);
        // A finite end face at the nose header corner retains an editable
        // rolled tip instead of a collapsed wing of a triangular patch.
        const double end=corner(-halfGap-5.5);
        header.add(17,54,[&](double t,double h){
            double b=end*(.31*h+.69*h*h);
            return s.at(mix(nose(b),atBrow(b,-halfGap),t),centre-b);
        },true);
        dest.push_back(header.close("Nose header"));
        // Split the net on the exact intersection of lamp and transverse
        // cut. The two exterior spans continue to one common cowl edge.
        auto crown=[&](double t,double h,bool wing){
            double b=wing?mix(tip,width,h):tip*(.31*h+.69*h*h);
            double b1=rim(10,-halfGap)*b/width;
            double u=mix(wing?nose(b):atBrow(b,halfGap),aft(b1),t);
            return s.at(u,centre-b*rim(u,-halfGap)/width);
        };
        for(bool wing:{false,true})cover.add(59,wing?16:49,[&](double t,double h){
            auto p=crown(t,h,wing);
            if(wing||h<=.12||h>=.99||t>=.994)return p;
            // Carry the fold along the hood, then open it towards the
            // windscreen. The roof transition of the underlying body loft
            // otherwise draws the crease inwards before the cowl.
            // Follow the same longitudinal row of the crown net.
            auto a=crown(t,36./49.,false);
            double guide=543.+.08*(a.x-235.)+53.*ease((a.x-885.)/375.);
            double span=ease((h-.12)/.548)*ease((.99-h)/.31);
            double shift=(guide-a.y)*span*ease((a.x-300.)/130.)*ease((.994-t)/.016);
            p.y+=shift;
            p.z-=.037*shift*ease((.76-h)/.17);
            // A cubic run-out holds the shoulder clear of the inner
            // pressing as the crest fades into the fixed hem.
            double r=clamp((t-.85)/.144);
            p.z+=8.*ease((t-.77)/.2)*(1.-r*r*r)*
                     ease((h-.47)/.39)*ease((.99-h)/.13);
            p.z-=bonnet::crownDraw(p,t,h);
            return p;
        },true);
        // The crown and outer strip share a longitudinal join. Use a
        // centred slope at the two tightly spaced poles on either side
        // to carry the draw through the join before closing the sheet.
        auto draw=[](V p){return bonnet::shoulderDraw(p.x,std::abs(p.y));};
        for(size_t i=0;i<cover.faces.size();++i)for(auto& row:cover.faces[i].poles){
            const bool wing=i>=2;
            const auto seam=wing?row.front():row.back();
            for(size_t j=0;j<row.size();++j){
                auto& p=row[j];
                const auto distance=wing?j:row.size()-1-j;
                double z=draw(p);
                if(distance==1||distance==2)z=draw(seam)+.5*(z-draw(seam*2.-p));
                p.z-=z;
            }
        }
        dest.push_back(cover.close("Hood"));
    }
    // The lamp sweeps inboard over the arch. Use the same shoulder
    // for both sides of the wing split. Keep the arch attachment land.
    V shoulder(V p)const{
        double above=std::hypot(p.x-Car::front,p.z-Car::centerZ);
        double corner=ease((p.x-202.)/221.)*ease((742.-p.x)/183.);
        double band=ease((p.z-576.)/151.)*ease((913.-p.z)/59.);
        double width=ease((p.y-824.)/74.);
        double turn=ease((p.x-296.)/86.)*ease((570.-p.x)/136.);
        double toe=ease((p.z-568.)/73.)*ease((751.-p.z)/92.);
        p.z+=18.*turn*toe*ease((p.y-766.)/78.);
        p.y-=(28.+4.6*turn*toe)*corner*band*width*ease((above-454.)/82.);
        return p;
    }
    void fenders(std::vector<BodyPanel>& dest)const{
        // Follow the wheel arc from the lamp cut to the descending rear
        // tangent. The opposite boundary goes across the shoulder then
        // down the A-post shut. Interpolate in the body chart, not a chord
        // through the wheel opening.
        Sheet wing;
        auto tail=sideLine(1,halfGap);
        double endZ=sill(Car::front+archR),endAngle=(endZ-Car::centerZ)/archR;
        double split=.524;
        auto ahead=[&](double h){
            if(h<.745){
                auto a=joint(1-h/.745,cutOffset);
                return P{a.x,s.height(a.x,a.y)};
            }
            auto p=sideLine(0,halfGap);
            double t=(h-.745)/.255;
            return P{mix(junction,p.x,t),mix(s.height(junction,lampZ+cutOffset),centre-rim(1.3,halfGap),t)};
        };
        auto main=[&](double t,double h){
            double a=mix(wingAngle-.006,endAngle,t);
            auto z=arc(std::max(0.,a));
            if(a<0)z.y+=archR*a;
            P inner{z.x,s.height(z.x,z.y)};
            P outer;
            if(t<=split){
                double k=t/split;
                auto point=sideLine(k,halfGap);
                double u=mix(nose(rim(1.3,halfGap)),aft(rim(10,halfGap)),k);
                outer={point.x,centre-rim(u,halfGap)};
            }else{
                double k=(t-split)/(1-split);
                double v=mix(centre-rim(10,halfGap),s.height(1338,sill(1338)),k);
                double x=solve(1300,1450,0.,[&](double x){
                    return x-post(0,s.row(x,v).z)+halfGap;
                });
                x+=ease((.1-k)/.1)*(tail.x-(post(0,tail.z)-halfGap));
                outer={x,v};
            }
            return inner+(outer-inner)*h;
        };
        const auto lamp=ahead(.745),tip=ahead(1.);
        wing.add(129,54,[&](double t,double h){
            auto q=main(t,h);
            if(t<.32)q+=(ahead(h)-main(0,h))*ease(1.-t/.32);
            auto p=s.row(q.x,q.y);
            double seat=ease((p.x-1272.)/23.)*ease((1351.-p.x)/14.)*ease((355.-p.z)/16.);
            p.y-=3.3*seat;
            auto edge=shoulder(p);
            // At the door cut, let the lower cheek turn into the
            // arch above the hollow. Leave the rolled edge on its datum.
            if(p.z>360.&&p.z<626.){
                const double u=post(0,p.z)-halfGap-p.x;
                const double h=p.z-swageZ(p.x);
                const double turn=ease((h+19.)/18.);
                const double lower=.38*sideBell(u/22.);
                const double arch=-.034*ease((626.-p.z)/36.);
                const double fall=(turn*arch-cheekPitch(h))*u*sideBell(u/45.);
                edge.y+=((1.-turn)*lower+fall)*ease((p.z-360.)/42.)*ease((u-.2)/1.7);
            }
            // Keep the lamp, wheel land and both panel returns on their
            // shared cuts. Let the arch relief die into the upper wing.
            double fade=ease((t-.0025)/.008)*ease((1335.-q.x)/225.)*
                        ease((h-.006)/.08)*ease((.994-h)/.025);
            if(fade==0.||p.z<=626.)return edge;
            auto section=[&](double v){
                auto r=s.at(s.along(q.x,v),v);
                return shoulder(wingSection(r));
            };
            auto a=section(q.y);
            // Join flank and bonnet charts along their section tangents.
            // Use physical height so the change in knot spacing at the
            // rail does not print a second line through the fender.
            // The lower end follows the lamp cut until the full
            // flank is available. Smooth the turn onto that flank.
            constexpr double flank=13.44;
            double high=centre-rim(s.along(q.x,rail+1.),halfGap);
            double along=(q.x-lamp.x)/(tip.x-lamp.x);
            double d=mix(lamp.y,tip.y,along)-flank;
            double low=flank+.5*(d+std::hypot(d,.165));
            if(high-low>.08&&q.y>low&&q.y<high){
                V b=section(low),c=section(high);
                V db=section(low+.025)-b,dc=c-section(high-.025);
                double height=c.z-b.z;
                if(height<=0.||db.z<=0.||dc.z<=0.)return edge;
                double u=(a.z-b.z)/height;
                double m=height*db.y/db.z,n=height*dc.y/dc.z;
                // Shorten the lower tangent where the lamp narrows
                // the section and carry the upper roll to the tip.
                double flare=ease((736.-q.x)/171.);
                m=mix(m,.51*(c.y-b.y),flare);
                n*=1.+.1*flare;
                a.y=mix(b.y,c.y,ease(u))+u*(1.-u)*((1.-u)*m-u*n);
            }
            edge.y=mix(edge.y,a.y,fade);
            // Match the crown along the cut. Fade before the lamp and
            // door corners to preserve both ends of the fender.
            double rise=ease((q.x-420.)/173.)*ease((1335.-q.x)/225.);
            edge.z+=(.32+.25*ease((q.x-640.)/470.))*rise*ease((h-.79)/.185);
            return edge;
        });
        frontShut(wing);
        doorReveal(wing,0,false);
        twin(dest,wing,"Front fender");
    }
    void bumper(std::vector<BodyPanel>& dest)const{
        Sheet cover;
        cover.depth=11;
        // The painted cover makes a narrow rise between SmartZone and each
        // lamp. Stations are densest either side of that rise and at the
        // swept tip of the headlight. U=-14 is the centre of the nose.
        static const Poly outline={{-14,541},{-13.5,541},{-13,542},{-12.83,543},{-12.66,548},
             {-12.29,575},{-11.81,607},{-11.51,617},{-11.41,626},{-11.34,681},{-11.31,726},
             {-11.27,749},{-11.23,751},{-11.17,749},{-11.12,715},{-11.06,691},{-10.95,687},
             {-8.53,687},{-8,683},{-7.66,676},{-6.35,636},{-5.7,619},{-5.31,618},
             {-3.74,625},{-2.02,630},{-1.48,636},{-1.05,659},{-.41,700},
             {0,731},{.47,750},{.94,774},{1.49,799},{1.95,816.3}};
        const double tip=s.along(402.,s.height(402.,816.3));
        Poly path;
        double run=0;
        V prev{};
        for(auto a:outline){
            if(a.x>0)a.x*=tip/outline.back().x;
            auto p=s.end(a.x,a.y);
            if(!path.empty())run+=std::max(17.,length(p-prev));
            path.push_back({run,a.x});
            prev=p;
        }
        // One continuous opening, including the two rising fog pockets.
        // Charts are split at the upper corners and below the undercut.
        // This lets the grille flare out under each painted side blade.
        constexpr double turn=-.62,toe=-4.56,lip=-7.8;
        constexpr double sillZ=284.,lipZ=302.,bladeZ=353.,heelZ=292.;
        constexpr double lowerZ=315.,upperZ=551.;
        const double divide=ordinate(path,turn,1);
        const int first=int(std::round(147*divide/run)),rest=147-first;
        // As the cover rises above the cooling duct, the span between
        // the lamp and the wheel narrows. Move the top around the side
        // while retaining the forefoot and the intake boundaries.
        auto reach=[](double z){
            static const Poly run{{570.,0.},{600.,18.},{622.,88.},{645.,124.},
                                 {707.,147.},{777.,170.},{843.3,junction-402.}};
            return 402.+ordinate(run,z);
        };
        auto bend=[&](double u,double z){
            double seam=s.end(0,z).x;
            if(u<=0.){
                auto p=s.end(u,z);
                if(p.x<.08)p.x=0;
                if(u<-3.8||z<=570.)return p;
                // Advance in the local surface chart through the
                // almost vertical tangent at the corner of the cover.
                double a=u+ease((u+3.8)/3.8)*(reach(z)-402.)/32.;
                return a<=0.?s.end(a,z):s.side(seam+a*32.,z);
            }
            return s.side(seam+(402.-seam)*u/tip+reach(z)-402.,z);
        };
        static const Poly fogBase={{toe,bladeZ},{-4.40,352},{-4.1,345},{-3.22,326},{-2.29,311},
                            {-1.81,306},{-1.28,304},{-.98,305},{-.78,308},{turn,lowerZ}};
        auto front=[&](double u,double z,double h=0.){
            if(z<438. && u>toe && bend(u,sillZ).x>216.){
                // Re-register the common end and side charts before
                // rolling the free edge on the painted shell.
                double x=bend(u,sillZ).x;
                double stop=u<turn ? ordinate(fogBase,u) : mix(lowerZ,438.,ease((x-330.)/72.));
                double lift=p2::nose::paintBreak(x)-sillZ;
                for(int pass=0;pass<4;++pass)
                    lift=p2::nose::paintBreak(x)-sillZ-p2::nose::heel(bend(u,sillZ+lift).x)
                         *p2::nose::pocketLift(sillZ+lift);
                z=p2::nose::chinRow(z,lift,stop);
            }
            V p=bend(u,z);
            // Keep the rolled edge beside the fog insert in its own chart.
            double across=ease((u+10.35)/2.95)*ease((-.37-u)/2.35);
            double line=552.+39.*clamp((u+11.)/10.);
            double below=clamp((line+2.-z)/81.);
            double relief=ease((line+10.-z)/14.)*(1.-below)*ease((z-line+83.)/55.);
            double t=clamp((u+12.)/12.);
            auto normal=normalize(V{-1.+.73*t,.12+.88*t,0.});
            double edge=4.85*relief*across;
            p+=normal*edge;
            // Move the aperture rails before building their returns and
            // fitting the lenses. The fixed grille and wing tips do not move.
            double outside=ease((u+6.9)/3.75);
            double raised=mix(p2::nose::centerLift(z),p2::nose::pocketLift(z),outside);
            double noseRise=mix(ease((u+11.1)/2.66),ease((u+11.31)/.385),ease((z-596.)/74.));
            double lamp=noseRise*ease((.76-u)/1.56);
            double low=raised*ease((519.+85.*outside-z)/83.);
            double high=(p2::nose::beamHeight(z)-z)*lamp;
            p.z+=p2::nose::heel(p.x)*mix(low,high,ease((z-428.-78.*outside)/84.));
            // Establish the lower facet in physical height after raising
            // the lens. Follow the front diagonal past the outer reflector.
            if(h>0. && h<1.){
                double g=p.x+p.y-(normal.x+normal.y)*edge;
                double level=616.+0.028*(g-540.);
                double d=p.z-level;
                double width=d<0?99.:37.;
                double draw=5.1*sqr(std::max(0.,1.-std::hypot(d,3.)/width));
                double span=ease((g-549.)/114.)*ease((1200.-g)/169.);
                double run=ease((h-.01)/.15)*ease((.99-h)/.14);
                p+=normal*((draw*span-edge)*run);
            }
            return shoulder(p);
        };
        auto high=[&](double u){return ordinate(outline,u>0?u*outline.back().x/tip:u)+27.*ease(u/tip);};
        static const Poly fogTop={{-14,393},{-5.2,393},{toe,395},{-4.44,398},{-4.29,405},
            {-2.4,511},{-1.60,557},{-1.29,570},{-1.07,574},{-.87,571},{-.71,564},{turn,upperZ}};
        auto innerU=[&](double t){return ordinate(path,t*divide);};
        auto outerU=[&](double t){return ordinate(path,mix(divide,run,t));};
        // Each span is reflected in Y. The first four faces are also the
        // unchanged lower boundaries of the SmartZone and lamp openings.
        constexpr int topN=32,middleN=26,lowN=8,footN=4,flangeN=29;
        cover.add(first,topN,[&](double t,double h){
            double u=innerU(t);
            // Ease into the narrow finger between the shield and lamps.
            // Carry its steep tangent only near the top of the panel.
            double z=high(u);
            // Fan the stations off the intake crest before sweeping aft.
            // Carrying the full crest slope to the shelf makes the knot
            // lines almost parallel at the join beside the fog light.
            double base=ordinate(fogTop,u);
            double relax=(base-upperZ)*1.72*ease((u+1.77)/.87);
            return front(u,mix(base,z,h)-((z-540)*ease((-5.-u)/3.)+relax)*h*(1.-h),h);
        },true);
        cover.add(rest,topN,[&](double t,double h){
            double u=outerU(t);
            return front(u,mix(upperZ,high(u),h),h);
        },true);
        // Outer jamb from the headlamp to the lower return.
        for(auto [n,low,up]:{std::tuple{middleN,lowerZ,upperZ},
                             {lowN,heelZ,lowerZ},{footN,sillZ,heelZ}}){
            cover.add(rest,n,[&](double t,double h){return front(outerU(t),mix(low,up,h));},true);
        }
        // The narrow lower edge is continuous even behind the undercut.
        cover.add(65,footN,[&](double t,double h){
            return front(mix(-14.,lip,.28*t+.72*t*t),mix(sillZ,lipZ,h));
        },true);
        cover.add(flangeN,footN,[&](double t,double h){
            return front(mix(lip,toe,t),mix(sillZ,lipZ,h));
        },true);
        cover.add(flangeN,lowN,[&](double t,double h){
            double u=mix(lip,-10.39,h);
            return front(mix(u,toe,t),mix(lipZ,bladeZ,h));
        },true);
        cover.add(32,footN,[&](double t,double h){
            return front(mix(toe,turn,t),mix(sillZ,mix(lipZ,heelZ,t),h));
        },true);
        // A separate patch at the sloping underside of each fog pocket.
        // Its leading edge must match the side blade, so split that blade
        // at the same number of spans.
        cover.add(32,lowN,[&](double t,double h){
            double u=mix(toe,turn,t);
            return front(u,mix(mix(lipZ,heelZ,t),ordinate(fogBase,u),h));
        },true);
        // Continue each of the four height bands to the wheel opening.
        // End the offset cut on the wheel arc. A vertical offset alone
        // moves the corner forward, opening a wedge below the fender.
        double zTop=joint(0,-cutOffset).y;
        double corner=solve(0.,1.,-archR,[&](double t){
            auto p=joint(t,-cutOffset);
            return -std::hypot(p.x-Car::front,p.y-Car::centerZ);
        });
        double dz=joint(corner,-cutOffset).y-joint(1,-cutOffset).y;
        for(auto [n,a,b]:{std::tuple{footN,sillZ,heelZ},{lowN,heelZ,lowerZ},
                           {middleN,lowerZ,upperZ},{topN,upperZ,zTop}}){
            cover.add(18,n,[&](double t,double h){
                double k=(mix(a,b,h)-sillZ)/(zTop-sillZ);
                double lift=dz*ease((k-.82)/.18);
                double z=mix(sillZ,joint(1,-cutOffset).y,k)+lift;
                double x=wheelX(Car::front,z,-1);
                double at=mix(reach(mix(a,b,h)),x,t);
                double height=mix(sillZ,joint(t,-cutOffset).y,k)+lift*t;
                double z1=p2::nose::chinRow(height,p2::nose::paintBreak(at)-sillZ,438.);
                auto panel=s.side(at,z1);
                // Match the rolled edge on the two different knot grids.
                panel.y+=.30*ease((k-.865)/.117)*ease((at-junction)/43.);
                return shoulder(panel);
            },true);
        }
        // The lamp rise compresses the knot lines at the intake crest.
        // Fair depth across two internal joins. Preserve height and the
        // front 45 degree projection, the turned edges and every seam.
        // Leave a differently sampled design alone.
        static_assert(topN==32);
        if(first==129 && rest==18){
            auto fair=[&](size_t strip,size_t start,size_t count,size_t offset){
                for(size_t side=0;side<2;++side){
                    auto& rows=cover.faces.at(strip+side).poles;
                    for(size_t i=0;i<count;++i)for(size_t j=0;j<29;++j){
                        auto& p=rows.at(i+start).at(j+4);
                        double d=p2::nose::lampShelf[i+offset][j]*.0001;
                        p.x-=d;
                        p.y+=side?-d:d;
                    }
                }
            };
            fair(0,118,16,0);
            fair(2,0,23,15);
            fair(26,0,9,37);
        }
        dest.push_back(cover.close("Front bumper cover"));
    }
};
void frontPanels(std::vector<BodyPanel>& dest,const Loft& s) {
    Fore f{s};
    f.bonnet(dest);
    f.fenders(dest);
    f.bumper(dest);
}

// Liftback hem around the backlight, through the deck break and down
// between the lamps. Terminate the bumper at a separate recessed edge.
enum class AftProfile { Body, LampDatum };
struct Aft {
    const Loft& s;
    static constexpr double hingeY=615,lampDatum=669;
    AftProfile profile=AftProfile::Body;
    double lipY=profile==AftProfile::LampDatum?lampDatum:635.5;
    static constexpr double corner=4186,baseZ=824;
    static double hinge(double y){return 3460.-17*sqr(y/hingeY);}
    V lip(double y)const{
        double v=solve(0,14,y,[&](double b){return s.at(last,centre-b).y;});
        return s.at(last,centre-v);
    }
    // Register the two lips at common X stations. Blend to their own
    // ends only at the header and deck break so the reveal stays even.
    double flankX(double t,double offset)const{
        double tip=lip(lipY+offset).x;
        if(profile==AftProfile::LampDatum)return mix(hinge(hingeY)-offset,tip,t);
        double end=lip(lipY).x;
        return mix(hinge(hingeY),end,t)-offset*ease(1.-t/.09)
            +(tip-end)*ease((t-.95)/.05);
    }
    V flank(double t,double offset)const{
        auto p=s.above(flankX(t,offset),flankY(t)+offset);
        if(s.target==SeamTarget::Assembly)surround(p);
        return p;
    }
    double flankY(double t)const{
        if(profile==AftProfile::LampDatum)return mix(hingeY,lipY,t+.14*std::sin(t*pi));
        double edge=hingeY+t*(5.+t*(28.+42.*t));
        return mix(edge,lipY,ease((t-.72)/.28));
    }
    // Estimated height corrections from the installed glass sections.
    // Use one field on both sides of the shut, before rolling either lip.
    // Fade to zero at the fixed roof and before reaching the lamp shelf.
    void surround(V& p)const{
        double x=p.x,y=std::abs(p.y);
        if(profile==AftProfile::LampDatum||x<3468.||x>4432.||y>744.||p.z<1077.)return;
        double header=4.15*(1.-ease((y-198.)/345.))*ease((x-3468.)/104.)*ease((3660.-x)/96.);
        double side=ease((x-3522.)/94.)*ease((4224.-x)/181.)*ease((p.z-1077.)/25.)
            *(.95+2.20*std::exp(-sqr((x-3818.)/85.))+1.35*std::exp(-sqr((x-3936.)/143.)));
        double deck=(2.35-10.65*ease((y-45.)/505.))*ease((x-4145.)/99.)*ease((4432.-x)/191.);
        p.z+=(header+side)*ease((744.-y)/116.);
        p.z+=deck*ease((713.-y)/138.)*ease((p.z-1077.)/25.);
    }
    // Continue the nearly upright lower liftback below the light bar.
    // The two side views constrain its silhouette. Depth and the runout
    // beneath each fixed lamp are estimates in the assembly frame.
    double setback(V p)const{
        double y=std::abs(p.y);
        if(profile==AftProfile::LampDatum||s.target==SeamTarget::PrintBlank||
           y>=712.||p.z>=807.)return 0.;
        auto at=[&](double z){return s.end(s.tailU(y,z),z).x;};
        double depth=807.-p.z,x=at(807.),rake=.04+.12*ease((y-240.)/315.);
        // Relax the slope beneath the bar without reversing the highlight.
        double runout=at(799.)-x-8.*rake;
        x+=rake*depth+runout*std::tanh(depth/8.);
        return (p.x-x)*ease((712.-y)/78.);
    }
    static double bottom(double y){
        return 725.+2.*sqr(y/600.)+12.*std::pow(y/600.,20);
    }
    // Above the optic the split rises almost straight to the lip.
    // Keep the foot of the split on its original lower-tail reference.
    double width(double t)const{
        double k=clamp((t-.72)/.28);
        double rise=profile==AftProfile::LampDatum?42.*ease((t-.73)/.27):(lipY-627.)*k*(1.4-.4*k);
        return 627.-27.*std::pow(1.-t,17)+rise;
    }
    V tailPoint(double t,double u,double offset)const{
        double y=(width(t)+offset)*u;
        double reach=mix(lampDatum,lipY,ease((t-.72)/.28));
        auto top=lip((reach+offset)*u);
        if(t==1)return top;
        double z=mix(bottom(600*u)-offset,top.z,t);
        V p=s.end(s.tailU(y,z),z);
        p.x-=setback(p);
        return p;
    }
    void liftback(std::vector<BodyPanel>& dest)const{
        Sheet hatch;
        hatch.depth=12;
        // Clearance for an independently removable pane and perimeter seal.
        auto light=[](double u,double t){
            double bow=49.*std::pow(u,20);
            double x=mix(3566-17*u*u+bow,4262-33*u*u-bow,t);
            double y=mix(576.,638.65,t)+.4*std::sin(2.*pi*t)+2.64*sqr(std::sin(pi*t));
            return P{x,y*u};
        };
        auto head=[&](double u){
            double y=(hingeY-halfGap)*u;
            return P{hinge(hingeY*u)+halfGap,y};
        };
        constexpr int across=46;
        hatch.add(across,15,[&](double u,double r){
            auto p=head(u)+(light(u,0)-head(u))*r;
            return s.above(p.x,p.y);
        },true);
        // Follow the bend across the narrow side of the aperture. A
        // straight chord here runs into the lower corner of the seal.
        double begin=hinge(hingeY)+halfGap,end=lip(lipY-halfGap).x;
        auto sidePoint=[&](double t,double r){
            auto in=light(1,t);
            double u=(in.x-begin)/(end-begin);
            double y=mix(flankY(t)-halfGap,in.y,r);
            double bend=flankY(mix(t,u,r))-mix(flankY(t),flankY(u),r);
            y+=ease((t-.28)/.28)*bend;
            return P{mix(flankX(t,-halfGap),in.x,r),y};
        };
        hatch.add(55,15,[&](double t,double r){
            auto p=sidePoint(t,r);
            return s.above(p.x,p.y);
        },true);
        hatch.add(across,15,[&](double u,double r){
            auto out=lip((lipY-halfGap)*u);
            auto in=light(u,1);
            double dy=sidePoint(1,r).y-mix(lipY-halfGap,light(1,1).y,r);
            auto p=s.above(mix(out.x,in.x,r),mix(out.y,in.y,r)+dy*ease((u-.72)/.28));
            // Gently crown the painted span between the rear fold (r=0)
            // and the glass seat (r=1). Leave both ends and the outboard
            // junctions on the original sheet. Estimated rise of 1 mm.
            if(profile==AftProfile::Body){
                double t=clamp((r-.20)/.60);
                p.z+=sqr(4.*t*(1.-t))*ease((.84-u)/.72);
            }
            return p;
        },true);
        hatch.add(across,69,[&](double u,double t){
            auto p=tailPoint(t,u,-halfGap);
            // A shallow seat under the removable cross-car optic.
            p.x-=liftbackRelief(p.y,p.z);
            p.x-=4.8*ease((p.z-807)/18.)*ease((879-p.z)/17.);
            return p;
        },true);
        for(auto& patch:hatch.faces)for(auto& row:patch.poles)for(auto& p:row)
            surround(p);
        dest.push_back(hatch.close("Liftback"));
    }
    // The leading roof pressing turns under the fixed rail, then back
    // inboard below the panorama corner. These are estimated forming
    // stations in body mm. Retain the existing roll at the very end and
    // the two sheet boundaries along the entire return.
    static void panoramaFlange(Patch& wall){
        if(wall.name!="Return"||wall.poles.front().front().x>=2000.||
           wall.poles.back().front().x<=2000.)return;
        for(auto& row:wall.poles){
            const auto p=row.front(),q=row.back();
            if(p.x<2050.||p.x>=2091.95)continue;
            const double hand=std::copysign(1.,p.y);
            if(p.x<2080.){
                // Swing the free edge aft as the side rebate narrows.
                V knee,tip;
                if(p.x<2060.){knee={2058.,590.5,1384.6};tip={2076.,602.,1382.7};}
                else if(p.x<2070.){knee={2067.,589.1,1388.9};tip={2099.,599.,1386.95};}
                else {knee={2075.,588.7,1390.4};tip={2103.,591.65,1389.3};}
                knee.y*=hand;tip.y*=hand;
                auto reach=[&](double t,double down){return blend(knee,tip,t)-V{0.,0.,down};};
                auto inside=knee+V{0.,q.y-p.y,-1.};
                row={p,blend(p,knee,.5),reach(0.,-.8),reach(.08,0.),reach(.55,0.),
                     tip,reach(1.,1.4),reach(.55,1.3),reach(.02,1.3),
                     inside,blend(q,inside,.45),q};
                continue;
            }
            // The rolled end doubles back below the seal. Shape both
            // faces independently through the bend and ease into the
            // transverse roll without disturbing its shared edge.
            std::array<V,10> bend;
            if(p.x<2087.)bend={{
                {2080.,588.7,1398.},{2079.,588.75,1391.},{2081.,589.,1390.4},
                {2088.9,589.65,1390.1},{2096.8,588.55,1389.6},{2097.5,589.95,1389.25},
                {2089.,588.85,1389.25},{2081.95,587.,1390.15},
                {2077.,585.7,1390.5},{2078.7,585.1,1393.4}}};
            else if(p.x<2091.)bend={{
                {2087.,588.85,1400.},{2084.,588.85,1393.},{2083.5,588.75,1391.6},
                {2083.,588.45,1390.9},{2086.25,588.05,1391.1},{2086.15,581.55,1391.25},
                {2082.9,586.65,1389.75},{2080.6,587.1,1390.45},
                {2079.2,587.65,1392.45},{2080.1,587.8,1396.1}}};
            else bend={{
                {2089.,588.8,1402.},{2085.,588.75,1400.},{2083.,588.65,1399.},
                {2079.9,588.5,1398.8},{2080.05,588.75,1398.35},{2080.75,589.15,1397.1},
                {2081.05,588.,1397.75},{2082.35,588.05,1398.1},
                {2083.35,587.95,1398.5},{2086.45,587.65,1398.25}}};
            for(size_t i=0;i<bend.size();++i){
                bend[i].y*=hand;
                row[i+1]=bend[i];
            }
        }
    }
    void header(std::vector<BodyPanel>& dest)const{
        Sheet front,roof;
        front.depth=roof.depth=12;
        // A separate cross-car panel spans the gap between the two glazings.
        front.add(40,14,[&](double t,double u){
            double x=mix(1857.+109.*t*t,2025.+67.*t*t,u);
            double y=(roofRailY(x)-4.3)*t;
            auto p=s.above(x,y);
            // Fair the shoulders into the two panes. Keep the plan
            // stations and fade out at the two fixed side returns.
            double t2=t*t;
            double leading=.55+t2*(28.5-7.*t2);
            double trailing=.9+13.6*t2;
            p.z+=4.5*(1.-t2)-mix(leading,trailing,u)*(1.-std::pow(t,8));
            // Carry the last part of the screen shoulder into the side
            // roll. Fade the estimated lift before the panorama shoulder.
            p.z+=.28*ease((t-.93)/.065)*ease((.25-u)/.15);
            // Fair the trailing shoulder into the last part of the glass arc.
            p.z+=.63*ease((t-.90)/.10)*ease((u-.5)/.35);
            return p;
        },true);
        auto leadingPanel=front.close("Roof leading panel");
        // Preserve the outer and inner sheets. Give the screen rebate
        // and its return room for two bends and a rounded free edge.
        // Insert two knots per span on every adjoining edge, including
        // the unchanged panorama roll, so the CAD boundaries still match.
        for(auto& wall:leadingPanel.faces)if(wall.name=="Return"){
            const bool aftEdge=wall.poles.front().front().x>2000.&&wall.poles.back().front().x>2000.;
            for(auto& row:wall.poles){
                if(row.size()!=6)throw std::logic_error("Unexpected front roof return");
                std::vector<double> knots{0,0,0,0,3,6,9,9,9,9};
                for(double t:{1.,2.,4.,5.,7.,8.}){
                    auto pos=std::upper_bound(knots.begin(),knots.end(),t);
                    int j=int(pos-knots.begin())-1;
                    const V next=row[j];
                    row.insert(row.begin()+j,next);
                    for(int k=j;k>j-3;--k)
                        row[k]=blend(row[k-1],row[k],(t-knots[k])/(knots[k+3]-knots[k]));
                    knots.insert(pos,t);
                }
                const auto p=row.front(),q=row.back();
                const double hand=std::copysign(1.,p.y);
                // Turn the toe out under the post as the glass edge ends.
                // Retract it before rising back to the panorama shoulder.
                const double forward=ease((1992.-p.x)/26.);
                const double weight=ease((2085.-p.x)/28.);
                if(aftEdge||!weight)continue;
                const double side=std::max(1.-forward,ease((std::abs(p.y)-582.)/23.));
                const double bow=sqr(p.y/606.);
                // Carry the corner around the post. Give the longer toe
                // more fall to pass under the rail without moving its root.
                const V toe{-forward*(13.-2.*bow+28.*side),hand*side*(11.+3.4*forward)*sqr(weight),0.};
                // Keep the centre shallow above the headliner. The outer
                // flanges drop below the rail. Depths and reach are estimates.
                const double centre=1.-ease((std::abs(p.y)-265.)/100.);
                const double seat=mix(10.1-.8*bow,8.74,centre)+side*(6.0+5.85*ease((p.x-2015.)/49.));
                const double fall=mix(2.6,.32,centre)+16.*forward*side;
                auto end=[&](double t,double down){
                    return p+toe*t-V{0.,0.,seat+fall*t+down};
                };
                const double back=p.z-q.z;
                const Loop folded{p,p-V{0.,0.,seat*.50},end(0.,-.8),end(.08,0.),
                    end(.55,0.),end(1.,0.),end(1.,1.4),end(.55,1.3),end(.02,1.3),
                    q-V{0.,0.,seat+.95-back},q-V{0.,0.,(seat+.85-back)*.4},q};
                for(size_t i=1;i+1<row.size();++i)row[i]=blend(row[i],folded[i],weight);
            }
        }
        for(auto& wall:leadingPanel.faces)panoramaFlange(wall);
        dest.push_back(std::move(leadingPanel));
        roof.add(52,13,[&](double t,double u){
            double y=mix(553.7,hingeY-halfGap,ease(u+.09*ease((u-.2)/.35)*ease((1.-u)/.27)))*t;
            double rearmost=hinge(hingeY*t)-halfGap;
            auto p=s.above(mix(panoRearX(t)+7.5,rearmost,u),y);
            // Ease the front shoulder into the rolled panorama edge.
            // Keep the centre saddle and the hatch-facing flange fixed.
            p.z+=.52*ease((t-.72)/.28)*(1.-ease(u/.64));
            p.y=roofplan::shift(p.y,roofplan::tail(p.x));
            return p;
        },true);
        auto bridge=roof.close("Roof header");
        // Carry the folded lateral edge out under the side rail up to
        // the fixed channel. Leave both cross-car rolls and the original
        // endpoints of each return section common to the primary sheets.
        for(auto& wall:bridge.faces){
            if(wall.name!="Return")continue;
            auto& rows=wall.poles;
            const V start=rows.front().front();
            if(key(start)!=key(bridge.faces[0].poles.back().front())&&
               key(start)!=key(bridge.faces[1].poles.back().front()))continue;
            for(auto& r:rows){
                const V edge=r.front();
                // Finish the side lap at the actual turn into the aft wall.
                // Keep the common end section intact at both corners.
                const double rail=ease((3404.-edge.x)/20.);
                const double turn=ease((edge.x-3393.)/12.)*ease((rows.back().front().x-edge.x)/4.25);
                const double lap=ease((edge.x-start.x)/3.)*std::max(rail,turn);
                if(lap==0.)continue;
                if(r.size()!=6)throw std::logic_error("Unexpected roof return profile");
                const double hand=std::copysign(1.,edge.y);
                auto set=[&](int i,double y,double down){
                    r[i]=blend(r[i],edge+V{0.,hand*y,-down},lap);
                };
                // Dip under the rail as its plan curve opens out. The
                // estimated section gains the same reach and drop in mm.
                const double dip=3.5*ease((edge.x-3393.)/20.);
                const double reach=9.0-4.5*ease((edge.x-3330.)/29.)+dip;
                set(1,-1.25,12.65+dip);
                set(2,reach,11.45+dip);
                set(3,reach,13.45+dip);
                set(4,-1.,13.45+dip);
            }
        }
        // Estimated fixed gutter. Subdivide the existing cubic wall sections
        // without changing their shape, so every joined end keeps the same
        // parameterization. Only the two aft walls turn under the lid.
        auto refine=[](Path& r){
            if(r.size()!=6)throw std::logic_error("Unexpected gutter profile");
            std::vector<double> knots={0.,0.,0.,0.,1.,2.,3.,3.,3.,3.};
            for(int j=1;j<18;++j){
                if(j%6==0)continue;
                double t=j/6.;
                int k=int(std::upper_bound(knots.begin(),knots.end(),t)-knots.begin())-1;
                r.insert(r.begin()+k,r[k]);
                for(int i=k;i>k-3;--i)
                    r[i]=blend(r[i-1],r[i],(t-knots[i])/(knots[i+3]-knots[i]));
                knots.insert(knots.begin()+k+1,t);
            }
        };
        auto run=[](double y){return ease((612.-std::abs(y))/4.);};
        auto draft=[&](V& p,double y){p.x-=(2.3+1.4*ease((std::abs(y)-600.)/9.))*run(y)*ease((p.x-3424.)/15.);};
        for(auto& f:bridge.faces){
            if(f.name.starts_with("Inner ")){
                for(auto& r:f.poles)for(auto& p:r)draft(p,r.back().y);
                continue;
            }
            if(f.name!="Return")continue;
            auto start=key(f.poles.front().front());
            bool aft=start==key(bridge.faces[0].poles.back().back())||
                     start==key(bridge.faces[1].poles.back().back());
            for(auto& r:f.poles){
                refine(r);
                if(!aft)continue;
                V e=r.front();
                double y=std::abs(e.y),w=run(y);
                double corner=ease((y-410.)/150.);
                double fork=ease((69.-std::abs(y-341.))/39.);
                double drop=ease((y-585.)/15.);
                // Lower the hem as it turns under the outer lid corner.
                // Extra reach alone crowds the lid midway through opening.
                double z=1354.2+4.8*fork-6.0*corner-27.*drop;
                // Extend only the low outer end of the landing. Keep the
                // shorter inboard shoulder below the moving inner pressing
                // and taper back into the shared return at the side rail.
                const double landing=44.*drop+57.*ease((y-592.)/8.);
                double span=mix(4.5,24.75-4.25*fork-2.*corner+landing,ease((609.5-y)/8.5));
                double fan=std::copysign(12.5*ease((y-574.)/22.)*ease((612.-y)/11.),e.y);
                const double shoulder=4.*ease((y-578.)/11.)*ease((600.-y)/10.);
                double end=ease((y-596.)/12.);
                double g=.85+1.1*drop;
                auto set=[&](int i,double x,double h,double flare=0.){
                    double relief=ease(i/2.)*ease((7.-i)/4.);
                    // Lower just the nose beside the moving pressing.
                    // Leave room at the root for the fixed pocket return.
                    h-=shoulder*ease((i-6.)/2.)*ease((14.-i)/2.);
                    r[i]=blend(r[i],V{e.x+x+2.*end*relief,r[i].y+flare*fan,h},w);
                };
                // Roll away from the swept leading edge, relieve both hinge
                // forks and carry the round hem down the side of the pocket.
                set(1,-.85,e.z-3.45);set(2,-2.15,e.z-9.35);set(3,-4.,e.z-16.);
                set(4,-4.5,z+10.);set(5,-4.25,z+4.+g);set(6,-2.7,z+g+.3);
                set(7,-.1,z+g,.25);set(8,span-2.*g,z+g,1.);
                set(9,span-.5*g,z+g,1.);set(10,span+.25*g,z,1.);
                set(11,span-.5*g,z-g,1.);set(12,span-2.*g,z-g,1.);
                set(13,-.1,z-g,.25);set(14,-4.1,z-g);set(15,-5.85,z+3.4);
                set(16,-6.1,z+10.);set(17,-5.5,e.z-16.);
                set(18,-4.65,e.z-13.3);set(19,-3.7,e.z-10.35);
                // Fold the underside outboard where the lip rolls to the jamb.
                for(int i=3;i<20;++i){
                    double roll=ease((i-8.)/4.)*ease((20.-i)/4.);
                    double curl=ease((i-3.)/4.)*ease((11.-i)/3.);
                    double inset=.75*curl*ease((612.75-y)/.75);
                    r[i].y+=std::copysign(1.,e.y)*end*(2.*roll*w-inset);
                }
                draft(r.back(),r.back().y);
            }
        }
        dest.push_back(std::move(bridge));
    }
    static double wheelCorner(){
        return wheelX(Car::rear,708,1);
    }
    static double joint(double x){
        static const Poly cut={{wheelCorner(),708},{3850,710},{3932,713},{3995,717},{4015,721},
                              {4037,730},{4060,746},{4122,799},{4154,823},{corner,baseZ}};
        return ordinate(cut,x);
    }
    // The tail and side lofts share one internal station below the lamp.
    // Bridge that join in plan, keeping X and height, including the draw
    // above the reflector. Pin both boundary rows: they drive other parts.
    static void fairCorner(Patch& side,Patch& end){
        auto pole=[&](int i,size_t j)->V&{
            auto& grid=i<0?side.poles:end.poles;
            return grid[grid.size()-1-std::abs(i)][j];
        };
        auto& join=end.poles.back();
        for(size_t j=1;j+1<join.size();++j){
            double v=(join[j].z-join.front().z)/(join.back().z-join.front().z);
            // Nest cubic spans from the two close lip poles out to the
            // undisturbed chords. The wider spans recede first at the
            // rolled edges. The runout is a modelling assumption.
            double taper=std::cbrt(4.*v*(1.-v)),weight=1.;
            for(int n=2;n<=7;++n,weight*=taper){
                auto a=pole(-n,j),b=pole(n,j),l=pole(-n-1,j),r=pole(n+1,j);
                double h=b.x-a.x,m=(a.y-l.y)/(a.x-l.x),k=(r.y-b.y)/(r.x-b.x);
                for(int i=1-n;i<n;++i){
                    auto& p=pole(i,j);
                    double u=(p.x-a.x)/h;
                    double y=mix(a.y,b.y,u*u*(3.-2.*u))+h*u*(1.-u)*(m*(1.-u)-k*u);
                    p.y=mix(p.y,y,weight);
                }
            }
        }
        // The two rows climb at different rates. Project the common
        // endpoint along Y onto the plane of their two crossing chords.
        const auto line=join;
        for(size_t j=1;j+1<join.size();++j){
            V l=pole(-1,j),r=pole(1,j);
            V nrm=cross(r-l,line[j+1]-line[j-1]);
            if(std::abs(nrm.y)<1.e-8)throw std::runtime_error("Rear corner tangent");
            join[j].y+=dot(nrm,l-join[j])/nrm.y;
            // For a clamped cubic, endpoint speed in X is 3 dx and
            // acceleration normal to the tangent plane is 3 times
            // second-pole sag. Match a local parabola despite tight knots.
            for(int s:{-1,1}){
                auto& p=pole(2*s,j);
                double rate=(pole(s,j).x-join[j].x)/(p.x-join[j].x);
                p.y+=(1.-6.*sqr(rate))*dot(nrm,join[j]-p)/nrm.y;
            }
        }
        side.poles.back()=join;
    }
    void bumper(std::vector<BodyPanel>& dest)const{
        Sheet cover;
        cover.depth=11;
        constexpr double bottomEdge=416;
        // Extend the turned loading lip to the foot of the hatch, then
        // let the face take over the same inset up the curved sides.
        auto shoulder=[](double z){return ease((z-721.)/22.);};
        cover.ledge=[&](V p){return p.z>720.?setback(p)*(1.-shoulder(p.z)):0.;};
        // First climb the radius of the hatch jamb, then cut under the pod.
        auto centreSide=[&](double t){
            if(t<.57){
                double u=t/.57;
                double z=bottom(600*u)-halfGap;
                return P{s.tailU((600+halfGap)*u,z),z};
            }
            if(t<.67){
                double h=(t-.57)/.10;
                double z=mix(bottom(600)-halfGap,baseZ,h);
                double y=600+halfGap+26.8*(1.-std::exp(-4.5*h));
                return P{s.tailU(y,z),z};
            }
            double v=(t-.67)/.33;
            double u=s.tailU(600+halfGap+26.8*(1.-std::exp(-4.5)),baseZ);
            return P{mix(u,last,v),baseZ};
        };
        // A single notch from reflector to reflector, high enough to
        // receive the licence recess. It opens onto the separate valance.
        static const Poly outline={{33,476},{34,485},{35,497},{36,502},{38,505},
            {39,503},{41,501},{43.1,497},{44,497},{44.31,502},{44.52,526},
            {45.26,603},{45.38,615},{45.53,622},{45.71,625},{47,625}};
        auto opening=[&](double u){
            double side=ordinate(outline,u)+valance::cornerRise;
            if(u<=42.)return side;
            // The straight diagonal at the inner end of each reflector
            // continues up the side of the moulded licence recess.
            double y=s.end(u,550.).y;
            static const Poly slot=openSpline(Poly{{0.,625.},{306.,625.},{334.,625.},
                {348.,621.},{362.,608.},{416.,541.},{422.,535.},{429.,533.},
                {447.,533.},{521.,536.}},20);
            return mix(side,ordinate(slot,y)+valance::plateRise,ease((u-42.)/2.35));
        };
        cover.add(102,46,[&](double t,double h){
            auto q=centreSide(t);
            auto p=s.end(q.x,mix(opening(q.x),q.y,h));
            // Control the draw by physical height on either side of the
            // hatch cut. The upper edge changes level below each lamp.
            p.x+=valance::draw(p.y)*ease((682.-p.z)/121.)*ease((q.x-last)/1.68);
            double y=std::abs(p.y);
            // The shoulder above the plate is pressed forward from a
            // long horizontal break, ending in the lamp return.
            double crease=639.-3.*ease((y-435.)/218.)-107.*std::pow(ease((y-643.)/168.),1.58);
            double roll=std::max(0.,crease-p.z);
            double ramp=std::min(1.,roll/79.);
            double corner=ease((y-408.)/158.);
            double hard=ease((714.-p.z)/52.)*ease((q.x-last)/2.6);
            double bottom=std::max(0.,545.-p.z);
            double draw=10.8*corner*(1.-std::exp(-roll/19.))*(1.-ramp*ramp);
            double form=hard*(2.7*corner*std::exp(-std::abs(p.z-crease)/12.)-draw);
            p.x+=form;
            p.y+=.57*ease((y-579.)/146.)*ease((p.z-546.)/61.)*form;
            p.x+=ease((y-300.)/125.)*ease((566.-y)/94.)*ease((626.-p.z)/98.)*
                 ease((25.-bottom)/23.)*15.;
            if(p.x>Car::length-.15)p.x=Car::length;
            // Ease the upright cover into a sloping shoulder below the
            // loading shelf. The sill return follows the same plan inset.
            if(profile==AftProfile::Body&&p.z>687.&&y<595.)
                p.x-=aftTrim::loadingInset(y)*ease((p.z-687.)/33.5);
            if(p.z>721.)p.x-=setback(p)*shoulder(p.z);
            return p;
        },true);
        cover.add(37,46,[&](double t,double h){
            // The local step begins behind the arch clip. The paint cut
            // above the reflector needs to meet the far end of the notch.
            double lower=mix(bottomEdge,opening(last),ease((t-.18)/.47));
            if(t==1)return s.end(last,mix(lower,baseZ,h));
            double edge=s.end(last,baseZ).x;
            double x=mix(wheelCorner(),edge,t);
            double cap=joint(x)-halfGap*ease((edge-x)/50.);
            double z=mix(lower,cap,h);
            // Ease the excess opening at the start of the kick. Stop
            // before the return used to construct the outer lamp.
            static const Poly relief={{3965,0},{4006,.22},{4034,.66},{4088,0}};
            z+=ordinate(relief,x)*ease((h-.78)/.22);
            double z0=mix(bottomEdge,708-halfGap,h);
            double a=wheelX(Car::rear,z0,1);
            double b=s.end(last,z).x;
            return s.side(mix(a,b,t),z);
        },true);
        fairCorner(cover.faces[2],cover.faces[0]);
        fairCorner(cover.faces[3],cover.faces[1]);
        dest.push_back(cover.close("Rear bumper cover"));
    }
};
void aftPanels(std::vector<BodyPanel>& dest,const Aft& a) {
    a.liftback(dest);
    a.header(dest);
    a.bumper(dest);
}

struct Quarter {
    const Loft& s;
    Aft deck;
    // Local subdivision of the outer wing isolates the charge door.
    static constexpr double lo=797,hi=1004,x1=3522,x2=3900,x3=4061;
    static constexpr int lower=10,across=34,wide=20,vertical=23;
    double lead(double z)const{return post(2,z)+halfGap;}
    static double floor(double x){
        return x<Aft::wheelCorner()?Car::centerZ+std::sqrt(sqr(Car::opening(Car::rear)+3.)-sqr(x-Car::rear)):
             Aft::joint(x)+halfGap*ease((x-Aft::wheelCorner())/14.);
    }
    static P port(int i,double u,double allowance=0.) {
        // A rounded rectangle with an angled rear edge rather than a
        // circular cap. Corner and edge stations describe one common cut.
        static const std::array<Poly,4> corners={{
            {{3585,849},{3591,844},{3601,841},{3620,840},{3718,841},{3744,842},{3754,843},{3762,847}},
            {{3762,847},{3771,854},{3780,864},{3829,927},{3837,943},{3838,954},{3836,964},{3832,970}},
            {{3587,966},{3594,971},{3606,974},{3626,975},{3795,980},{3812,979},{3825,976},{3832,970}},
            {{3585,849},{3580,855},{3578,865},{3577,887},{3577,934},{3578,946},{3581,958},{3587,966}}
        }};
        auto& p=corners[i];
        double total=0;
        for(size_t j=1;j<p.size();j++)total+=length(p[j]-p[j-1]);
        u*=total;
        P q=p.back();
        for(size_t j=1;j<p.size();j++){
            double dist=length(p[j]-p[j-1]);
            if(u<=dist){
                q=p[j-1]+(p[j]-p[j-1])*(u/dist);
                break;
            }
            u-=dist;
        }
        return q+P{(q.x-3700)*allowance/120.,(q.y-910)*allowance/66.};
    }
    void socket(Sheet& body,Sheet& flap)const{
        // Four strips lead to the hole. A second independent web turns
        // into the aperture from the opposite side of the clearance.
        for(int side=0;side<4;side++){
            bool horizontal=side%2==0;
            auto frame=[&](double u,double v){
                P edge=horizontal?P{mix(x1,x2,u),side==0?lo:hi}:P{side==1?x2:x1,mix(lo,hi,u)};
                return edge+(port(side,u,halfGap)-edge)*v;
            };
            body.add(horizontal?across:vertical,8,[&](double u,double v){
                auto p=frame(u,v);
                return s.side(p.x,p.y);
            });
            flap.add(horizontal?across:vertical,7,[&](double u,double v){
                P mid=horizontal?P{mix(3614,3745,u),side==0?867.:945.}:
                                 P{side==1?3745.:3614.,mix(867,945,u)};
                auto p=mid+(port(side,u,-halfGap)-mid)*v;
                return s.side(p.x,p.y);
            });
        }
        flap.add(across,vertical,[&](double u,double v){return s.side(mix(3614,3745,u),mix(867,945,v));});
    }
    static double lamp(double z){
        static const Poly arc={{Aft::corner,Aft::baseZ+halfGap},{4171,837},{4133,867},{4096,908},
                               {4066,953},{4053,978},{4054,993},{x3,hi}};
        return ordinate(arc,z,1);
    }
    // Shape the painted opening around the fixed outer cover. Keep the
    // original lamp curve above for the carrier, masks and mount datums.
    void lampPocket(V& p)const{
        double x=p.x,z=p.z;
        if(z>=hi-1.e-7&&z<1046.&&x>4198.&&x<4365.){
            // Leave the cover slightly proud. Ease the extra step as the
            // flank rolls around the tail, fading before the deck break.
            p.y+=.48*ease((x-4198.)/87.)*ease((4365.-x)/56.)*ease((1046.-z)/42.);
        }
        if(z<=837.||z>=1046.||x<=3995.||x>=4180.)return;
        // Estimated X against height through the leading radius. Spread
        // the cut change over the adjacent skin on the same side loft.
        static const Poly lip={{4171,837},{4156.5,850},{4143,861},{4135.6,867},
            {4127.7,875},{4119.85,884},{4098.2,908},{4090.6,918},{4076.25,939},
            {4066.25,953},{4060.4,962},{4058.45,967},{4058.1,972},{4058.6,978},
            {4059.5,985},{4060.55,990},{4062.3,996},{4063.95,1000},{4065.75,hi}};
        double edge=lamp(z);
        double w=ease(1.-std::abs(x-edge)/50.)*ease((1030.-z)/(1030.-hi));
        if(w>0.){
            p=s.side(x+w*(ordinate(lip,z,1)-edge),z);
            p.y+=.14*w*ease((z-837.)/45.)*ease((963.-z)/48.);
        }
        // Ease the opposite step where the cover recedes at the tip.
        p.y-=.46*ease((p.x-4024.)/44.)*ease((4120.-p.x)/42.)
                *ease((z-975.)/29.)*ease((1046.-z)/42.);
    }
    size_t lowerSide(Sheet& q,Sheet* flap)const{
        double x0=solve(3430,3480,0.,[&](double x){return x-lead(floor(x));});
        q.add(9,lower,[&](double u,double t){
            double z=mix(floor(x0),lo,t),x=mix(lead(z),x1,u);
            return s.side(x,mix(floor(x),lo,t));
        });
        q.add(across,lower,[&](double u,double t){
            double x=mix(x1,x2,u);
            return s.side(x,mix(floor(x),lo,t));
        });
        q.add(9,vertical,[&](double u,double t){
            double z=mix(lo,hi,t);
            return s.side(mix(lead(z),x1,u),z);
        });
        size_t middle=q.faces.size();
        if(flap)socket(q,*flap);
        else q.add(across,vertical,[&](double u,double t){return s.side(mix(x1,x2,u),mix(lo,hi,t));});
        q.add(wide,lower,[&](double u,double t){
            double z0=mix(Aft::baseZ+halfGap,884,t);
            double x=mix(x2,lamp(z0),u);
            double z=mix(floor(mix(x2,Aft::corner,u)),mix(lo,884,u),t);
            return s.side(x,z);
        });
        q.add(wide,vertical,[&](double u,double t){
            double x=mix(x2,lamp(mix(884,hi,t)),u);
            return s.side(x,mix(mix(lo,884,u),hi,t));
        });
        return middle;
    }

    // The bottom of the quarter window rises over the wheel. Its upper
    // edge continues over both door openings and down the A-post.
    static P window(double z){
        static const Poly c={{3438,1118},{3470,1129},{3495,1140},{3511,1150},
                             {3519,1162},{3521,1192},{3521,1235},{3518,1262}};
        if(z<1118)return {post(2,z)+halfGap,z};
        return {ordinate(c,z,1),z};
    }
    V upper(double u,double t,bool high)const{
        V endpoint=deck.flank(u,halfGap);
        V first=deck.flank(0,halfGap);
        double L=lead(hi),R=s.end(last,hi).x;
        double base=mix(L,R,u);
        double z=mix(hi,1262,t);
        auto wl=window(high?1262:z);
        double x0=high?mix(wl.x,first.x,t):wl.x;
        double v0=s.height(wl.x,wl.y);
        double v1=s.height(base,hi);
        double v2=centre-s.breadth(endpoint.x,endpoint.y);
        // The last knot at the tail is the deck break. Parameter bands
        // converge toward it without a diagonal hidden under the lamp.
        double b=mix(s.height(window(1262).x,1262),rail,u);
        double v=high?mix(b,v2,t):mix(v1,b,t);
        if(!high)v+=ease((.47-u)/.47)*(v0-mix(s.height(L,hi),s.height(window(1262).x,1262),t));
        double sideV=high?mix(rail,centre-s.breadth(deck.flank(1,halfGap).x,deck.lipY+halfGap),t):
                          mix(s.height(R,hi),rail,t);
        double left=mix(x0,s.at(last,sideV).x,u);
        double x=high?left+(endpoint.x-mix(first.x,deck.flank(1,halfGap).x,u))*t:left;
        return s.row(x,v);
    }
    void top(Sheet& q)const{
        constexpr int m=55,n=12;
        const double a=lead(hi),b=s.end(last,hi).x;
        std::array<double,5> x={a,x1,x2,x3,b};
        std::array<int,4> counts={9,across,wide,22};
        for(int col=0;col<4;col++){
            for(bool high:{false,true})
                q.add(counts[col],high?n:m,[&](double u,double t){
                    return upper((mix(x[col],x[col+1],u)-a)/(b-a),t,high);
                });
        }
        // Across the top of the tail lamp, to the liftback pillar. The
        // outboard and upper edges are the same curves as the quarter.
        auto lip=deck.lip(deck.lipY+halfGap);
        auto startV=s.height(b,hi),endV=centre-s.breadth(lip.x,lip.y);
        q.add(n,m,[&](double u,double t){
            double z0=Aft::bottom(600)-halfGap;
            double h=mix((hi-z0)/(lip.z-z0),1.,t);
            double z=mix(z0,lip.z,h);
            double w=last+u*(s.tailU(deck.width(h)+halfGap,z)-last);
            if(t==1)return s.at(last,mix(rail,endV,u));
            if(u==0)return s.at(last,mix(startV,rail,t));
            double high=s.at(w,rail).z;
            return s.end(w,mix(hi,high,t));
        });
        roofEdge(q);
    }
    void roofEdge(Sheet& q)const{
        constexpr int n=12;
        const Poly frame={{1386,968},{1390,989},{1402,1002},{1450,1037},{1580,1112},
            {1780,1237},{1940,1323},{2025,1357},{2140,1376},{2320,1387},{2507,1392},
            {2693,1395},{2880,1393},{3068,1388},{3199,1378},{3306,1361},
            {3414,1333},{3480,1303},{3511,1279},window(1262)};
        double foreV=s.height(1386,968),screenV=centre-s.breadth(1281,705);
        q.add(108,n,[&](double u,double t){
            // Separate rails either side of windscreen and panoramic roof.
            double x=mix(frame.front().x,frame.back().x,u);
            auto p=s.side(x,ordinate(frame,x));
            double y0=roofRailY(x);
            double y=mix(y0,617.25,ease((x-3310)/198.));
            double a=x-105*(1-ease(u/.14))-77.25*ease((x-3310)/208.);
            if(u==1)return upper(0,t,true);
            double v=mix(s.height(x,p.z),centre-s.breadth(a,y),t);
            double xx=mix(x,a,t);
            if(u<.12){
                Fore f{s};
                double station=mix(foreV,screenV,t);
                double front=solve(1230.,1440.,0.,[&](double p){
                    return p-f.cowl(s.row(p,station).y)-5.5;
                });
                xx+=ease((.12-u)/.12)*(front-mix(1386.,1281.,t));
            }
            // Grow the painted rail at its inner edge. Retain the jamb
            // and its turned underside at the original support stations.
            auto point=s.row(xx,v);
            static const Poly draw=openSpline(roofplan::draws,24);
            double span=xx<draw.back().x?ordinate(draw,xx):roofplan::tail(xx);
            point.y-=span*ease((t-.09)/.61);
            return point;
        });
    }
    // Both wings use one estimated metal section above the rear moulding.
    // Work in installed coordinates after the aperture shift. Change only
    // the outboard ordinate, before offsetting the inside and rolling the
    // free edges. The flap, cut perimeter and moulding land are fixed.
    static void quarterSection(V& p){
        double x=p.x,z=p.z;
        // Opposite the short rolled edge on the rear door, ahead of the socket.
        if(x<3504.&&z>785.&&z<840.)
            p.y+=ease((3504.-x)/42.)*(.32*sideBell((z-802.)/15.)-.40*sideBell((z-823.)/16.));
        if(x<3470.||x>=3985.)return;
        if(z>765.&&z<865.){
            double r=std::hypot(x-Car::rear,z-Car::centerZ)
                    -Car::opening(Car::rear)-Car::flare(Car::rear);
            // Recover one turn about 54 mm above the black edge. Ease out
            // before the charging lip, earlier in height on the aft flank.
            double reach=ease((x-3502.)/76.)*ease((3824.-x)/161.);
            double rise=ease((z-789.+6.*ease((x-3680.)/120.))/42.);
            p.y+=7.8*reach*rise*ease((70.-r)/33.);
            // Carry a common section across the skew charts ahead of the
            // cut. Without this blend the first corner pinches the highlight.
            double start=3504.-32.*ease((r-13.)/26.);
            double w=ease((x-start)/22.)*ease((3632.-x)/109.)
                    *ease((r-1.)/10.)*ease((67.-r)/32.);
            double d=r-10.;
            double fair=919.9-.012*(x-x1)-.055*d-.0053*d*d-4.8*ease((r-29.)/37.);
            p.y=mix(p.y,fair,w);
        }
        // Spread the steep nose above the shoulder over the first 17 mm
        // of release only. Keep the foot, outgoing tangent and rail fixed.
        double h=Waist(x).crease,t=z-h;
        if(t>0.&&t<17.){
            double w=ease((x-3505.)/153.)*ease((3985.-x)/96.);
            double gain=.5+.5*ease(t/17.);
            p.y+=w*(shoulderFold({x,p.y,h+t*gain})-shoulderFold(p));
        }
    }

    // Carry the shoulder above the socket to the corner of the lamp.
    // The turn between the side and end charts opens away from the
    // lens. Run the correction out at the deck crease and window rail.
    static void quarterCrest(V& p){
        double x=p.x,z=p.z;
        if(x<3545.||x>4320.||z<hi-1.e-7||z>1118.)return;
        // Approximate the shared edge in XZ, from (4267.4,1004)
        // at the lamp to (4265.7,1053) at the deck. Fade completely
        // before the short deck return to keep the back face oriented.
        double h=z-hi,dx=x-4267.4+.035*h;
        // Retain a finite blend at the cut. A vanishing span leaves a
        // sharp change of tangent where the two charts meet the lens.
        double width=h+5.*ease((1027.-z)/22.);
        double u=std::abs(dx)/(width*(dx<0?.92:1.48));
        p.y-=.057*width*sqr(clamp(1.-u))*ease((1053.-z)/23.);
        // Raise the existing release along the local section slope.
        double w=ease((z-1016.)/21.)*ease((1118.-z)/74.);
        double dz=15.*ease((x-3620.)/340.)*ease((4290.-x)/345.);
        p.z+=w*dz;
        p.y+=w*(2.6*ease((x-3545.)/220.)*ease((3980.-x)/175.)-(.60-.18*ease((x-3940.)/207.))*dz);
    }
    static void reconcileBrow(Sheet& sheet,const Patch& uncut){
        // Reuse the uncut wing as the reference for the common skin. The
        // socket's diagonal strips sample the same turn with unequal spans.
        auto ordinateAt=[&](V q){
            auto rowAt=[&](double v){
                double u=solve(0.,uncut.spansU(),q.x,[&](double u){return sample(uncut,u,v).x;});
                return sample(uncut,u,v);
            };
            double v=solve(0.,uncut.spansV(),q.z,[&](double v){return rowAt(v).z;});
            return rowAt(v).y;
        };
        // Two residual corrections at Greville stations. Taper to zero
        // before reaching the lip and the unsplit chart boundaries.
        for(int pass=0;pass<2;++pass)for(auto& patch:sheet.faces){
            Patch old=patch;
            int m=patch.spansU(),n=patch.spansV();
            for(int i=0;i<m+3;++i)for(int j=0;j<n+3;++j){
                V& p=patch.poles[i][j];
                if(p.x<=x1+6.||p.x>=x2-45.||p.z<=lo||p.z>=863.)continue;
                double w=ease((p.x-x1-6.)/16.)*ease((x2-p.x-45.)/130.)
                        *ease((p.z-lo)/8.)*ease((863.-p.z)/27.);
                V q=sample(old,m*greville(i,m+3),n*greville(j,n+3));
                p.y+=w*(ordinateAt(q)-q.y);
            }
        }
    }
    void build(std::vector<BodyPanel>& dest)const{
        Patch uncut; // The right wing precedes the left in the catalogue.
        for(bool left:{false,true}){
            Sheet body,flap;
            body.roofRail=true;
            if(deck.profile==AftProfile::Body)body.draw=[](V p){
                auto d=inset(p);
                // Aim the upper return behind the mask to screen
                // the lamp support through the gap.
                double upper=ease((p.x-4068.)/20.)*ease((4342.-p.x)/37.)
                        *ease((1015.-p.z)/11.);
                if(upper>0.&&p.z>=hi-1.e-7)
                    d=normalize(blend(d,V{-.32,-.943,-.092},upper));
                // Turn the forward return under the rising lens tip.
                double w=ease((p.z-953.)/13.)*ease((1005.-p.z)/8.)
                        *ease((4075.-p.x)/13.)*ease((p.x-4038.)/19.);
                return w>0.?normalize(blend(d,V{.22,-.975,0.},w)):d;
            };
            flap.depth=10;
            flap.roll=2;
            size_t middle=lowerSide(body,left?&flap:nullptr);
            top(body);
            // Bring both shoulders to a continuous highlight just above
            // the charging aperture. Keep a common spline boundary on
            // the break and enough height for the rolled upper edge.
            for(auto sheet:{&body,&flap})for(auto& patch:sheet->faces)
                for(auto& row:patch.poles)for(auto& p:row){
                    double u=ease((p.x-3487.)/84.)*ease((4053.-p.x)/209.)*
                             ease((p.z-lo)/40.)*ease((1165.-p.z)/161.);
                    if(u<=0.)continue;
                    p=s.side(p.x+flapDX*u,p.z+flapDZ*u);

                }
            for(auto& patch:body.faces)for(auto& row:patch.poles)
                for(auto& p:row){
                    if(deck.profile==AftProfile::Body)lampPocket(p);
                    quarterSection(p);
                    deck.surround(p);
                    if(deck.profile==AftProfile::Body){quarterRelease(p,s);quarterCrest(p);}
                }
            if(left)reconcileBrow(body,uncut);
            else uncut=body.faces.at(middle);
            auto put=[&](const Sheet& shell,std::string name){
                auto obj=shell.close(name+(left?" L":" R"));
                if(left)for(auto& face:obj.faces)for(auto& row:face.poles)for(auto& v:row)v=mirrorY(v);
                dest.push_back(std::move(obj));
            };
            if(deck.profile==AftProfile::Body)doorReveal(body,2,true);
            put(body,"Rear quarter and roof rail");
            if(left)put(flap,"Charge flap");
        }
    }
};

// Sample the actual two edges of a hem in the direction taken by a walk
// around the skin. The back points share exactly the same parameters.
struct Lip {V face,inner;};
using Rim=std::vector<Lip>;
Rim trace(const BodyPanel& panel,size_t which,int side,int intervals=0){
    size_t count=0;
    while(count<panel.faces.size()&&panel.faces[count].name.starts_with("Skin "))++count;
    auto front=border(panel.faces.at(which),side);
    auto back=border(panel.faces.at(count+which),side);
    int n=int(front.size())-3;
    Rim out;
    int samples=intervals?intervals+2:n;
    for(int i=0;i<=2*samples;i++){
        double t=i*.5;
        // Retain the two end spans at the folds and sample the lamp
        // aperture at its design stations even on a denser hatch web.
        if(samples!=n&&t>1.)t=t>=samples-1?n-(samples-t):1.+(t-1.)*(n-2.)/(samples-2.);
        Basis b(n,t);
        out.push_back({b.apply(front),b.apply(back)});
    }
    return out;
}
int nearest(const Rim& r,V p){
    auto d=[&](const Lip& q){return length(q.face-p);};
    return int(std::min_element(r.begin(),r.end(),[&](auto& a,auto& b){return d(a)<d(b);})-r.begin());
}
void append(Rim& dst,const Rim& r,int from,int to){
    for(int i=from;;i+=(to>from?1:-1)){
        auto p=r.at(i);
        if(dst.empty()||length(dst.back().face-p.face)>.001)dst.push_back(p);
        if(i==to)break;
    }
}
int endIndex(const Rim& r){return int(r.size())-1;}
void reflectHalf(Rim& r){
    for(int i=endIndex(r)-1;i>0;--i)
        r.push_back({mirrorY(r[i].face),mirrorY(r[i].inner)});
}
void traceOpenings(const std::vector<BodyPanel>& pieces,Rim& shield,Rim& lamp,Rim& pod,Rim& intake,Rim& diffuser){
    auto part=[&](std::string name)->const BodyPanel&{
        for(const auto& p:pieces)if(p.name==name)return p;
        throw std::runtime_error("Absent aperture boundary on "+name);
    };
    // A small painted finger separates shield and headlamp. Extend each
    // upper opening only to its own side of that finger.
    auto& front=part("Front bumper cover");
    auto lower=trace(front,2,2);
    auto inner=trace(front,0,2);
    append(lower,inner,0,endIndex(inner));
    auto brow=trace(part("Nose header"),0,3);
    int split=nearest(lower,{70,502,749});
    append(shield,lower,endIndex(lower),split+1);
    append(shield,brow,nearest(brow,{68,499,759}),endIndex(brow));
    reflectHalf(shield);
    append(lamp,lower,split-1,0);
    auto wing=trace(part("Front fender R"),0,3);
    append(lamp,wing,nearest(wing,{594,890,844}),0);
    auto hood=trace(part("Hood"),2,3);
    append(lamp,hood,0,endIndex(hood));
    append(lamp,brow,0,nearest(brow,{70,507,759}));

    // Up the undercut, out to the fog pocket and across the upper bar.
    for(auto [i,k]:{std::pair{10,2},{14,3},{14,2},{18,2},{4,3},{0,0}}){
        auto p=trace(front,i,k);
        append(intake,p,endIndex(p),0);
    }
    reflectHalf(intake);

    auto& rear=part("Rear bumper cover");
    auto half=trace(rear,0,0),end=trace(rear,2,0);
    int outer=0;
    while(outer<endIndex(end)&&end[outer+1].face.z<=416.0001)++outer;
    append(half,end,endIndex(end),outer);
    for(int i=endIndex(half);i>0;i--)
        diffuser.push_back({mirrorY(half[i].face),mirrorY(half[i].inner)});
    append(diffuser,half,0,endIndex(half));
    auto bottom=trace(rear,0,2),corner=trace(rear,2,2);
    append(pod,bottom,nearest(bottom,{4469,631,823}),0);
    append(pod,corner,0,nearest(corner,{4186,823,821}));
    // Outboard lamp only. Its upper opening turns off the flank, around
    // the rear corner and along the horizontal shelf to the hatch shut.
    auto& q=part("Rear quarter and roof rail R");
    for(auto [i,k]:{std::pair{4,1},{5,1},{12,0},{14,0}}){
        auto p=trace(q,i,k);
        append(pod,p,0,endIndex(p));
    }
    auto side=trace(part("Liftback"),6,1,36);
    append(pod,side,nearest(side,{4453,626,1004}),nearest(side,{4468,624,824}));
}

// Broad inner pressings inferred from stripped earlier donor shells. Only
// the large paired service apertures, draw beads and the open backlight
// surround are reproduced. The hardware, mounting pads and small holes
// are deliberately omitted. All local station and section values estimated.
double bead(double x,double centre,double radius){
    return ease(1.58*(1.-std::abs(x-centre)/radius));
}
// A rectangular patchwork around each service window. The middle cell
// has four separate webs ending on a rounded oblique free edge. This is a
// through opening in the pressing, with only the removable skin beyond.
template<class F> void accessWindows(Sheet& q,const std::array<double,4>& us,
                                    const std::array<double,4>& vs,
                                    const std::array<int,3>& nu,
                                    const std::array<int,3>& nv,
                                    double rake,F at) {
    for(int i=0;i<3;i++)for(int j=0;j<3;j++){
        if(i==1&&j==1)continue;
        q.add(nu[i],nv[j],[&](double u,double v){
            return at(mix(us[i],us[i+1],u),mix(vs[j],vs[j+1],v));
        },true);
    }
    for(int k=0;k<4;k++)q.add(k%2?nv[1]:nu[1],5,[&](double u,double v){
        double a=2*u-1;
        P p=k%2?P{k==1?1.:-1.,a}:P{a,k==2?1.:-1.};
        auto d=p/std::pow(sqr(sqr(p.x))+sqr(sqr(p.y)),.25);
        P cut{d.x*.44,d.y*.32+rake*d.x};
        P t=p+(cut-p)*v;
        return at(mix(us[1],us[2],.5+.5*t.x),mix(vs[1],vs[2],.5+.5*t.y));
    },true);
}

BodyPanel hoodBacking(const Loft& s){
    Sheet sheet;
    sheet.depth=3.6;sheet.roll=1.2;
    sheet.draw=[](V){return V{0,0,-1};};
    // A deep perimeter bead wraps the central dished field. Inboard of
    // the wing hems the width grows toward the windscreen ends.
    accessWindows(sheet,{0,.455,.725,1},{0,.548,.811,1},
                  {30,17,17},{42,19,15},-.34,[&](double u,double t){
        double y=u*mix(763,790,t);
        double x=mix(186+59*u*u+82*std::pow(u,11),1062+210*u*u,t);
        auto p=s.above(x,y);
        double r=std::pow(std::pow(u/.68,3.1)+std::pow(std::abs(t-.429)/.356,3.1),1./3.1);
        double dish=ease((.86-r)/.13);
        double arch=.409+.145*sqr(u/.52);
        double draw=20.+27.*bead(r,1.,.119)+19.*bead(u,.91,.068);
        draw+=19*bead(t,.871-.095*u*u,.058)*ease((.94-u)/.15);
        draw+=11*bead(t,.038,.04);
        draw+=dish*(8+21*bead(t,arch,.048)+11*bead(t,.256,.035)+10*bead(t,.65,.042));
        draw+=dish*bead(t,arch+.096,.084)*14*(bead(u,0.,.037)+bead(u,.207,.036)+bead(u,.413,.035));
        draw+=12*bead(u,.81,.08)*bead(t,.32,.25);
        draw+=10*bead(u,.605,.067)*bead(t,.745,.09);
        p.z-=draw;
        return p;
    });
    bonnet::press(sheet.faces,[&](double x,double y){return s.above(x,y).z;});
    return sheet.close("Hood inner pressing");
}

// Close the lower edge of the hatch, where the narrower inner pressing
// turns out to the hem. The weather seal and lock are independent items.
// A stepped section preserves clearance for the two end buffers.
BodyPanel liftbackFold(const Loft& s){
    Patch fold{"Liftback bottom return",{},false};
    for(int i=0;i<97;i++){
        double t=2.*greville(i,97)-1.,y=563.*t;
        double h=Aft::bottom(std::abs(y))+halfGap+5.5;
        V toe=s.end(s.tailU(std::abs(y),h),h);
        // Follow the outer hem at the toe, leaving the upper seat fixed.
        toe.x-=Aft{s}.setback(toe);
        double relief=19.*bead(std::abs(t),.932,.073)+15.*bead(0.,.107,.101);
        double b=782.+11.*sqr(t);
        V at=s.end(s.tailU(std::abs(y),b),b);
        auto& row=fold.poles.emplace_back();
        for(auto q:Poly{{0,0},{.027,1.5},{.13,4.},{.31,7.},{.46,8.},{.72,7.},{.89,2.},{1.,0.}}){
            double x=mix(toe.x-15.,at.x-36.-relief+2.7,q.x);
            double z=mix(h,b-3.8,q.x)+q.y;
            row.emplace_back(x,y,z);
        }
    }
    return {fold.name,closeSheet(fold,{-1.3,0.,-2.3})};
}
BodyPanel liftbackBacking(const Loft& s){
    Sheet sheet;
    sheet.depth=3.6;sheet.roll=1.2;
    sheet.draw=[](V v){
        double a=ease((v.z-954.)/120.)*pi*.5;
        return V{-std::cos(a),0,-std::sin(a)};
    };
    auto pane=[&](double u,double t){
        double bow=43*std::pow(u,18);
        return P{mix(3613-12*u*u+bow,4230-27*u*u-bow,t),mix(550.,596.,t)*u};
    };
    // A relieved leading edge and two flat seat lands for the liftback hinges.
    // Keep the flange continuous around each of the two spaced fasteners.
    auto relief=[](double y){return ease((102.-std::abs(y-341.))/44.);};
    auto wrap=[&](double u,double t){
        return P{mix(3478-15*u*u+27.4*relief(u*593.),4388-119*u*u,t),u*mix(593.,627.,t)};
    };
    auto web=[&](P p,double r){
        V v=s.above(p.x,p.y);
        // Leave a flatter weld land alongside the glass. The channel
        // narrows down each side, so its two shoulders merge into one.
        auto centreDraw=24.*bead(r,.46,.40)+4*bead(r,.84,.13);
        auto sideDraw=14.5*sqr(std::sin(pi*clamp((r-.095)/.805)));
        v.z-=23.+mix(centreDraw,sideDraw,ease((p.y-485.)/60.));
        v.z=mix(v.z,1357.97+1.55*ease((3511.-p.x)/6.)-.00003*sqr(p.y-341.),relief(p.y)*ease((3568.-p.x)/27.));
        // The drive fasteners need a common land. Without this shallow
        // flattening their washers would straddle the crown of the bead.
        double seat=ease((119.-std::abs(p.x-4096.))/69.);
        v.z=mix(v.z,1112.-.38*(v.x-4096.)+10.47*std::hypot(1.,.38),seat);
        return v;
    };
    // Three joined spans encircle the glass on each side. The extra
    // cross-car boundary is retained on the turn into the lower pressing.
    sheet.add(40,10,[&](double u,double r){
        auto a=wrap(u,0);
        return web(a+(pane(u,0)-a)*r,r);
    },true);
    sheet.add(40,10,[&](double t,double r){
        auto a=wrap(1,t);
        return web(a+(pane(1,t)-a)*r,r);
    },true);
    std::array<double,4> knots={0,.378,.76,1};
    std::array<int,3> counts={18,17,12};
    auto centre=[&](double u,double v){
        double z=mix(782.+11*u*u,987.+9*u*u,v);
        double y=u*mix(566.,578.,v);
        V p=s.end(s.tailU(y,z),z);
        double d=36.+19.*bead(u,.932,.073)+15.*bead(v,.107,.101);
        d+=18.*bead(v,.36+.13*ease((.46-u)/.35),.078);
        d+=12.*bead(u,.337,.068)*ease((.91-v)/.27)+10*bead(v,.85,.11);
        d+=14.*bead(u,.507+.08*v,.148)*bead(v,.61,.227);
        p.x-=d+.79*liftbackRelief(y,p.z);
        return p;
    };
    for(int i=0;i<3;i++){
        auto station=[&](double u){return mix(knots[i],knots[i+1],u);};
        // An upper surround that meets the service cradle needs the
        // same sequence of knot intervals as the large openings below.
        sheet.add(counts[i],10,[&](double u,double r){
            double t=station(u);
            auto a=wrap(t,1);
            return web(a+(pane(t,1)-a)*r,r);
        },true);
        sheet.add(counts[i],12,[&](double u,double r){
            double t=station(u);
            auto a=web(wrap(t,1),0.),b=centre(t,1.);
            V p=blend(a,b,r);
            p.x+=17*std::sin(r*pi);
            p.z+=11*std::sin(r*pi);
            return p;
        },true);
    }
    accessWindows(sheet,knots,{0,.10,.605,1},counts,{5,15,12},.164,centre);
    return sheet.close("Liftback inner pressing");
}

} // namespace
const Patch& roofplan::antennaSeat(){
    // Keep the contact calculation on the same B-spline as the header.
    // Only the positive half is needed for this symmetric seat.
    static const Patch face=[]{
        Skin reference;
        reference.patches=makePatches();
        const Loft loft(reference);
        std::vector<BodyPanel> panels;
        Aft{loft}.header(panels);
        return panels.back().faces.front();
    }();
    return face;
}
std::vector<BodyPanel> doorPressingDatums(const Skin& skin){
    // Hold the inner flange references fixed as the show face changes.
    std::vector<BodyPanel> result;
    doors(result,Loft(skin),false);
    return result;
}
static std::vector<BodyPanel> panelSet(const Skin& skin,AftProfile profile){
    const Loft s(skin);
    const Aft a{s,profile};
    std::vector<BodyPanel> result;
    doors(result,s,true);
    frontPanels(result,s);
    aftPanels(result,a);
    Quarter{s,a}.build(result);
    return result;
}
std::vector<BodyPanel> bodyPanelPatches(const Skin& skin){
    auto parts=panelSet(skin,AftProfile::Body);
    // Trace the optical fitting rails on the original reference net.
    // Carry the same corner sweep on the pressed skins and both lamp shells.
    for(auto& part:parts){
        if(part.name!="Hood"&&part.name!="Nose header"&&part.name!="Front bumper cover")continue;
        for(auto& face:part.faces)for(auto& row:face.poles)for(auto& p:row)p=nose::cornerDraw(p);
    }
    return parts;
}
std::vector<BodyPanel> pillarAppliques(const Skin& skin){
    // Fixed covers between the windscreen and each moving door sash.
    // The rail sets the path. Width, crown, fold and depth are estimates
    // in mm, constrained by the visible reveal and adjacent model parts.
    const Loft loft(skin);
    Sheet rail;
    Quarter{loft,Aft{loft}}.roofEdge(rail);
    const auto& surface=rail.faces.front();
    Patch face{"A pillar applique R",{},false};
    const V out=normalize(V{-.29,.78,.82});
    // Work in sections across the windscreen rake. Parameter a runs from
    // cowl to roof and b from the door edge to the glass edge.
    const V rise=normalize(V{732.,0.,392.}),across{0.,1.,0.},normal=cross(rise,across);
    // Cover the stepped setback from the fixed rail to the outer door
    // reveal. The same taper is taken up by the concealed return.
    const auto shoulder=[](double s){return 23.*std::exp(-sqr((s-2050.)/165.));};
    constexpr double depth=1.18;
    constexpr int lengthwise=103,crosswise=24;
    for(int i=0;i<lengthwise;++i){
        const double a=greville(i,lengthwise);
        auto& row=face.poles.emplace_back();
        for(int j=0;j<crosswise;++j){
            const double b=greville(j,crosswise);
            double u=mix(.52+.022*b,31.46-1.88*b,a);
            double v=mix(.55,13.42,b);
            double roll=std::min({a*88.,b*18.,(1.-a)*106.,(1.-b)*18.});
            V p=surface.at(u,v);

            const double s=dot(p,rise);
            const double spread=shoulder(s)+12.+6.*ease(a/.165)-9.4*ease((s-1820.)/280.);
            const double drop=2.*ease((s-1950.)/205.)+2.-5.5*(1.-ease(a/.125));
            const double heel=ease(a/.22);
            const double edge=heel*(14.3-4.7*ease((s-2180.)/185.));
            // The highlight crests just below the largest sash setback.
            const double shape=.8*shoulder(s+50.);
            const double crown=4.6+shape;
            const double lip=shape+9.*ease((s-1670.)/110.)*(1.-ease((s-1760.)/200.));
            p+=sqr(1.-b)*(across*spread-normal*(drop*(1.-b)))
              +normal*(heel*(b*crown-lip*std::pow(b,12)))-across*(edge*std::pow(b,6));
            // Turn the foot of the fixed trim over the painted rail.
            // Only the lower glass-side margin spreads onto the cowl.
            const double toe=sqr(clamp((1440.-p.x)/160.));
            p.y-=21.*toe*std::pow(b,6);
            p.z+=4.4*toe*ease((b-.46)/.36);
            p.x-=5.0*ease((.07-a)/.07)*ease((b-.28)/.38);
            row.push_back(p+out*(1.94+.69*ease(roll)));
        }
        // Turn the door-side edge back behind the reveal. Keep the opening
        // separate from the moving sash and the painted hem behind it.
        const double reach=shoulder(dot(row.front(),rise))+8.
                         +11.*ease((a-.065)/.055)*(1.-ease((a-.12)/.10))
                         +24.*ease((a-.46)/.52);
        const auto tip=row.front();
        const auto start=1.-ease((a-.075)/.055);
        Loop turn;
        for(const auto& d:Poly{{-reach,-9.+3.6*start},{-reach,-6.+1.4*start},{1.-reach,-4.},{4.-reach,-4.},
                              {-1.1,-4.},{.9,-3.6},{1.3,-2.1},{.9,-.75}})
            turn.push_back(tip+across*d.x+normal*d.y);
        row.insert(row.begin(),turn.begin(),turn.end());
    }
    // The return changes the direction of the section. Follow it around the
    // lip so the nominal sheet depth does not collapse at the shoulder.
    Patch back=face;
    const auto count=int(face.poles[0].size());
    for(int i=0;i<lengthwise;++i)for(int j=0;j<count;++j){
        const auto along=face.poles[std::min(i+1,lengthwise-1)][j]-face.poles[std::max(i-1,0)][j];
        const auto& row=face.poles[i];
        const auto span=row[std::min(j+1,count-1)]-row[std::max(j-1,0)];
        // At the foot the rows sweep laterally. Keep the folded edge in
        // the rake section to avoid pinching the inside of the turn.
        const double taper=ease((i-5.)/9.);
        const V guide=rise*(1.-taper)+normalize(along)*taper;
        back.poles[i][j]-=normalize(cross(span,guide))*depth;
    }
    back.name+=" inside";
    BodyPanel panel{face.name,closeSheet(face,back)};
    std::vector<BodyPanel> parts{panel};
    panel.name.back()='L';
    for(auto& patch:panel.faces){
        for(auto& row:patch.poles)for(auto& p:row)p=mirrorY(p);
        patch.flip=!patch.flip;
    }
    parts.push_back(std::move(panel));
    return parts;
}
FasciaOpenings fasciaOpenings(const Skin& skin,FasciaOpenings* inside){
    // Preserve the installed lamp fitting datums independently of the
    // new shut line above the lenses, just as for the door pressings.
    auto parts=panelSet(skin,AftProfile::LampDatum);
    FasciaOpenings openings;
    auto put=[&](Path FasciaOpenings::* field,const Rim& r){
        if(inside)(inside->*field).clear();
        for(const auto& pt:r){
            (openings.*field).push_back(pt.face);
            if(inside)(inside->*field).push_back(pt.inner);
        }
    };
    Rim shield,lamp,pod,intake,diffuser;
    traceOpenings(parts,shield,lamp,pod,intake,diffuser);
    put(&FasciaOpenings::shield,shield);
    put(&FasciaOpenings::headlampR,lamp);
    put(&FasciaOpenings::tailLampR,pod);
    put(&FasciaOpenings::intake,intake);
    put(&FasciaOpenings::diffuser,diffuser);
    return openings;
}
std::vector<BodyPanel> closureBackingPatches(const Skin& skin){
    Loft s(skin);
    auto inner=hoodBacking(s);
    // Follow the moving hood only at the forward hem. Keep the striker
    // lands on their existing plane.
    for(auto& face:inner.faces)for(auto& row:face.poles)for(auto& p:row){
        const double u=std::abs(p.y)/763.;
        const double distance=p.x-186.-59.*u*u-82.*std::pow(u,11);
        if(distance<52.)p+=(nose::cornerDraw(p)-p)*ease((52.-distance)/39.);
    }
    return {std::move(inner),liftbackBacking(s),liftbackFold(s)};
}
std::vector<std::vector<V>> panelSeams(const Skin& skin,SeamTarget target){
    Loft s(skin,target);
    std::vector<Path> result;
    auto both=[&](Path p){
        result.push_back(p);
        for(auto& v:p)v=mirrorY(v);
        result.push_back(p);
    };
    for(auto& post:posts){
        Path p;
        // Follow the sill and shoulder crease between XZ stations so a
        // projected scribe will not bridge a change in side curvature.
        for(size_t i=1;i<post.size();i++){
            P a=post[i-1],b=post[i];
            int n=int(std::ceil(length(b-a)/7.));
            for(int j=0;j<n;j++){
                auto q=a+(b-a)*(j/double(n));
                p.push_back(s.side(q.x,q.y));
            }
        }
        p.push_back(s.side(post.back().x,post.back().y));
        both(p);
    }
    Fore f{s};
    Path hood,wing;
    for(int i=0;i<=96;i++)hood.push_back(f.sideLine(i/96.));
    for(int i=0;i<=28;i++){
        auto q=f.joint(i/28.,0);
        wing.push_back(s.side(q.x,q.y));
    }
    both(hood);both(wing);
    Aft a{s};
    Path quarter;
    for(int i=0;i<=38;i++){
        double x=mix(Aft::wheelCorner(),Aft::corner,i/38.);
        quarter.push_back(s.side(x,Aft::joint(x)));
    }
    both(quarter);
    // One continuous line across each of the short nose and cowl spans.
    auto transverse=[&](const Path& half){
        Path full(half.rbegin(),half.rend());
        for(size_t i=1;i<half.size();i++)full.push_back(mirrorY(half[i]));
        result.push_back(std::move(full));
    };
    Path brow,nose,cowl;
    const double tip=f.corner(0.);
    for(int i=0;i<=72;i++){
        double t=i/72.,v=.3*t+.7*t*t;
        double b=tip*v,c=f.rim(1.3)*v,d=f.rim(10)*v;
        brow.push_back(s.at(f.atBrow(b,0),centre-b));
        nose.push_back(s.at(f.nose(c),centre-c));
        cowl.push_back(s.at(f.aft(d),centre-d));
    }
    if(target==SeamTarget::Assembly){
        for(auto& p:brow)p=p2::nose::cornerDraw(p);
        for(auto& p:nose)p=p2::nose::cornerDraw(p);
    }
    transverse(brow);transverse(nose);transverse(cowl);
    Path hatch;
    for(int i=0;i<=40;i++)hatch.push_back(a.tailPoint(0,i/40.,0));
    for(int i=1;i<=42;i++)hatch.push_back(a.tailPoint(i/42.,1,0));
    for(int i=1;i<=64;i++)hatch.push_back(a.flank(1-i/64.,0));
    for(int i=1;i<=40;i++){
        double y=Aft::hingeY*(1-i/40.);
        hatch.push_back(s.above(Aft::hinge(y),y));
    }
    both(hatch);
    Path port;
    for(int i=0;i<4;i++)for(int j=0;j<18;j++){
        double u=j/18.;
        auto p=Quarter::port(i,i<2?u:1-u);
        port.push_back(mirrorY(s.side(p.x+flapDX,p.y+flapDZ)));
    }
    port.push_back(port.front());
    result.push_back(std::move(port));
    return result;
}
void addBodyPanels(Model& model,const Skin& skin){
    auto emit=[&](const BodyPanel& panel,const std::string& group){
        std::vector<V> hems;
        auto solid=adaptiveBand(panel.faces,group=="Panels"?.039:.067,&hems);
        model.add(group,panel.name,Paint,openings::finish(model,panel.name,solid),Print::Skip,
                  "Reconstruction. Gaps, pressings and returns approximate. No attachment or fit data");
        model.parts.back().hemVertices=std::move(hems);
        if(panel.name=="Nose header")model.parts.back().tone=fascia::headerTone;
        // The small exposed portions behind the ends of the lower door
        // mouldings have an estimated dark edge finish. The skin, return
        // and rigid black strip keep independent physical boundaries.
        if(panel.name.starts_with("Front door ")||panel.name.starts_with("Rear door "))
            model.parts.back().tone=[](V p,V){
                double top=ordinate(rocker,p.x);
                return uint8_t(mix(6.,255.,ease((p.z-top+.85)/2.7)));
            };
    };
    for(const auto& panel:bodyPanelPatches(skin))emit(panel,"Panels");
    for(const auto& panel:closureBackingPatches(skin))emit(panel,"Closure structure");
}
} // namespace p2
