#include "knuckles.hpp"
#include "wheel_speed_seats.hpp"
#include "brake_mounts.hpp"
#include "p2/rolling.hpp"
#include "p2/shocks.hpp"
#include "p2/surface.hpp"

namespace p2 {
namespace aft {
V bladeSeat(bool high);
V outerLink(bool high);
}
namespace {
// 31681838 and 31681852 donor outlines. Sections, machining, spacing and
// fasteners are illustrative. In the RH construction frame X and Z are
// relative to the axle centre. Y is absolute, increasing outwards in mm.
using Pieces=std::vector<Solid>;
constexpr auto fixing="Illustrative hardware at modeled joints. Unmeasured spacing, no attachment specification";
constexpr auto frontStudy="31681838 donor form, estimated strut and wheel seats. Pin locations follow this model only";
constexpr auto rearStudy="31681852 donor form. Estimated integrated clevises, bearing carrier and blade pads";

Solid finishCast(const Solid& s){
    return s.WithPrecision(4.e-6).RemoveDegenerates().WithPrecision(s.GetPrecision());
}
Solid rim(const Poly& p,P a={},int n=64){
    return revolved(p,n).Translate({a.x,0.,a.y});
}
Solid passage(P c,double r,double lo,double hi,int n=48){
    return cylinderY(r,lo,hi,c.x,c.y,n);
}
Solid uprightPost(P c,double r,double lo,double hi,int n=56){
    return Solid::Cylinder(hi-lo,r,r,{n}).Translate({c.x,c.y,lo});
}
Solid web(Poly p,double a,double b,double blend=2.,double corner=7.){
    // Tangent arcs limit the return to the tightest corner, including
    // the acute tips of the lightening pockets.
    Poly loop;
    for(size_t i=0;i<p.size();++i){
        P q=p[i],u=p[(i+p.size()-1)%p.size()]-q,v=p[(i+1)%p.size()]-q;
        double l=.435*std::min(length(u),length(v));
        u=normalize(u); v=normalize(v);
        double half=.5*std::acos(std::clamp(dot(u,v),-1.,1.));
        if(half>pi*.5-1.e-6)continue;
        double r=std::min(corner,l*std::tan(half));
        blend=std::min(blend,r*.76);
        auto c=q+normalize(u+v)*(r/std::sin(half));
        auto start=q+u*(r/std::tan(half))-c;
        double h=std::atan2(start.y,start.x);
        double arc=(pi-2.*half)*(cross(u,v)<0?1.:-1.);
        int steps=std::max(2,int(std::ceil(std::abs(arc)/(.098*pi))));
        for(int j=0;j<=steps;++j)loop.push_back(c+polar(r,h+arc*(j/double(steps))));
    }
    return roundedPlate(std::move(loop),-b,-a,blend,3).Rotate(90.);
}
Solid pad(P c,double lo,double hi,double r,double e=1.45){
    return rim({{0.,lo},{r-e,lo},{r-.32*e,lo+.27*e},{r,lo+e},
                {r,hi-e},{r-.3*e,hi-.3*e},{r-e,hi},{0.,hi}},c,48);
}
// Flanged heads with smooth, unthreaded shanks for the carrier.
Solid head(double li,double end,double r){
    auto stem=rim({{0.,li-4.},{r,li-4.},{r,end-1.15},{r-1.,end},{0.,end}}, {},40);
    auto crown=rim({{0.,li-8.6},{1.38*r,li-8.6},{1.58*r,li-7.45},
                     {1.58*r,li-1.65},{0.,li-1.65}}, {},6);
    auto lip=rim({{0.,li-2.75},{1.79*r,li-2.75},{1.86*r,li-2.2},
                   {1.86*r,li-.6},{1.74*r,li},{0.,li}}, {},44);
    return stem+crown+lip;
}
Solid retainer(double a,double r){
    auto ring=rim({{0.,a},{1.78*r,a},{1.92*r,a+.64},{1.92*r,a+2.3},{0.,a+2.3}}, {},40);
    auto hex=rim({{0.,a+1.9},{1.68*r,a+1.9},{1.68*r,a+8.6},
                   {1.43*r,a+9.6},{0.,a+9.6}}, {},6);
    return (ring+hex)-passage({},r+.75,a-1.,a+11.);
}

struct Knuckle {
    Model& m;
    Axle axle;
    Pieces casting,voids;
    V center()const{return {axle.x(),0.,Car::centerZ};}
    void add(std::string part,Mat mat,const Solid& shape,const char* note=fixing)const{
        std::string name=axle.isFront?"Front ":"Rear ";
        m.both("Suspension",name+part,mat,shape.Translate(center()),Print::Skip,note);
    }
    void registerRing(){
        // Machined land, neck and a recessed mouth for the existing hub.
        // The rear shield has a continuous centre sheet under the four bearing ears.
        const double mount=axle.face()+(axle.isFront?rolling::flangePlane-.72:brakeMount::rearPlateIn-.26);
        const double lo=axle.isFront?718.:722.;
        casting.push_back(rim({{0.,lo},{44.,lo},{45.55,lo+1.6},{46.,lo+6.3},
               {50.,lo+9.6},{54.,lo+12.8},{56.2,lo+19.},{56.1,750.},
               {51.8,764.},{51.7,mount-16.},{54.2,mount-11.},
               {54.2,mount-1.1},{53.1,mount},{0.,mount}}, {},112));
        voids.push_back(rim({{0.,645.},{41.8,645.},{41.8,lo-1.},{39.4,lo+2.},
                 {39.4,766.},{41.,769.},{48.55,775.8},
                 {48.55,mount-1.2},{49.75,mount},{49.75,818.},{0.,818.}}, {},112));

        // Use the same local frame for both the cast lug and its two passages.
        pickup::Seat seat{axle};
        casting.push_back(pickup::lug(seat));
        voids.push_back(pickup::receiver(seat));

        // Counterbores reach the inboard face. The shared, asymmetrical
        // pattern carries through the flange in both the CAD and mesh models.
        for(int i=0;i<4;++i){
            P c=rolling::registerPoint(i),axis=normalize(c);
            auto base=pad(c,lo+11.,lo+35.,15.1);
            auto shaft=pad(c,mount-16.,mount,12.6,1.);
            auto root=pad(axis*38.,lo+18.,mount-9.,14.5);
            casting.push_back(Solid::Hull({base,root,shaft}));
            double spot=axle.face()+rolling::bearingScrewFace;
            voids.push_back(rim({{0.,664.},{12.48,664.},{12.48,spot+1.46},
                      {rolling::bearingSeat,spot+7.29},{rolling::bearingSeat,mount+2.},
                      {0.,mount+2.}},c,64));
            add(rolling::registerName(i),Chrome,
                profile::mesh(rolling::bearingScrew(i)).Translate({0.,axle.face(),0.}),
                "30746608 reference head. Reconstructed bore pattern and seats. Unthreaded, no fitting data");
        }
    }

