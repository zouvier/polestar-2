#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include "release_light.hpp"
#include <manifold/polygon.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>

namespace p2 {
namespace {
// Installed X aft, Y outboard on the right and Z up, in model mm.
// Front layout follows the LHD MY24 donor pair catalogued as 32344520
// and 32344523. Earlier rear trim is informed by Ahammer and Van Rosse,
// Chalmers 2022, figures 1 to 10, and detached and installed photographs.
// All contours, sections, supports and control positions are estimates.
constexpr auto visual="Photo reconstruction. Contours and placement estimated, no fixture measurements";
constexpr auto inner="Indicative backing for inspection. No verified retention geometry";
constexpr auto keys="US LHD control layout study. Static detail, no mechanism or installation data";

Poly offset(const Poly& p,double d){
    double area=0.;std::size_t n=p.size();
    for(std::size_t i=0;i<n;i++)area+=cross(p[i],p[(i+1)%n]);
    Poly q;
    for(std::size_t i=0;i<n;i++){
        auto u=normalize(p[i]-p[(i+n-1)%n]),v=normalize(p[(i+1)%n]-p[i]);
        auto t=normalize(u+v);
        q.push_back(p[i]+(area>0.?d:-d)*P{t.y,-t.x}/dot(t,u));
    }
    return q;
}
Solid slab(const Poly& p,double a,double b,double fillet){
    return roundedPlate(p,-b,-a,fillet).Rotate(90.);
}
// Independent inner and outer reveals. Positive profile offset goes
// towards the surrounding skin, measured in the side plane.
Solid lip(const Poly& p,const Poly& profile){
    Bands loops;
    for(auto v:profile){
        auto& path=loops.emplace_back();
        for(auto a:offset(p,v.x))path.emplace_back(a.x,v.y,a.y);
    }
    return loftRings(loops,false);
}
Solid dish(const Poly& p,double a,double b,double radius,double t){
    Bands loops;
    for(auto uv:Poly{{-radius,b},{-.47*radius,b-.12*radius},{-.12*radius,b-.47*radius},
                      {0.,b-radius},{0.,a+1.},{-.4,a},{-t+.45,a},{-t,a+.7},{-t,b-radius},
                      {-(radius+t)*.5,b-t-.42},{-radius,b-t}}){
        auto& loop=loops.emplace_back();
        for(auto c:offset(p,uv.x))loop.emplace_back(c.x,uv.y,c.y);
    }
    return loftRings(loops);
}
Poly move(Poly p,P centre){
    for(auto& v:p)v+=centre;
    return p;
}

P releaseCentre(bool rear){return rear?P{2800.,950.}:P{1860.,950.};}
void formPoint(V& v,bool aft){
    double center=aft?2895.:1900.;
    // Return the front arm pad towards the backing as the doorway
    // narrows by the B post. Preserve the switch recess.
    if(!aft)v.y+=.26*std::max(667.-v.y,0.)*ease((v.x-1995.)/195.);
    v.y+=3.2*sqr((v.x-center)/450.)+2.4*sqr((v.z-704.)/320.)-2.5;
}
struct Card {
    Model& model;
    bool rear;
    std::string title;
    // Origin of the armrest and origin of the release cup.
    P arm,handle;
    double length;
    Card(Model& m,bool aft):model(m),rear(aft),title(aft?"Rear door ":"Front door "),
        arm(aft?P{2649.,737.}:P{1672.,730.}),handle(releaseCentre(aft)),
        length(aft?422.:580.){}

