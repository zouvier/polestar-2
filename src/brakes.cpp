#include "p2/rolling.hpp"
#include "brake_mounts.hpp"
#include "p2/shocks.hpp"
#include "p2/surface.hpp"
#include <manifold/polygon.h>

namespace p2 {
namespace {
using Solids=std::vector<Solid>;
using Loop=std::vector<V>;

Solid plate(Poly p,double a,double b,double blend){
    return roundedPlate(std::move(p),-b,-a,blend).Rotate(90.);
}
// Geometry study only. All shapes are static and use mm in the wheel
// frame. Within each caliper X is outward on its projected centreline,
// Y is outboard from the wheel mounting face and Z runs across the pads.
// Only the interfaces to the existing model constrain the hidden faces.
constexpr double rake=13.;
P frontFrame(P p){
    double c=std::cos(rake*deg),s=std::sin(rake*deg);
    return {-c*p.x+s*p.y,s*p.x+c*p.y};
}
Poly fromElevation(Poly p){
    for(auto& q:p)q=frontFrame(q);
    return p;
}
Solid turn(P p,Poly path,int n=48){
    return revolved(std::move(path),n).Translate({p.x,0.,p.y});
}
Solid drill(P p,double r,double lo,double hi,int n=40){
    return cylinderY(r,lo,hi,p.x,p.y,n);
}
// Re-triangulate the short slivers where bores meet fillet bands
// before rotating and translating out to the wheel station.
Solid dressed(Solid s){
    return s.Simplify(.004).WithPrecision(6.e-6).RemoveDegenerates();
}
Solid ring(P p,double r,double R,double lo,double hi){
    return turn(p,{{r,lo},{R,lo},{R,hi},{r,hi}});
}
Solid axis(V a,V b,double r,int n=32){
    V v=b-a;
    double h=length(v);
    V normal=v/h;
    V u=std::abs(normal.x)<.93?normalize(cross(normal,V{1.,0.,0.})):
                               normalize(cross(normal,V{0.,0.,1.}));
    return Solid::Cylinder(h,r,r,{n}).Transform({u,cross(normal,u),normal,a});
}
Solid otherSide(Solid s,double mid=-30.5){
    return mirror(s).Translate({0.,mid*2.,0.});
}
Solid portScrew(V p,V n){
    auto stud=[&](double a,double b,double r,int k=32){
        return axis(p+n*a,p+n*b,r,k);
    };
    return stud(-6.2,6.7,2.72)+stud(.24,4.78,4.96,6)+stud(5.91,7.35,3.16);
}
Solid rubberCap(V p,V n){
    auto neck=axis(p+n*5.3,p+n*15.6,4.4);
    return neck+axis(p+n*6.8,p+n*8.35,5.2)
        +ellipsoid(p+n*15.4,{4.4,4.4,1.76},24)-axis(p+n*4.53,p+n*8.62,3.52);
}
const char* level(double z){return z>0.?"upper ":"lower ";}

struct Caliper {
    Model& m;
    Axle a;
    void add(std::string title,Mat mat,Solid s)const{
        std::string label=a.isFront?"Front ":"Rear ";
        s=a.isFront?s.Mirror({1,0,0}).Rotate(0.,rake):s.Rotate(0.,-36.);
        auto located=brakeMount::located(s.Translate(rolling::origin(a)));
        m.both("Brakes",label+title,mat,located,Print::Skip,
               a.isFront?"MY24 fleet p. 30 elevation and Brembo P 94 001 pad envelope. Split, depth, details and gaps reconstructed":
               "Rear slider photo study with P 86 029 pad envelope. Hidden shape, guides and offsets unmeasured");
    }

    // Crimp and open hard-line union. The reconstruction stops at this
    // socket. There is no inferred brake pipe or body-side fastener.
    void hoseEnd(Loop path,V start,V direction)const{
        V v=normalize(direction),u=normalize(cross(v,V{0.,0.,1.}));
        if(a.isFront){
            path.push_back(start-v*34.);
            path.push_back(start-v*24.);
        }
        path.push_back(start-v*13.);
        path.push_back(start-v*4.);
        path.push_back(start+v*4.);
        path.push_back(start+v*10.);
        path.push_back(start+v*13.);
        auto unionEnd=revolved({{4.87,0.},{6.1,0.},{6.35,.4},{6.35,3.4},
             {6.,3.81},{6.,5.26},{6.35,5.67},{6.35,10.},{6.,10.41},{6.,11.86},
             {6.35,12.27},{6.35,14.6},{7.5,15.25},{7.5,18.1},{6.55,18.1},
             {6.55,20.4},{7.25,20.4},{7.25,23.4},{6.45,24.3},{6.45,29.6},
             {6.,30.},{4.45,30.},{3.81,29.4},{3.81,20.9},{1.95,19.2},
             {1.95,14.2},{4.87,14.2}},40);
        if(a.isFront){
            auto band=revolved({{4.84,-2.38},{6.47,-2.38},{6.94,-1.82},{6.94,1.82},
                                {6.47,2.38},{4.84,2.38}},32);
            for(int i=0;i<3;++i)
                add("inboard hose band "+std::to_string(i+1),Seal,
                    band.Transform({u,v,cross(u,v),start-v*(11.+10.*i)}));
        }
        add("caliper inboard hose end",Seal,tube(openSpline(path,6),a.isFront?4.33:4.37,24));
        add("inboard hose socket",Brake,unionEnd.Transform({u,v,cross(u,v),start}));
    }