    void anchors(){
        // Axes from the existing caliper lugs in brakes.cpp. Apply the rear
        // carrier clocking to both the cutter and the fastener centre.
        bool front=axle.isFront;
        double inner=front?727.5:740.5,outer=axle.face()-(front?99.45:88.55);
        // The bridge follows the interrupted outer edge of the caliper
        // opening. Two separate fingers alone omit the casting between them.
        Poly boundary=front?
              Poly{{-113.,-58.},{-92.,-12.},{-87.,30.},{-82.,97.},
                   {-60.,105.},{-16.,39.},{-19.,-52.},{-88.,-67.}}:
              Poly{{16.,52.},{24.,108.},{43.,118.},{70.,71.},{111.,16.},
                    {120.,-4.},{81.,-22.},{49.,-74.},{15.,-39.}};
        casting.push_back(web(boundary,inner+5.,outer-2.5,2.9,12.));
        auto edge=front?
              Poly{{-110.,-48.},{-94.,-7.},{-89.,29.},{-82.,91.},
                   {-70.,91.},{-76.,32.},{-86.,-12.},{-99.,-51.}}:
              Poly{{35.,110.},{65.,67.},{113.,12.},{103.,3.},
                   {57.,59.},{27.,100.}};
        casting.push_back(web(edge,inner+1.,outer-6.,2.1,11.));
        for(bool high:{false,true}){
            P p=brakeMount::axis(front,high);
            auto start=pad(p,inner,outer,16.6,1.3);
            auto land=pad(normalize(p)*51.,inner+4.,outer-.75,22.);
            auto foot=pad(normalize(p)*75.,inner+8.,outer-1.5,16.);
            casting.push_back(Solid::Hull({start,land,foot}));
            casting.push_back(passage(p,13.1,inner-1.5,outer+.42));
            if(!front){
                P runner=polar(length(P{118.,65.}),std::atan2(high?65.:-65.,118.)+36.*deg);
                voids.push_back(passage(runner,10.15,757.,781.));
            }
            // A shallow pilot counterbore receives the inboard end of the sleeve.
            voids.push_back(passage(p,7.28,inner-44.,outer+9.));
            voids.push_back(passage(p,9.13,axle.face()+brakeMount::seat(front)-4.48,outer+9.));
            voids.push_back(passage(p,12.1,inner-46.,inner-1.4));
            brakeMount::fastening(m,axle,high,false);
        }
    }
    void splashSeats(){
        // Sloping returns to the strut rib, steering arm and lower heel.
        // Cast the seats as part of the upright, then open the counterbores.
        const double plane=axle.face()+brakeMount::frontPocket-.26;
        for(auto& site:brakeMount::sites){
            auto land=pad(site.hole,plane-19.,plane-1.85,10.44,1.62);
            auto foot=pad(site.root,axle.face()+site.base-5.,axle.face()+site.base+8.,14.75);
            auto neck=pad(site.hole,axle.face()+site.start,plane-11.,8.24);
            auto lip=pad(site.hole,plane-6.,plane,8.91,.64);
            casting.push_back(Solid::Hull({foot,neck,land})+lip);
        }
    }
    void frontClamp(){
        // 31681838 and TJ 36527.5.0, fig. 1. A high split collar and two
        // flared ribs straddle the driver paths behind the upper bearings.
        auto f=shock::frame(true);
        f[3]-=center();
        auto local=[&](const Solid& s){return s.Transform(f);};
        auto barrel=revolved({{0.,166.},{36.4,166.},{38.2,167.8},{39.1,176.},
                   {39.8,182.},{39.3,187.},{39.8,204.},{38.8,213.},
                   {37.8,219.},{36.4,221.},{0.,221.}},88).Rotate(90.);
        auto lug=pad({-44.,195.},-25.,26.,15.);
        auto start=Solid::Hull({lug,ovalBox({-27.,.5,194.},{24.,52.,40.},6.)});
        casting.push_back(local(barrel+start));
        // Thin webs behind a thicker pair of edge ribs. Leave the access
        // to the dial and the lower edge of the strut completely open.
        auto heel=local(ovalBox({0.,30.,192.},{50.,13.,39.},5.));
        auto root=web({{-40.,40.},{23.,33.},{53.,53.},{48.,82.},
                        {6.,96.},{-33.,79.}},723.,752.,3.,8.);
        casting.push_back(Solid::Hull({heel,root}));
        auto ribA=web({{35.,28.},{60.,32.},{62.,61.},{41.,86.},
                       {20.,70.}},706.,744.,3.,7.);
        auto ribF=web({{-73.,66.},{-48.,49.},{-23.,57.},{-25.,89.},
                       {-63.,107.}},728.,749.,2.3,8.);
        casting.push_back(Solid::Hull({ribA,local(ovalBox({24.,26.,190.},{17.,17.,51.},4.))}));
        casting.push_back(Solid::Hull({ribF,local(ovalBox({-23.,26.,191.},{17.,17.,46.},4.))}));
        // Carry the upper shield boss across the end of the web scallop.
        // Cutting the full width here opens the blind seat on one flank.
        auto protect=pad(brakeMount::sites[0].hole,742.,791.,12.2,2.8);
        voids.push_back(web({{-34.,117.},{-5.,94.},{23.,91.},{36.,103.},
                     {41.,164.},{-45.,171.}},697.,779.,4.,9.)-protect);
        voids.push_back(local(revolved({{0.,70.},{30.,70.},{30.,165.},
                {29.35,167.},{29.35,219.},{30.6,221.},{34.6,224.},
                {34.6,252.},{0.,252.}},96).Rotate(90.)));
        voids.push_back(local(box({-46.,0.,194.},{92.,5.,94.})));
        voids.push_back(local(passage({-44.,195.},6.7,-48.,64.)));
        voids.push_back(local(passage({-44.,195.},12.4,25.9,90.)));
        voids.push_back(local(passage({-44.,195.},12.4,-58.,-24.9)));
        V u{-44.,0.,195.};
        add("Upright clamp bolt",Chrome,local(head(-25.65,38.5,5.7).Translate(u)));
        add("Upright clamp nut",Graphite,local(retainer(26.6,5.7).Translate(u)));
        voids.push_back(passage({0.,0.},56.1,519.,677.));
    }

