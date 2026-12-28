#pragma once
#include "brake_details.hpp"

namespace p2::brakeDetail {
struct Boss {
    P centre;
    double r,low,high;
    int n;
};
// The native and installed paths share the casts, all bores and the
// actuator envelope. Hidden shapes and interfaces remain estimates.
template<class Tools> struct Housing : Details<Tools> {
    using Body=typename Tools::Body;
    using Details<Tools>::axis;
    using Details<Tools>::otherSide;
    using Details<Tools>::drill;
    using Details<Tools>::plate;
    using Details<Tools>::ring;
    using Details<Tools>::turn;
    static constexpr P a0{142.,0.},b0{148.,45.};
    static constexpr int sectors=40;
    static Poly fromElevation(Poly p){
        for(auto& q:p)q=frontFrame(q);
        return p;
    }
    static Body blank(bool inner){
        // The outline in XZ is scaled from the front brake photograph on
        // p. 30 of the MY24 fleet brochure. Its depth is not in that view.
        Poly cast{{-109.1,188.2},{-87.2,169.3},{-95.4,118.6},{-132.7,-54.3},
                  {-149.8,-113.9},{-177.5,-121.3},{-189.4,-101.0},{-202.3,-69.1},
                  {-212.7,-39.9},{-217.2,-3.2},{-215.7,32.7},{-209.0,64.9},
                  {-197.2,93.4},{-180.5,125.2},{-156.4,154.5},{-125.3,177.8}};
        cast=roundCorners(fromElevation(cast),11.,7);
        auto slot=drill({0.,0.},190.3,-51.,-10.,224);
        // Working window opens down to the pad shoulders. A second, wider
        // axial relief clears the ears on both sides of the backing plates.
        auto window=Tools::flatPlate(rect(87.,-68.18,234.,7.18,4.2),-71.5,71.5,2.2);
        auto shell=inner?plate(cast,-82.,-30.68,4.8):plate(cast,-30.32,23.2,4.8);
        return shell-slot-window;
    }
    static Body frontBoss(Body body,V p,V n){
        body=body+axis(p-n*25.,p,6.14);
        body=body-axis(p-n*9.,p+n*19.,3.25);
        // Spot face at the end of the small cast boss.
        body=body-axis(p+n*.03,p+n*19.,6.55);
        return body;
    }
    static Body cupBore(double t){
        return turn({149.5,t},{{0.,-3.},{23.39,-3.},{23.39,9.48},{20.52,9.48},
                           {20.52,18.95},{0.,18.95}},64);
    }
    static Body crossSeat(P q){return drill(q,5.17,-94.,10.8);}
    static Body outboard(){
        auto outer=blank(false);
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
        std::vector<Body> pockets{plate(roundCorners(fromElevation(high),7.),13.1,31.,2.6),
                       plate(roundCorners(fromElevation(middle),9.),17.94,32.,3.),
                       plate(roundCorners(fromElevation(base),7.),13.1,31.,3.),
                       plate(roundCorners(fromElevation(facet),12.),21.24,30.,1.7)};
        for(auto p:Poly{{-150.9,-53.6},{-113.1,114.9}}){
            P q=frontFrame(p);
            pockets.push_back(Tools::ellipsoid({q.x,26.5,q.y},{6.,6.,6.},28));
        }
        outer=outer-Tools::join(pockets);
        for(double t:{-36.,30.})outer=outer-cupBore(t);
        for(double sign:{-1.,1.}){
            outer=outer-drill({196.,sign*45.},2.54,-1.,29.);
            for(auto q:crossPins(sign))outer=outer-crossSeat(q);
        }
        for(double k:{-1.,1.})outer=frontBoss(outer,frontPort(false,k),frontNormal(k));
        return outer;
    }
    static Body inboard(){
        auto inside=blank(true);
        // The inboard wall has a raised central spine and two machined
        // registration lands. Retain the host's two independent pin axes.
        Poly spine{{127.,-83.},{120.,-63.},{121.,48.},{134.,76.},{155.,84.},
                    {180.,72.},{181.,35.},{191.,19.},{190.,-14.},{179.,-31.},
                    {179.,-68.},{170.,-77.}};
        std::vector<Body> ribs{plate(roundCorners(spine,10.),-95.3,-77.,3.2)};
        for(double t:{-36.,30.})
            ribs.push_back(drill({149.5,t},26.,-96.5,-79.,64));
        for(bool high:{false,true}){
            auto q=frontFrame(brakeMount::axis(true,high));
            ribs.push_back(Tools::tower({
                {q,18.3,-98.,-75.5,52},
                {{137.,q.y*.78},20.8,-94.,-72.,48},
                {{128.,q.y*1.34},11.,-83.5,-73.,36}}));
        }
        auto web=plate(roundCorners({{91.,-74.},{96.,-43.},{109.,-23.},{109.,23.},
                                    {100.,42.},{95.,76.},{139.,73.},{136.,-76.}},8.),-88.,-74.,3.);
        inside=inside+Tools::join(ribs)+web;
        // Shallow drafted returns run down from the inlet shelf. Their
        // edges are broken independently of the ears and the lower arch.
        for(double k:{-1.,1.}){
            auto gusset=plate(roundCorners({{109.,47.},{112.,65.},{145.,47.},
                        {134.,14.},{121.,25.}},5.),-96.82,-81.,2.2);
            auto hollow=plate(roundCorners({{110.,36.},{121.,12.},{126.,18.},
                        {115.,45.}},5.),-104.,-86.63,.56);
            if(k<0.){
                gusset=Tools::reflect(gusset,{0.,0.,1.});
                hollow=Tools::reflect(hollow,{0.,0.,1.});
            }
            inside=(inside+gusset)-hollow;
        }
        auto boss=plate(roundCorners({{175.,-20.},{216.,-16.},{216.,17.},
                        {175.,20.}},5.),-86.2,-74.1,1.78);
        inside=inside+boss;
        for(bool high:{false,true}){
            P c=frontFrame(brakeMount::axis(true,high));
            auto land=turn(c,{{0.,-98.78},{12.28,-98.78},{12.86,-98.19},{12.86,-97.},{0.,-97.}});
            inside=(inside+land)-Tools::socket(c,true);
        }

        for(double t:{-36.,30.}){
            inside=inside-otherSide(cupBore(t));
        }
        for(double sign:{-1.,1.}){
            P p{196.,sign*45.};
            inside=inside-drill(p,2.54,-94.,-64.);
            inside=inside-drill(p,4.21,-93.,-81.2);
            // Short socket recesses on the inside face, blind ends on
            // the show side. No thread, torque or shank specification.
            for(P q:brakeDetail::crossPins(sign)){
                auto seat=crossSeat(q);
                inside=inside-seat-drill(q,9.4,-94.,-76.);
            }
        }

        for(double k:{-1.,1.})inside=frontBoss(inside,frontPort(true,k),frontNormal(k));
        P inlet=feedCentre();
        auto seat=plate(rect(149.,-14.,179.,14.,4.),-99.,-87.,2.2);
        inside=(inside+seat)-drill(inlet,5.56,-105.,-86.);
        return inside;
    }
    // Original model's register and fastener axes, in the pre-clocked
    // frame. The carrier straddles the rotor ends. Its stepped pockets
    // leave a thin shelf on each side of the pad tabs.
    template<class Guide> static Body rearCarrier(const Guide& addGuide){
        auto back=plate(roundCorners({{86.,-62.},{88.,-40.},{91.,0.},{88.,40.},{86.,62.},
                        {108.,62.},{108.,47.},{103.,31.},{101.,0.},{103.,-31.},
                        {108.,-47.},{108.,-62.}},6.),-74.,-62.8,2.32);
        std::vector<Body> yoke{back};
        auto slot=drill({0.,0.},172.25,-50.,-16.,224);
        for(double sign:{-1.,1.}){
            P guide=brakeDetail::guideCentre(sign);
            P lug{94.,66.*sign};
            auto foot=drill(lug,13.12,-87.,-63.1,52);
            Boss bearing{guide,11.1,-71.5,-60.2,40};
            Boss landBoss{lug,12.6,-75.,-63.6,40};
            auto ear=drill(bearing.centre,bearing.r,bearing.low,bearing.high,bearing.n);
            auto stem=Tools::bracket(ear,bearing,landBoss,rect(131.,55.,154.,75.,4.),
                                     -70.2,-61.,1.5,sign<0);
            auto corner=plate(roundCorners({{108.,47.},{119.,45.5},{131.,44.},{137.,44.},
                        {140.,52.},{163.,52.},{172.5,55.},{172.,67.},{165.,74.},
                        {145.,77.},{117.,78.},{109.,86.},{101.,83.},{101.,68.},
                        {106.,63.}},5.),-68.,6.1,2.2);
            auto land=plate(rect(100.,68.,113.,85.,4.),-7.,10.32,1.21);
            // Open side windows continue through the backing plate seats.
            auto guideSlot=Tools::sectionPrism(rect(137.95,31.,167.46,61.96,2.),-60.,-52.);
            auto outerSlot=Tools::sectionPrism(rect(137.95,31.,167.46,61.96,2.),-14.,-6.4);
            auto lipSlot=Tools::sectionPrism(rect(136.36,36.,154.35,56.44,3.),-6.82,8.);
            auto leg=(corner+land)-slot-guideSlot-outerSlot-lipSlot;
            if(sign<0)leg=Tools::reflect(leg,{0.,0.,1.});
            yoke.push_back(foot+ear+stem+leg);
            addGuide(guide,sign);
        }
        auto frame=Tools::join(yoke);
        for(double sign:{-1.,1.}){
            P c{94.,66.*sign};
            auto land=turn(c,{{0.,-87.87},{11.64,-87.87},{12.2,-87.31},{12.2,-86.},{0.,-86.}});
            frame=(frame+land)-Tools::socket(c,false);
            frame=frame-drill({118.,65.*sign},5.48,-96.,-51.,44)
                       -drill({118.,65.*sign},10.65,-94.,-71.48,48);
        }
        return Tools::dress(frame);
    }

    static Body rearShell(){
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
        auto aperture=Tools::flatPlate(rect(146.,-50.5,215.,-15.,4.6),-13.1,13.1,2.8);
        auto arch=plate(roundCorners({{173.,-37.},{181.,-37.},{183.,-22.},{183.,22.},
                                      {181.,37.},{173.,37.}},4.),-66.,-5.,1.7);
        auto housing=drill({142.,0.},29.8,-91.2,-61.32,64);
        auto core=turn({142.,0.},{{0.,-52.},{25.39,-52.},{25.39,-63.62},
                         {22.52,-63.62},{22.52,-78.84},{0.,-78.84}},64);
        auto body=Tools::faceUnion(claw,lip)+((pier+arch)-slot-aperture)+housing;
        for(double sign:{-1.,1.}){
            auto shoulder=plate(roundCorners({{119.,22.},{152.,12.},{172.,34.},
                          {160.,43.},{138.,52.},{125.,71.},{113.,68.},{114.,55.},
                          {123.,39.}},4.),-84.55,-75.65,1.78);
            auto rib=plate(roundCorners({{159.,18.},{177.,19.},{188.,23.},
                       {191.,29.},{185.1,36.},{169.,36.},{151.,28.}},4.),-70.1,4.,1.81);
            if(sign<0){
                shoulder=Tools::reflect(shoulder,{0.,0.,1.});
                rib=Tools::reflect(rib,{0.,0.,1.});
            }
            P p{118.,65.*sign};
            auto ridge=Tools::flatPlate(roundCorners({{172.,-79.},{184.,-76.},{192.,-56.},
                    {192.,-26.},{188.,-8.},{175.,6.},{156.,8.},{154.,-14.},{158.,-64.}},
                    6.),19.,34.,2.6);
            if(sign<0)ridge=Tools::reflect(ridge,{0.,0.,1.});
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

    static Body ports(Body body){
        // Rear ports only on the sliding body, as in the donor views.
        V p=brakeDetail::rearPort();
        auto n=brakeDetail::rearNormal();
        body=(body+axis(p-n*13.,p,6.52))-axis(p-n*8.,p+n*4.,3.22);
        V plug=brakeDetail::rearTakeoff(),v=brakeDetail::rearLine();
        body=(body+axis(plug-v*13.,plug,8.57))-axis(plug-v*10.,plug+v*11.,4.91);
        return body;
    }
    // The hollow actuator and its lid share clocked sections on two axes.
    static Body lid(){
        auto cover=Tools::envelope(a0,b0,27.82,23.86,-125.5,-122.27,-122.27,sectors);
        for(auto p:{a0,b0}){
            double r=p==a0?23.46:19.61;
            cover=cover+ring(p,r-1.31,r,-126.5,-125.)
                       +drill(p,r*.379,-127.4,-124.9,44);
            for(int i=0;i<6;i++){
                auto rib=plate(rect(r*.327,-1.07,r-.65,1.07,.84),-126.73,-124.,.32);
                cover=cover+rib.Rotate(0.,60.*i+14.).Translate({p.x,0.,p.y});
            }
        }
        return cover;
    }
    static Body bore(P ear){return drill(ear,3.51,-125.,-80.);}
    static Body earLand(Body body,P ear){
        return (body+drill(ear,6.52,-91.2,-84.,32))-bore(ear);
    }
    static Body actuator(){
        auto barrel=turn(b0,{{0.,-119.},{22.,-119.},{22.,-96.3},{21.,-94.4},
                             {20.8,-92.8},{19.5,-91.65},{0.,-91.65}},56);
        std::vector<Body> strips;
        for(int i=0;i<16;i++){
            P r=polar(21.9,i*2.*pi/16.);
            strips.push_back(drill(b0+r,1.22,-117.5,-98.4,16));
        }
        auto span=Tools::envelope(a0,b0,27.8,23.8,-122.,-99.,-116.,sectors);
        auto motor=span+drill(a0,26.7,-119.,-91.55)+barrel+Tools::join(strips);
        auto cavity=Tools::envelope(a0,b0,24.9,19.7,-131.,-101.,-118.,sectors);
        motor=motor-cavity-drill(b0,18.75,-124.,-94.32)-drill(a0,22.1,-118.,-94.25);
        auto socket=plate(rect(161.,52.,186.,72.,4.),-118.,-98.,2.1)
                    -plate(rect(168.,55.5,191.,68.5,3.),-115.2,-100.8,1.36);
        motor=motor+socket;
        for(double sign:{-1.,1.}){
            P ear=motorEar(sign);
            motor=(motor+drill(ear,6.7,-104.,-91.55,32))-bore(ear)-drill(ear,5.89,-114.,-103.86,36);
        }
        return motor;
    }
};
} // namespace p2::brakeDetail