    // The front takeoff shows a pierced tag, a large waist and several
    // narrow collars. Use the existing hole in the strut, not the adjacent
    // stabiliser tab. The loop and hardware are static clearance shapes.
    void frontLine()const{
        auto t=shock::frame(true);
        auto at=[&](V p){
            V d=t[3]+t[0]*p.x+t[1]*p.y+t[2]*p.z-rolling::origin(a);
            auto loc=frontFrame({d.x,d.z});
            return V{loc.x,d.y,loc.y};
        };
        auto tag=[&](std::string label,Mat mat,Solid s){
            m.both("Brakes","Front inboard hose "+label,mat,brakeMount::located(s.Transform(t)),Print::Skip,
                   "Takeoff tag study. Strut seat, hardware and routing inferred");
        };
        const P eye{-46.,231.7},hose{-72.,231.7};
        auto link=plate(roundCorners({{-83.2,220.6},{-69.,220.6},{-49.,223.5},
                        {-37.8,223.5},{-37.8,239.9},{-49.,239.9},{-69.,242.8},
                        {-83.2,242.8}},6.8),2.32,4.6,.63);
        tag("clip",Brake,link-drill(eye,4.94,1.,6.)-drill(hose,7.95,1.,6.));
        tag("clip pin",Alloy,drill(eye,4.34,-11.,6.)+drill(eye,7.49,4.9,6.21)
                              +drill(eye,7.25,6.,10.94,6));
        tag("clip collar",Brake,drill(eye,7.73,-9.23,-2.33,6)-drill(eye,4.82,-10.,-2.));
        tag("grommet",Seal,turn(hose,{{4.8,-3.5},{8.42,-3.5},{9.54,-2.2},{9.54,2.},
                 {7.52,2.},{7.52,4.92},{9.54,4.92},{9.54,9.18},{8.42,10.54},{4.8,10.54}}));
        // From the caliper through the grommet, turning forward alongside the liner.
        Loop path{{164.,-104.,41.},{164.,-104.,48.},{164.,-104.,57.},{164.,-104.,69.},
                 {161.,-107.,86.},{155.,-115.,101.},{147.,-128.,116.},
                 {135.,-148.,135.},{119.,-173.,159.},{104.,-195.,178.},
                 {98.3,-208.,183.5}};
        for(double y:{27.,17.,10.,0.,-8.})path.push_back(at({hose.x,y,hose.y}));
        path.push_back(at({-74.,-17.,231.2}));
        path.push_back(at({-82.,-26.,229.4}));
        path.push_back(at({-94.,-30.8,227.1}));
        const V base{-137.,-31.,221.};
        hoseEnd(path,at(base),at(base+V{-1.,0.,-.14})-at(base));
    }

    // Each piston has an open cup behind the backing plate. The short rim
    // and the annular lip are visible in the clearance to the pad shim.
    void cup(std::string title,P p,double r,double seat,bool invert=false)const{
        auto side=[&](const Solid& s){return invert?otherSide(s):s;};
        auto cup=turn(p,{{0.,seat+9.3},{r-2.7,seat+9.3},{r-2.7,seat-.92},
                         {r-2.14,seat-1.45},{r-.3,seat-1.45},{r,seat-1.18},
                         {r,seat+10.41},{r-.54,seat+11.2},{0.,seat+11.2}},64);
        auto lip=turn(p,{{r+.24,seat-.77},{r+.84,seat-1.12},{r+1.5,seat-.69},
                         {r+1.75,seat-.38},{r+2.17,seat-.59},{r+2.8,seat-.27},
                         {r+2.8,seat+1.92},{r+.24,seat+1.92}},64);
        add(title+"piston",Brake,side(cup));
        add(title+"piston boot",Seal,side(lip));
    }

    // Replacement backing proportions and spaced ears from P 94 001.
    // The reference profile calls out 137.8 x 94.9. The product entry
    // rounds that to 138 x 95 and lists an 18 mm stack.
    void frontPads()const{
        Poly half{{113.8,0.},{113.2,13.},{111.24,27.},{109.,34.},{109.,39.},
                  {118.9,64.},{121.8,67.7},{125.,69.},{183.,69.},{185.,65.6},{190.,65.6},
                  {192.,69.},{204.,69.},{204.,55.4},{190.,55.4},{188.,57.},
                  {183.9,57.},{183.9,49.5},{193.4,49.5},{193.4,40.5},
                  {198.7,40.5},{198.7,48.},{204.,48.},{204.,35.1},
                  {188.,35.1},{188.,11.},{194.,9.},{196.,0.}};
        Poly shape=half;
        for(int j=int(half.size())-2;j>0;--j)shape.emplace_back(half[j].x,-half[j].y);
        auto plateFace=plate(roundCorners(shape,1.82,3),-.32,4.43,.42)
            .Translate({-109.,0.,0.}).Scale({94.9/95.,1.,137.8/138.}).Translate({109.,0.,0.});
        for(double t:{-62.,62.})
            plateFace=plateFace-sectionPrism(rect(193.,t-3.,199.8,t+3.,1.4),-1.,7.);
        auto notch=drill({181.,-23.3},5.63,-14.,7.)
                   +box({186.5,0.,-23.3},{11.,28.,10.74});
        auto shim=plate(roundCorners({{115.7,0.},{111.9,37.},{123.,66.},{174.,66.},
                      {175.,11.},{179.,6.},{179.,-6.},{175.,-11.},{174.,-66.},
                      {123.,-66.},{111.9,-37.}},7.),4.61,5.4,.28);
        // The inner boundary rises slightly at midspan. The outer arc
        // remains inside the nominal 375 mm rotor in wheel projection.
        Poly land{{115.4,0.},{114.8,15.},{112.7,26.},{110.54,36.6},{111.25,40.},
                  {120.6,63.},{125.3,67.1},{172.8,67.1},{175.65,63.},
                  {179.8,49.},{183.4,35.},{185.95,17.},{186.74,0.}};
        auto lining=land;
        for(int j=int(land.size())-2;j>0;--j)lining.emplace_back(land[j].x,-land[j].y);
        auto friction=plate(roundCorners(lining,3.2),-12.6,-.51,.58);
        for(bool inside:{false,true}){
            std::string name=inside?"inner pad":"outer pad";
            auto side=[&](const Solid& s){return inside?otherSide(s.Mirror({0,0,1})):s;};
            add(name,Graphite,side(friction-notch));
            add(name+" plate",Black,side(plateFace-notch));
            add(name+" shim",Seal,side(shim));
            for(double t:{-36.,30.}){
                cup(std::string(inside?"caliper inboard ":"caliper outboard ")+level(t),
                    {149.5,t},20.,7.18,inside);
                // Paired folded tabs face the open mouths of the pistons.
                // Direction alternates as in the replacement backing views.
                Poly tab{{-13.6,12.7},{-14.1,10.8},{-12.9,7.3},{-10.5,5.94},
                         {-9.3,5.6},{9.3,5.6},{10.5,5.94},{12.9,7.3},{14.1,10.8},
                         {13.6,12.7},{12.77,12.3},{13.11,10.7},{12.04,7.89},
                         {10.2,6.83},{9.18,6.56},{-9.18,6.56},{-10.2,6.83},
                         {-12.04,7.89},{-13.11,10.7},{-12.77,12.3}};
                auto clip=prism(tab,-4.25,8.5)+drill({0.,0.},3.08,6.23,7.9,24);
                if((t>0.)!=inside)clip=clip.Rotate(0.,90.);
                clip=clip.Translate({149.5,0.,t});
                add(name+" "+level(t)+"clip",Alloy,inside?otherSide(clip):clip);
            }
        }
        // A shallow reduced middle on the two long pins. Both ends pass
        // through actual cast walls, the pad ears stay independent.
        for(double t:{-45.,45.}){
            P p{196.,t};
            auto pin=turn(p,{{0.,-87.9},{2.86,-87.9},{3.48,-87.44},{3.48,-84.4},
                      {2.04,-84.4},{2.04,-46.},{1.72,-44.5},{1.72,-16.5},
                      {2.04,-15.},{2.04,17.65},{1.56,18.6},{0.,18.6}},28);
            add(t>0.?"caliper upper insert":"caliper lower insert",Brake,pin);
        }
        // Pressed cruciform spring, visible between the two pad pins.
        // Vary both the cut width and the height in the bowed arms.
        std::vector<Loop> ribs;
        for(P x:Poly{{-48.,192.7},{-45.,193.57},{-42.,193.13},{-39.,193.15},
                     {-36.,194.9},{-29.,195.1},{-15.,194.4},{-10.,193.6},{-7.,193.6},
                     {7.,193.6},{10.,193.6},{15.,194.4},{29.,195.1},{36.,194.9},
                     {39.,193.15},{42.,193.13},{45.,193.57},{48.,192.7}}){
            double w=std::abs(x.x)>37.?10.9:14.7-std::abs(x.x)*.19;
            ribs.push_back({{x.y,-30.5-w,x.x},{x.y-.94,-30.5-w,x.x},
                            {x.y-.94,-30.5+w,x.x},{x.y,-30.5+w,x.x}});
        }
        auto spring=loftRings(ribs,true);
        Poly leaf{{196.82,-65.8},{197.61,-64.8},{197.61,-52.},{195.8,-45.},{194.1,-40.},
                  {194.1,-21.},{195.8,-16.},{197.61,-9.},{197.61,3.8},{196.82,4.8},
                  {196.51,3.7},{196.51,-8.8},{194.7,-15.7},{193.,-21.1},{193.,-39.9},
                  {194.7,-45.3},{196.51,-52.2},{196.51,-64.7}};
        spring=spring+prism(leaf,-6.,12.)+axis({192.,-30.5,0.},{195.,-30.5,0.},2.32);
        add("pad cross spring",Alloy,spring);
    }