    void frontFoot(){
        // Split neck facing outwards. The stem is unchanged at (859,706).
        P ball{-1.,706.};
        auto collar=rim({{0.,-101.65},{18.65,-101.65},{19.65,-100.65},
               {19.8,-88.},{19.2,-83.},{20.35,-73.},{0.,-68.}}).Rotate(90.).Translate({ball.x,ball.y,0.});
        auto ears=ovalBox({-1.,722.,-86.5},{50.,23.,30.},7.);
        auto wrist=web({{-44.,-48.},{-14.,-92.},{11.,-95.},
                    {48.,-43.},{36.,-33.},{-30.,-32.}},706.,742.,3.,11.);
        casting.push_back(wrist);
        auto shoulder=web({{-34.,-42.},{-27.,-65.},{-17.,-83.},{15.,-83.},
                           {38.,-45.},{26.,-32.}},719.,751.,3.,8.);
        casting.push_back(Solid::Hull({shoulder,uprightPost(ball,18.8,-82.,-64.)}));
        casting.push_back(collar+ears);
        voids.push_back(uprightPost(ball,11.25,-114.,-71.));
        voids.push_back(box({-1.,726.,-89.},{4.2,45.,37.}));
        auto at=[](const Solid& s){return s.Rotate(0.,0.,-90.).Translate({-1.,723.5,-88.});};
        voids.push_back(at(passage({},5.85,-40.,40.)));
        add("Upright lower pinch screw",Chrome,at(head(-25.75,36.9,4.85)));
        add("Upright lower pinch nut",Graphite,at(retainer(25.75,4.85)));
    }

