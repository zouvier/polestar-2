#include "p2/surface.hpp"
#include "drive_pump.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace p2 {
namespace {
// External casting study. See the two MY24 donor pairs, Pacific Motors
// 240410 and Gronvolds 623624/623625. No dimensions, mounting, retention
// or connections measured. Coordinates follow the existing axle envelopes.
using Pieces=std::vector<Solid>;
using std::string;
constexpr auto basis="MY24 donor silhouettes. Contours, hardware and registration estimated. No fit or functional data";
constexpr auto proxy="Illustrative package detail. Position, shape and attachment inferred";
constexpr double axle=Car::centerZ;

Solid turned(double x,double z,const Poly& section,int steps=80){
    return revolved(section,steps).Translate({x,0,z});
}
Solid pad(Poly path,double a,double b,double edge=1.2){
    return roundedPlate(std::move(path),a,b,edge,3);
}
Solid deck(double x0,double y0,double x1,double y1,double a,double b,double r,double edge=1.2){
    return pad(rect(x0,y0,x1,y1,r),a,b,edge);
}
// Visible flared washer and hex head only. No shank or fastening dimensions.
Solid head(double r){
    auto washer=revolved({{0,0},{1.19*r,0},{1.28*r,.09*r},{1.28*r,.24*r},
                          {1.16*r,.32*r},{0,.32*r}},24);
    auto hex=revolved({{0,.215*r},{r,.215*r},{r,.93*r},{.89*r,1.05*r},{0,1.05*r}},6);
    return (washer+hex).Rotate(90);
}
Solid post(double r,double low,double high,double x,double y,int segments=32){
    return cylinderY(r,low,high,0,0,segments).Rotate(90).Translate({x,y,0});
}
// An angular span on the curved body. Angles run from aft through the top
// toward the nose. The axial section closes on its own inner return.
Solid sector(double x,double z,const Poly& section,double a,double b){
    Bands rows;
    int n=int(std::ceil((b-a)/3.75));
    for(int i=0;i<=n;i++){
        auto d=polar(1.,deg*mix(a,b,double(i)/n));
        auto& layer=rows.emplace_back();
        for(auto p:section)layer.emplace_back(x+d.x*p.x,p.y,z+d.y*p.x);
    }
    return loftRings(rows);
}
// Cast webs follow stations (axial distance, angle in degrees, crest radius).
// A short crown chamfer lets even the thin vanes pick up a highlight.
Solid web(double x,double z,const Loop& profile,double width,double plunge){
    Bands bands;
    for(auto p:profile){
        P d=polar(1.,p.y*deg),t{-d.y,d.x};
        Loop& row=bands.emplace_back();
        double h=width/2;
        for(P q:Poly{{-h,-plunge},{-h,-.72},{.65-h,0},{h-.65,0},{h,-.72},{h,-plunge}}){
            P v=P{x,z}+(p.z+q.y)*d+q.x*t;
            row.emplace_back(v.x,p.x,v.y);
        }
    }
    return loftRings(bands);
}

struct Unit {
    Model& m;
    bool front;
    // Axial origins are fixed by the shafts in chassis.cpp, in mm.
    double station()const{return front?Car::front:Car::rear;}
    double split(int s)const{return front?(s<0?104.:55.):(s<0?67.:133.);}
    double face()const{return front?185.:204.;}
    double reach()const{return front?203.:222.;}
    double cx()const{return front?6.:-11.;}
    double cz()const{return axle+(front?14.:10.);}
    double radius()const{return front?116.:125.;}
    void put(const string& label,Mat mat,const Solid& part,const char* ref=basis)const{
        m.add("Drivetrain",(front?"Front ":"Rear ")+label,mat,
              part.Translate({station(),0,0}),Print::Skip,ref);
    }
    void cap(string name,V location,double radius=6.,int turn=0)const{
        put(name,Alloy,head(radius).Rotate(turn).Translate(location),proxy);
    }

    void barrel()const{
        const double a=-split(-1),b=split(1),r=radius(),x=cx(),z=cz();
        // Rolled shoulders and a hollow cylindrical return at the split.
        Pieces out{turned(x,z,{{r-14,a},{r+8,a},{r+9,a+1},{r+9,a+8},{r+7,a+10},
            {r+3,a+10},{r,a+13},{r,b-14},{r+2.5,b-11},{r+7,b-11},{r+8,b-10},
            {r+8,b-1},{r+7,b},{r-14,b},{r-16,b-2},{r-16,a+2}},96)};
        const double p=a+10.,q=b-11.;
        auto arch=[&](double y,double u,double v){
            out.push_back(sector(x,z,{{r-4,y-2.5},{r+4.6,y-2.3},{r+5.6,y-1.4},
                             {r+5.6,y+1.4},{r+4.6,y+2.3},{r-4,y+2.5}},u,v));
        };
        if(front){
            arch(-51.,12,341);
            arch(1.,-57,204);
            for(double angle:{-101.,-75.,-48.,-19.,27.,126.,186.,234.}){
                out.push_back(web(x,z,{{p-3.,angle,r+6.},{p+13.,angle,r+4.5},
                         {q-19.,angle,r+4.5},{q+3.,angle,r+6.}},5.,12.));
            }
        }else{
            // On the exposed casting, the bay follows a dogleg past the
            // short stub. The lower V is skewed towards the long bell.
            for(double y:{-26.,7.,42.,77.,104.})arch(y,19,266);
            for(double h:{-86.,-31.,6.,53.,118.,169.,212.})
                out.push_back(web(x,z,{{p-3,h,r+9},{p+18,h,r+7},
                    {q-15,h,r+7},{q+3,h,r+9}},5.,16.));
            out.push_back(web(x,z,{{p-3.,141.,r+10.},{-41.,143.,r+9.},{-34.,148.,r+8.},
                 {55.,148.,r+9.},{63.,144.,r+11.},{79.,143.,r+11.},{q+2.,153.,r+8.}},6.2,16.));
            out.push_back(web(x,z,{{p-3.,181.,r+9.},{-43.,185.,r+10.},{-3.,191.,r+11.},
                 {4.,191.,r+11.},{55.,181.,r+9.},{q+2.,174.,r+8.}},5.5,16.));
            out.push_back(web(x,z,{{p-3.,-58.,r+7.},{-26.,-62.,r+7.6},{19.,-67.,r+8.7},
                      {51.,-66.,r+9.},{83.,-62.,r+8.},{q+2.,-58.,r+7.}},5.5,15.));
            out.push_back(web(x,z,{{p-3,18,r+11},{-21,28,r+8},{35,35,r+7.2},
                       {75,35,r+10},{q+2,44,r+13}},5.5,19.));
            for(P t:Poly{{-47,-7},{16,68},{-27,94},{8,-43}})
                out.push_back(post(8.1,z+r-16.,z+r+6.,t.x,t.y));
        }
        put(front?"Asynchronous motor case":"Permanent magnet motor case",Chrome,unite(out));
    }