    // Short freeform panels share a gentle longitudinal bow. The relief
    // behind the trim stays in a separate plane near the inner pressing.
    Solid form(Solid s,double step=0.)const{
        if(step>0.)s=s.RefineToLength(step);
        return s.Warp([aft=rear](V& v){formPoint(v,aft);});
    }
    void both(const std::string& name,Mat mat,Solid shape,double step=0.,const char* note=visual)const{
        model.both("Door trim",title+name,mat,form(shape,step),Print::Skip,note);
    }
    void one(bool left,const std::string& name,Mat mat,Solid shape,double step=0.)const{
        auto s=form(shape,step);
        model.add("Door trim",title+name+(left?" L":" R"),mat,left?mirror(s):s,Print::Skip,keys);
    }
    Poly outline()const{
        return closedSpline(rear?Poly{{2516,495},{2518,430},{2534,399},{2578,390},{2810,390},
           {2920,394},{2976,416},{3024,466},{3083,519},{3146,618},{3250,742},{3313,835},{3320,904},
           {3322,1012},{3317,1041},{3252,1045},{3116,1048},{2914,1041},{2726,1035},
           {2616,1001},{2576,978},{2554,961},{2532,853},{2522,682}}:
           Poly{{1439,621},{1439,496},{1448,428},{1476,397},{1515,386},{1692,384},{1946,382},
           {2164,386},{2234,395},{2282,421},{2307,488},{2329,698},{2359,871},{2364,1002},
           {2340,1024},{2292,1029},{2168,1028},{1970,1020},{1785,1012},
           {1640,1007},{1580,982},{1502,957},{1464,935},{1448,846}},5);
    }
    Poly mouth()const{
        return closedSpline(rear?Poly{{2668,648},{2714,603},{2790,527},{2820,512},{2904,511},
            {2934,531},{3016,615},{3049,651},{3036,660},{2934,662},{2804,663},{2693,661}}:
            Poly{{1470,590},{1477,536},{1502,516},{1543,489},{1585,481},{1755,485},
            {1894,504},{2045,544},{2152,580},{2202,609},{2228,705},{2206,731},
            {1864,726},{1698,724},{1652,730},{1610,744},{1591,715},{1526,646},{1488,615}},6);
    }
    Poly woofer()const{
        return closedSpline(Poly{{2545,484},{2541,531},{2549,565},{2573,576},{2643,577},
            {2678,568},{2740,510},{2735,492},{2699,450},{2668,429},{2637,425},
            {2580,426},{2558,446}},5);
    }
    Poly tweeter()const{
        return roundCorners({{2635.,921.},{2728.,922.},{2714.,970.},{2639.,969.}},18.,8);
    }
    Poly upper()const{
        return rear?closedSpline(Poly{{2691,778},{2693,883},{2721,898},{2819,901},
            {2864,912},{2884,954},{2903,983},{2993,986},{3145,988},{3184,973},
            {3186,935},{3121,839},{3062,767},{2967,751},{2742,749}},6):
            closedSpline(Poly{{1797,793},{1787,867},{1815,890},{1905,894},{1944,902},
            {1964,930},{1989,982},{2034,988},{2238,995},{2295,987},{2298,941},
            {2257,772},{2223,753},{1942,750},{1809,753}},6);
    }
    Poly pullWell()const{
        auto p=rect(-61.,-30.,61.,30.,25.,13);
        for(auto& q:p){q.x-=.33*q.y;q.y+=.033*q.x;}
        return move(p,handle);
    }
    // The lower skirt rolls into the storage opening. Its lower lip
    // stands farther inboard than the cavity above it.
    double crown(double x,double z)const{
        if(rear)return -16.*ease((x-2690.)/123.)*ease((3020.-x)/99.)*
                ease((z-401.)/112.)*ease((628.-z)/85.);
        double sill=482.+122.*sqr((x-1600.)/600.);
        return -22.*ease((x-1456.)/146.)*ease((2252.-x)/145.)*
                ease((z-390.)/110.)*ease((std::min(645.,sill+100.)-z)/50.);
    }
    void body()const;
    void sill()const;
    void pocket()const;
    void sound()const;
    void release()const;
    void releaseLight()const;
    void grab()const;
    double switchStart()const{return rear?175.:231.;}
    double switchEnd()const{return rear?295.:386.;}
    double gripX(double x)const{return rear?x*.78:x;}
    void switches(bool left)const;
    void backing()const;
};

void Card::body()const{
    // Behind the returns the shell stays open. The upper insert, release
    // cup, speaker fields and map well each have real apertures.
    auto p=outline();
    auto base=slab(p,675.,724.,13.)-slab(offset(p,-4.6),679.6,750.,8.4);
    auto cut=[&](const Poly& q){base-=sectionPrism(q,649.,708.);};
    cut(mouth());
    cut(upper());
    cut(pullWell());
    if(rear){
        cut(woofer());cut(tweeter());
    }else{
        cut(ellipse({1736,808},{48.,48.},64));
    }
    // A separate ground-light lens occupies a real cut in the lower
    // return of the front moulding.
    if(!rear){
        auto lens=rect(1910.,693.,1952.,713.,3.,5);
        base-=prism(lens,364.,43.);
        both("ground light",Lamp,roundedPlate(offset(lens,-.65),382.7,391.,1.6));
        both("ground light hood",Seal,roundedPlate(offset(lens,2.),391.8,396.,1.6),0.,inner);
    }
    auto formed=base.RefineToLength(18.15).Warp([&](V& v){
        v.y+=crown(v.x,v.z)*ease((693.-v.y)/12.);
    });
    both("trim card",Sill,formed);
    // Seat the elbow panel behind an actual opening. Its padded centre
    // is set farther outboard than the peripheral trim.
    auto rim=lip(upper(),{{-5.,684.},{-5.,679.},{-4.,676.},{-.7,673.5},{1.,672.8},
         {2.6,673.},{3.8,674.},{3.8,674.15},{-.8,674.15},{-.8,684.}});
    both("insert welt",Seal,rim,32.);
    auto inset=slab(offset(upper(),1.),685.,693.,3.);
    both("upper pad",Cabin,inset,28.);

    // Shallow rib grid on the hidden face, cropped by the actual pad.
    // Broad lands carry the relief without assigning hole centres.
    double end=rear?3180.:2287.,start=rear?2704.:1740.;
    double h=rear?742.:745.;
    auto field=offset(upper(),-7.);
    auto lattice=sectionPrism(field,694.,707.)-sectionPrism(offset(upper(),-10.),691.,710.);
    Solid ribs;
    for(double x=start+32.;x<end;x+=rear?82.:84.)
        ribs+=sectionPrism(rect(x-1.4,h,x+1.4,h+280.,.9,4),695.,706.);
    for(double z=h+61.;z<h+250.;z+=65.)
        ribs+=sectionPrism(rect(start-40.,z-1.4,end+30.,z+1.4,.9,4),695.,706.);
    lattice+=ribs^sectionPrism(offset(upper(),-8.),692.,710.);
    // Shorten ribs behind the reduction case and its motor, retaining
    // the web on the pad side. This relief is specific to the trial lift.
    auto relief=rear?rect(2796.,688.,2962.,773.,9.,5):rect(1756.,656.,1927.,739.,10.,5);
    lattice-=sectionPrism(relief,698.65,711.);
    both("inlay web",Seal,lattice,27.,inner);
}

// The top of the waist rises behind the rear glass. The return runs
// across the top of the base skin to the glass side of the card.
void Card::sill()const{
    double a=rear?2573.:1460.,b=rear?3332.:2366.;
    // The outer belt, A post triangle and glass path belong to the door.
    // Reduce the reach of the seal where the raised ledge meets the taper
    // of the pane. The last section turns down to clear each post.
    auto liftAt=[&](double x){
        return rear ? 55.-15.*ease((2689.-x)/116.)-29.*ease((x-3042.)/270.) :
                      70.-54.*ease((1655.-x)/197.);
    };
    auto beltZ=[&](double x){
        double t=rear?(x-2562.)/760.:(x-1478.)/876.;
        return liftAt(x)+(rear?1005.+20.*t+16.*sqr(t)+9.*ease((t-.74)/.26):952.+34.*t);
    };
    auto contour=roundCorners({{661.,-6.},{661.,-62.},{673.3,-62.},{673.3,-6.},
        {720.7,-6.},{720.7,0.},{664.,0.}},2.45,5);
    Bands spans;
    for(int i=-3;i<=53;i++){
        double t=clamp(i/50.),x=mix(a+2.,b-2.,t);
        double turn=(i<0?i:i>50?i-50:0)*pi/6.;
        x+=2.*std::sin(turn);
        double z=beltZ(x);
        auto& path=spans.emplace_back();
        double end=ease((.07-std::min(t,1.-t))/.07);
        auto profile=offset(contour,-1.7*(1.-std::cos(turn)));
        for(auto v:profile){
            double h=(z-(rear?993.+8.*t:981.+22.*t+liftAt(x)-70.))/62.;
            double nose=1.-ease((v.x-661.)/20.);
            path.emplace_back(x,v.x-(rear?2.:.2)+end*(.25+3.6*nose)-.1*liftAt(x)*(1.-nose),z+v.y*h-end*4.);
        }
    }
    both("window ledge",Sill,loftRings(spans));

    // A separate inner waist strip turns over the high point of the
    // pressing. Stop short of the swept pane and the vertical glass run.
    spans.clear();
    // Turn down the inner belt seal at the guide. Narrow the wiping
    // section and deepen its inboard leg where the card falls away.
    for(int i=rear?-8:0;i<=(rear?42:50);i++){
        double t=clamp(i/42.);
        double station=(rear?-i:i-42)/8.;
        double fold=ease(station);
        double x=mix(a+(rear?33.:107.),b-20.,t)+(rear?-50.:72.)*clamp(station);
        double z=beltZ(x);
        double retreat=.105*liftAt(x);
        double reach=rear?772.-21.*t-4.*sqr(t)-.16*liftAt(x):738.7+22.5*t;
        double lift=rear?8.*ease((t-.84)/.16):0.;
        if(!rear)reach-=1.8*ease((.28-t)/.28);
        double turn=ease(station*2.);
        double tuck=10.*fold;
        reach-=21.*fold;
        // The web leans outboard to follow the high point of the inner
        // pressing. Keep its foot inboard of the front lock return.
        double bottom=rear?993.:984.+15.*ease((x-2390.)/28.);
        double heel=mix(-18.,bottom-z,turn);
        double toe=mix(727.,772.2+retreat-tuck,turn);
        auto q=roundCorners({{toe,heel},{toe+5.,heel+turn*1.5},{732.,4.},
            {732.5,8.+lift},{reach-3.,10.+lift},{reach,14.+lift},
            {reach-.7,16.+lift},{reach-4.5,14.+lift},{729.,12.+lift},
            {716.,4.},{716.,1.3},{726.,1.3}},1.,4);
        auto& right=spans.emplace_back();
        for(auto c:q)right.emplace_back(x,c.x-retreat+tuck,c.y+z);
    }
    model.both("Door trim",title+"waist return",Seal,loftRings(spans),Print::Skip,inner);
}
void Card::pocket()const{
    // Behind the opening the lower well continues toward the sill. The
    // cavity opens upward into the finger recess. A separate lip turns
    // into the sheet and the outer bin has an independent floor.
    auto bowl=closedSpline(rear?Poly{{2650,657},{2724,578},{2774,479},{2816,450},
         {2903,452},{2936,468},{2986,546},{3076,643},{3065,684},{2708,683}}:
         Poly{{1461,621},{1463,503},{1520,427},{1648,413},{1964,422},{2136,476},
              {2228,558},{2254,710},{2234,744},{1908,743},{1706,741},{1631,763},{1584,749},{1502,662}},6);
    if(rear)both("pocket liner",Seal,dish(bowl,680.5,723.,7.2,4.8),32.);
    else{
        // The back rolls toward the grip to clear the regulator. Keep
        // parallel lands either side of the slope so the rim and the
        // outer wall retain their section behind the seat-memory keys.
        auto back=slab(bowl,680.5,723.,6.2)-slab(offset(bowl,-4.8),660.,718.2,3.1);
        back=back.RefineToLength(23.).Warp([](V& v){
            double t=ease((v.z-617.)/45.)*ease((v.x-1564.)/132.);
            v.y-=26.8*t*clamp((v.y-680.8)/36.7);
        });
        both("pocket liner",Seal,back);
    }
    if(rear){
        auto ledge=roundCorners({{2720,638},{2758,618},{2839,607},{2958,609},
            {3025,636},{3035,662},{2708,664}},14.,6);
        auto brow=slab(ledge,703.,717.2,2.1)-slab(offset(ledge,-3.),706.,731.,1.);
        both("pocket brow",Sill,brow,18.);
    }
    auto rim=lip(mouth(),{{-1.4,675.1},{-3.,675.1},{-4.6,675.9},{-5.,677.},
        {-4.6,678.5},{-3.4,679.45},{-1.3,679.45}});
    both("map pocket",Sill,rim.RefineToLength(20.).Warp([&](V& v){
        v.y+=crown(v.x,v.z)*ease((679.45-v.y)/2.6);
    }));
}

// Possible PD03 opener lights. The Sweden Parts interior lighting drawing,
// items 7 and 8, lists left and right bodies for both rows. Interim SJ
// 1001860P pp. 135-136 distinguishes rear functions 10/243 and 10/244.
// Neither establishes installed equipment, a mount or dimensions. One
// unlit solid per rear door. No separate connector, screw or panel piercing.
Bands lightSections(P handle){
    // The top of pullWell rises .033 per mm aft. The inside of the cup is
    // inset 5.4 + 3.1 normal to that line. Leave .02 vertical relief at the
    // broad shoe so that independent float exports keep distinct surfaces.
    constexpr double rise=.033;
    const double roof=handle.y+30.-(5.4+3.1)*std::hypot(1.,rise);
    // Stay at the leading end of the ceiling, behind the thickened
    // nose of the pull. Turn towards the front as the neck recedes.
    const double face=handle.x-33.4,heel=face-8.6;
    Bands rows;
    // Rounded sections turn from the cabin-facing diffuser to a short heel
    // against the back of the bowl. The terminal plane is below the fillet.
    auto section=[&](double x,double y,double z,double width,double depth,double r,double turn=0.){
        auto& row=rows.emplace_back();
        for(auto p:rect(-width*.5,-depth*.5,width*.5,depth*.5,r,6)){
            double u=x+p.x;
            row.emplace_back(u,y+p.y*std::sin(turn),
                roof+rise*(u-handle.x)+z+p.y*std::cos(turn));
        }
    };
    // Light window, reveal, then a rolled shoulder bearing on the ceiling.
    section(face,665.1,-2.8,12.4,2.4,.85);
    section(face,665.3,-2.8,12.9,2.9,1.1);
    section(face,666.0,-2.8,13.3,3.3,1.3);
    section(face,666.0,-2.6,15.4,4.0,1.4);
    section(face,666.3,-2.6,16.2,4.8,1.8);
    section(face,666.9,-2.6,16.56,5.16,1.98);
    section(face,671.0,-2.6,16.56,5.16,1.98);
    section(face-.15,672.5,-2.55,16.2,5.06,1.9);
    section(face-.85,674.0,-2.5,14.4,4.90,1.75);
    section(face-2.8,676.0,-2.5,11.4,4.7,1.6);
    section(heel+1.85,679.5,-2.5,8.6,4.5,1.5);
    section(heel+.2,683.0,-2.5,7.6,4.4,1.4);
    // Keep the outer bend inside the cup's three-segment radius return.
    // Its straight back lies at 696 - 3.1 before the card is bowed.
    for(int i=0;i<=12;++i){
        double a=i*pi/24.;
        section(heel,685.82+4.70*std::sin(a),-7.20+4.70*std::cos(a),
                7.6,4.4,1.4,a);
    }
    section(heel,690.52,-9.6,7.6,4.4,1.4,pi*.5);
    section(heel,690.52,-11.0,7.6,4.4,1.4,pi*.5);
    section(heel,690.52,-11.7,7.,3.8,1.1,pi*.5);
    section(heel,690.52,-12.0,5.6,2.4,.7,pi*.5);
    return rows;
}
void Card::releaseLight()const{
    auto first=model.parts.size();
    both("release light",NeutralPlastic,loftRings(lightSections(handle)),0.,
         "Possible PD03 rear opener lamp. Estimated cup seat, no verified fit, retention or wiring");
    // After form(), the bright window ends below |Y| 664.8 and the
    // dark reveal starts beyond 665.3. Keep a single selectable mesh.
    for(auto i=first;i<model.parts.size();++i)
        model.parts[i].tone=[](V p,V)->uint8_t{
            return opener::window(p.y)?255:10;
        };
}

// The pull is a tapered loop. Its forward wall sweeps back from the
// bright rim into a separately formed recess. The black reveal continues
// behind the upper lip of the carrier.
void Card::release()const{
    Poly band=rear?roundCorners({{2556,905},{2671,903},{2825,905},{2861,917},
            {2885,987},{2630,984},{2560,979}},16.,6):
        roundCorners({{1466,876},{1692,889},{1900,899},{1940,906},{1957,920},
            {1983,989},{1815,983},{1707,982},{1640,978},{1556,948},{1468,922}},10.,6);
    auto p=pullWell();
    auto mask=slab(band,651.,666.,4.)-sectionPrism(p,615.,710.);
    if(rear)mask-=sectionPrism(tweeter(),645.,682.);
    both("release surround",Sill,mask,30.);
    both("release bezel",Black,lip(p,{{-.8,674.},{-.8,650.6},{1.,649.3},{3.,649.},
         {4.4,648.4},{3.8,647.},{1.,646.},{-2.,646.2},{-4.,648.},{-4.5,652.},
         {-4.5,671.},{-3.,674.}}));
    Bands loop;
    for(auto row:Loop{{-5.4,661.,0.},{-5.4,646.,.05},{-5.7,640.,.1},{-6.5,636.,.15},
                      {-7.9,634.8,.19},{-9.3,635.,.68},{-10.8,636.,.97},{-11.8,638.,1.},
                      {-12.2,648.,1.},{-12.5,657.,.96},{-10.,661.,.88}}){
        auto& ring=loop.emplace_back();
        for(auto c:offset(p,row.x)){
            double lead=clamp(.5-(c.x-handle.x)/100.);
            double dx=row.z*(21.*lead-.4);
            double y=row.y-4.*lead*ease((662.-row.y)/14.);
            ring.emplace_back(c.x+dx,y,c.y);
        }
    }
    both("release lever",Alloy,loftRings(loop,false));
    both("release cup",Chrome,dish(offset(p,-5.4),662.,696.,7.8,3.1));
    // Keep the upper seam deep enough for a visible mounting return.
    auto seat=slab(offset(band,-2.),667.,673.9,1.6)-sectionPrism(offset(p,1.),640.,700.);
    if(rear)seat-=sectionPrism(offset(tweeter(),.8),640.,700.);
    else seat-=sectionPrism(offset(upper(),5.1),640.,700.);
    both("release backing",Seal,seat,24.,inner);
    if(!rear){
        // A diagonal step leads from the fore pocket wall up to the latch.
        auto face=roundCorners({{1466,624},{1474,617},{1570,697},{1618,785},
                {1622,880},{1467,874}},10.,7);
        both("forward bolster",Sill,slab(face,651.,673.8,2.9),23.);
    }
}

// The rear card carries a small perforated field beside the pull and a
// much larger opening low at the leading corner. Keep the front pocket
// full length. Its midrange sits behind the cloth on the grab instead.
Solid grille(Poly p,P origin,double face,double pitch){
    manifold::Polygons paths;
    double area=0.;
    for(std::size_t i=0;i<p.size();++i)area+=cross(p[i],p[(i+1)%p.size()]);
    if(area<0.)std::reverse(p.begin(),p.end());
    paths.push_back(p);
    for(int i=-30;i<=30;++i)for(int j=-21;j<=21;++j){
        P c=origin+pitch*P{j+((i%2)?0.5:0.),i*.51};
        bool ok=true;
        for(std::size_t k=0;k<p.size();k++){
            auto d=p[(k+1)%p.size()]-p[k];
            if(cross(d,c-p[k])<length(d)*.78*pitch){ok=false;break;}
        }
        if(!ok)continue;
        // Stagger the pierced diamonds. Different diagonal lengths
        // keep web edges clear of the next row after the card bows.
        Poly hole{c+P{.38*pitch,0.},c-P{0.,.365*pitch},c-P{.38*pitch,0.},c+P{0.,.365*pitch}};
        paths.push_back(std::move(hole));
    }
    return Solid::Extrude(paths,2.3).Translate({0,0,-face-2.3}).Rotate(90.);
}
void Card::sound()const{
    if(!rear){
        // Only a short seat and a tapered blind back show through on
        // removal. The cabin face is covered by the textile trim.
        auto seat=ellipse({1736.,808.},{46.7,46.7},56);
        both("midrange veil",Cabin,slab(ellipse({1736.,808.},{33.7,33.7},56),667.4,669.1,.65));
        both("midrange surround",Seal,lip(seat,{{0.,670.},{0.,696.},{-7.,696.},{-9.,677.},{-6.,670.}}));
        both("midrange back",WheelWell,revolved({{0.,723.},{26.,723.},{31.,718.},{32.,710.},{50.,706.},
             {52.,702.},{51.,700.},{45.,697.},{42.,695.},{34.,693.},{10.,693.},{0.,691.}},56)
             .Scale({.87,1.,.87}).Translate({1736.,0.,808.}),0.,inner);
        return;
    }
    auto bank=[&](Poly aperture,P c,double face,std::string name,double pitch){
        auto rim=lip(aperture,{{-.7,face+8.},{-.7,face+3.},{-1.3,face+1.},{-2.6,face},
            {-4.2,face+.3},{-5.2,face+1.8},{-5.2,face+8.}});
        both(name+" surround",Seal,rim);
        both(name+" grille",Graphite,grille(offset(aperture,-6.),c,face+2.,pitch));
        both(name+" liner",WheelWell,dish(offset(aperture,-1.),face+8.9,face+26.,6.,3.1),0.,inner);
    };
    bank(tweeter(),{2674.,946.},649.8,"upper speaker",3.9);
    bank(woofer(),{2631.,500.},672.2,"lower speaker",6.25);
}

// The contrasting inlay turns up toward the latch at its forward end.
// A separate padded grip nests in the cut edge. Behind its raised leg
// the space across the card is open, between two hollow shoulders.
void Card::grab()const{
    double L=length;
    auto height=[&](double z){return z+(rear?12.*ease((z-110.)/52.)-9.*ease((z-81.)/26.):0.);};
    auto outline=[&](Poly pts){
        for(auto& p:pts){
            if(p.x<270.){
                double flare=rear?39.*ease((p.y-83.)/66.)*ease((120.-p.x)/72.):42.*ease((80.-p.x)/80.)*ease((146.-p.y)/65.);
                p.x=gripX(p.x)-(rear?50.:30.)*ease((113.-p.x)/90.)-flare;
            }
            p.y=height(p.y);
            p+=arm;
        }
        return closedSpline(pts,6);
    };
    auto coat=outline({{0,78},{22,110},{39,139},{39,161},{59,162},{156,162},
          {187,155},{231,90},{251,71},{L-42.,76},{L+3.,76},{L,16},{L-20.,14},
          {247,6},{97,4},{61,4},{37,19},{-5,62}});
    auto ridge=outline({{115,112},{103,147},{139,149},{166,148},{179,139},
          {202,95},{216,80},{233,75},{L-39.,80},{L+3.,79},{L+1.,42},{L-45.,41},
          {246,36},{181,36},{157,51},{143,81}});
    // The cloth does not end on a vertical cut plane. Its nose sweeps
    // outward while the return narrows towards the edge of the pocket.
    auto nose=[&](Solid s){
        return s.RefineToLength(rear?12.:17.).Warp([&](V& v){
            double d=(rear?39.:36.)*ease((arm.x+gripX(87.)-v.x)/(rear?110.:107.));
            v.y+=d*clamp((666.-v.y)/66.);
        });
    };
    auto fabric=slab(coat,600.,612.5,5.7)-sectionPrism(offset(ridge,1.1),584.,619.);
    both("textile insert",Fabric,nose(fabric));
    P pin=arm+P{gripX(153.),height(107.)};
    auto soft=slab(ridge,596.5,613.,4.1)-cylinderY(8.85,589.,601.,pin.x,pin.y,40);
    both("armrest pad",Sill,soft,rear?25.:13.);
    both("grab button",Chrome,revolved({{0.,595.7},{6.,595.7},{7.3,596.},{8.1,597.},
        {8.1,600.4},{0.,600.4}},40).Translate({pin.x,0.,pin.y}));

    // End cheeks and returns. The front presswork has a concealed
    // acoustic opening behind continuous cloth. There is no low front
    // woofer grille. The shorter rear grab sits above the map pocket.
    double start=switchStart();
    auto wing=outline({{9,73},{31,119},{46,158},{108,158},{157,160},
        {181,148},{173,124},{127,125},{112,111},{112,82},
        {109,45},{120,28},{153,23},{192,24},{207,30},{222,56},{232,60},
        {L-28.,61},{L-4.,60},{L-5.,19},{L-40.,18},{239,11},
        {117,10},{67,10},{50,21}});
    auto lower=slab(wing,614.1,666.,3.1)-slab(offset(wing,-3.4),619.,688.,1.1);
    if(!rear){
        lower-=cylinderY(35.,600.,678.,arm.x+64.,arm.y+78.,48);
        // The textile continues around the forward cheek of the handle.
        auto p=closedSpline(Poly{{1622,739},{1631,688},{1654,672},{1684,671},{1726,701},
                     {1730,775},{1682,798},{1655,791},{1632,766}},6);
        auto returnLip=slab(move(p,{54.,84.}),666.9,669.,.86)-cylinderY(35.,653.,693.,1736.,808.,56);
        both("grab underlay",Sill,returnLip,20.,inner);
    }
    both("armrest carrier",Seal,nose(lower));
    auto foot=roundCorners({{arm.x+start-9.,arm.y+27.},{arm.x+L-9.,arm.y+28.},
        {arm.x+L-9.,arm.y+60.},{arm.x+start+2.,arm.y+59.}},9.,5);
    both("armrest return",Sill,slab(foot,666.9,672.,1.8),30.,inner);
    // Support the fore end at the shoulder. The bridge turns out to
    // the liner before the hand recess begins.
    auto bridge=roundCorners({{gripX(42.),133.},{gripX(107.),133.},
         {gripX(108.),151.},{gripX(51.),156.}},5.,5);
    for(auto& p:bridge)p.y=height(p.y);
    both("grab heel",Seal,slab(move(bridge,arm),rear?666.9:669.95,672.2,1.),16.,inner);

    auto cushion=rect(arm.x+switchEnd()+.85,615.,arm.x+L-5.,666.,8.,9);
    auto elbow=roundedPlate(cushion,arm.y+62.,arm.y+79.,7.7).RefineToLength(16.)
        .Warp([&](V& v){
            v.z+=10.*ease((v.x-arm.x-switchEnd())/86.)*ease((v.z-arm.y-62.)/16.);
        });
    both("elbow cushion",Sill,elbow,23.);
    // A shallow seam runs around the inside of the pull and follows
    // the top edge of the armrest. It ends at the turn into the elbow.
    Poly line=openSpline(Poly{{gripX(168.),137.},{gripX(182.),112.},{gripX(193.),88.},
        {gripX(211.),72.},{gripX(226.),68.},{L-24.,71.}},12);
    Loop seam;
    for(auto v:line)seam.emplace_back(arm.x+v.x,595.43,arm.y+height(v.y));
    both("grip seam",Fabric,tube(seam,.61,8),rear?0.:8.);

    // Storage-compartment light, kept as a lens without illumination.
    auto lens=rect(arm.x+269.,632.,arm.x+305.,645.,3.,5);
    auto s=roundedPlate(lens,0.,3.2,1.4);
    s=s.Warp([&](V& v){v.z+=arm.y+(rear?9.7:7.7)+.019*(v.x-arm.x-269.);});
    both("pocket light",Lamp,s);
}

// Each key has a physical opening through the cap. The light backing
// seen in the small channels is an unlit insert. Keep the drawing open
// so no key generates detached islands when the channels are cut.
enum class Mark{Window,Lock,Unlock,Rear,Left,Right,Memory,One,Two};
Solid legend(Mark mark,P center,bool left,bool relief=false){
    Poly line;
    switch(mark){
    case Mark::Window:
        line={{-4.,-2.2},{-4.,.5},{-.5,2.8},{4.,2.8},{4.,-2.2},{-2.75,-2.2}};break;
    case Mark::Lock:case Mark::Unlock:
        line={{-.95,.2},{-3.5,.2},{-3.5,-4.},{3.5,-4.},{3.5,.2},{2.2,.2},
              {2.2,2.3},{1.45,3.45},{0.,4.},{-1.45,3.45},{-2.2,2.35}};
        if(mark==Mark::Lock)line.push_back({-2.2,1.05});
        else for(std::size_t i=6;i<line.size();++i)line[i].x+=1.8;
        break;
    case Mark::Rear:
        line={{-4.,-2.3},{-4.,1.},{-.8,3.},{4.,3.},{4.,-2.3},{1.,-2.3},{-2.1,.8}};break;
    case Mark::Left:line={{-1.65,3.},{-1.65,-3.},{2.3,-3.}};break;
    case Mark::Right:line={{-2.,-3.},{-2.,3.},{1.,3.},{2.3,2.},{2.3,1.},{1.1,0.},{.26,-.1},{2.6,-3.}};break;
    case Mark::Memory:line={{-3.,-3.3},{-3.,3.},{0.,-.55},{3.,3.},{3.,-3.3}};break;
    case Mark::One:line={{-1.5,1.8},{0.,3.1},{0.,-3.1}};break;
    case Mark::Two:line={{-2.,1.7},{-1.,3.1},{1.,3.1},{2.,2.1},{2.,.7},{-2.,-3.1},{2.1,-3.1}};break;
    }
    for(auto& p:line){
        if(left)p.x=-p.x;
        p+=center;
    }
    if(relief){
        line.front()+=.16*normalize(line[1]-line.front());
        line.back()+=.16*normalize(line[line.size()-2]-line.back());
    }
    return relief?prism(stroke(line,.61),.39,.99):prism(stroke(line,.92),-6.,12.);
}

void Card::switches(bool left)const{
    bool driver=left&&!rear;
    double a=arm.x+switchStart(),b=arm.x+switchEnd(),z=arm.y+76.;
    auto plate=rect(a,615.,b,666.,8.,9);
    auto surround=roundedPlate(plate,-13.,0.,2.);
    // Every finger well has its own return down to the recessed tray.
    auto insert=[&](const std::string& name,Mat mat,Solid s){
        one(left,name,mat,s.Translate({0,0,z}));
    };
    auto socket=[&](Poly p){
        surround-=prism(p,-16.,25.);
    };
    auto key=[&](std::string name,Mark mark,P pos,double w,double h,double rise=0.){
        auto p=rect(pos.x-w*.5,pos.y-h*.5,pos.x+w*.5,pos.y+h*.5,2.,5);
        auto map=[&](Solid s){
            return s.Warp([&](V& v){
                double t=(v.x-pos.x)/w;
                v.z+=.55-rise*t;
            });
        };
        auto markShape=[&](bool relief){
            auto s=legend(mark,pos,left,relief);
            if(mark==Mark::Rear)s+=legend(Mark::Window,pos+P{0.,10.5},left,relief);
            return s;
        };
        auto cap=roundedPlate(p,-3.2,1.45,1.16)-prism(offset(p,-1.28),-5.,6.);
        insert(name,Black,map(cap-markShape(false)));
        insert(name+" inlay",Alloy,map(roundedPlate(offset(p,-1.65),-4.5,.72,.32)+markShape(true)));
        auto stem=rect(pos.x-w*.31,pos.y-h*.32,pos.x+w*.31,pos.y+h*.32,2.,5);
        auto support=roundedPlate(stem,-11.95,-5.05,.45);
        insert(name+" foot",Seal,support.Warp([&](V& v){
            v.z+=ease((v.z+12.)/7.)*(.55-rise*(v.x-pos.x)/w);
        }));
    };
    double first=a+(driver?14.:32.);
    if(rear){
        socket(rect(first-11.,630.,first+11.,651.,3.5,6));
        key("lock key",Mark::Lock,{first,640.5},19.,18.);
    }else{
        socket(rect(first-10.,618.,first+10.,663.,4.,6));
        key("lock key",Mark::Lock,{first,651.5},17.,20.6);
        key("unlock key",Mark::Unlock,{first,629.5},17.,20.6);
    }
    if(driver){
        double c=a+37.;
        for(int side:{-1,1}){
            double y=640.5+side*15.3;
            socket(rect(c-9.,y-6.7,c+9.,y+6.7,2.6,5));
            key(side>0?"mirror left key":"mirror right key",side>0?Mark::Left:Mark::Right,
                {c,y},16.,11.6);
        }
        socket(ellipse({c,640.5},{7.4,7.4},48));
        auto stick=revolved({{0.,-11.9},{5.2,-11.9},{5.2,-4.},{6.7,-1.},{6.6,1.},
                            {4.2,3.},{4.2,6.},{5.8,7.},{6.,9.},{5.,10.},{0.,10.}},48);
        insert("mirror joystick",Black,stick.Rotate(90.).Translate({c,640.5,0.}));
        insert("mirror switch collar",Chrome,
           revolved({{6.55,1.55},{7.8,.6},{8.8,.6},{8.75,1.5},{7.7,2.35},{6.4,2.35}},40)
            .Rotate(90.).Translate({c,640.5,0.}));
        socket(rect(b-25.,618.36,b-5.,662.69,4.,5));
        key("window inhibit",Mark::Rear,{b-15.,640.5},17.2,42.);
    }
    int windows=driver?4:1;
    for(int i=0;i<windows;++i){
        double cx=driver?1976.+40.*(i/2):a+(rear?86.:76.);
        double y=driver?(i%2?629.8:651.2):640.5;
        double width=driver?20.1:24.;
        // Short rocker and separate finger ramp. At a 40 mm pitch the
        // original 51 mm recesses would have merged into a common opening.
        double cut=driver?23.25:36.,end=driver?13.:15.;
        double lever=driver?22.6:27.;
        socket(rect(cx-cut,y-width*.5,cx+end,y+width*.5,3.4,6));
        auto label="window switch "+std::to_string(i+1);
        double lead=cx-cut+1.,stop=cx-.5*lever-1.;
        auto slope=roundCorners({{lead,-11.95},{lead,-.9},{lead+2.5,-1.},{stop-3.,-10.},
                                 {stop,-10.},{stop,-11.95}},.72,4);
        insert(label+" recess",Sill,sectionPrism(slope,y-width*.5+1.65,y+width*.5-1.65));
        key(label,Mark::Window,{cx,y},lever,width-1.6,3.);
    }
    one(left,"switch surround",Seal,surround.Translate({0.,0.,z}),22.5);
    auto inclined=[](Solid part){return part.Rotate(55.,0.,0.).Translate({1910.,703.,593.});};
    if(!rear){
        // The tilted shelf carries the memory switch on the left. The
        // right-hand moulding is unbroken at this position.
        auto ledge=slab(closedSpline(Poly{{1823,573},{1820,531},{1858,505},{2055,514},
            {2159,552},{2196,590},{2192,606},{2011,614},{1970,619},{1844,618}},5),690.5,713.7,6.);
        auto outside=roundedPlate(rect(-48.9,-12.9,48.9,12.9,8.9,7),-14.,32.,.75);
        if(left)ledge-=inclined(outside);
        auto cavity=slab(rect(1861.,563.,2065.,602.,13.,6),696.,733.,3.);
        one(left,"pocket plinth",Seal,ledge-cavity,21.);
    }
    if(!driver)return;

    // M / 1 / 2 sit low, in the aft incline of the driver pocket.
    auto pad=rect(-48.,-12.,48.,12.,8.,7);
    auto recess=rect(-43.,-9.,43.,9.,6.,7);
    auto memo=[&](const std::string& name,Mat mat,Solid shape){
        one(true,"memory "+name,mat,inclined(shape));
    };
    memo("surround",Sill,roundedPlate(pad,-8.9,0.,2.2)-prism(recess,-6.2,12.));
    for(int j=0;j<3;j++){
        double x=(j-1)*27.7;
        auto keycap=rect(x-13.3,-8.,x+13.3,8.,j==1?2.2:4.,6);
        auto mark=j==0?Mark::Two:j==1?Mark::One:Mark::Memory;
        std::string label=j==0?"2":j==1?"1":"M";
        auto raised=roundedPlate(keycap,-3.,1.5,1.1)-prism(offset(keycap,-1.18),-4.,5.);
        memo(label,Black,raised-legend(mark,{x,0.},true));
        memo(label+" inlay",Alloy,roundedPlate(offset(keycap,-1.56),-3.25,.74,.35)+legend(mark,{x,0.},true,true));
    }
    memo("insert",Chrome,roundedPlate(offset(recess,-.75),-5.6,-3.81,.71));
}

// The shell and the removable inner shield occupy separate planes. Keep
// a return on the shield over the existing aperture land. These generic
// support surfaces indicate the topology, without locating retainers.
void Card::backing()const{
    // Open U sections on the web suggest the reverse-side ledges seen
    // on detached cards. No drilled pattern or clip pitch is implied.
    auto land=[&](std::string name,double x,double z,double w,double a,double b){
        auto shape=roundCorners({{x-w,a},{x-w,b},{x+w,b},{x+w,a},
            {x+w-3.,a},{x+w-3.,b-3.},{x-w+3.,b-3.},{x-w+3.,a}},1.1,4);
        auto tab=prism(shape,z,19.);
        model.both("Door trim",title+name,Seal,tab,Print::Skip,inner);
    };
    if(rear){
        land("forward web return",2758.,796.,17.,705.,730.9);
        land("aft web return",2982.,848.,19.,705.,730.9);
        land("pocket bridge",2854.,538.,31.,722.6,730.75);
    }else{
        land("forward web return",1940.,792.,18.,705.,731.);
        land("aft web return",2108.,854.,19.,706.,731.);
    }
    if(!rear){
        auto blanket=roundCorners({{1487.,528.},{1531.,437.},{1631.,418.},{2160.,435.},
                {2237.,496.},{2253.,624.},{2190.,677.},{2113.,657.},{1627.,658.},
                {1574.,695.},{1500.,648.}},31.,6);
        auto mat=slab(blanket,725.85,730.25,2.);
        mat-=sectionPrism(rect(1834.,569.,1979.,623.,6.,7),715.,740.);
        model.both("Door trim",title+"pocket mat",Fabric,mat,Print::Skip,inner);
    }
}

} // namespace
Bands opener::formedLightSections(){
    auto sections=lightSections(releaseCentre(true));
    for(auto& row:sections)for(auto& p:row)formPoint(p,true);
    return sections;
}
void addDoorCards(Model& model){
    for(bool rear:{false,true}){
        Card d(model,rear);
        d.body();
        d.sill();
        d.pocket();
        d.backing();
        d.switches(false);
        d.switches(true);
        d.grab();
        d.release();
        if(rear)d.releaseLight();
        d.sound();
    }
}
} // namespace p2