    void steering(){
        // Scalloped extension terminating in a return around the modeled tie
        // rod shoe. Its upper face sits clear of the strut adjusting collar.
        auto foot=web({{30.,-39.},{57.,-42.},{101.,9.},{106.,26.},
                {95.,33.},{40.,40.}},688.,733.,3.,9.);
        auto neck=web({{12.,-38.},{27.,-49.},{62.,-44.},{62.,47.},
                {23.,52.},{14.,26.}},714.,751.,3.,8.);
        casting.push_back(Solid::Hull({foot,neck}));
        auto cap=web({{69.,6.},{85.,3.},{113.,4.},{119.,20.},{105.,35.},
                    {72.,40.}},666.7,712.,2.5,7.);
        casting.push_back(cap);
        auto shoe=Solid::Hull({uprightPost({136.,676.},16.,4.,24.),
                    ovalBox({104.,676.,28.},{23.,14.,17.},4.5)});
        voids.push_back(shoe);
        voids.push_back(web({{67.,-31.},{99.,3.},{103.,20.},{61.,25.}},
                            716.,781.,3.2,8.));
        voids.push_back(web({{63.,-28.},{96.,8.},{101.,21.},{63.,24.}},
                         651.,701.,3.4,8.));
    }
    void rearForks(){
        // The two clevises grow from a common spine on 31681852. Bridge
        // *outside* the rubber eyes so both mouths remain open inboard.
        V a=aft::outerLink(false)-center(),b=aft::outerLink(true)-center();
        auto flank=[](V p,double dx,double dz){return P{p.x+dx,p.z+dz};};
        casting.push_back(web({flank(a,-26,-12),flank(a,21,-19),{-34.,-78.},
            {-7.,-61.},{-13.,48.},flank(b,23,13),flank(b,-24,13),
            flank(b,-31,-42),flank(a,-26,50)},719.,740.,3.7,14.));
        // Tapered diagonal return under the common aft cheek. The opening
        // between the two eyes is deep on both front and rear faces.
        casting.push_back(web({flank(a,19,-14),flank(a,27,-15),flank(b,27,-5),
            flank(b,26,12),flank(b,19,12)},694.,733.,2.7,8.));
        casting.push_back(web({flank(a,-25,-12),flank(a,-16,-8),
             flank(b,-17,3),flank(b,-26,7)},702.,731.,2.9,7.));
        // Low cross ribs tie the nose to the bearing ring and caliper arch.
        casting.push_back(web({flank(a,14,-15),{-50.,-80.},{41.,-79.},{75.,-61.},
            {71.,-18.},{36.,26.},{36.,104.},flank(b,19,-11),{-53.,46.},
            {-91.,-12.}},733.,753.,3.,11.));
        casting.push_back(web({{-72.,86.},{-16.,43.},{45.,63.},{32.,96.},
                        {-18.,77.},{-68.,113.}},732.,748.,2.7,7.));
        casting.push_back(web({flank(b,20,-11),{-47.,59.},{-16.,51.},
            {38.,95.},{38.,111.},{-11.,68.},{-47.,73.},flank(b,24,7)},
            722.,740.,2.2,6.));
        casting.push_back(web({flank(a,17,-13),{-47.,-64.},{31.,-67.},
                  {42.,-78.},{-47.,-76.},flank(a,23,-23)},717.,743.,2.3,8.));

        for(V p:{a,b}){
            auto along=[&](const Solid& s){return s.Rotate(0.,0.,-90.).Translate(p);};
            for(double d:{-1.,1.}){
                auto cheek=pad({},19.,26.25,17.4,1.45);
                auto seat=ovalBox({-30.,22.625,0.},{6.,7.25,48.},2.8);
                auto f=Solid::Hull({cheek,seat});
                casting.push_back(along(d<0.?f.Mirror({0,1,0}):f));
            }
            // Open the slot toward the subframe, rounding the two inner
            // corners just beyond the link eye. Leave a cheek on each side.
            voids.push_back(along(web({{-25.,-27.},{110.,-27.},{110.,27.},{-25.,27.}},
                                      -19.2,19.2,.8,13.)));
            voids.push_back(along(passage({},6.35,-77.,77.)));
            voids.push_back(along(passage({},13.,26.3,225.)));
            voids.push_back(along(passage({},13.,-120.,-26.3)));
        }
        // An open-waisted leading flange with a shallow triangular
        // pocket between the two blade bosses and the smaller round port.
        V lo=aft::bladeSeat(false)-center(),hi=aft::bladeSeat(true)-center();
        P port{-91.,8.};
        casting.push_back(web({{-169.,15.},{-149.,18.},{-87.,18.},{-83.,4.},
                     {-121.,-48.},{-138.,-95.},{-161.,-97.}},
                     666.,675.4,2.5,10.));
        casting.push_back(web({{-169.,14.},{-161.,14.},{-154.,-94.},{-162.,-98.}},
                    659.,673.,2.3,5.));
        casting.push_back(web({{-163.,12.},{-95.,18.},{-94.,9.},{-157.,4.}},
                    659.,673.,2.4,6.));
        casting.push_back(web({{-148.,-103.},{-130.,-39.},{-87.,7.},{-97.,9.},
                    {-138.,-32.},{-157.,-95.}},659.,673.,2.,6.));
        casting.push_back(web({{-159.,-37.},{-129.,-29.},{-123.,-37.},{-156.,-47.}},
                    661.,673.,2.4,6.));
        // Fold back at the port to meet the ridge between the two eyes.
        // The tip of the return stays outside the forward pin corridor.
        casting.push_back(web({{-161.,14.},{-90.,18.},{-82.,5.},{-106.,-6.},
            {-151.,-15.}},669.,690.,3.,9.));
        casting.push_back(web({{-123.,5.},{-95.,21.},{-81.,17.},{-80.,-7.},
            {-103.,-10.}},669.,733.,3.,7.));
        casting.push_back(web({flank(a,-25,-14),flank(a,-15,-11),
            {-106.,-4.},{-105.,10.},{-120.,10.},flank(a,-26,15)},
            669.,726.,2.5,8.));
        casting.push_back(web({{-158.,-89.},{-139.,-95.},flank(a,-19,-7),
                 flank(a,-26,-7),{-153.,-65.}},670.,702.,2.,5.));
        casting.push_back(pad(port,667.,726.,13.2));
        voids.push_back(passage(port,5.2,640.,758.));
        voids.push_back(passage(port,7.3,650.,670.));
        for(V p:{lo,hi}){
            P c{p.x,p.z};
            casting.push_back(pad(c,p.y,676.,17.));
            voids.push_back(passage(c,6.35,630.,763.));
            voids.push_back(passage(c,8.,643.,p.y+1.5));
        }
        // Hollow the return behind the leading web.
        voids.push_back(web({{-119.,30.},{-85.,28.},{-69.,59.},{-79.,99.},
                    {-96.,92.}},734.,760.,2.7,11.));
    }