    // Each casting is constructed with increasing positive axial stations
    // then handed. One side carries the long, stepped reduction bowl.
    void bell(int s)const{
        auto hand=[=](const Solid& v){return s>0?v:mirror(v);};
        const string suffix=s>0?" R":" L";
        const string location=s>0?"right ":"left ";
        const bool gear=front?(s>0):(s<0);
        const double r=radius(),x=cx(),z=cz(),b=split(s)+.83,f=face(),a=b+12.8;
        const double lip=gear?r+9.7:r+8.7, skirt=gear?r-3.:r-9.;
        const double j=f-(gear?34.:31.),k=gear?skirt-11.:skirt-7.;
        // Recessed split with broad internal reveal. A circular boss for
        // the output is on the shaft axis, eccentric to the casting.
        Pieces out{turned(x,z,{{r-14,b},{lip-1,b},{lip,b+1.},{lip,a-4},
            {lip-1.5,a-2.5},{skirt+4.,a-2.5},{skirt,a+1},{k+2.,j-8.},
            {k,j},{k-4,j+4.},{66.,f-12.},{38.,f-12.},{38.,f-24.},
            {k-17.,j-9.},{skirt-14.,a-2.},{r-14.,a-6.}},88)};
        out.push_back(turned(0,axle,{{0.,f-27.},{63.,f-27.},{66.,f-20.},
            {66.,f-9.},{62.,f-5.},{62.,f-1.},{61.,f},{34.,f},{34.,f-6.},{0.,f-6.}}));
        for(int i=0;i<9;i++){
            double angle=(gear?9.:23.)+40.*i;
            if(gear || i%3!=2)out.push_back(web(x,z,{{a-4.,angle,skirt+10.},
                {a+4.,angle,skirt+6.},{j-6.,angle+4.,k+8.},{j+4.,angle+6.,k+1.},
                {f-12.7,angle+9.,69.}},5.3,15.));
            P c=P{x,z}+polar(lip-2.5,deg*(angle+16.));
            out.push_back(cylinderY(9.5,b+.8,a-.6,c.x,c.y,24));
            auto h=head(4.9).Rotate(-90.).Translate({c.x,a-.17,c.y});
            put("Split head "+location+std::to_string(i+1),Alloy,hand(h),proxy);
        }
        if(gear){
            double y=mix(a,j,.54),v=mix(skirt,k+2.,.54);
            out.push_back(turned(x,z,{{v-10.,y-3.},{v+4.,y-2.4},{v+5.,y-1.4},
                                {v+5.,y+1.4},{v+3.,y+2.7},{v-10,y+3.}}));
            for(double t:{-109.,-7.,137.})
                out.push_back(web(x,z,{{a-4.,t,skirt+9.},{y-3.,t+16.,v+7.},
                     {j-6.,t+29.,k+8.}},5.,16.));
        }
        if(front){
            // Flats under the two different bridges. Keep the outboard
            // extremity clear of the original inboard boots.
            out.push_back(deck(5.,146.,76.,172.,418.,474.,12.,3.));
            for(double y:{150.,166.})
                out.push_back(deck(63.,y-3.,90.,y+3.,402.,457.,2.6));
        }
        if(!front&&gear){
            // Broad perimeter rib and a local projecting boss on the
            // exposed geared flank, below the angled upper gusset.
            out.push_back(web(x,z,{{a,195.,r+1.},{108.,202.,131.},
                    {149.,215.,132.},{172.,227.,119.}},7.,24.));
            out.push_back(web(x,z,{{a,244.,127.},{109.,235.,129.},
                    {149.,215.,132.},{164.,208.,121.}},7.2,22.));
            out.push_back(cylinderY(13.,101.,169.,-122.,308.,34));
        }
        // Finish the passage after joining the eccentric bowl. Its
        // inner wall can cross the shaft axis bore behind the boss.
        // Keep the existing R34 x 6 seat. The R29.5 lip must also clear
        // the back of the casting during the separate display motion.
        auto bore=turned(0,axle,{{0.,f-32.},{32.,f-32.},{32.,f-27.},
            {30.5,f-25.5},{30.5,f+1.},{0.,f+1.}});
        put("Reduction cover"+suffix,Chrome,hand(unite(out)-bore));
        auto reveal=turned(x,z,{{r-11.,b-.62},{r+6.4,b-.62},
                 {r+6.4,b-.23},{r-11.,b-.23}},80);
        put("Split reveal "+location+"ring",Seal,hand(reveal),proxy);
        // Estimated slip register. Carry the lip seat back into the
        // counterbore while retaining the original external face gaps.
        Poly rim=front?Poly{{30.,f+.7}}:Poly{{30.,f-5.2},{32.5,f-5.2},{33.3,f-4.4},{33.3,f+.7}};
        rim.insert(rim.end(),{{54.,f+.7},{56.,f+2.},{56.,f+7.},
                       {53.,f+9.},{48.,f+9.},{47.,f+11.},{47.,reach()-1.},
                       {46.,reach()},{36.,reach()},{34.,reach()-2.},{30.,reach()-2.}});
        put("Output collar"+suffix,Graphite,hand(turned(0,axle,rim)));
        put("Output lip "+location+"insert",Seal,hand(turned(0,axle,
            {{23.,f-2.},{28.8,f-2.},{29.5,f},{29.5,reach()-3.},{27.,reach()-1.},
             {23.,reach()-1.},{22.,reach()-2.},{22.,f+2.}},60)),proxy);
    }
    void accessory()const{
        // 32383807, same US donor, especially the underside and lid in
        // views 5 and 1. Two staggered angled shoulders, a recessed long
        // edge and pierced lugs. Installation and handedness estimated.
        Poly outline={{-333.,-70.},{-333.,142.},{-326.,149.},{-183.,149.},
              {-172.,139.},{-172.,91.},{-181.,80.},{-181.,-12.},{-172.,-23.},
              {-172.,-108.},{-182.,-116.},{-198.,-116.},{-239.,-142.},
              {-282.,-112.},{-291.,-112.}};
        const auto center=P{-245.,7.};
        auto plan=[&](double scale){
            auto p=outline;
            for(auto& v:p)v=center+(v-center)*scale;
            return roundCorners(p,9.,5);
        };
        Pieces casework{pad(plan(.924),390.,459.,4.),pad(plan(.989),450.,463.,2.),
                         pad(plan(.959),386.,399.,3.)};
        for(double z:{400.,436.})casework.push_back(pad(plan(.956),z,z+3.6,.85));
        // Recessed wall bosses and the cast feet visible at the lower lip.
        for(P p:Poly{{-338.,-57.},{-338.,-43.},{-316.,155.},{-305.,155.},
                           {-168.,-61.},{-168.,120.}}){
            P dir=p.x<-330?P{1.,0.}:p.x>-175?P{-1.,0.}:P{0.,-1.};
            P q=p+dir*22.;
            auto lug=Solid::Hull({post(10.,386.,394.,p.x,p.y),
                                   post(12.,386.,395.,q.x,q.y)});
            casework.push_back(lug-post(4.3,382.,405.,p.x,p.y));
            casework.push_back(post(7.,392.,454.,p.x+13.*dir.x,p.y+13.*dir.y));
        }
        casework.push_back(deck(-209.,-7.,-176.,58.,401.,440.,6.,2.5));
        for(double x:{-269.,-245.,-221.})casework.push_back(deck(x-2.,135.,x+2.,146.,390.,451.,1.8));
        put("Accessory housing",Chrome,unite(casework),proxy);
        // Raised narrow perimeter and a step to the center field. Keep the
        // loose salvaged flying lead and handwritten yard markings out.
        Pieces lid{pad(plan(1.),464.,471.,2.2),pad(plan(.955),470.,475.,2.2)};
        put("Accessory lid",Alloy,unite(lid),proxy);
        auto underside=pad(plan(.852),383.4,385.3,.7);
        Pieces flutes{underside};
        for(P q:Poly{{-306.,-275.},{-267.,-232.},{-225.,-194.}})
            flutes.push_back(deck(q.x,-49.,q.y,-44.,380.,384.,2.));
        flutes.push_back(deck(-203.,4.,-198.,68.,380.,384.,2.));
        put("Accessory lower pressing",Chrome,unite(flutes),proxy);
        put("Accessory socket",Graphite,deck(-175.,7.,-153.,42.,407.,434.,4.)
                    +deck(-165.,6.,-161.,43.,405.,436.,1.8),proxy);
        auto stub=turned(-194.,411.,{{0.,112.5},{9.,112.5},{9.,127.},
                      {10.,128.},{10.,131.},{8.,133.},{0.,133.}},28);
        put("Accessory pipe stub",Chrome,mirror(stub),proxy);
        // Unconnected covers describe only what is visible from outside.
        int i=0;
        for(P t:Poly{{-313.,-94.},{-265.,-127.}}){
            double angle=i?35.:45.;
            auto boot=deck(-20.,-29.,20.,7.4,-14.,14.,4.,1.6)
                     +deck(-21.,-13.,21.,-9.,-15.,15.,1.8);
            V origin{t.x,t.y,420.};
            put("Accessory collar "+std::to_string(++i),Datum,
                boot.Rotate(0,0,-angle).Translate(origin),proxy);
            auto blank=deck(-16.,-33.,16.,-29.8,-11.,11.,1.5);
            put("Accessory blank "+std::to_string(i),Graphite,
                blank.Rotate(0,0,-angle).Translate(origin),proxy);
        }
    }