    void front()const{
        // The outline in XZ is scaled from the front brake photograph on
        // p. 30 of the MY24 fleet brochure. Its depth is not in that view.
        Poly cast{{-109.1,188.2},{-87.2,169.3},{-95.4,118.6},{-132.7,-54.3},
                  {-149.8,-113.9},{-177.5,-121.3},{-189.4,-101.0},{-202.3,-69.1},
                  {-212.7,-39.9},{-217.2,-3.2},{-215.7,32.7},{-209.0,64.9},
                  {-197.2,93.4},{-180.5,125.2},{-156.4,154.5},{-125.3,177.8}};
        cast=roundCorners(fromElevation(cast),11.,7);
        auto slot=cylinderY(190.3,-51.,-10.,0.,0.,224);
        // Working window opens down to the pad shoulders. A second, wider
        // axial relief clears the ears on both sides of the backing plates.
        auto window=roundedPlate(rect(87.,-68.18,234.,7.18,4.2),-71.5,71.5,2.2);
        auto outer=plate(cast,-30.32,23.2,4.8)-slot-window;
        auto inside=plate(cast,-82.,-30.68,4.8)-slot-window;
        // Smoothly recessed castings on the outer half leave a high
        // bridge over the pads and narrow ribs around the three recesses.
        Poly high{{-172.,119.},{-150.,150.},{-111.,186.},{-101.,181.},
                  {-115.7,124.9},{-151.3,105.6},{-159.4,108.6}};
        Poly middle{{-210.1,-12.1},{-211.2,24.5},{-204.9,57.9},{-188.6,96.7},
                    {-179.4,108.2},{-167.9,89.0},{-180.1,64.2},{-188.6,20.8},{-189.8,-4.7}};
        Poly base{{-208.6,-35.1},{-184.9,-26.2},{-178.7,-30.3},{-159.8,-62.5},
                  {-170.5,-121.3},{-179.,-121.},{-190.1,-103.9},{-204.9,-63.2}};
        auto facet=Poly{{-98.,107.},{-121.3,82.3},{-133.9,36.},{-145.,-22.1},
                         {-138.3,-59.1},{-100.,-44.},{-78.,112.}};
        Solids pockets{plate(roundCorners(fromElevation(high),7.),13.1,31.,2.6),
                       plate(roundCorners(fromElevation(middle),9.),17.94,32.,3.),
                       plate(roundCorners(fromElevation(base),7.),13.1,31.,3.),
                       plate(roundCorners(fromElevation(facet),12.),21.24,30.,1.7)};
        for(auto p:Poly{{-150.9,-53.6},{-113.1,114.9}}){
            P q=frontFrame(p);
            pockets.push_back(ellipsoid({q.x,26.5,q.y},{6.,6.,6.},28));
        }
        outer=outer-unite(pockets);
        // The inboard wall has a raised central spine and two machined
        // registration lands. Retain the host's two independent pin axes.
        Poly spine{{127.,-83.},{120.,-63.},{121.,48.},{134.,76.},{155.,84.},
                    {180.,72.},{181.,35.},{191.,19.},{190.,-14.},{179.,-31.},
                    {179.,-68.},{170.,-77.}};
        Solids ribs{plate(roundCorners(spine,10.),-95.3,-77.,3.2)};
        for(double t:{-36.,30.})
            ribs.push_back(drill({149.5,t},26.,-96.5,-79.,64));
        for(bool high:{false,true}){
            auto q=frontFrame(brakeMount::axis(true,high));
            auto land=drill(q,18.3,-98.,-75.5,52);
            auto tower=drill({137.,q.y*.78},20.8,-94.,-72.,48);
            auto side=drill({128.,q.y*1.34},11.,-83.5,-73.,36);
            ribs.push_back(Solid::Hull({land,tower,side}));
        }
        auto web=plate(roundCorners({{91.,-74.},{96.,-43.},{109.,-23.},{109.,23.},
                                    {100.,42.},{95.,76.},{139.,73.},{136.,-76.}},8.),-88.,-74.,3.);
        inside=inside+unite(ribs)+web;
        // Shallow drafted returns run down from the inlet shelf. Their
        // edges are broken independently of the ears and the lower arch.
        for(double k:{-1.,1.}){
            auto gusset=plate(roundCorners({{109.,47.},{112.,65.},{145.,47.},
                        {134.,14.},{121.,25.}},5.),-96.82,-81.,2.2);
            auto hollow=plate(roundCorners({{110.,36.},{121.,12.},{126.,18.},
                        {115.,45.}},5.),-104.,-86.63,.56);
            if(k<0.){gusset=gusset.Mirror({0,0,1});hollow=hollow.Mirror({0,0,1});}
            inside=(inside+gusset)-hollow;
        }
        auto boss=plate(roundCorners({{175.,-20.},{216.,-16.},{216.,17.},
                        {175.,20.}},5.),-86.2,-74.1,1.78);
        inside=inside+boss;
        for(bool high:{false,true}){
            P c=frontFrame(brakeMount::axis(true,high));
            auto land=turn(c,{{0.,-98.78},{12.28,-98.78},{12.86,-98.19},{12.86,-97.},{0.,-97.}});
            inside=(inside+land)-brakeMount::socket(c,true);
        }

        for(double t:{-36.,30.}){
            auto bore=turn({149.5,t},{{0.,-3.},{23.39,-3.},{23.39,9.48},{20.52,9.48},
                           {20.52,18.95},{0.,18.95}},64);
            outer=outer-bore;
            inside=inside-otherSide(bore);
        }
        for(double sign:{-1.,1.}){
            P p{196.,sign*45.};
            outer=outer-drill(p,2.54,-1.,29.);
            inside=inside-drill(p,2.54,-94.,-64.);
            inside=inside-drill(p,4.21,-93.,-81.2);
            // Short socket recesses on the inside face, blind ends on
            // the show side. No thread, torque or shank specification.
            for(P q:Poly{{181.,91.*sign},{152.,131.*sign}}){
                auto seat=drill(q,5.17,-94.,10.8);
                outer=outer-seat;
                inside=inside-seat-drill(q,9.4,-94.,-76.);
                auto pin=turn(q,{{0.,-82.8},{7.42,-82.8},{8.1,-82.12},{8.1,-76.4},
                                 {4.56,-76.4},{4.56,9.26},{3.9,9.91},{0.,9.91}},36)
                           -drill(q,4.32,-84.,-78.,6);
                add(std::string("caliper ")+level(sign)+(q.x>170.?"bridge screw":"end screw"),Gold,pin);
            }
        }

        // Transfer line around the low end with two seats. Opposite
        // tangential ports support the pair of capped bleed screws.
        for(bool inner:{false,true}){
            Solid& body=inner?inside:outer;
            double y=inner?-81.74:22.6;
            std::string key=inner?"caliper inboard ":"caliper ";
            for(double k:{-1.,1.}){
                V p{156.,y,103.*k};
                V n=normalize(V{-.29,0.,k});
                body=body+axis(p-n*25.,p,6.14);
                body=body-axis(p-n*9.,p+n*19.,3.25);
                // Spot face at the end of the small cast boss.
                body=body-axis(p+n*.03,p+n*19.,6.55);
                if(k>0){
                    add(key+"bleeder screw",Brake,portScrew(p,n));
                    add(key+"bleeder cap",Seal,rubberCap(p,n));
                }else{
                    auto nut=axis(p-n*4.,p+n*5.,2.98)+axis(p+n*.27,p+n*5.8,5.33,6);
                    add(key+"transfer ferrule",Gold,nut-axis(p-n*6.,p+n*7.,2.31));
                }
            }
        }
        Loop line{{155.5,22.6,-104.7},{154.28,22.6,-108.95},{151.5,24.,-117.},
                   {146.2,26.,-130.4},{136.,26.3,-144.},{129.,26.4,-152.},
                   {126.,24.,-157.},{124.,19.,-159.},{123.5,6.,-159.8},
                   {123.5,-65.,-159.8},{124.,-79.,-159.2},{127.,-84.8,-157.},
                   {136.,-87.4,-145.},{145.,-87.5,-130.},{152.,-83.65,-115.3},
                   {154.28,-81.74,-108.95},{155.5,-81.74,-104.7}};
        add("caliper balance tube",Gold,tube(openSpline(line,5),1.83,16));

        // Inboard inlet and the visible beginning of its flexible line.
        P inlet{164.,0.};
        auto seat=plate(rect(149.,-14.,179.,14.,4.),-99.,-87.,2.2);
        inside=(inside+seat)-drill(inlet,5.56,-105.,-86.);
        auto eye=ring(inlet,5.45,10.2,-109.,-99.28);
        auto stem=axis({164.,-104.,8.},{164.,-104.,39.},3.9);
        auto ferrule=axis({164.,-104.,34.},{164.,-104.,53.},5.86)
                   +axis({164.,-104.,36.},{164.,-104.,39.},6.28)
                   +axis({164.,-104.,49.},{164.,-104.,52.},6.28);
        add("caliper inboard feed eye",Brake,(eye+stem+ferrule)-axis({164.,-104.,40.},{164.,-104.,55.},4.82));
        add("caliper inboard feed screw",Alloy,drill(inlet,4.95,-114.,-87.)
            +drill(inlet,8.8,-115.,-109.4,6));
        frontLine();

        add("caliper inboard casting",Gold,dressed(inside));
        add("caliper proxy",Gold,outer);
        frontPads();
    }