    void rearFoot(){
        // The heel carries the longitudinal bush between the two existing
        // fork cheeks. Both faces of the eye stay accessible.
        V p{71.,705.,-101.};
        auto along=[&](const Solid& s){return s.Rotate(0.,0.,-90.).Translate(p);};
        auto eye=along(pad({},-18.1,18.1,20.7,1.8));
        auto seat=web({{54.,-87.},{88.,-87.},{89.,-60.},{75.,-27.},
                     {47.,-37.}},711.,739.,3.,9.);
        casting.push_back(Solid::Hull({eye,seat}));
        casting.push_back(web({{33.,-64.},{58.,-96.},{79.,-92.},{95.,-64.},
            {101.,-14.},{81.,-5.},{39.,-38.}},720.,749.,2.4,10.));
        casting.push_back(web({{69.,-93.},{83.,-92.},{91.,-52.},{113.,-5.},
                 {103.,-5.},{76.,-49.}},712.,740.,3.1,8.));
        casting.push_back(web({{49.,-43.},{67.,-57.},{93.,-55.},{112.,-13.},
                        {106.,5.},{75.,45.},{41.,21.}},724.,753.,3.,9.));
        voids.push_back(along(passage({},15.85,-40.,40.,64)));
        // Roll the bottom of the blade return clear of the longitudinal
        // eye. Keep the entire gauge line through the isolated casting.
        voids.push_back(along(passage({},17.,-260.,-80.)));
    }
    void build(){
        registerRing();
        anchors();
        if(axle.isFront){
            splashSeats();
            frontClamp();
            frontFoot();
            steering();
        }else{
            rearForks();
            rearFoot();
        }
        auto s=finishCast(unite(casting)-unite(voids));
        if(!axle.isFront){
            m.both("Suspension","Rear Upright",Alloy,brakeMount::located(s.Translate(center())),Print::Skip,rearStudy);
            return;
        }
        for(bool left:{false,true}){
            Pieces cutters;
            auto cutter=brakeMount::shieldStem(true,left);
            for(auto& site:brakeMount::sites)
                cutters.push_back(cutter.Translate({site.hole.x,axle.face(),site.hole.y}));
            auto shape=brakeMount::located(finishCast(s-unite(cutters)).Translate(center()));
            m.add("Suspension",left?"Front Upright L":"Front Upright R",Alloy,
                  left?mirror(shape):shape,Print::Skip,frontStudy);
        }
    }
};
} // namespace

void addKnuckles(Model& model,bool front){
    Knuckle k{model,Axle{front,{}},{},{}};
    k.build();
    pickup::add(model,{k.axle});
}
} // namespace p2