    // Front wrap follows the jacketed donor, interrupted by boss windows,
    // pipes and a cast saddle. The underside remains exposed.
    void jacket()const{
        const double x=cx(),z=cz();
        auto wrap=sector(x,z,{{133.,-134.},{137.,-134.},{138.,-132.},
                          {138.,138.},{136.8,140.},{133.,140.}},24,232);
        auto window=[](double y,double z,double w,double h){
            return sectionPrism(rect(y-w*.5,z-h*.5,y+w*.5,z+h*.5,9.),52.,179.).Rotate(0,0,90);
        };
        wrap=wrap-window(-53.,424.,38.,34.)-window(-53.,314.,41.,36.)
                 -window(63.,340.,80.,88.)-window(-126.,359.,45.,112.);
        wrap=wrap-prism(rect(-27.,-102.,37.,-68.,10.),450.,93.)
                 -prism(rect(-18.,32.,31.,88.,10.),452.,91.);
        // Formed crown relief, parting upstand and a clipped lower corner.
        // Roll into the body of the same wrap and retain the window lips.
        auto relief=sector(x,z,{{136.,-125.},{140.,-118.},{142.,-103.},{142.,-37.},
                         {139.5,-23.},{136.,-18.}},29.,66.);
        relief=relief-prism(rect(48.,-86.,97.,-48.,7.),399.,110.);
        auto seam=sector(x,z,{{136.,-11.},{140.,-8.},{140.,-4.},{136.,-2.}},28.,214.);
        wrap=(wrap+relief+seam)-prism(roundCorners({{40.,124.},{119.,98.},
             {168.,88.},{179.,161.},{44.,164.}},8.),300.,171.);
        put("Formed acoustic jacket",Fabric,wrap);
        // Visible flats beneath the punched windows. Each is an outer
        // impression only, with a shallow dark ring.
        int n=0;
        for(V p:Loop{{-118.,-53.,424.},{-127.,-53.,314.},{-123.,55.,341.}}){
            ++n;
            double r=n==3?24.:12.;
            const double end=n==3?-142.:p.x-5.;
            auto seat=turned(0,0,{{0.,n==3?-.95:-6.},{r,n==3?-.95:-6.},{r,11.},{r-2.,13.},{0.,13.}},28)
                           .Rotate(0,0,90.).Translate({end+13.,p.y,p.z});
            if(n==3){
                auto block=sectionPrism(roundCorners({{32.,315.},{74.,313.},{96.,332.},
                    {97.,366.},{77.,378.},{52.,378.},{52.,363.},{32.,359.}},7.),133.,141.)
                    .Rotate(0,0,90.);
                seat=seat+block+deck(-148.,78.,-136.,83.,325.,375.,2.)
                         +deck(-146.,37.,-137.,89.,317.,322.,2.);
                auto headAt=[&](double y,double z){
                    return head(4.6).Rotate(0,-90).Translate({-141.6,y,z});};
                put("Window shoulder head",Alloy,headAt(64.,369.));
                put("Window lower head",Alloy,headAt(91.,349.));
            }
            put("Jacket window seat "+std::to_string(n),Chrome,seat);
            put("Jacket window plug "+std::to_string(n),n==3?Graphite:Alloy,
                head(n==3?11.:6.).Rotate(0,-90).Translate({end-.5,p.y,p.z}),proxy);
        }
    }