    // P 86 029 reference plate drawings 22141 and 22142. The narrow ears
    // reach into the carrier slots. Friction material spans 84 by 51.2.
    void rearPads()const{
        Poly arc{{113.52,0.},{111.9,25.},{111.9,28.},{114.9,33.6},{145.4,42.},
                 {146.,47.},{145.,53.},{139.3,54.},{139.3,57.},{141.,61.2},
                 {166.6,61.2},{166.6,56.7},{161.2,56.2},{161.1,49.3},
                 {159.8,44.3},{163.2,36.8},{166.2,22.},{168.,5.},{168.,0.}};
        Poly blank=arc;
        for(int i=int(arc.size())-2;i>0;--i)blank.emplace_back(arc[i].x,-arc[i].y);
        Poly friction{{116.,0.},{114.,23.},{114.,27.},{117.,32.},{149.,42.},
                      {160.,42.},{163.2,31.},{165.2,9.},{165.2,-9.},{163.2,-31.},
                      {160.,-42.},{149.,-42.},{117.,-32.},{114.,-27.},{114.,-23.}};
        auto area=roundCorners(friction,3.5,4);
        auto stamp=roundCorners(blank,2.06,4);
        auto notch=drill({160.,0.},5.64,-66.,-5.)+box({170.,-35.,0.},{20.,62.,11.28});
        auto crescent=drill({164.8,0.},6.1,-35.,-1.);
        add("outer pad",Graphite,plate(area,-22.5,-12.4,.72)-crescent);
        add("outer pad plate",Black,plate(stamp,-12.2,-7.69,.47));
        add("outer pad shim",Brake,plate(area,-7.5,-6.9,.23));
        add("inner pad",Graphite,plate(area,-53.68,-43.5,.72)-notch);
        add("inner pad plate",Black,plate(stamp,-58.6,-53.88,.47)-notch);
        add("inner pad shim",Graphite,plate(area,-59.4,-58.8,.23)-notch);
        // Projected feelers at the inner notch. Neither routing nor switch
        // internals are specified by the envelope.
        for(double sign:{-1.,1.}){
            Loop wire{{166.6,-59.75,sign*10.},{168.,-59.5,sign*8.},{170.,-58.,sign*8.4},
                      {171.6,-57.,sign*10.},{170.,-56.,sign*12.},{168.65,-55.9,sign*15.},
                      {167.94,-56.8,sign*20.}};
            auto spring=tube(openSpline(wire,4),.63,12);
            add(std::string("inner pad ")+level(sign)+"notch spring",Alloy,spring);
        }
    }

