#include "divider.hpp"
#include "footwell.hpp"
#include "p2/assembly.hpp"
#include "p2/linkages.hpp"
#include "p2/seat.hpp"
#include "p2/floor.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"

namespace p2 {
std::vector<mats::Piece> mats::hardware(){
    std::vector<Piece> result;
    for(double y:centres){
        std::string prefix=y==centres[0]?"Inner mat ":"Outer mat ";
        auto part=[&](const std::string& label,Mat mat,Poly poly){
            manifold::mat3x4 frame{V{1.,0.,0.},V{0.,1.,0.},V{0.,0.,1.},V{x,y,height}};
            auto& p=result.emplace_back(Piece{prefix+label,mat,frame,{},{},{}});
            p.z.turn(poly,72);
        };
        part("floor pin",Graphite,{{0.,-8.12},{3.1,-8.12},{4.31,-7.2},{4.31,.29},{11.4,.29},{11.4,.77},
            {10.95,1.04},{4.64,1.04},{4.64,7.54},{5.88,8.32},{5.88,9.65},{5.49,10.28},{4.73,10.63},{0.,10.68}});
        part("socket",Seal,{{6.39,1.62},{9.26,1.62},{9.26,8.55},{13.1,8.55},{13.1,9.31},
            {12.55,10.06},{11.25,10.48},{9.02,10.48},{7.32,9.86},{6.34,9.15},{6.34,8.03},{5.36,7.12},
            {5.36,5.34},{6.39,4.53}});
        part("backing ring",Black,{{9.55,1.27},{12.5,1.27},{12.5,1.89},{9.55,1.89}});
    }
    return result;
}
namespace {
constexpr auto trim="Reconstructed trim surface. No fastening, load or fit data";
void footwells(Model& m){
    auto cloth=cabin::floor(true);
    m.add("Cabin trim","Carpet",Seal,openings::pierce(adaptiveBand(cloth.faces,.17),cloth.name),Print::Skip,trim);
    auto liner=sectionPrism(roundCorners({{1204,247},{1249,306},{1246,348},
          {1220,443},{1215,492},{1198,492},{1202,333}},5.),-512.,512.);
    m.add("Cabin trim","Upper footwell",Sill,liner,Print::Skip,trim);
    constexpr auto basis="MY24 manual and textile set 31693058. Pin locations, mat edges and snap sections estimated. No retention or pedal travel data";
    for(auto& p:mats::hardware()){
        auto part=profile::mesh(p.z).Rotate(90.,0.,0.).Translate(p.frame[3]);
        m.both("Cabin trim",p.label,p.finish,part,Print::Skip,basis);
    }
    for(bool back:{false,true})for(int side:{-1,1}){
        Poly path;
        if(back)path={{2366.,174.},{2618.,174.},{2618.,560.},{2366.,560.},
                      {2366.,515.},{2402.,515.},{2402.,245.},{2366.,245.}};
        else if(side<0)path={{1297.,180.},{1530.,176.},{1756.,167.},{1756.,588.},{1377.,588.},
                             {1377.,490.},{1297.,490.}};
        else path={{1296.,208.},{1365.,176.},{1586.,174.},{1756.,167.},{1756.,588.},
                   {1577.,588.},{1394.,567.},{1325.,538.},{1296.,496.}};
        auto outline=roundCorners(path,back?19.:26.,10);
        std::string name=back?"Rear mat":"Foot mat";
        auto suffix=side>0?" R":" L";
        auto at=[&](P p){
            double y=side*p.y;
            return V{p.x,y,cabin::finish(p.x,y)+8.2};
        };
        auto mat=drape(outline,9.,at,{0,0,6.});
        if(!back)for(double y:mats::centres)
            mat-=Solid::Cylinder(25.,9.77,9.77,{72}).Translate({mats::x,side*y,323.});
        m.add("Cabin trim",name+suffix,Sill,mat,Print::Skip,basis);
        // Sewn edging is removable with the mat, separate from the fitted carpet.
        std::vector<V> seam;
        for(size_t j=0;j<outline.size();++j){
            auto a=outline[j],b=outline[(j+1)%outline.size()],u=normalize(b-a);
            auto t=normalize(a-outline[(j+outline.size()-1)%outline.size()]);
            auto v=normalize(outline[(j+2)%outline.size()]-b);
            auto outside=[](P q){return P{q.y,-q.x};};
            P start=a+2.5*outside(normalize(t+u)),end=b+2.5*outside(normalize(u+v));
            int steps=std::max(1,int(std::ceil(length(b-a)/8.)));
            for(int k=0;k<steps;++k)seam.push_back(at(start+(end-start)*(double(k)/steps))-V{0.,0.,2.5});
        }
        m.add("Cabin trim",name+" binding"+suffix,Seal,tube(seam,2.12,16,true),Print::Skip,basis);
    }
}
// The side supports are a packaging estimate. Keep the pan, flanges
// and both boards intact. Only the new shoes and clips have screw seats.
struct RailSeat {
    const char* name;
    V origin; // head bearing centre on the right
    bool rear;
    Solid place(const Solid& s,int hand=1) const {
        // Rotate each fastener into place. A reflection would reverse its lead.
        return (rear?s.Rotate(0.,90.,0.):s.Rotate(180.,0.,0.))
            .Translate({origin.x,hand*origin.y,origin.z});
    }
};
const RailSeat seats[]{
    {"Inner", {3442.,452.,582.},false},
    {"Outer", {3422.,485.5,582.},false},
    {"End",   {4375.,506.,607.},true}
};

// Six nominal 6 x 20 screws. The shallow helical pairing is illustrative,
// with a one mm pitch and radial relief. No thread form or grade is known.
Solid railThread(bool pocket){
    Bands rows;
    for(int j=56;j<=(pocket?168:160);++j){
        double z=j/8.;
        auto& row=rows.emplace_back();
        for(int i=0;i<24;++i){
            double turn=i/24.;
            double flank=std::abs(std::remainder(z-turn,1.));
            double r=2.5+.5*clamp((.4375-flank)/.375)+(pocket?.18:0.);
            auto q=polar(r,2.*pi*turn);
            row.push_back({q.x,q.y,z});
        }
    }
    return loftRings(rows);
}
Solid railScrew(){
    auto head=Solid::Cylinder(5.,5.6,5.6,{36}).Translate({0.,0.,-5.});
    auto drive=Solid::Cylinder(3.5,2.9,2.9,{6}).Translate({0.,0.,-5.5});
    auto stem=Solid::Cylinder(7.5,3.,3.,{24});
    return (head-drive)+stem+railThread(false);
}

// Clip returns capture the uncut sheet edge and index in the existing
// seam. The opposing end folds limit longitudinal travel. These are
// installed envelopes, with no inference about assembly or spring force.
Solid railClip(bool rear){
    std::vector<Solid> pieces;
    auto plate=[&](double x,double y,double u,double v,double z,double h){
        pieces.push_back(box({(x+u)/2.,(y+v)/2.,(z+h)/2.},{u-x,v-y,h-z}));
    };
    auto fold=[&](double x,double u,double y,double v,double dx,double dy){
        plate(x,y,u,v,555.7,560.);
        plate(x+std::min(dx,0.),y,u+std::max(dx,0.),v+dy,555.7,556.5);
    };
    double a=rear?4292.:3390.,b=rear?4353.:3474.;
    // Two separated upper ledges support the shoe across the raised rib.
    plate(a+1.,445.,b-1.,458.,559.4,574.);
    plate(a+1.,rear?484.:480.,b-1.,504.,559.4,574.);
    for(double x:{a+4.,b-8.})plate(x,451.,x+4.,500.,564.,573.);
    double slot=rear?4314.:3446.;
    fold(slot,slot+20.,442.2,443.,0.,8.);
    plate(slot,442.2,slot+20.,450.,559.2,562.);
    if(!rear){
        // The inboard toe steps onto the forward pan flat. Leave space
        // for the raised flute in the separate side pressing.
        plate(3360.,444.,3402.,453.,559.,563.);
        plate(3362.,402.,3372.,450.,559.,563.);
        plate(3362.,402.,3372.,413.,558.5,560.);
        plate(3392.,500.,3472.,506.,558.5,561.);
        fold(3360.,3360.8,445.,452.,8.,0.);
    }else{
        // Run a thin tongue below the tie panel. The socket rises on
        // its forward side and seats against the transverse return.
        plate(4336.,447.,4407.,511.,558.8,560.2);
        plate(4401.,450.,4405.,509.,558.5,559.5);
        plate(4356.,500.,4402.,509.,558.5,559.5);
        // Spread the inner and outer toes on separate flange flats.
        plate(4272.,451.,4300.,465.,559.4,564.);
        plate(4274.,460.,4284.,464.,558.5,561.);
        plate(4296.,503.,4320.,520.,559.3,564.);
        plate(4298.,515.,4318.,520.,558.5,560.);
        fold(4406.2,4407.,451.,467.,-8.,0.);
        // Carry the return from below as well as locating its end face.
        plate(4375.5,500.,4385.,511.,587.,597.);
        pieces.push_back(sectionPrism({{4336.,564.},{4344.,573.},{4354.,573.},
            {4384.,595.},{4384.,615.},{4398.,615.},{4398.,591.},
            {4352.,566.},{4349.,564.}},499.,513.));
    }
    return unite(pieces);
}
Solid loadFloorSupport(){
    std::vector<Solid> ribs;
    // A thin inboard lip clears the tub rim. Widen it at the forward ear.
    Poly cap{{3390.,451.},{3412.,446.},{3426.,409.},{3442.,401.},
        {3458.,409.},{3476.,445.},{3530.,445.},{3590.,441.},{3808.,441.},
        {3840.,450.},{4076.,450.},{4120.,443.},{4310.,443.},{4376.,455.},
        {4383.,476.},{4383.,497.},{3390.,497.}};
    ribs.push_back(prism(roundCorners(cap,8.),632.5,1.75));
    // The bearing strips meet both undersides at the same level.
    for(auto [a,b]:Poly{{3404.,3548.},{3570.,3774.},{3828.,4060.},{4106.,4350.}}){
        ribs.push_back(prism(rect(a,453.,b,461.,3.),634.,1.));
        ribs.push_back(prism(rect(a,476.,b,491.,5.),634.,1.));
    }
    // Open channel along the tub edge, with a shallower bridge behind
    // the central stay to leave the space under the side pocket open.
    Poly web=roundCorners({{3395.,633.},{3395.,613.},{3420.,604.},{3490.,604.},
        {3540.,615.},{3800.,615.},{3840.,604.},{3910.,604.},{3940.,618.},
        {4280.,618.},{4356.,606.},{4381.,606.},{4381.,633.}},7.);
    ribs.push_back(sectionPrism(web,471.,474.));
    ribs.push_back(sectionPrism(web,493.,496.));
    auto crossWeb=[&](double x,double width,const Poly& yz){
        ribs.push_back(sectionPrism(roundCorners(yz,2.),-x-width,-x).Rotate(0.,0.,90.));
    };
    for(double x:{3401.,3518.,3580.,3642.,3704.,3766.,3828.,3931.,3996.,
                  4061.,4126.,4191.,4256.,4321.,4360.})
        crossWeb(x,2.6,{{472.,633.5},{472.,620.},{479.,625.},{488.,625.},
                      {495.,620.},{495.,633.5}});
    // Retain the centre foot on the outer flat. Spread the ends onto
    // the clip shoulders so the board strips fall between the bearings.
    for(auto [x,end]:Poly{{3390.,3474.},{4292.,4353.}}){
        ribs.push_back(prism(rect(x,444.,end,505.,2.),574.,8.));
        for(double station:{x+10.,end-12.})
            crossWeb(station,4.,{{446.,580.},{471.,605.},{471.,633.5},
                                {496.,633.5},{496.,591.},{503.,580.}});
    }
    {
        double x=3885.;
        ribs.push_back(prism(rect(x-24.,500.,x+24.,510.,4.),558.5,4.5));
        ribs.push_back(prism(rect(x-23.,487.,x+23.,511.,4.),562.,4.));
        ribs.push_back(sectionPrism(roundCorners({{x-17.,564.},{x-22.,610.},
            {x-22.,633.},{x+22.,633.},{x+22.,610.},{x+17.,564.}},3.),490.,494.));
        for(double dx:{-17.,14.})
            crossWeb(x+dx,3.,{{472.,633.5},{473.,608.},{478.,588.},{489.,564.},{507.,564.},
                              {507.,572.},{495.,587.},{495.,633.5}});
    }
    // Transverse return and the aft screw land.
    crossWeb(4375.,9.,{{471.,633.5},{471.,607.},{483.,597.},{513.,597.},
                     {517.,603.},{517.,617.},{500.,617.},{495.,633.5}});
    auto body=unite(ribs);
    for(const auto& seat:seats)
        body-=seat.place(Solid::Cylinder(12.,3.4,3.4,{32}).Translate({0.,0.,-1.}));
    return body;
}
void railMounts(Model& m){
    constexpr auto note="Estimated cargo rail mounting pair. Dimensions, attachment, load and fit unknown";
    const auto front=railClip(false),rear=railClip(true);
    const auto screw=railScrew(),bore=railThread(true);
    for(int hand:{1,-1}){
        const std::string side=hand>0?" R":" L";
        auto clip=hand>0?front:mirror(front);
        auto end=hand>0?rear:mirror(rear);
        for(const auto& seat:seats){
            (seat.rear?end:clip)-=seat.place(bore,hand);
            m.add("Cargo",std::string(seat.name)+" floor rail screw"+side,Graphite,
                  seat.place(screw,hand),Print::Skip,note);
        }
        m.add("Cargo","Front floor rail clip"+side,Alloy,clip,Print::Skip,note);
        m.add("Cargo","Rear floor rail clip"+side,Alloy,end,Print::Skip,note);
    }
}
void loadArea(Model& m){
    auto add=[&](std::string name,Mat mat,Solid part,const std::string& evidence=trim){
        m.add("Cargo",name,mat,part,Print::Skip,evidence);
    };
    auto pair=[&](std::string name,Mat mat,Solid shape,const std::string& evidence=trim){
        m.both("Cargo",name,mat,shape,Print::Skip,evidence);
    };
    divider::build(m);
    auto well=cabin::lowerTub();
    add(well.name,Fabric,adaptiveBand(well.faces,.092),
        "Underfloor insert. Nominal shelf dimensions from later Polestar diagram. Installed location and moulding depth provisional");
    // Leave room for the individual backrests and the through-load
    // door. A separate short transition joins the lower cargo deck.
    auto ramp=sectionPrism(roundCorners({{3159.,581.},{3198.5,615.},{3358.,615.},
        {3367.,666.},{3230.,682.},{3222.,675.},{3203.,679.},{3192.,674.},
        {3185.,662.},{3185.,643.},{3181.,625.},{3173.,605.},{3161.,589.}},3.),-492.,492.);
    // Relieve each run on the same axis, stopping before the central split.
    auto p=seat::carpetLine;
    auto groove=[&](double y0,double y1){return cylinderY(1.90,y0,y1,p.x,p.z,72);};
    add("Seatback transition",Fabric,ramp-groove(-491.,-120.)-groove(-116.,491.));
    // A separate return over each split covers the change of level.
    // Its width, section and path approximate the soft carpet in photos.
    for(int side:{-1,1}){
        bool left=side<0;
        double y0=left?-491.:-116.,y1=left?-120.:491.;
        auto strip=roundedPlate(rect(-55.,y0,0.,y1,3.),-2.4,2.4,1.8);
        // Taper the shoulders of the return within the existing radius.
        // Keep the crease tip, the upper carpet surface and the free end.
        strip=strip.Warp([](V& q){
            double tail=clamp((q.x+1.8)/1.8);
            double flank=clamp((std::abs(q.z)-.6)/.7);
            q.x-=.22*tail*flank;
        });
        // Relief under the lower lip of the through-load door. This
        // section must leave room for the independently moving door.
        if(!left)strip=strip-prism(rect(-62.,-65.5,-12.,103.5,4.),-5.,10.);
        add(left?"Backrest carpet lip L":"Backrest carpet lip R",Fabric,
            strip.Rotate(0.,seat::carpetStart,0.).Translate(seat::carpetLine),
            "Illustrative carpet fold. No retention, strength or measured travel data");
    }
    // From floor level the inboard wall follows the 100 cm portion
    // before stepping out into the side pockets at 130 cm.
    struct Row{double x,y,h;};
    const Row limits[]={{3384,500,1073},{3430,500,1078},{3770,500,1078},
          {3890,500,1078},{3930,510,1078},{3956,560,1070},{3986,626,1058},
          {4009,650,1049},{4207,650,973},{4234,638,950},{4295,558,892},
          {4330,538,851},{4390,526,790}};
    Bands rails;
    Poly outline{{3370,471.5}};
    for(auto p:limits){
        auto& ring=rails.emplace_back();
        double side=p.y;
        outline.emplace_back(p.x,side-2.);
        for(auto q:rect(side,584.,side+36.,p.h,12.,5))
            ring.emplace_back(p.x,q.x,q.y);
    }
    pair("Side liner",Sill,loftRings(rails),
           "US MY24 cargo drawing E and F at floor height. Transitions and stations estimated");
    outline.emplace_back(4390,471.5);
    pair("Side pocket shelf",Fabric,prism(outline,635.,31.));
    pair("Load floor support",Sill,loadFloorSupport(),
         "Estimated cargo rails and bearing faces. Handed details, loads and physical fit unknown");
    railMounts(m);
    // The shelf rotates between fixed side ledges. Leaving it as wide
    // as the floor makes it cut through the upper opening as the lid rises.
    pair("Shelf support",Seal,roundedPlate(rect(3410,361.,3852,528.,15),1080.,1115.,5.));
    add("Seatback top valance",Sill,roundedPlate(rect(3365,-512.,3441,512.,19),1117.,1138.,8.));
    pair("Shelf pivot cover",Sill,roundedPlate(roundCorners({{3446,372},{3446,515},
         {3804,518},{3840,460},{3868,392},{3832,387},{3590,372}},12.),1117.,1138.,6.));
    pair("Shelf spindle",Graphite,cylinderY(6.,361.5,370.,3475.,1127.,28));
    Poly table{{3459.,-342.},{3459.,342.},{3490.,359.},{3591.,363.},{3820.,378.},
         {3967.,387.},{4034.,364.},{4066.,320.},{4066.,-320.},{4034.,-364.},
         {3967.,-387.},{3820.,-378.},{3591.,-363.},{3490.,-359.}};
    auto shelf=roundedPlate(roundCorners(table,25.),1117.,1139.,9.);
    add("Parcel shelf",Sill,shelf,
        "US MY24 450 mm from load floor to underside. Outline, installation and thickness estimated");
    pair("Parcel shelf insert",Cabin,roundedPlate(roundCorners({{3484,22},{3484,323},
         {3642,331},{3878,345},{4016,318},{4016,22}},43.),1109.5,1116.,2.8));
    pair("Parcel shelf strap point",Sill,ovalBox({3991.,350.,1143.},{23.,18.,6.8},2.8));
    // Visible right-side cargo net and its narrow elastic rim.
    auto netFrame=rect(4014,679,4202,850,19.);
    Loop edge;for(auto p:netFrame)edge.emplace_back(p.x,628.,p.y);
    add("Pocket net binding",Seal,tube(edge,5.,12,true));
    std::vector<Solid> netting;
    for(int k=0;k<11;k++){
        double t=k*15.7;
        netting.push_back(capsule({4030.+t,628.,688.},{4030.+t,628.,841.},1.8,12));
    }
    for(int k=0;k<10;k++){
        double t=k*15.;
        netting.push_back(capsule({4021.,628.,697.+t},{4195.,628.,697.+t},1.8,12));
    }
    add("Pocket net",Sill,unite(netting));
    // The threshold sits below the closed hatch and above the cargo
    // floor. Tuck the outer ends forward alongside the bulb.
    auto curve=[](Solid s){
        return s.Warp([](V& p){
            double k=std::abs(p.y)/473.;
            p.x-=(32.*k*k+8.*std::pow(k,12.))*clamp((p.x-4392.)/49.);
        });
    };
    auto sill=sectionPrism(roundCorners({{4392.,611.},{4412.,611.},{4435.,697.},
             {4440.,740.},{4439.,768.},{4412.,772.},{4398.,768.},{4392.,733.}},9.),-475.,475.);
    auto pass=prism(rect(4398,-53,4449,53,14.),743.,54.);
    // Local opening for the recessed striker and space beneath the
    // existing threshold for the slotted ends. The outer ribs stay put.
    auto cup=prism(rect(4395.1,-69.7,4450.,69.7,2.4),710.,85.);
    auto ends=prism(rect(4397.9,-128.,4450.,128.,2.2),707.,36.);
    add("Threshold",Sill,curve(sill-pass)-(cup+ends));
    for(int i=0;i<11;i++){
        double y=82.+36.*i;
        pair("Threshold rib "+std::to_string(i+1),Graphite,curve(
                 roundedPlate(rect(4403,y-1.6,4433,y+1.6,1.4),772.55,774.,.61)));
    }
}
} // namespace
void cabin::writeCargoSections(const fs::path& folder,const Model& interior){
    // Use the same posed, precision-limited section writer as all
    // component cuts. A nominal rectangular blank would lose the recess,
    // the separate pocket shelves and the slight rise over the seatbacks.
    Model deck,side;
    for(const auto& p:interior.parts){
        if(p.group=="Cargo")deck.parts.push_back(p);
        if(p.group=="Cargo"||p.group=="Rear seats"||p.group=="Backrest R"
            ||p.group=="Ski hatch"||p.group=="Rear armrest"||p.group=="Centre restraint")
            side.parts.push_back(p);
    }
    const double z=658.25,y=divider::bandStation;
    Json meta{{"units","mm"},{"fit_verified",false},{"scope","Carpet, right seatback and cargo trim only. No body aperture or load rating."},
        {"sections",Json::object()}};
    auto cut=[&](std::string name,const Model& shape,char axis,double station,const links::Settings& pose){
        auto current=shape;
        if(!pose.empty())links::pose(current,pose);
        auto file=name+".dxf";
        writeSectionSet(folder/file,current,axis,station);
        meta["sections"][name]={{"file",file},{"axis",std::string(1,axis)},{"station_mm",station},{"settings",pose}};
    };
    cut("floor",deck,'z',z,{});
    cut("stowed",side,'y',y,{});
    cut("divider",side,'y',y,{{"divider",divider::travel}});
    cut("folded",side,'y',y,{{"backrest-l",seat::fold},{"backrest-r",seat::fold}});
    writeJson(folder/"index.json",meta);
}
void addCabinLiners(Model& m){footwells(m);loadArea(m);}
} // namespace p2