    void bridge(int s)const{
        const bool right=s>0;
        auto hand=[=](const Solid& v){return s>0?v:mirror(v);};
        const string where=right?"right ":"left ";
        const double y=right?232.:216.,x=right?45.:58.,h=right?533.:522.;
        auto plate=pad(roundCorners({{6.,146.},{69.,146.},{79.,155.},{78.,176.},{64.,184.},
                                    {19.,181.},{4.,167.}},7.),475.,486.,1.6);
        auto ring=post(30.,h-36.,h,x,y,48);
        auto beam=Solid::Hull({ring,deck(17,153,64,171,477,494,7.,2.)});
        // Open under the overhanging eye, with two side webs.
        Pieces casting{plate,beam};
        for(double d:{-1.,1.}){
            auto fin=sectionPrism(roundCorners({{158.,480.},{163.,492.},{y-5.,h-22.},
                      {y+2.,h-34.},{184.,480.}},4.),-2.6,2.6)
                      .Rotate(0,0,90).Translate({x+16.*d,0,0});
            casting.push_back(fin);
        }
        for(P t:Poly{{16.,156.},{67.,155.},{67.,173.}})
            casting.push_back(post(8.55,479.,497.,t.x,t.y));
        if(right){
            // Projecting tongue on the longer bridge turns down over
            // the exposed shoulder of the reduction housing.
            auto shelf=pad(roundCorners({{-67.,148.},{25.,147.},{40.,173.},
                       {40.,210.},{-53.,184.},{-74.,172.}},9.),476.,488.,2.);
            casting.push_back(shelf);
            casting.push_back(sectionPrism(roundCorners({{-69.,480.},{33.,496.},
                         {55.,523.},{13.,505.},{-69.,488.}},5.),166.,172.));
            casting.push_back(post(12.,462.,494.,-57.,163.));
            cap("Bridge tongue head",{-57.,163.,494.45},6.);
        }
        auto bore=post(11.4,h-70,h+5.,x,y);
        auto arm=unite(casting)-bore;
        for(P t:Poly{{16.,156.},{67.,155.},{67.,173.}})
            arm=arm-post(7.3,496.8,511.,t.x,t.y);
        put("Upper "+where+"bridge",Chrome,hand(arm));
        int j=0;
        for(P t:Poly{{16.,156.},{67.,155.},{67.,173.}})
            cap("Bridge "+where+"head "+std::to_string(++j),{t.x,s*t.y,497.35},4.9);
        // Spoked cushion with a visible, open ferrule. This arrests at
        // the eye. No attempt is made to register a body-side mount.
        Pieces shoe{post(23.,h+.75,h+25.5,x,y,44),
                    deck(x-35,y-17,x+35,y+17,h+.8,h+6.2,8.)};
        for(double offset:{-16.,-5.4,5.4,16.}){
            shoe.push_back(deck(x-34,y+offset-2.7,x+34,y+offset+2.7,h+2.,h+25.,2.,1.));
        }
        put("Upper "+where+"cushion",Seal,hand(unite(shoe)-post(15.8,h-3,h+28,x,y)));
        auto eye=turned(0,0,{{8.,h+1.},{14.9,h+1.},{15.1,h+3.},{15.1,h+24.6},
                    {14.,h+25.7},{9.,h+25.7},{8.,h+24.7}},40).Rotate(90).Translate({x,y,0});
        put("Upper "+where+"eye",Alloy,hand(eye));
    }
    void frontLid()const{
        // Widened shelf on the forward side. Keep the angled plug end and
        // lid separate, with two curved shoes seated on the outer wrap.
        const auto footprint=roundCorners({{-145.,-111.},{-126.,-137.},{-39.,-137.},{-20.,-113.},
                       {-20.,-31.},{0.,-13.},{0.,110.},{-22.,137.},{-122.,137.},{-145.,109.}},13.);
        Pieces casting{pad(footprint,505.,559.,4.),
                       pad(footprint,555.,564.,2.)};
        for(double y:{-94.,94.}){
            auto foot=deck(-116.,y-11.,-17.,y+11.,429.,513.,6.,2.);
            casting.push_back(foot-cylinderY(139.2,-150.,150.,cx(),cz()));
        }
        for(double y:{-81.,-57.,-33.,-9.,15.,39.,63.,87.})
            casting.push_back(deck(-150.,y-2.1,-140.,y+2.1,509.,560.,1.9));
        casting.push_back(deck(-144.,-148.,-65.,-117.,518.,552.,6.,2.));
        put("Drive electronics case",Chrome,drivePump::seat(unite(casting)),proxy);
        Pieces lid{pad(footprint,565.,571.8,1.8),
                   deck(-130.,-103.,-35.,107.,569.,581.,11.,3.5),
                   deck(-126.,-104.,-76.,-28.,580.,586.,6.)};
        for(double y:{20.,39.,58.,77.})
            lid.push_back(deck(-118.,y-2.,-49.,y+2.,579.,584.,1.8));
        put("Upper inverter cover",Alloy,unite(lid),proxy);
        int i=0;
        for(P p:Poly{{-128.,-120.},{-48.,-126.},{-138.,1.},{-122.,124.},{-32.,125.},{-11.,12.}})
            cap("Cover head "+std::to_string(++i),{p.x,p.y,572.3},4.8);
        put("Top socket surround",Graphite,deck(-116.,13.,-76.,87.,587.,598.,7.)+
                   deck(-111.,5.,-80.,77.,584.55,589.,5.),proxy);
        cap("Socket head",{-96.,57.,598.5},5.1);

        // A short return to the independent accessory cabinet. The real
        // harness outside the local volume is unknown.
        for(double y:{-94.,94.}){
            auto rib=sectionPrism(roundCorners({{-174.,433.},{-163.,433.},{-127.,487.},{-127.,504.},
                           {-139.,504.},{-158.,472.},{-174.,446.}},3.),y-8.,y+8.);
            put(y<0?"Accessory left cheek":"Accessory right cheek",Chrome,rib,proxy);
        }
    }