    // Original model's register and fastener axes, in the pre-clocked
    // frame. The carrier straddles the rotor ends. Its stepped pockets
    // leave a thin shelf on each side of the pad tabs.
    void rearCarrier()const{
        auto back=plate(roundCorners({{86.,-62.},{88.,-40.},{91.,0.},{88.,40.},{86.,62.},
                        {108.,62.},{108.,47.},{103.,31.},{101.,0.},{103.,-31.},
                        {108.,-47.},{108.,-62.}},6.),-74.,-62.8,2.32);
        Solids yoke{back};
        auto slot=drill({0.,0.},172.25,-50.,-16.,224);
        for(double sign:{-1.,1.}){
            P guide{118.,65.*sign};
            P lug{94.,66.*sign};
            auto foot=drill(lug,13.12,-87.,-63.1,52);
            auto ear=drill(guide,11.1,-71.5,-60.2);
            auto shoulder=plate(rect(131.,55.,154.,75.,4.),-70.2,-61.,1.5);
            if(sign<0)shoulder=shoulder.Mirror({0,0,1});
            auto stem=Solid::Hull({ear,shoulder,drill(lug,12.6,-75.,-63.6,40)});
            auto corner=plate(roundCorners({{108.,47.},{119.,45.5},{131.,44.},{137.,44.},
                        {140.,52.},{163.,52.},{172.5,55.},{172.,67.},{165.,74.},
                        {145.,77.},{117.,78.},{109.,86.},{101.,83.},{101.,68.},
                        {106.,63.}},5.),-68.,6.1,2.2);
            auto land=plate(rect(100.,68.,113.,85.,4.),-7.,10.32,1.21);
            // Open side windows continue through the backing plate seats.
            auto guideSlot=sectionPrism(rect(137.95,31.,167.46,61.96,2.),-60.,-52.);
            auto outerSlot=sectionPrism(rect(137.95,31.,167.46,61.96,2.),-14.,-6.4);
            auto lipSlot=sectionPrism(rect(136.36,36.,154.35,56.44,3.),-6.82,8.);
            auto leg=(corner+land)-slot-guideSlot-outerSlot-lipSlot;
            if(sign<0)leg=leg.Mirror({0,0,1});
            yoke.push_back(foot+ear+stem+leg);
            // The two separate turned guides slide inside the moving
            // ears. Keep the boot OD within the host's local relief.
            auto shaft=turn(guide,{{0.,-94.45},{7.45,-94.45},{7.91,-93.86},
                    {7.91,-89.38},{4.77,-89.38},{4.77,-62.6},{4.14,-61.9},{0.,-61.9}},40);
            add(std::string(level(sign))+"guide",Chrome,shaft-drill(guide,3.78,-96.,-91.,6));
            auto boot=turn(guide,{{5.21,-89.12},{8.37,-89.12},{9.19,-88.8},
                   {9.19,-86.46},{6.57,-86.46},{6.57,-74.35},{8.38,-74.35},
                   {9.1,-73.97},{9.1,-72.99},{8.14,-72.6},{8.14,-71.81},{5.21,-71.81}});
            add(std::string("slider ")+level(sign)+"sleeve",Seal,boot);
        }
        auto frame=unite(yoke);
        for(double sign:{-1.,1.}){
            P c{94.,66.*sign};
            auto land=turn(c,{{0.,-87.87},{11.64,-87.87},{12.2,-87.31},{12.2,-86.},{0.,-86.}});
            frame=(frame+land)-brakeMount::socket(c,false);
            frame=frame-drill({118.,65.*sign},5.48,-96.,-51.,44)
                       -drill({118.,65.*sign},10.65,-94.,-71.48,48);
        }
        add("slider bracket",Gold,dressed(frame));
    }

