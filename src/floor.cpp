#include "p2/floor.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
namespace p2::cabin {
namespace {
double ramp(double x,double lo,double hi){return ease((x-lo)/(hi-lo));}
double land(double x,double a,double b,double c,double d){
    return ramp(x,a,b)*ramp(x,d,c);
}
}
// The earlier RiDC cars give a 412/417 mm threshold and an 87 mm
// step down. Use 325 near the footwell. The floor drops beside the
// centre tunnel behind the front seats, then wraps the high aft cover.
// The right-hand cover has an extra raised pressing. All transitions
// are estimates independent of the underbody's actual loading.
double finish(double x,double y){
    double w=std::abs(y);
    double z=230.+95.*ramp(x,1185.,1287.);
    // Local steps clear the ribs on the forward lid.
    z+=6.*ramp(x,1500.,1610.)+15.*land(x,1871.,1910.,1983.,2063.);
    z=mix(z,286.,ramp(x,2296.,2360.));
    z+=16.*land(x,2390.,2440.,2595.,2639.)*land(y,257.,306.,451.,501.);
    z+=4.4*ramp(w,606.,663.);
    // Do not stack the spine height with the rise under the rear seat.
    // Draw the tunnel inboard along the seat rail beds. Keep the same
    // transverse slope at the lower corners as the front and rear wells.
    const double bed=land(x,1650.,1750.,2321.,2420.);
    double tunnel=land(x,1333.,1421.,2780.,2840.)*ramp(w,168.-26.*bed,112.-9.*bed);
    double shelf=ramp(x,2647.,2732.)*ramp(w,579.-.10*(x-2730.),502.-.10*(x-2730.));
    z=mix(z,447.,std::max(tunnel,shelf));
    double shoulder=land(x,2710.,2775.,2995.,3044.);
    // Flat clearance above two separate arch pressings on the pack.
    double wide=y>0.?438.:389.;
    double peak=shoulder*ramp(w,wide+47.,wide);
    z=mix(z,531.,peak);
    return z+7.5*land(x,3041.,3089.,3181.,3224.)*ramp(w,455.,403.);
}
namespace {
BodyPanel sheet(bool carpet,bool rear){
    Patch panel{carpet?"Carpet":rear?"Seat well pan":"Passenger floor pan",{},false};
    // Use one spline support grid for both parts. Bound the vertical
    // separation even through the steep returns around the rear seat.
    Poly edge{{1166,508},{1188,510},{1203,516},{1242,521},{1260,525},{1290,575},
        {1322,661},{1362,674},{1427,674},{1560,674},{1785,675},{1863,675},
        {1981,675},{2070,675},{2256,675},{2374,675},{2466,675},{2600,674},{2619.,674.},{2620.6,674.},{2664.,674.},{2702.,674.},
        {2775,673},{2981,671},{3095,666},{3147,658},{3180,547},
        {3205,525},{3228,524},{3247,524}};
    for(size_t i=1;i<edge.size();++i){
        if(carpet&&i<=2)continue;
        if(carpet&&edge[i].x>2702.)break;
        if(rear&&edge[i-1].x<2620.)continue;
        if(!rear&&!carpet&&edge[i].x>2619.)break;
        auto a=edge[i-1],b=edge[i];
        double step=(a.x<1450.||(a.x>1730.&&a.x<2010.)||a.x>2200.)?12.:26.;
        int n=int(std::ceil((b.x-a.x)/step));
        for(int k=panel.poles.empty()?0:1;k<=n;k++){
            auto p=a+(b-a)*(k/double(n));
            auto& row=panel.poles.emplace_back();
            for(int j=-57;j<=57;++j){
                double t=j/57.;
                // Return inside the front/belt posts and bend inboard
                // of the rear kick-up rails. Keep a tangent into each edge.
                double width=p.y-16.5*land(p.x,1306.,1350.,1480.,1550.)
                    -23.*land(p.x,2170.,2245.,2515.,2608.);
                double limit=543.-.655*(p.x-3070.);
                width=mix(width,std::min(width,limit),ramp(p.x,2965.,3064.));
                double y=width*t;
                double h=finish(p.x,y);
                double bead=1.55*sqr(std::cos(10.*pi*t))+1.1*ramp(std::abs(t),.89,.99);
                // Local ribs in the rear deck land on the flange behind
                // the paired apertures. Keep the footwell break clear.
                if(rear){
                    double w=std::abs(y);
                    bead=mix(bead,1.18,land(p.x,2670.,2731.,3020.,3094.));
                    bead+=2.3*land(p.x,3053.,3078.,3114.,3142.)*land(w,84.,130.,339.,377.)
                         *sqr(std::cos(20.*pi*t));
                    bead+=4.1*land(p.x,2728.,2751.,3018.,3044.)*
                           land(w,415.,436.,449.,476.);
                }
                row.emplace_back(p.x,y,carpet?h:h-11.+bead);
            }
        }
    }
    return {panel.name,closeSheet(panel,{0,0,carpet?-6.5:-2.2})};
}
} // namespace
BodyPanel floor(bool carpet){return sheet(carpet,false);}
BodyPanel benchPan(){return sheet(false,true);}

// Openings visible in a stripped rear clip. Do not use these curves
// to establish clearance to a real cover, or as working templates.
void floorPorts(const std::string& name,std::vector<openings::Slot>& out){
    const openings::Plane up{{0,0,0},{0,0,1}};
    if(name=="Seat well pan"){
        for(double side:{-1.,1.}){
            double width=side>0.?430.:394.;
            Poly a{{2742.,79.},{2750.,46.},{2957.,46.},{3003.,57.},{3032.,80.},
                  {3032.,352.},{3005.,387.},{2944.,width},{2779.,width},{2748.,width-29.}};
            for(auto& p:a)p.y*=side;
            out.push_back({up,roundCorners(a,27.,5),350.,595.});
        }
    }else if(name=="Passenger floor pan"){
        out.push_back({up,rect(2459.,322.,2570.,435.,20.,6),238.,343.});
    }else if(name=="Seat crossmember hat"){
        for(double sign:{-1.,1.}){
            for(auto a:Poly{{3231.,100.},{3239.,304.},{3268.,424.}})
                out.push_back({up,ellipse({a.x,sign*a.y},{6.4,6.4},32),561.,636.});
            out.push_back({up,rect(3245.,sign*206.-5.,3266.,sign*206.+5.,4.4),561.,636.});
        }
    }
}
} // namespace p2::cabin