    void frontTerminal()const{
        // Orange interface at the smaller bell, modelled as a blind plug.
        auto side=sectionPrism(roundCorners({{-150.,353.},{-110.,354.},{-74.,419.},
                 {-74.,442.},{-147.,442.},{-156.,418.}},7.),-214.,-151.);
        auto ridge=sectionPrism(roundCorners({{-153.,366.},{-110.,365.},{-76.,422.},
                    {-78.,444.},{-148.,444.},{-157.,422.}},6.),-204.,-198.);
        auto keep=cylinderY(116.7,-223.,-139.,cx(),cz());
        auto body=(side+ridge)-keep;
        auto base=deck(-130.,-171.,-70.,-148.,389.,435.,6.,2.)
                -cylinderY(109.,-185.,-138.,cx(),cz());
        auto fin=deck(-139.,-206.,-77.,-155.,423.,430.,4.,1.)-keep;
        put("Side plug housing",Chrome,body+base+fin);
        put("Plug key",Graphite,deck(-150.,-230.,-122.,-215.,370.,405.,4.)+
               deck(-149.,-225.,-119.,-216.,386.,391.,3.));
        put("Plug boot",Datum,deck(-148.,-208.,-74.,-163.,445.,462.,6.,2.3)
                +deck(-166.,-207.,-159.,-158.,378.,447.,3.,1.)
                +deck(-165.,-207.,-129.,-163.,445.,458.,5.,1.7)
                +deck(-168.,-198.,-164.5,-169.,391.,435.,1.3,.8));
        // Abbreviated outer sleeves. No internals or extrapolated routing.
        int j=0;
        for(double x:{-134.,-112.,-90.}){
            ++j;
            put("Terminal shoulder "+std::to_string(j),Datum,
                post(9.,462.65,473.,x,-186.)+post(10.5,464.,467.,x,-186.));
            put("Connector sleeve "+std::to_string(j),Datum,tube(openSpline({
                {x,-186.,473.7},{x,-186.,502.},{x,-186.,537.},
                {x,-163.,537.},{x,-149.,537.}},5),6.85,18),proxy);
        }
        auto brace=deck(-146.,-199.,-78.,-173.,492.,504.,5.);
        for(double x:{-134.,-112.,-90.})brace=brace-post(8.4,488.,508.,x,-186.);
        put("Sleeve clip",Graphite,brace,proxy);
    }
    // Paired end loops and housings are apparent in the US take-off.
    // The second MY24 car shows open saddles at the same ends. Keep the
    // rings, dark canisters and clipped lines individually selectable.
    void outboard(int s)const{
        bool right=s>0;
        string key=right?"Right ":"Left ";
        auto hand=[=](const Solid& t){return s>0?t:mirror(t);};
        double x=right?119.:115.,z=right?351.:366.,u=right?204.:207.;
        double r=right?36.:39.;
        auto loop=turned(x,z,{{r+2.,u-17.},{r+7.,u-17.},{r+9.,u-15.},{r+9.,u+9.},
              {r+7.,u+11.},{r+2.,u+11.}},60);
        auto neck=sectionPrism(roundCorners({{67.,452.},{70.,468.},{115.,448.},
            {138.,z+35.},{114.,z+24.},{102.,z+36.},{92.,419.}},5.),158.,u+2.);
        neck=neck-cylinderY(r+2.,122.,u+8.,x,z);
        auto foot=deck(77.,154.,102.,166.,425.,459.,3.);
        auto ridge=sectionPrism(roundCorners({{91.,441.},{96.,445.},{126.,z+41.},
                                         {119.,z+37.}},3.),166.,u+5.);
        auto saddle=(loop+neck+ridge+foot)-cylinderY(113.,143.,182.,cx(),cz());
        saddle=saddle-cylinderY(r+1.5,145.,u+15.,x,z)
                     -box({41.,159.,448.},{73.,28.,58.})
                     -box({64.,159.,429.},{55.,28.,58.});
        put(key+"outboard saddle",Chrome,hand(saddle));
        auto can=turned(x,z,{{0.,u-35.},{r-6.,u-35.},{r-3.,u-32.},{r-3.,u-24.},
                 {r,u-20.},{r,u+16.},{r-3.,u+19.},{r-3.,u+24.},
                 {r-8.,u+29.},{14.,u+29.},{13.,u+37.},{0.,u+37.}},56);
        put(key+"round housing",Graphite,hand(can));
        put(key+"end band",Alloy,hand(turned(x,z,{{r+.6,u+12.1},{r+4.,u+12.1},
                                                {r+4.,u+14.9},{r+.6,u+14.9}},60)));
        auto stub=turned(0,0,{{0,0},{14.,0},{14.,8.},{15.,10.},{15.,14.},
                        {12.,15.},{12.,24.},{0.,24.}},32).Rotate(0,0,-90.);
        double p=right?98.:-85.,h=right?380.:365.;
        put(key+"hose ferrule",Chrome,stub.Translate({132.,p,h}));
        Loop line={{x,u+37.8,z},{x,u+63.,z},{x+12.,u+82.,z},{185.,u+84.,z},
                   {221.,u+61.,z+6.},{226.,u+14.,z+15.},{215.,156.,h+3.},
                   {200.,std::abs(p),h},{156.8,std::abs(p),h}};
        if(!right)line={{x,u+37.8,z},{x,u+60.,z},{x,u+76.,z+10.},
            // Keep the two existing end lands. The left loop turns in
            // ahead of the column socket on the LHD rack.
            {139.,u+76.,z+46.},{151.,u+45.,z+64.},{158.,u-4.,z+64.},
            {201.,160.,h+53.},{245.,104.,h},{212.,-p,h},{156.8,-p,h}};
        auto path=openSpline(line,6);
        path[1]={x,u+42.,z};
        path[path.size()-2]={165.,std::abs(p),h};
        put(key+"return loop",Seal,hand(tube(path,10.,16)),proxy);
        put(key+"loop cuff",Graphite,hand(turned(x,z,{{10.7,u+38.5},{12.5,u+38.5},
                             {13.5,u+39.5},{13.5,u+46.},{10.7,u+46.}},32)));
    }
    void rearBox()const{
        // US/Canada SMB 00-043P p.6 shows the module behind the rear
        // drive, with a broad base, raised center and skewed upper cover.
        auto slab=sectionPrism(roundCorners({{104.,258.},{156.,258.},{189.,273.},
            {208.,303.},{208.,405.},{189.,428.},{174.,461.},{121.,461.},
            {111.,425.},{111.,318.}},12.,5),-109.,46.);
        const auto limit=cylinderY(142.5,-220.,198.,cx(),cz());
        auto core=slab-limit;
        auto facePanel=sectionPrism(roundCorners({{-145.,299.},{-119.,271.},{54.,271.},
                  {77.,292.},{141.,302.},{154.,321.},{154.,387.},{125.,413.},
                  {54.,422.},{39.,453.},{-120.,453.},{-145.,419.}},12.,5),
                  -158.,-134.).Rotate(0,0,90);
        auto step=sectionPrism(roundCorners({{-117.,289.},{39.,289.},{63.,300.},
                  {93.,308.},{111.,345.},{78.,374.},{58.,386.},{32.,429.},
                  {-77.,429.},{-117.,407.}},16.,5),-191.,-150.).Rotate(0,0,90);
        Pieces body{core,facePanel,step,
             deck(133.,-153.,184.,-94.,303.,434.,10.,3.),
             deck(139.,-174.,186.,-146.,320.,431.,10.,3.)};
        // Rolled outer shoulders and external gussets on the aft face.
        for(double y:{-104.,-89.,21.,39.}){
            body.push_back(sectionPrism(roundCorners({{171.,407.},{208.,377.},
                 {214.,391.},{184.,449.},{169.,449.}},5.),y-2.8,y+2.8));
        }
        for(double y:{-126.,60.})for(double z:{292.,408.})
            body.push_back(cylinderY(11.,134.,202.,-y,z,30).Rotate(0,0,-90));
        body.push_back(sectionPrism(roundCorners({{131.,317.},{152.,315.},{159.,351.},
                {158.,393.},{121.,399.},{118.,377.}},6.),60.,131.)-limit);
        for(double y:{-98.,-39.,37.}){
            auto support=deck(66.,y-8.,136.,y+8.,249.,433.,5.,2.);
            body.push_back(support-limit);
        }
        // The front of this shelf reaches over the motor. The photographed
        // MY25 36003824 also shows the triangular perimeter from directly
        // above. Width and shoulder placement here remain estimates.
        const auto crown=roundCorners({{12.,10.},{74.,-89.},{76.,-116.},
                    {130.,-116.},{130.,75.},{104.,75.},{100.,51.},{33.,51.}},8.,5);
        body.push_back(deck(124.,-118.,168.,49.,421.,508.,10.,3.));
        body.push_back(deck(103.,-97.,148.,37.,488.,528.,8.,2.5));
        body.push_back(pad(crown,504.,539.,2.5));
        body.push_back(deck(126.,-131.,139.,78.,459.,502.,6.,1.7)-limit);
        for(double y:{-84.,-39.,12.})
            body.push_back(sectionPrism(roundCorners({{96.,504.},{130.,454.},{154.,446.},
                        {160.,504.},{118.,522.}},4.),y-2.8,y+2.8));
        const Poly heads={{28.,9.},{61.,-46.},{89.,-103.},{117.,-102.},
                       {119.,-25.},{91.,39.},{48.,39.}};
        for(auto p:heads)body.push_back(post(8.,505.,538.,p.x,p.y));
        put("Drive electronics case",Chrome,unite(body),proxy);
        auto lid=pad(crown,539.85,546.,1.3);
        auto field=roundCorners({{41.,6.},{93.,-85.},{110.,-85.},{110.,17.},
                       {99.,28.},{55.,28.}},6.);
        put("Upper inverter cover",Alloy,lid+pad(field,545.,549.,1.6),proxy);
        put("Cover cap",Graphite,post(10.,546.8,551.,115.,56.));
        int n=0;
        for(auto p:heads)
            cap("Cover head "+std::to_string(++n),{p.x,p.y,546.65},4.);
        n=0;
        for(double y:{-126.,60.})for(double z:{292.,408.})
            put("Cast lug head "+std::to_string(++n),Alloy,head(5.).Rotate(0,90)
                    .Translate({202.65,y,z}),proxy);
        put("Lateral socket",Graphite,deck(143.,-205.,182.,-175.,313.,340.,5.)+
                  deck(141.,-198.,184.,-193.,311.,343.,2.),proxy);
    }