    Solid rearShell()const{
        // One moving claw with two distinct fingers, a view through the
        // bridge and a raised transverse rib above the outside spring.
        Poly face{{103.,-42.},{140.,-44.1},{168.,-41.},{182.,-34.},{185.,-25.},
                  {181.,-20.},{169.,-16.},{166.,-10.},{166.,13.},{170.,17.},
                  {182.,22.},{184.,31.},{173.,39.},{147.,43.},{102.,42.},
                  {102.,23.},{122.,21.},{132.,17.},{137.,9.},{139.,0.},
                  {137.,-9.},{132.,-17.},{122.,-21.},{103.,-23.}};
        auto claw=plate(roundCorners(face,6.),-6.46,9.35,2.13);
        auto lip=plate(rect(137.,-55.5,153.6,55.5,3.),-5.56,11.52,1.85);
        // The wing of the raised lip is independent of the sliding guides.
        auto pier=plate(rect(136.,-38.,184.,38.,9.),-79.,1.4,3.);
        auto slot=drill({0.,0.},172.6,-63.83,-1.25,224);
        auto aperture=roundedPlate(rect(146.,-50.5,215.,-15.,4.6),-13.1,13.1,2.8);
        auto arch=plate(roundCorners({{173.,-37.},{181.,-37.},{183.,-22.},{183.,22.},
                                      {181.,37.},{173.,37.}},4.),-66.,-5.,1.7);
        auto housing=drill({142.,0.},29.8,-91.2,-61.32,64);
        auto core=turn({142.,0.},{{0.,-52.},{25.39,-52.},{25.39,-63.62},
                         {22.52,-63.62},{22.52,-78.84},{0.,-78.84}},64);
        auto body=claw+lip+((pier+arch)-slot-aperture)+housing;
        for(double sign:{-1.,1.}){
            auto shoulder=plate(roundCorners({{119.,22.},{152.,12.},{172.,34.},
                          {160.,43.},{138.,52.},{125.,71.},{113.,68.},{114.,55.},
                          {123.,39.}},4.),-84.55,-75.65,1.78);
            auto rib=plate(roundCorners({{159.,18.},{177.,19.},{188.,23.},
                       {191.,29.},{185.1,36.},{169.,36.},{151.,28.}},4.),-70.1,4.,1.81);
            if(sign<0){shoulder=shoulder.Mirror({0,0,1});rib=rib.Mirror({0,0,1});}
            P p{118.,65.*sign};
            auto ridge=roundedPlate(roundCorners({{172.,-79.},{184.,-76.},{192.,-56.},
                    {192.,-26.},{188.,-8.},{175.,6.},{156.,8.},{154.,-14.},{158.,-64.}},
                    6.),19.,34.,2.6);
            if(sign<0)ridge=ridge.Mirror({0,0,1});
            body=body+shoulder+drill(p,10.1,-86.,-74.68)+((rib+ridge)-slot);
            auto faceLug=turn({119.5,32.*sign},{{0.,8.},{6.85,8.},{6.85,9.3},
                              {5.23,10.7},{0.,10.7}},32);
            body=body+faceLug;
            body=body-drill(p,6.96,-91.,-71.7);
            body=body-drill({119.5,32.*sign},2.41,-3.,17.,36);
        }
        // Bores in the finished claw have to remain open after union.
        return body-core;
    }

    void rearSpring()const{
        Loop left{{119.5,3.,-32.},{119.5,9.93,-32.},{119.5,13.,-32.},
                  {117.,14.1,-33.},{104.,13.46,-40.},{99.8,13.33,-42.},
                  {99.,12.75,-48.},{105.,12.41,-58.},{106.,12.18,-67.},
                  {104.,12.4,-74.},{100.,13.45,-76.},{97.4,14.4,-72.},
                  {98.45,16.9,-58.},{99.,17.89,-40.},{102.,17.96,-24.},{105.,17.96,-10.}};
        auto line=left;
        line.push_back({105.9,17.96,0.});
        for(auto i=left.rbegin();i!=left.rend();++i)line.push_back({i->x,i->y,-i->z});
        add("caliper face spring",Brake,tube(openSpline(line,5),1.38,16));
    }

