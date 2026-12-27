#pragma once
#include "brake_mounts.hpp"
#include "p2/shocks.hpp"
#include "p2/surface.hpp"

namespace p2::brakeDetail {
// Display geometry in the caliper frame, shared by the mesh and native
// writers. X follows the radial centreline, Y points outboard and Z runs
// across the pads. All dimensions and hidden interfaces are estimates.
constexpr double rake=13.;
inline P frontFrame(P p){
    double c=std::cos(rake*deg),s=std::sin(rake*deg);
    return {-c*p.x+s*p.y,s*p.x+c*p.y};
}
inline const char* level(double z){return z>0.?"upper ":"lower ";}

inline P guideCentre(double sign){return {118.,65.*sign};}
inline P motorEar(double sign){return {142.+sign*25.,sign*17.};}
inline V frontPort(bool inner,double k){return {156.,inner?-81.74:22.6,103.*k};}
inline V frontNormal(double k){return normalize(V{-.29,0.,k});}
inline V rearPort(){return {176.2,-83.,2.};}
inline V rearNormal(){return normalize(V{.48,-.93,.46});}
inline V rearTakeoff(){return {160.,-90.,-37.};}
inline V rearLine(){return normalize(V{.09,-.82,-.57});}
inline P feedCentre(){return {164.,0.};}
inline Poly crossPins(double sign){return {{181.,91.*sign},{152.,131.*sign}};}

template<class Tools> struct Details {
    using Body=typename Tools::Body;
    typename Tools::Output& m;
    Axle a;
    static Body plate(Poly p,double lo,double hi,double blend){
        return Tools::plate(std::move(p),lo,hi,blend);
    }
    static Body turn(P p,Poly path,int n=48){
        return Tools::revolve(std::move(path),n).Translate({p.x,0.,p.y});
    }
    static Body drill(P p,double r,double lo,double hi,int n=40){
        return Tools::drill(p,r,lo,hi,n);
    }
    static Body ring(P p,double r,double R,double lo,double hi){
        return turn(p,{{r,lo},{R,lo},{R,hi},{r,hi}});
    }
    static Body otherSide(const Body& s,double mid=-30.5){
        return Tools::reflect(s,{0.,1.,0.}).Translate({0.,mid*2.,0.});
    }
    static Body axis(V a,V b,double r,int n=32){
        V v=b-a;
        double h=length(v);
        V normal=v/h;
        V u=std::abs(normal.x)<.93?normalize(cross(normal,V{1.,0.,0.})):
                                   normalize(cross(normal,V{0.,0.,1.}));
        return Tools::cylinder(h,r,n).Transform({u,cross(normal,u),normal,a});
    }
    static Body portScrew(V p,V n){
        auto stud=[&](double a,double b,double r,int k=32){
            return axis(p+n*a,p+n*b,r,k);
        };
        return stud(-6.2,6.7,2.72)+stud(.24,4.78,4.96,6)+stud(5.91,7.35,3.16);
    }
    static Body rubberCap(V p,V n){
        auto neck=axis(p+n*5.3,p+n*15.6,4.4);
        return neck+axis(p+n*6.8,p+n*8.35,5.2)
            +Tools::ellipsoid(p+n*15.4,{4.4,4.4,1.76},24)-axis(p+n*4.53,p+n*8.62,3.52);
    }

    void add(std::string title,Mat mat,Body s)const{
        std::string label=a.isFront?"Front ":"Rear ";
        s=a.isFront?Tools::reflect(s,{1,0,0}).Rotate(0.,rake):s.Rotate(0.,-36.);
        Tools::emit(m,label+title,mat,s.Translate(rolling::origin(a)),a.isFront?
            "MY24 fleet p. 30 elevation and Brembo P 94 001 pad envelope. Split, depth, details and gaps reconstructed":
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
        auto unionEnd=Tools::revolve({{4.87,0.},{6.1,0.},{6.35,.4},{6.35,3.4},
             {6.,3.81},{6.,5.26},{6.35,5.67},{6.35,10.},{6.,10.41},{6.,11.86},
             {6.35,12.27},{6.35,14.6},{7.5,15.25},{7.5,18.1},{6.55,18.1},
             {6.55,20.4},{7.25,20.4},{7.25,23.4},{6.45,24.3},{6.45,29.6},
             {6.,30.},{4.45,30.},{3.81,29.4},{3.81,20.9},{1.95,19.2},
             {1.95,14.2},{4.87,14.2}},40);
        if(a.isFront){
            auto band=Tools::revolve({{4.84,-2.38},{6.47,-2.38},{6.94,-1.82},{6.94,1.82},
                                {6.47,2.38},{4.84,2.38}},32);
            for(int i=0;i<3;++i)
                add("inboard hose band "+std::to_string(i+1),Seal,
                    band.Transform({u,v,cross(u,v),start-v*(11.+10.*i)}));
        }
        add("caliper inboard hose end",Seal,Tools::tube(openSpline(path,6),a.isFront?4.33:4.37,24));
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
        auto tag=[&](std::string label,Mat mat,Body s){
            Tools::emit(m,"Front inboard hose "+label,mat,s.Transform(t),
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
        auto side=[&](const Body& s){return invert?otherSide(s):s;};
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
        auto plateFace=Tools::sizeBlank(plate(roundCorners(shape,1.82,3),-.32,4.43,.42),
                                        {109.,0.,0.},{94.9/95.,1.,137.8/138.});
        for(double t:{-62.,62.})
            plateFace=plateFace-Tools::sectionPrism(rect(193.,t-3.,199.8,t+3.,1.4),-1.,7.);
        auto notch=drill({181.,-23.3},5.63,-14.,7.)
                   +Tools::box({186.5,0.,-23.3},{11.,28.,10.74});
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
            auto side=[&](const Body& s){return inside?otherSide(Tools::reflect(s,{0,0,1})):s;};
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
                auto clip=Tools::prism(tab,-4.25,8.5)+drill({0.,0.},3.08,6.23,7.9,24);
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
        auto spring=Tools::loftRings(ribs,true);
        Poly leaf{{196.82,-65.8},{197.61,-64.8},{197.61,-52.},{195.8,-45.},{194.1,-40.},
                  {194.1,-21.},{195.8,-16.},{197.61,-9.},{197.61,3.8},{196.82,4.8},
                  {196.51,3.7},{196.51,-8.8},{194.7,-15.7},{193.,-21.1},{193.,-39.9},
                  {194.7,-45.3},{196.51,-52.2},{196.51,-64.7}};
        spring=spring+Tools::prism(leaf,-6.,12.)+axis({192.,-30.5,0.},{195.,-30.5,0.},2.32);
        add("pad cross spring",Alloy,spring);
    }

    void crossPin(P q,double sign)const{
        auto pin=turn(q,{{0.,-82.8},{7.42,-82.8},{8.1,-82.12},{8.1,-76.4},
                         {4.56,-76.4},{4.56,9.26},{3.9,9.91},{0.,9.91}},36)
                   -drill(q,4.32,-84.,-78.,6);
        add(std::string("caliper ")+level(sign)+(q.x>170.?"bridge screw":"end screw"),Gold,pin);
    }
    void frontFitting(const std::string& key,V p,V n,double k)const{
        if(k>0){
            add(key+"bleeder screw",Brake,portScrew(p,n));
            add(key+"bleeder cap",Seal,rubberCap(p,n));
        }else{
            auto nut=axis(p-n*4.,p+n*5.,2.98)+axis(p+n*.27,p+n*5.8,5.33,6);
            add(key+"transfer ferrule",Gold,nut-axis(p-n*6.,p+n*7.,2.31));
        }
    }
    void balanceTube()const{
        Loop line{{155.5,22.6,-104.7},{154.28,22.6,-108.95},{151.5,24.,-117.},
                   {146.2,26.,-130.4},{136.,26.3,-144.},{129.,26.4,-152.},
                   {126.,24.,-157.},{124.,19.,-159.},{123.5,6.,-159.8},
                   {123.5,-65.,-159.8},{124.,-79.,-159.2},{127.,-84.8,-157.},
                   {136.,-87.4,-145.},{145.,-87.5,-130.},{152.,-83.65,-115.3},
                   {154.28,-81.74,-108.95},{155.5,-81.74,-104.7}};
        add("caliper balance tube",Gold,Tools::tube(openSpline(line,5),1.83,16));

    }
    void frontFeed(P inlet)const{
        auto eye=ring(inlet,5.45,10.2,-109.,-99.28);
        auto stem=axis({164.,-104.,8.},{164.,-104.,39.},3.9);
        auto ferrule=axis({164.,-104.,34.},{164.,-104.,53.},5.86)
                   +axis({164.,-104.,36.},{164.,-104.,39.},6.28)
                   +axis({164.,-104.,49.},{164.,-104.,52.},6.28);
        add("caliper inboard feed eye",Brake,(eye+stem+ferrule)-axis({164.,-104.,40.},{164.,-104.,55.},4.82));
        add("caliper inboard feed screw",Alloy,drill(inlet,4.95,-114.,-87.)
            +drill(inlet,8.8,-115.,-109.4,6));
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
        auto notch=drill({160.,0.},5.64,-66.,-5.)+Tools::box({170.,-35.,0.},{20.,62.,11.28});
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
            auto spring=Tools::tube(openSpline(wire,4),.63,12);
            add(std::string("inner pad ")+level(sign)+"notch spring",Alloy,spring);
        }
    }

    void rearCup()const{
        cup("caliper inboard ",{142.,0.},22.,.32,true);
    }
    void rearBleeder(V p,V n)const{
        add("caliper inboard bleeder screw",Brake,portScrew(p,n));
        add("caliper inboard bleeder cap",Seal,rubberCap(p,n));
    }
    void rearGuide(P guide,double sign)const{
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
    void rearSpring()const{
        Loop left{{119.5,3.,-32.},{119.5,9.93,-32.},{119.5,13.,-32.},
                  {117.,14.1,-33.},{104.,13.46,-40.},{99.8,13.33,-42.},
                  {99.,12.75,-48.},{105.,12.41,-58.},{106.,12.18,-67.},
                  {104.,12.4,-74.},{100.,13.45,-76.},{97.4,14.4,-72.},
                  {98.45,16.9,-58.},{99.,17.89,-40.},{102.,17.96,-24.},{105.,17.96,-10.}};
        auto line=left;
        line.push_back({105.9,17.96,0.});
        for(auto i=left.rbegin();i!=left.rend();++i)line.push_back({i->x,i->y,-i->z});
        add("caliper face spring",Brake,Tools::tube(openSpline(line,5),1.38,16));
    }

    void parkingLead()const{
        auto plug=plate(rect(169.,56.1,192.,67.9,2.),-114.4,-101.6,1.1)
                  +plate(rect(186.4,54.8,193.,69.2,2.),-116.,-100.,1.02);
        add("parking brake actuator plug",Graphite,plug);
        Loop lead{{193.52,-108.,62.},{200.,-108.,62.},{206.,-110.,59.},{208.,-120.,52.},
                  {208.,-132.,48.},{202.,-143.,44.},{196.,-153.,43.}};
        add("parking brake actuator cable end",Seal,Tools::tube(openSpline(lead,6),3.83,16));
    }
    void parkingScrew(P ear,double sign)const{
        add(std::string("parking brake actuator ")+level(sign)+"screw",Brake,
            drill(ear,2.88,-107.,-81.4,28)+drill(ear,5.33,-109.1,-104.31,32)
            -drill(ear,2.7,-110.,-106.6,6));
    }
    void rearHose(V plug,V v)const{
        auto pipe=axis(plug-v*6.,plug+v*16.,4.3)+axis(plug+v*.32,plug+v*8.12,7.35,6)
                  +axis(plug+v*14.,plug+v*26.,5.74);
        pipe=pipe+axis(plug+v*21.6,plug+v*24.87,6.17);
        add("caliper inboard ferrule",Brake,pipe-axis(plug+v*16.,plug+v*28.,4.84));
        Loop hose{plug+v*16.8,plug+v*23.8,plug+v*29.,plug+v*37.,{162.,-129.,-61.},
                  {157.,-144.,-68.},{154.,-161.,-71.},{157.,-185.,-69.},
                  {168.,-210.,-60.},{184.,-232.,-44.}};
        hoseEnd(hose,{202.,-258.,-28.},{.51,-.72,.46});
    }
    static Body shieldHead(){
        auto head=Tools::revolve({{0.,-64.32},
                              {6.17,-64.32},{6.44,-63.93},{6.44,-63.14},{5.83,-62.61},
                              {5.41,-60.71},{4.36,-60.26},{0.,-60.26}},40);
        Poly recess;
        for(int i=0;i<12;i++)recess.push_back(polar(i%2?1.77:2.8,i*pi/6.));
        head=head-Tools::sectionPrism(roundCorners(recess,.41,3),-62.93,-59.);
        return head;
    }
};
} // namespace p2::brakeDetail