    void rearEars(int s)const{
        const bool near=s<0;
        auto hand=[=](const Solid& v){return s<0?mirror(v):v;};
        const string tag=near?"Left ":"Right ";
        // Two different swept roots with a through eye and interrupted
        // shelf. Rib pockets remain open on the outside face.
        const double u=near?219.:235.,x=near?102.:99.,z=near?428.:451.;
        const double a=near?124.:152.,frontEdge=near?6.:-30.;
        auto root=sectionPrism(roundCorners({{frontEdge,434.},{x-2.,363.},{x+13.,384.},
                     {x+14.,z+2.},{x+6.,z+16.},{x-21.,z+18.},
                     {56.,496.},{frontEdge,497.}},10.),a,a+19.);
        auto bore=cylinderY(10.,a-30.,u+31.,x,z,40);
        auto landing=cylinderY(24.,a+5.,u+9.,x,z,48);
        auto lip=cylinderY(27.,u-12.,u+4.,x,z,48);
        auto tray=Solid::Hull({deck(frontEdge,a+2.,34.,a+29.,480.,499.,8.,2.),
                 deck(x-17.,u-9.,x+4.,u+6.,z-2.,z+14.,6.,2.)});
        Pieces vanes{root,landing,lip};
        if(!near){
            // The far ear curls out over the right end plate. A curved
            // shelf and three transverse webs leave its pockets open.
            auto outline=roundCorners({{-29.,150.},{60.,151.},{91.,174.},{112.,225.},
                             {98.,242.},{39.,242.},{3.,238.},{-19.,218.},{-29.,188.}},17.);
            vanes.push_back(pad(outline,455.,462.,1.8));
            Poly toe={{-32.,170.},{-28.,204.},{-22.,219.},{-9.,233.},
                      {22.,241.},{64.,242.},{75.,239.}};
            vanes.push_back(prism(stroke(toe,5.2),458.,42.));
            Poly wall;
            for(int i=0;i<=22;++i){
                double a=mix(1.53,3.14,i/22.);
                wall.push_back({94.+89.*std::cos(a),161.+78.*std::sin(a)});
            }
            vanes.push_back(prism(stroke(wall,5.),459.,30.));
            vanes.push_back(deck(68.,152.,84.,243.,436.,476.,6.,2.));
            for(int i=0;i<3;++i){
                double v=176.+i*21.;
                auto vane=roundCorners({{-29.+i*6.,v-4.},{23.+i*14.,v+6.},
                                        {23.+i*14.,v+12.},{-28.+i*6.,v+2.}},1.7);
                vanes.push_back(prism(vane,459.,39.-i*1.7));
            }
        }else{
            vanes.push_back(tray);
            // Long triangular spur over the geared side. The shell below
            // the diagonal rib is curved back to clear the reduction bowl.
            auto flank=roundCorners({{-91.,124.},{-65.,99.},{-51.,99.},{25.,139.},
                        {97.,208.},{112.,216.},{95.,224.},{-72.,172.}},12.);
            vanes.push_back(pad(flank,436.,448.,2.));
            Poly ridge={{-85.,132.},{-49.,149.},{31.,181.},{98.,220.}};
            vanes.push_back(prism(stroke(ridge,6.3),440.,50.));
            vanes.push_back(pad(roundCorners({{-79.,127.},{-44.,101.},{8.,136.},
                          {6.,142.},{-44.,109.},{-77.,138.}},5.),437.,491.,1.));
            vanes.push_back(post(10.,428.,482.,-73.,151.));
            vanes.push_back(post(8.,444.,488.,-18.,166.));
        }
        for(int i=0;near&&i<3;i++){
            const double dx=frontEdge+i*21.;
            const double dy=a+11.+i*3.;
            auto v=Solid::Hull({deck(dx,dy,dx+5.,dy+25.,440.,504.,2.),
                 deck(x-3.,u-4.-i*9.,x+11.,u-i*9.,z-18.,z+12.,1.6)});
            vanes.push_back(v);
        }
        auto boss=post(13.,437.,510.,frontEdge+14.,a+13.);
        vanes.push_back(boss);
        auto casting=unite(vanes)-bore;
        if(near)casting=casting-post(4.8,463.,500.,-73.,151.)-post(4.,466.,495.,-18.,166.);
        casting=casting-turned(cx(),cz(),{{0.,a-40.},{near?129.:123.,a-40.},
                    {near?126.5:123.,a+14.},{120.2,169.},{116.,174.},{91.,190.},
                    {87.,u+20.},{0.,u+20.}});
        casting=casting-post(6.5,494.,518.,frontEdge+14.,a+13.);
        put(tag+"swept yoke",Chrome,hand(casting));
        put(tag+"yoke ferrule",Graphite,hand(turned(x,z,{{6.,u-32.},{9.3,u-32.},{9.3,u+9.7},
              {15.,u+9.7},{15.,u+12.},{14.,u+13.2},{6.,u+13.2}},40)));
    }
    void rearWrap()const{
        // The stripped rear casting is seen without its cover at Pacific.
        // The second MY24 set retains a felt-like shroud over the crown
        // and part of the neighboring case. Leave access to both views.
        auto mat=sector(cx(),cz(),{{142.,-113.},{146.,-113.},{147.,-109.},
                             {147.,114.},{146.,119.},{142.,119.}},37.,170.);
        mat=mat-prism(roundCorners({{-168.,-34.},{-106.,-26.},{-72.,7.},{-68.,77.},
                          {-107.,105.},{-164.,115.}},17.,5),346.,200.);
        mat=mat-prism(roundCorners({{-36.,-66.},{18.,-44.},{32.,-6.},{20.,22.},
                       {-16.,8.},{-53.,-38.}},11.,6),431.,100.);
        mat=mat-prism(rect(-166.,-125.,-2.,-89.,11.),371.,239.)
               -prism(rect(8.,-124.,120.,-56.,15.),388.,240.)
               -prism(rect(-62.,58.,43.,139.,12.),463.,100.);
        for(P p:Poly{{-67.,-83.},{-69.,39.},{46.,68.}})
            mat=mat-post(8.5,436.,520.,p.x,p.y);
        put("Crown shroud",Fabric,mat);
        // Narrow hanging return on the side of the module, away from its
        // lid. The masking seen on a dismantled unit is incomplete.
        auto flap=deck(133.,-139.,163.,-101.,512.,518.,5.,1.5)
                 +deck(145.,-139.,163.,-133.,440.,517.,2.)+
                  deck(146.,-154.,168.,-132.,438.,445.,4.);
        put("Cover shroud",Fabric,flap,proxy);
    }