    void parking(Solid& body)const{
        // Offset parking actuator. Empty casting, separate perimeter lid
        // and the short visible end of the harness. No internal parts.
        P a0{142.,0.},b0{148.,45.};
        auto barrel=turn(b0,{{0.,-119.},{22.,-119.},{22.,-96.3},{21.,-94.4},
                             {20.8,-92.8},{19.5,-91.65},{0.,-91.65}},56);
        Solids strips;
        for(int i=0;i<16;i++){
            P r=polar(21.9,i*2.*pi/16.);
            strips.push_back(drill(b0+r,1.22,-117.5,-98.4,16));
        }
        auto span=Solid::Hull({drill(a0,27.8,-122.,-99.),drill(b0,23.8,-122.,-116.)});
        auto motor=span+drill(a0,26.7,-119.,-91.55)+barrel+unite(strips);
        auto cavity=Solid::Hull({drill(a0,24.9,-131.,-101.),drill(b0,19.7,-131.,-118.)});
        motor=motor-cavity-drill(b0,18.75,-124.,-94.32)-drill(a0,22.1,-118.,-94.25);
        auto cover=Solid::Hull({drill(a0,27.82,-125.5,-122.27),drill(b0,23.86,-125.5,-122.27)});
        for(auto p:{a0,b0}){
            double r=p==a0?23.46:19.61;
            cover=cover+ring(p,r-1.31,r,-126.5,-125.)
                       +drill(p,r*.379,-127.4,-124.9,44);
            for(int i=0;i<6;i++){
                auto rib=plate(rect(r*.327,-1.07,r-.65,1.07,.84),-126.73,-124.,.32);
                cover=cover+rib.Rotate(0.,60.*i+14.).Translate({p.x,0.,p.y});
            }
        }
        auto socket=plate(rect(161.,52.,186.,72.,4.),-118.,-98.,2.1)
                    -plate(rect(168.,55.5,191.,68.5,3.),-115.2,-100.8,1.36);
        motor=motor+socket;
        auto plug=plate(rect(169.,56.1,192.,67.9,2.),-114.4,-101.6,1.1)
                  +plate(rect(186.4,54.8,193.,69.2,2.),-116.,-100.,1.02);
        add("parking brake actuator plug",Graphite,plug);
        Loop lead{{193.52,-108.,62.},{200.,-108.,62.},{206.,-110.,59.},{208.,-120.,52.},
                  {208.,-132.,48.},{202.,-143.,44.},{196.,-153.,43.}};
        add("parking brake actuator cable end",Seal,tube(openSpline(lead,6),3.83,16));
        for(double sign:{-1.,1.}){
            P ear{142.+sign*25.,sign*17.};
            auto bore=drill(ear,3.51,-125.,-80.);
            motor=(motor+drill(ear,6.7,-104.,-91.55,32))-bore-drill(ear,5.89,-114.,-103.86,36);
            body=(body+drill(ear,6.52,-91.2,-84.,32))-bore;
            add(std::string("parking brake actuator ")+level(sign)+"screw",Brake,
                drill(ear,2.88,-107.,-81.4,28)+drill(ear,5.33,-109.1,-104.31,32)
                -drill(ear,2.7,-110.,-106.6,6));
        }
        add("parking brake actuator",Seal,dressed(motor));
        add("parking brake actuator lid",Black,dressed(cover));
    }
    void rear()const{
        rearCarrier();
        rearPads();
        rearSpring();
        auto body=rearShell();
        cup("caliper inboard ",{142.,0.},22.,.32,true);
        parking(body);
        // Rear ports only on the sliding body, as in the donor views.
        V p{176.2,-83.,2.};
        auto n=normalize(V{.48,-.93,.46});
        body=(body+axis(p-n*13.,p,6.52))-axis(p-n*8.,p+n*4.,3.22);
        add("caliper inboard bleeder screw",Brake,portScrew(p,n));
        add("caliper inboard bleeder cap",Seal,rubberCap(p,n));
        V plug{160.,-90.,-37.},v=normalize(V{.09,-.82,-.57});
        body=(body+axis(plug-v*13.,plug,8.57))-axis(plug-v*10.,plug+v*11.,4.91);
        auto pipe=axis(plug-v*6.,plug+v*16.,4.3)+axis(plug+v*.32,plug+v*8.12,7.35,6)
                  +axis(plug+v*14.,plug+v*26.,5.74);
        pipe=pipe+axis(plug+v*21.6,plug+v*24.87,6.17);
        add("caliper inboard ferrule",Brake,pipe-axis(plug+v*16.,plug+v*28.,4.84));
        Loop hose{plug+v*16.8,plug+v*23.8,plug+v*29.,plug+v*37.,{162.,-129.,-61.},
                  {157.,-144.,-68.},{154.,-161.,-71.},{157.,-185.,-69.},
                  {168.,-210.,-60.},{184.,-232.,-44.}};
        hoseEnd(hose,{202.,-258.,-28.},{.51,-.72,.46});
        add("caliper proxy",Gold,dressed(body));
    }
};
// Map both faces of the pressing. Each bead has an opposite hollow.
// The rolled outer edge turns outboard around the face of the disc.
// Only the rear plate continues behind the bearing as a closed annulus.
struct Guard {
    const bool front;
    const double radius;
    struct Pair { V back,face; };
    using Course=std::vector<Pair>;

