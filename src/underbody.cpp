#include "liner_clips.hpp"
#include "p2/closures.hpp"
#include "p2/openings.hpp"
#include "p2/shocks.hpp"
#include "p2/front_floor.hpp"
#include "p2/mouldings.hpp"
#include "p2/surface.hpp"
#include <cmath>
#include <algorithm>

namespace p2 {
namespace linerTrim {
namespace {
using Frame=manifold::mat3x4;
using Kit=std::vector<Part>;
using profile::axis;

// 31694435 and the early lamp-access drawing show a row along the lip,
// two inboard nuts and a separate pair at the spat. Neither the total
// number nor the reverse of a MY24 fastening is resolved. These positions
// and folded-edge captures are removable model joints, not OE clip IDs.
struct Site{
    std::string label;
    Frame frame;
    bool front;
    double dip;
    bool driven,lower;
};
std::vector<Site> stations(bool front){
    std::vector<Site> result;
    auto lip=[&](double degrees,double drop=0.){
        double c=std::cos(degrees*deg),s=std::sin(degrees*deg);
        double dip=front?0.:5.*ease((c-.75)/.25);
        double edge=849.+33.*s-(front?.087:.1325)*drop;
        V radial{c,0,s},out{0,1,0};
        V o=V{front?Car::front:Car::rear,edge-9.,Car::centerZ-drop}+(389.-dip)*radial;
        // Forward screw group and two upper clips in the MY24 bumper
        // view. The SHR43001 rear photo shows six screws aft of the tyre.
        // Retainers and extra edge stations are model hypotheses.
        bool driven=front?degrees>130.:degrees<60.;
        result.push_back({std::string(front?"Front":"Rear")+" liner edge "+
                         std::to_string(result.size()+1),{out,radial,cross(out,radial),o},front,dip,driven,!front&&degrees<9.});
    };
    if(front){
        lip(180.,29.);
        for(double a:{178.,165.,152.,139.,124.,107.,89.,72.,54.,36.,19.,6.})lip(a);
    }else{
        for(double a:{167.,148.,128.,108.,88.,71.,56.,43.,31.,18.,6.8})lip(a);
        lip(0.,22.);
    }
    return result;
}
struct Stud {
    V base;
    double inner,outer;
};
constexpr Stud inner[]{
    {{623.,523.51,467.},549.62,556.25},{{693.,525.99,502.},547.14,552.92}};

void edge(Kit& items,const Site& s){
    auto put=[&](const std::string& tag,Mat finish)->Part&{
        return items.emplace_back(Part{s.label+tag,finish,s.frame,{},{},{}});
    };
    auto& shoe=put(" keeper",Graphite);
    // A three-finger spring bridging from the liner trough. The central
    // finger rises behind the flare return. The two narrower leaves stay
    // between the flare and liner. The painted panel is never drilled.
    double t=(s.front?11.15:12.15)+s.dip;
    auto bend=[&](Poly xy,double a,double b){
        for(auto& p:xy)p.y=-p.y;
        shoe.z.extrude(std::move(xy),a,b);
    };
    shoe.y.extrude(rect(-6.45,-7.2,5.86,7.2,1.14,4),6.18,7.);
    shoe.y.turn({{3.,5.37},{4.54,5.37},{5.23,6.22},{5.23,6.61},{3.,6.61}},40);
    shoe.y.bore(axis(4.07,4.9,7.6),{},48);
    if(s.lower){
        // The moulded arch stops above the lower two positions. Turn
        // these leaves through a second bend around the leading edge
        // of the valance, without perforating the valance or rear tub.
        V o=s.frame[3];
        double x=(4000.-o.x)/s.frame[1].x;
        double y=(o.z<345.?873.89:873.04)-o.y;
        auto tine=[&](double start,double stop,bool outer){
            double m=y+(outer?4.42:-2.08);
            double begin=3991.7-o.x;
            bend({{4.7,6.98},{5.42,7.03},{8.89,begin-1.13},{10.98,begin},
                  {m-3.,x-3.25},{m-.7,x-2.2},{m+.58,x-.73},
                  {m-2.1,x+6.25},{m-2.31,x+7.64},{m-1.56,x+7.81},
                  {m-1.33,x+6.43},{m+1.48,x-1.04},{m+.1,x-2.54},
                  {m-2.68,x-4.05},{11.21,begin-.79},
                  {9.48,begin-1.74},{5.99,6.24},{4.7,6.24}},start,stop);
        };
        tine(-3.1,3.1,true);
        for(double z:{-7.2,3.65})tine(z,z+3.55,false);
    }else{
        bend({{4.7,6.23},{5.9,6.23},{6.94,6.59},{7.61,7.68},
             {7.61,t+2.61},{7.94,t+3.},{10.,t+3.23},{16.9,t+3.23},{18.1,t+3.86},
             {17.77,t+4.52},{16.65,t+4.03},{9.83,t+4.03},{7.4,t+3.68},
             {6.8,t+2.9},{6.8,7.95},{6.31,7.22},{5.72,6.96},{4.7,6.96}},-3.1,3.1);
        for(double z:{-7.2,3.65})
            bend({{4.63,6.28},{5.64,6.28},{7.87,8.34},{16.36,t-1.25},{18.04,t-.99},
                  {17.82,t-.32},{16.26,t-.54},{7.52,9.02},{5.32,6.94},{4.63,6.94}},z,z+3.55);
    }
    if(s.driven){
        auto& seat=put(" collar",Seal).y;
        seat.turn({{2.94,-1.29},{6.58,-1.29},{7.24,-.96},{7.24,-.68},
                   {6.81,-.45},{3.82,-.45},{3.82,7.22},{4.49,7.47},
                   {4.48,7.93},{3.74,9.28},{3.74,12.85},{3.39,13.23},{2.94,13.23}},48);
        seat.cut.push_back({profile::Feature::Extrusion,rect(-.61,-6.,.61,6.),{},3.4,14.});
        screw(put(" screw",Black).y,-1.70);
        return;
    }
    // Split tail and independently removable drive pin. Small separation
    // on all annuli shows the seated state without claiming interference.
    auto& clip=put(" collar",Seal);
    clip.y.turn({{2.23,-1.48},{4.29,-1.48},{4.29,-2.11},{6.82,-2.11},
                 {8.33,-1.58},{8.7,-.82},{8.7,-.4},{8.36,-.23},{3.82,-.23},
                 {3.82,7.22},{4.49,7.47},{4.48,7.93},{3.42,10.64},{2.23,10.64}},48);
    clip.y.cut.push_back({profile::Feature::Extrusion,{{-.61,-6.},{.61,-6.},{.61,6.},{-.61,6.}},
                         {},3.4,11.});
    put(" pin",Black).y.turn({{0.,-2.56},{3.27,-2.56},{3.95,-2.17},{3.95,-1.68},
                         {2.03,-1.68},{2.03,10.12},{1.53,10.72},{0.,10.72}},40);
}
void innerStud(Kit& items,const Stud& d,int i){
    auto put=[&](const std::string& tag,Mat finish)->profile::Recipe&{
        return items.emplace_back(Part{"Front liner abutment "+std::to_string(i)+tag,finish,
                      {{1,0,0},{0,1,0},{0,0,1},d.base},{},{},{}}).y;
    };
    double l=d.inner-d.base.y,h=d.outer-d.base.y;
    // Flat backing disc against the existing rail face. No body cut or
    // assumption about a hidden attachment to the production member.
    put(" post",Graphite).turn({{0,0},{10.46,0},{10.46,1.32},{8.18,2.2},
                    {3.15,2.2},{3.15,h+8.6},{2.65,h+9.3},{0,h+9.3}},48);
    put(" ferrule",Black).turn({{3.41,2.47},{7.8,2.47},{7.8,3.63},{5.58,4.54},
                    {5.58,l-2.65},{8.,l-1.32},{8.,l},{3.41,l}},48);
    auto& nut=put(" nut",Graphite);
    nut.turn({{0,h},{9.42,h},{9.42,h+1.44},{7.1,h+2.28},{0,h+2.28}},48);
    nut.extrude(ellipse({0.,0.},{6.34,6.34},6),h+1.82,h+6.96);
    nut.bore(axis(3.37,h-.75,h+7.44),{},40);
}
} // namespace
std::vector<Part> clips(){
    Kit result;
    for(bool front:{true,false})for(auto& s:stations(front))edge(result,s);
    int n=0;
    for(auto& d:inner)innerStud(result,d,++n);
    return result;
}
void cut(const std::string& name,std::vector<openings::Hole>& bores){
    bool fore=name=="Front liner R"||name=="Front liner L";
    if(!fore&&name!="Rear liner R"&&name!="Rear liner L")return;
    auto put=[&](V at,V direction,double r){
        if(name.ends_with(" L")){at=mirrorY(at);direction=mirrorY(direction);}
        bores.push_back({at,direction,r,11.,48});
    };
    for(auto& s:stations(fore))put(s.frame[3],s.frame[1],4.16);
    if(fore)for(auto& d:inner)put({d.base.x,d.inner,d.base.z},{0,1,0},4.09);
}
void install(Model& m){
    for(const auto& h:clips())
        m.both("Wheel wells",h.label,h.finish,
              profile::fromAxes(h.x,h.y,h.z,h.label).Transform(h.frame),Print::Skip,
              "Assumed liner retention study. Unverified stations, hardware and engagement");
}
} // namespace linerTrim

namespace {
// The inner fender is an open, returned arch. Carried-in material follows
// the barrel around the shoulder and leaves a swept cutout up the inboard
// wall. The two silhouettes refer to 31694435 and 31694437 donor images.
// The ribs and clearances do not locate suspension or panel clips.
BodyPanel well(bool front){
    double axle=front?Car::front:Car::rear;
    auto name=front?"Front liner R":"Rear liner R";
    struct Arc{double a,drop;};
    std::vector<Arc> rail;
    for(double dz:{151.,143.,119.,80.,49.,21.})rail.push_back({pi,dz});
    for(int i=0;i<=106;++i)rail.push_back({pi*(1-i/106.),0.});
    for(double dz:{21.,45.,86.,120.,142.,149.})rail.push_back({0.,dz});
    Patch outside{name,{},false},inside{name,{},false};
    for(auto [a,drop]:rail){
        double rear=std::cos(a),top=std::sin(a);
        double left=front?139.:214.,right=front?153.:185.;
        double pocket=mix(left,right,ease((rear+.4)/.9));
        if(front)pocket+=98.*ease((rear+.523)/.14)*ease((-.075-rear)/.14);
        // Maintain a monotone draw in the deep front pocket. The last
        // return starts at pocket+17, which can lie beyond the blend.
        double mouth=mix(258.,pocket,.48);
        if(front)mouth=std::max(mouth,pocket+23.);
        double key=front?1.-ease((std::abs(rear-.092)-.275)/.203):1.-ease((std::abs(rear-.173)-.323)/.157);
        double shoulder=ease((std::abs(rear)-.26)/.18)*ease((.955-std::abs(rear))/.11);
        double bead=shoulder*std::pow(.5+.5*std::cos((front?22.:32.)*a),5.);
        double depth=drop/151.;
        double outer=859.+33.*top-7.*depth;
        if(front&&rear<0.)outer-=7.*depth;
        if(!front&&rear>0.)outer-=13.*depth;
        // Y, radius and inner-skin displacement in that order.
        struct Ring{double y,r,dy,dr;};
        std::vector<Ring> rows{
            {outer,395.,-.3,3.8},{outer-4.,394.,-.3,3.8},
            {outer-11.,392.,-.3,3.8},{outer-16.,389.,-.4,3.8},
            {outer-22.,389.,-.4,3.8},{outer-32.,394.,-.4,3.8},
            {outer-46.,394.,-.4,3.8},{772.,390.,-.4,3.8},
            {722.,388.,-.4,3.8},{661.,385.-bead*2.,-.9,3.8},
            {620.,381.-bead*4.,-1.2,3.5},{593.,375.-bead*7.,-1.85,3.15},
            {571.,354.-bead*7.,-2.85,2.35},{562.,327.-bead*6.,-3.7,1.},
            {559.+bead*8.,302.,-3.7,.65},{554.+bead*9.,271.,-3.8,.5},
            {550.+bead*5.,mouth,-3.8,.3},
            {547.,pocket+17.,-3.8,.15},{549.,pocket+11.,-3.8,.1},
            {553.,pocket+6.,-3.8,.1},{553.,pocket,-3.8,.1}
        };
        if(front){
            // Draw the felt over the high shoulder of the strut tower. The
            // central aperture remains open to the spring and hose below.
            // The lip turns outboard above the spring seat. Spans and
            // stand-off are model clearances, not a measured cut line.
            const Ring crown[]{
                {765.,391.,-.4,3.8},{722.,388.,-.5,3.8},{699.,384.,-.8,3.7},
                {682.,378.,-1.7,3.3},{672.,371.,-2.7,2.7},{666.,365.,-3.3,1.9},
                {663.,358.,-3.7,1.1},{661.,353.,-3.8,.4},{660.,347.,-3.8,.14},
                {659.,341.,-3.8,.11},{659.,336.,-3.8,0.},{659.,332.,-3.8,-.2},
                {660.,329.,-3.7,-.9},{662.,327.,-3.3,-1.9}};
            for(size_t i=7;i<rows.size();++i){
                auto& p=rows[i];
                const auto& q=crown[i-7];
                p={mix(p.y,q.y,key),mix(p.r,q.r,key),mix(p.dy,q.dy,key),mix(p.dr,q.dr,key)};
            }
        }
        auto& strip=outside.poles.emplace_back();
        auto& back=inside.poles.emplace_back();
        for(size_t i=0;i<rows.size();++i){
            // Stop each shortened station earlier on the same section
            // line. This preserves the fold and the inside/outside order.
            double step=double(i)-key*(front?0.:11.83)*std::max(0.,double(i)-6.)/14.;
            size_t j=std::min(rows.size()-2,size_t(step));
            double u=step-j;
            auto p=rows[j],q=rows[j+1];
            double y=mix(p.y,q.y,u),r=mix(p.r,q.r,u);
            double dy=mix(p.dy,q.dy,u),dr=mix(p.dr,q.dr,u);
            // Additional draw under the C-pillar foot.
            if(!front&&rear<0.)r-=14.5*ease((y-583.)/68.)*ease((819.-y)/64.)*
                                    ease((a-1.90)/.30)*ease((2.85-a)/.30);
            if(!front&&rear>.75) r-=5.*ease((rear-.75)/.25);
            if(rear<-.99&&drop>49.){
                double land=ease((drop-49.)/51.)*ease((y-583.)/36.);
                double face=deflectorSeat(front,y)+(front?3.8:0.);
                r=mix(r,axle-face,land);
                dr=mix(dr,3.8,land);
            }
            // The outer bead rises behind the edge of the flare. Keep
            // the fastener valley; turn down beneath the C-post step.
            if(i==6){
                double form=ease((top+.009)/.235)*(front?1.:ease((.976-rear)/.121));
                double draw=front?0.:2.02*ease((a-1.87)/.22)*ease((2.89-a)/.3);
                for(auto h:Poly{{.19,2.6},{.52,4.51},{.84,4.12}}){
                    double radius=r+form*(h.y-draw*.924);
                    double width=mix(outer-32.,y,h.x);
                    strip.emplace_back(axle+rear*radius,width,Car::centerZ-drop+top*radius);
                    back.emplace_back(axle+rear*(radius+dr),width+dy,Car::centerZ-drop+top*(radius+dr));
                }
            }
            if(!front&&i>6){
                // A formed step follows the outboard edge of the removable
                // adjustment panel. The panel can drop toward the wheel.
                double rib=ease((a-.817)/.152)*ease((1.918-a)/.147);
                if(rib>0.){
                    // Broaden the return around the forward shoulder
                    // of the damper access piece. This maintains a lap
                    // in side projection without bonding the two skins.
                    double nose=ease((a-1.622)/.103)*ease((1.915-a)/.111);
                    double v=(y-793.)/(24.5+8.8*nose);
                    double q=1.-v*v;
                    if(q>0.){
                        r-=(19.4+.32*nose)*rib*q*q;
                        dy-=3.3*rib*clamp(3.1*std::abs(v*q))*(v>0.?1.:-1.);
                    }
                }
            }
            double z=Car::centerZ-drop;
            // Run the wet edge into a short upturned return at the
            // rear valance. The base of the fold is ahead of the two
            // lower keepers. The crown trough continues underneath.
            if(!front&&rear>.97&&i<2){
                double h=z+top*r;
                double gain=ease((h-231.)/51.)*ease((415.-h)/18.);
                double width=875.6-2.6*ease((321.-h)/46.)
                             -1.3*ease((h-370.)/18.);
                y=mix(y,i==0?width:width-15.,gain);
                r=mix(r,((i==0?3991.25:3984.9)-axle)/rear,gain);
                dy=mix(dy,i==0?-.98:-.52,gain);
            }
            strip.emplace_back(axle+rear*r,y,z+top*r);
            back.emplace_back(axle+rear*(r+dr),y+dy,z+top*(r+dr));
        }
    }
    return {name,closeSheet(std::move(outside),std::move(inside))};
}
// The MY24 adjustment view shows an open notch over the damper and two
// retention points on the rear liner. Keep the lift-up piece separate.
BodyPanel accessFlap(){
    struct S{double x,bottom,base,knee,mid,tip,outer;};
    Patch p{"Rear liner access flap R",{},false},q{p.name+" return",{},false};
    const S rows[]{
      {3489.,631.,567.,660.,580.,681.,617.},{3491.,594.,561.,653.,577.,693.,646.},
      {3495.,582.,560.,638.,571.,701.,674.},{3508.,572.,560.,628.,565.,708.45,705.},
      {3520.,565.,560.,623.,563.,712.75,715.},{3529.,570.,561.,626.,566.,714.8,727.},
      {3537.,586.,565.,632.,570.,715.87,737.},{3546.,592.,567.,638.,575.,716.,748.},
      {3558.,596.,570.,646.,605.,718.,761.},{3579.,597.,585.,655.,634.,720.,769.},
      {3595.,594.,602.,652.,645.,721.,772.},{3604.,589.,613.,646.,646.,721.,773.},
      {3616.,588.,615.,647.,638.,721.,772.},{3622.,597.,636.,654.,647.,721.,770.},
      {3625.,631.,650.,674.,656.,720.,771.},{3629.,660.,653.,690.,662.,720.,769.},
      {3635.,677.,657.,699.,672.,719.,770.},{3645.,685.,659.,703.,678.,717.,768.},
      {3664.,687.,661.,703.,678.,715.,765.},{3675.,682.,661.,701.,680.,713.,761.},
      {3680.,671.,662.,696.,679.,712.,761.},{3686.,644.,661.,685.,670.,711.,762.},
      {3691.,612.,660.,673.,665.,709.,760.},{3697.,597.,655.,659.,662.,707.,760.},
      {3705.,593.,645.,650.,655.,704.,761.},{3717.,589.,628.,641.,645.,700.,762.},
      {3732.,581.,604.,637.,623.,696.,760.},{3743.,570.,589.,629.,607.,692.,755.},
      {3754.,564.,579.,616.,594.,686.,743.},{3769.,574.,573.,608.,590.,679.,733.},
      {3782.,567.,574.,605.,592.,673.,721.},{3793.,552.,571.,607.,591.,667.,701.},
      {3805.,544.,571.,601.,588.,660.,685.},{3812.,542.,572.,599.,587.,654.,676.},
      {3819.,550.,573.,593.,586.,648.,669.},{3824.,567.,576.,591.,586.,640.,657.},
      {3827.,587.,581.,602.,592.,624.,637.},{3829.,595.,583.,605.,594.,618.,623.}};
    for(auto s:rows){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        auto land=[&](double y,double z,double angle,double t){
            // Crown laid over the main liner. The inner bead kinks
            // away from the working space around the lower screw.
            double v=(s.x-3768.)/38.+2.6*(t-.39);
            double u=(s.x-3568.)/37.-1.9*(t-.33);
            double rib=5.*(ease(1.-std::abs(v))+ease(1.-std::abs(u)))*
                         ease((t-.116)/.17)*ease((.71-t)/.24);
            double dy=std::cos(angle),dz=-std::sin(angle);
            double shift=4.*ease((3541.-s.x)/16.)*ease((.92-t)/.18);
            a.emplace_back(s.x,y+shift+rib*dy,z+rib*dz);
            b.emplace_back(s.x,y+shift+(rib-3.1)*dy,z+(rib-3.1)*dz);
        };
        double m0=std::atan2(s.mid-s.base,s.knee-s.bottom);
        for(double t:{0.,.07,.16,.25,.4,.58,.75,.92,1.})
            land(mix(s.base,s.mid,t),mix(s.bottom,s.knee,t),m0,t*.47);
        for(double t:{.05,.12,.2,.29,.38,.49,.59,.72,.81,.91,.96,1.}){
            double y=mix(s.mid,s.outer,t*t);
            double z=mix(s.knee,s.tip,1.-sqr(1.-t));
            double m=std::atan2((s.outer-s.mid)*t,(s.tip-s.knee)*(1.-t));
            land(y,z,mix(m0,m,ease(t/.4)),.47+.53*t);
        }
    }
    return {p.name,closeSheet(p,q)};
}
// Varying floor stations keep the outer valances, access covers and
// axle shields independent. The two lowest stations reference the two
// manual clearance callouts. Their actual longitudinal locations are unknown.
double ground(double x){
    return 146.+7.*ease((x-890.)/1010.)+8.*ease((x-1900.)/1620.)
          +60.*sqr(clamp((601.-x)/558.))+133.*ease((x-3675.)/842.);
}
Poly floorPair(Poly edge){
    auto p=edge;
    for(auto it=edge.rbegin();it!=edge.rend();it++)p.emplace_back(it->x,-it->y);
    return roundCorners(p,17.,4);
}
// Individual folded side returns close the view over the thin shields.
// Their lands follow the lower stations, without filling the underfloor
// or running through a wheel opening as a solid block.
void returns(Model& m){
    auto baffle=[&](const std::string& name,double from,double to,double y,double bottom,
                  double upper,double fold,double wall,Mat finish){
        Patch r{name,{},false},back{name+" rear",{},false};
        int count=int((to-from)/22.)+4;
        for(int i=0;i<count;i++){
            double u=greville(i,count);
            double x=mix(from,to,u);
            auto& line=r.poles.emplace_back();
            double top=upper, lowZ=ground(x)+bottom;
            if(name.starts_with("Front"))top=244.-35.*ease((x-477.)/135.);
            if(name.starts_with("Rear"))top+=94.*ease((x-3760.)/417.);
            auto& inner=back.poles.emplace_back();
            double radius=.72*fold;
            for(int k=0;k<=8;k++){
                auto point=[&](double delta){
                    if(k<2)return V{x,y+delta,mix(lowZ,top-radius-3.,k*.85)};
                    double a=pi*.5*clamp((k-2)/5.);
                    return V{x,y+radius-(radius-delta)*std::cos(a)+(k==8?fold-radius:0.),
                             top-radius+(radius-delta)*std::sin(a)};
                };
                line.push_back(point(0.));
                inner.push_back(point(wall));
            }
        }
        auto shape=sampleBand(closeSheet(r,back),3,3);
        m.both("Underbody",name,finish,shape,Print::Skip,
               "Estimated folded shield edge. Airflow and attachment unknown");
    };
    baffle("Front wheelhouse deflector",553.,1190.,400.,39.,238.,18.,2.9,WheelWell);
    baffle("Sill undertray return",1257.,3183.,687.,12.,201.,4.5,1.8,Sill);
    baffle("Forward return cap",1171.,1316.,470.,13.,209.,9.,2.6,WheelWell);
    baffle("Aft return cap",3167.,3289.,411.,16.,219.,9.,2.6,WheelWell);
    baffle("Rear wheelhouse deflector",3250.,4037.,393.,24.,215.,10.,2.8,WheelWell);
}
void shields(Model& m){
    auto cover=[&](std::string label,const Poly& outline,double offset,double thick,
                   double step,double start,double end,Mat finish=WheelWell){
        auto shape=drape(outline,step>0?16.:34.,[&](P pt){
            double x=pt.x,y=pt.y;
            double relief=0.;
            if(step>0.){
                double rib=std::abs(std::remainder(y,step));
                double draw=ease((x-start)/46.)*ease((end-x)/46.);
                relief=6.4*ease((rib-21.)/15.)*draw;
            }
            double z=ground(x)+offset+relief+12.*ease((std::abs(y)-511.)/189.);
            return V{x,y,z+thick};
        },V{0,0,thick});
        m.add("Underbody",label,finish,shape,Print::Skip,
              "Undertray profile study from donor views. No clips or undercarriage tolerances");
    };
    foredeck::addFrontShields(m);
    cover("Centre underfloor",floorPair({{1421,645},{1442,685},
          {3112,685},{3183,564},{3185,526}}),0.,6.,169.,1310.,3091.,Sill);
    addRearShields(m);
    for(double dir:{1.,-1.}){
        auto sided=[dir](Poly p){for(auto& a:p)a.y*=dir;return roundCorners(p,12.,4);};
        std::string suffix=dir>0?" R":" L";
        cover("Rocker undertray"+suffix,sided({{1301,696},{1310,795},{1474,812},
               {3024,810},{3130,781},{3130,696}}),6.,7.,0.,0.,0.);
    }
}
} // namespace

std::vector<BodyPanel> wheelLiners(){
    std::vector<BodyPanel> set;
    for(int i=0;i<3;++i){
        auto liner=i==2?accessFlap():well(i==0);
        set.push_back(liner);
        liner.name.back()='L';
        for(auto& face:liner.faces){
            face.flip=!face.flip;
            for(auto& row:face.poles)for(auto& q:row)q=mirrorY(q);
        }
        set.push_back(std::move(liner));
    }
    return set;
}
void addUnderbody(Model& m){
    shields(m);returns(m);addAirGuides(m);shock::addClips(m);linerTrim::install(m);
    for(auto& liner:wheelLiners())
        m.add("Wheel wells",liner.name,WheelWell,openings::pierce(adaptiveBand(liner.faces,.086),liner.name),
              Print::Skip,"Formed liner study. Suspension envelope unknown");
}
} // namespace p2