    void rearSleeves()const{
        // Two observed outer hose silhouettes. The ends are blind. No
        // internal ports, service positions or measured routes.
        auto collar=turned(0,0,{{0.,175.},{16.,175.},{17.,178.},{17.,183.},
                   {14.,185.},{14.,190.},{0.,190.}},36);
        auto band=turned(0,0,{{10.9,192.},{12.7,192.},{12.7,199.},{10.9,199.}},36);
        for(int s:{-1,1}){
            double z=s>0?405.:365.;
            string which=s>0?"Upper ":"Lower ";
            put(which+"line end",Graphite,mirror(collar).Translate({164.,0,z}));
            put(which+"line band",Chrome,mirror(band).Translate({164.,0,z}));
            Loop raw={{164.,-190.8,z},{164.,-214.,z}};
            if(s>0)raw.insert(raw.end(),{{164.,-244.,z+6.},{165.,-263.,459.},
                 {118.,-270.,495.},{75.,-253.,509.},{35.,-170.,527.},{35.,-119.,527.}});
            else raw.insert(raw.end(),{{160.,-248.,z-3.},{141.,-258.,323.},
                   {99.,-250.,306.},{83.,-226.,306.},{83.,-190.,306.}});
            auto path=openSpline(raw,7);
            path[1]={164.,-196.,z};
            put(which+"side return",Seal,tube(path,10.45,18),proxy);
        }
        put("Low side stub",Chrome,mirror(turned(83.,306.,{{0.,182.5},{14.,182.5},{14.,185.},
                      {12.,186.},{12.,189.},{0.,189.}},36)));
        auto riser=deck(18.,-102.,46.,-68.,445.,533.,11.,2.5);
        auto inlet=mirror(turned(35.,527.,{{0.,84.},{13.,84.},{13.,108.},
                       {16.,109.},{16.,115.},{13.,118.},{0.,118.}},36));
        put("High side riser",Chrome,(riser+inlet)-cylinderY(142.,-125.,-49.,cx(),cz()));

        // The short forward stub appears with or without the aft module.
        // The long pipe visible on the stripped unit is obscured in the
        // installed configuration, so no routing is implied here.
        auto stub=turned(0.,0.,{{0.,137.4},{12.,137.4},{12.,143.},{9.,146.},
                  {9.,165.},{10.,167.},{10.,171.},{8.,172.},{0.,172.}},34);
        put("Forward pipe",Chrome,stub.Rotate(0,0,90.).Translate({0.,75.,403.}));
        auto lip=turned(0.,0.,{{0.,172.8},{7.6,172.8},{7.6,174.},{0.,174.}},28);
        put("Forward pipe cap",Graphite,lip.Rotate(0,0,90.).Translate({0.,75.,403.}),proxy);
    }