    static double crest(double x,double flat,double limit){
        return ease((limit-std::abs(x))/(limit-flat));
    }
    double frontHeight(P q,double r,double t)const{
        double y=-62.4+4.2*ease((r-93.)/22.)-.52*ease((r-169.)/11.);
        // Two dished courses, a raised lower corner and a pressed triangle.
        y-=2.48*crest(r-157.,6.,11.)*crest(t-61.,26.,32.);
        y-=2.76*crest(r-142.,11.,19.)*crest(t+28.,40.,48.);
        const double ridge=std::abs(r*std::sin((t+79.)*deg));
        y+=2.04*crest(ridge,1.3,5.8)*ease((r-107.)/14.)*ease((185.-r)/7.);
        double wing=(t+105.)/10.;
        y-=2.6*crest(wing,0.,1.-.006*(r-151.))*crest(r-148.,12.,21.);
        // Recessed screw pads keep the three heads below the field.
        for(auto& s:brakeMount::sites)
            y=mix(y,brakeMount::frontPocket,crest(length(q-s.hole),11.,18.));
        return y;
    }
    double rearHeight(double r,double t)const{
        double y=brakeMount::rearPlateIn-5.4*ease((r-74.)/13.)
                 +2.75*ease((r-95.)/22.)-.93*ease((r-148.)/13.);
        // Seven radial swages, with short radiused ends at the land.
        double dist=r*std::abs(std::remainder(t-215.,36.))*deg;
        y-=2.25*crest(dist,1.35,5.55)*ease((r-83.)/7.)*ease((164.-r)/6.);
        y+=1.26*crest(r-139.,1.2,5.5)*crest(t-211.,101.,114.)*ease((dist-4.)/5.);
        return y;
    }
    Course section(double t)const{
        Course row;
        P dir=polar(1.,t*deg);
        auto pair=[&](double r,double y,double s,double z){
            row.push_back({{r*dir.x,y,r*dir.y},{s*dir.x,z,s*dir.y}});
        };
        auto land=[&](double r){
            double y=front?frontHeight(dir*r,r,t):rearHeight(r,t);
            pair(r,y,r,y+(front?1.38:brakeMount::rearPlateOut-brakeMount::rearPlateIn));
        };
        if(front){
            land(76.-3.1*crest(t,12.,35.)+4.6*crest(t+110.,5.,18.));
            for(double r=83.;r<180.;r+=3.25)land(r);
        }else{
            land(49.05);land(74.);
            for(double r=77.;r<164.;r+=3.)land(r);
        }
        const double y=front?-58.72:-59.13;
        pair(radius-5.,y,radius-5.,y+1.32);
        pair(radius+.45,y-.54,radius+.56,y+.89);
        pair(radius+2.45,y-.46,radius+1.91,y+.95);
        pair(radius+3.82,y+.6,radius+2.64,y+1.56);
        pair(radius+4.48,y+2.48,radius+3.16,y+2.81);
        pair(radius+4.92,y+5.06,radius+3.61,y+5.27);
        pair(radius+5.37,y+5.62,radius+4.32,y+6.37);
        return row;
    }
    Solid form()const{
        Net n;
        const double a=front?-125.:87.,b=front?115.:342.;
        const int count=front?216:252;
        auto cell=[&](Pair p,Pair q,Pair r,Pair s){
            n.quad(p.back,q.back,r.back,s.back);
            n.quad(p.face,s.face,r.face,q.face);
        };
        // Replace the coarse polar grid locally by courses concentric
        // with each stamp. Carry both faces continuously into the bore.
        struct Window {int i0,i1,j0,j1;};
        std::vector<Window> punched;
        if(front)for(const auto& site:brakeMount::sites){
            P c=site.hole;
            double r=length(c),t=std::atan2(c.y,c.x)/deg,w=std::asin(18.15/r)/deg;
            double step=(b-a)/count;
            int i0=int(std::floor((t-w-a)/step)),i1=int(std::ceil((t+w-a)/step));
            int j0=1+int(std::floor((r-18.15-83.)/3.25)),j1=1+int(std::ceil((r+18.15-83.)/3.25));
            if(i0<0||i1>count||j0<1||j1>30)
                throw std::runtime_error("Splash seat outside pressing");
            punched.push_back({i0,i1,j0,j1});
            std::vector<Course> spokes;
            auto spoke=[&](int i,int j){
                auto end=section(mix(a,b,double(i)/count))[j];
                P dir=normalize(P{end.back.x,end.back.z}-c);
                auto& q=spokes.emplace_back();
                auto point=[&](double d){
                    P u=c+dir*d;
                    double y=frontHeight(u,length(u),std::atan2(u.y,u.x)/deg);
                    q.push_back({{u.x,y,u.y},{u.x,y+1.38,u.y}});
                };
                point(3.81);
                for(int k=0;k<=16;++k)point(11.+7.*k/16.);
                q.push_back(end);
            };
            for(int j=j0;j<j1;++j)spoke(i0,j);
            for(int i=i0;i<i1;++i)spoke(i,j1);
            for(int j=j1;j>j0;--j)spoke(i1,j);
            for(int i=i1;i>i0;--i)spoke(i,j0);
            for(size_t i=0;i<spokes.size();++i){
                auto& p=spokes[i];
                auto& q=spokes[(i+1)%spokes.size()];
                for(size_t j=1;j<p.size();++j)cell(p[j-1],p[j],q[j],q[j-1]);
                n.quad(p[0].back,q[0].back,q[0].face,p[0].face);
            }
        }
        auto join=[&](const Course& a,const Course& b,size_t count,int i){
            for(size_t j=0;j<count-1;++j){
                bool cut=false;
                for(auto w:punched)
                    if(i>=w.i0 && i<w.i1 && int(j)>=w.j0 && int(j)<w.j1)cut=true;
                if(!cut)cell(a[j],a[j+1],b[j+1],b[j]);
            }
            n.quad(a[0].back,b[0].back,b[0].face,a[0].face);
            auto& l=a[count-1];auto& r=b[count-1];
            n.quad(l.back,l.face,r.face,r.back);
        };
        auto trim=[&](const Course& q,bool flip){
            for(size_t j=front?0:1;j+1<q.size();++j)
                n.quad(q[j].back,q[j].face,q[j+1].face,q[j+1].back,flip);
        };
        auto from=section(a),prior=from;
        trim(from,false);
        for(int i=1;i<=count;i++){
            auto next=section(mix(a,b,double(i)/count));
            join(prior,next,prior.size(),i-1);
            prior=std::move(next);
        }
        trim(prior,true);
        if(!front){
            for(int i=1;i<=72;++i){
                auto next=i==72?from:section(mix(b,a+360.,i/72.));
                join(prior,next,2,-1);
                prior=std::move(next);
            }
        }
        auto s=n.solid("Brake splash panel");
        if(front)return dressed(s);
        Solids holes;
        for(int i=0;i<4;++i)holes.push_back(drill(rolling::registerPoint(i),6.84,-64.,-50.,56));
        return dressed(s-unite(holes));
    }
};
void shieldScrews(Model& m,const Axle& a){
    auto head=revolved({{0.,-64.32},
                          {6.17,-64.32},{6.44,-63.93},{6.44,-63.14},{5.83,-62.61},
                          {5.41,-60.71},{4.36,-60.26},{0.,-60.26}},40);
    Poly recess;
    for(int i=0;i<12;i++)recess.push_back(polar(i%2?1.77:2.8,i*pi/6.));
    head=head-sectionPrism(roundCorners(recess,.41,3),-62.93,-59.);
    for(bool left:{false,true}){
        auto screw=head+brakeMount::shieldStem(false,left);
        for(auto& site:brakeMount::sites){
            auto q=screw.Translate(rolling::origin(a)+V{site.hole.x,0.,site.hole.y});
            auto name=std::string("Front splash ")+site.name+" screw";
            m.add("Brakes",name+(left?" L":" R"),Brake,left?mirror(q):q,Print::Skip,
                  "Three seats visible on 31681838 donor. Screw shape and locations inferred");
        }
    }
}
} // namespace
Solid dustGuard(const Axle& a){
    return Guard{a.isFront,a.disc()*.5}.form();
}

void addCaliper(Model& model,const Axle& a){
    std::string label=a.isFront?"Front ":"Rear ";
    model.both("Brakes",label+"splash panel",Graphite,dustGuard(a).Translate(rolling::origin(a)),Print::Skip,
       a.isFront?"Front three-seat pressing from 31681838 photos. Pattern unmeasured":
                 "31681852 donor and four-hole shield study. Reconstructed bearing sandwich");
    if(a.isFront)shieldScrews(model,a);
    model.both("Brakes",label+"disc retainer",Chrome,rolling::mesh(rolling::retainer()).Translate(rolling::origin(a)),
               Print::Skip,"Retainer angle from reference drawing. Other dimensions assumed");
    for(bool high:{false,true})brakeMount::fastening(model,a,high,true);
    Caliper c{model,a};
    if(a.isFront)c.front();else c.rear();
}
} // namespace p2