    void rearTop()const{
        // The local pair turns over the shoulder in the bulletin.
        // Termination is abbreviated. No vehicle harness or internals.
        put("Top connection bezel",Graphite,deck(-47.,66.,11.,91.,490.,536.,6.,2.));
        put("Top receptacle",Graphite,deck(38.,52.,98.,72.,505.,538.,6.,2.));
        for(int i=0;i<2;i++){
            const string index=std::to_string(i+1);
            double x=i?81.:55.,r=x-26.;
            put("Top plug "+index,Seal,cylinderY(11.,91.7,104.,52.-x,521.,32));
            put("Aft plug "+index,Datum,turned(x,521.,{{0.,72.7},{11.,72.7},
                {11.,78.},{12.,79.},{12.,83.},{10.,85.},{10.,91.},{0.,91.}},32));
            Loop arc={{x,91.8,521.}};
            for(int j=0;j<=28;j++){
                P p=polar(r,j*pi/28.);
                arc.emplace_back(26.+p.x,113.+p.y,521.+.12*p.y);
            }
            arc.emplace_back(52.-x,104.9,521.);
            put("Top sleeve "+index,Datum,tube(arc,6.9,16),proxy);
        }
    }

    void rearEnd()const{
        // The exposed right end is a stepped kidney-shaped cover, wholly
        // different from the more conical geared end. Keep the output
        // aperture clear and step around the projecting upper eye.
        const auto profile=roundCorners({{-78.,318.},{-72.,363.},{-43.,389.},
                 {-32.,408.},{-10.,428.},{-8.,444.},{41.,444.},{47.,408.},
                 {59.,404.},{86.,389.},{114.,391.},{127.,373.},{127.,314.},
                 {117.,299.},{63.,303.},{51.,284.},{44.,255.},{0.,253.},
                 {-34.,267.},{-42.,287.},{-69.,291.}},9.,5);
        auto plate=pad(profile,-211.,-205.,1.4).Rotate(90.);
        // A low continuous reveal around the edge of this panel.
        auto land=profile;
        for(P& p:land)p=P{18.,345.}+.944*(p-P{18.,345.});
        auto rim=sectionPrism(profile,209.,213.)-sectionPrism(land,208.,216.);
        Pieces cheeks{plate,rim,
               cylinderY(66.,210.,215.,0.,axle,64),
               pad(rect(-4.,402.,37.,437.,5.),-217.,-210.,2.).Rotate(90.),
               sectionPrism(roundCorners({{54.,372.},{90.,370.},{123.,360.},
                          {124.,366.},{57.,379.}},3.),210.,216.)};
        int n=0;
        for(P p:Poly{{-65.,311.},{-37.,282.},{32.,263.},{93.,309.},
                    {114.,377.},{50.,393.},{-19.,411.},{-64.,357.}}){
            cheeks.push_back(cylinderY(8.,205.,215.,p.x,p.y,24));
            cap("End panel head "+std::to_string(++n),{p.x,215.45,p.y},4.55,-90);
        }
        put("End register plate",Chrome,unite(cheeks)-cylinderY(59.,200.,225.,0.,axle,72));
        put("End index field",Graphite,pad(rect(1.,407.,32.,432.,4.),-218.7,-217.55,.45)
                 .Rotate(90.),proxy);
        // Blind plug at the canted upper shoulder. No contacts.
        auto frame=deck(-77.,162.,-41.,199.,430.,460.,7.,2.);
        auto step=deck(-71.,174.,-44.,202.,453.,468.,4.);
        put("End socket plinth",Chrome,(frame+step)-cylinderY(114.1,142.,208.,cx(),cz()));
        put("End socket",Graphite,deck(-72.,184.,-43.,213.,469.,487.,4.)+
            deck(-74.,193.,-41.,198.,468.7,489.,2.),proxy);
    }
    void jacketDetails()const{
        auto rib=[&](double inside,double outside,double a,double b,double y,double h){
            return sector(cx(),cz(),{{inside,y-h},{outside-.7,y-h},{outside,y-h+.7},
                     {outside,y+h-.7},{outside-.7,y+h},{inside,y+h}},a,b);
        };
        // Ladder-like external retainer crossing the two exposed window
        // seats on the forward face of 623625. End fasteners are visible
        // through real apertures.
        Pieces retainer{rib(139.,144.,146.,206.,-53.,16.5)};
        for(double y:{-67.,-39.})retainer.push_back(rib(142.,150.,147.,205.,y,2.));
        for(double a:{160.,171.,182.,192.})
            retainer.push_back(rib(142.,149.,a,a+1.7,-53.,15.));
        auto strap=unite(retainer);
        for(double z:{424.,314.})
            strap=strap-cylinderY(13.4,92.,204.,-53.,z,32).Rotate(0,0,90.);
        put("Jacket retainer",Sill,strap);
        put("Diagonal jacket lap",Seal,rib(142.9,145.,32.,63.,-102.,6.5));
        put("Crown jacket tab",Graphite,rib(138.8,143.2,39.,63.,73.,10.5));
        // Partial low hose return beneath the loose line in the donor.
        auto line=openSpline({{-155.,55.,341.},{-172.,55.,341.},{-185.,55.,341.},{-189.,57.,313.},
                    {-211.,98.,306.},{-238.,97.,325.},{-238.,97.,365.}},7);
        line[1]={-160.,55.,341.};
        line[line.size()-2]={-238.,97.,354.};
        put("Lower return",Seal,tube(line,9.,16),proxy);
        put("Return seat",Graphite,post(12.,365.8,382.6,-238.,97.),proxy);
        put("Lower cuff",Chrome,turned(0,0,{{9.9,157.},{11.4,157.},{11.4,162.},{9.9,162.}},28)
                   .Rotate(0,0,90.).Translate({0.,55.,341.}),proxy);
    }
    void make()const{
        if(front){
            accessory();
            frontLid();
            frontTerminal();
            jacket();
            jacketDetails();
            for(int s:{-1,1}){bridge(s);outboard(s);}
        }else{
            rearBox();
            rearEnd();
            rearWrap();
            rearSleeves();
            rearTop();
            for(int s:{-1,1})rearEars(s);
        }
        barrel();
        for(int s:{-1,1})bell(s);
    }
};
} // namespace

void addDriveUnits(Model& m){
    Unit{m,true}.make();
    Unit{m,false}.make();
    drivePump::add(m);
}
} // namespace p2
