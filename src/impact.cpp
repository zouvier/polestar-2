#include "p2/impact.hpp"
#include "p2/surface.hpp"
#include "extension_keeper.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2::impact {
namespace {
using profile::Recipe;
using profile::axis;
using openings::Plane;
using Pieces=std::vector<Part>;
constexpr const char* limits="32262382 and 31681549 studies. Beam orientation from an installed teardown. Local rail pattern estimated from a dented part and checked against US MY24 stock 240410 photos. Model dimensions only. No verified impact, towing or installation data";
constexpr V aft{1.,0.,0.};
constexpr double center=3350.,radius=3292.;
constexpr double width=594.;
constexpr double toeY=494.,toeZ=521.;
constexpr double seat=378.;
const Plane forward{{0.,0.,0.},aft};
std::string hand(double side){return side>0?" R":" L";}

// Rolled section in the radial plane. The offset web changes direction
// part-way across. Cut through both cells at the open ends of the beam.
Sweep crossBeam(){
    auto section=[](Poly q,double corner){
        auto p=roundCorners(q,corner,4);
        for(auto& v:p)v.x=radius-v.x;
        std::reverse(p.begin(),p.end());
        return p;
    };
    auto edge=section({{0.,420.},{3.95,420.},{3.95,443.},{48.5,443.},
                       {52.,446.5},{52.,518.},{49.,521.},{4.3,521.},{4.3,579.},{0.,579.}},1.45);
    auto lo=section({{4.5,446.6},{46.4,446.6},{48.3,448.5},{48.3,492.9},
                      {28.4,483.8},{4.5,492.9}},2.75);
    auto hi=section({{4.5,496.6},{28.5,487.7},{48.3,496.9},{48.3,515.8},
                      {46.8,517.4},{4.5,517.4}},2.38);
    return {"Front reinforcement",Alloy,center,std::asin(width/radius),
            std::move(edge),{std::move(lo),std::move(hi)}};
}
// Lower transverse member, 31681549 family. Preserve the separate
// feet and short arms. The bent member in the donor views is not a
// source for either the bow or the height in the car.
Sweep legBar(){
    double r=2220.;
    return {"Front lower crossmember",Alloy,124.+r,std::asin(659./r),
            rect(r-24.,237.,r,279.,3.1,5),{rect(r-21.1,240.,r-2.9,276.,1.95,4)}};
}
Solid curve(const Sweep& arc){
    auto revolve=[&](const Poly& p,double overshoot){
        double a=arc.halfAngle+overshoot;
        return Solid::Revolve({p},{96},2.*a/deg).Rotate(0.,0.,180.-a/deg)
                      .Translate({arc.cx,0.,0.});
    };
    auto body=revolve(arc.perimeter,0.);
    for(auto& p:arc.voids)body=body-revolve(p,.0032);
    return body;
}
void trimBeam(std::vector<openings::Slot>& out){
    // The upper flange rises toward each end. Two small reliefs and
    // holes interrupt the projecting lower lip, as seen on the loose bar.
    auto cut=[&](Poly path){
        out.push_back({forward,std::move(path),7.,198.});
    };
    cut(roundCorners({{-638.,537.},{-596.,560.},{-588.,577.},{-528.,569.},
          {-455.,551.},{-406.,541.},{-373.,539.},{373.,539.},{406.,541.},
          {455.,551.},{528.,569.},{588.,577.},{596.,560.},{638.,537.},
          {650.,610.},{-650.,610.}},4.8,6));
    for(double s:{-1.,1.}){
        cut(roundCorners({{s*260.,404.},{s*650.,404.},{s*650.,501.},
            {s*611.,475.},{s*577.,443.},{s*512.,432.},{s*386.,423.},{s*260.,417.}},5.,5));
        cut(rect(64.*s-34.,411.,64.*s+34.,435.,3.4,4));
    }
}
void mountings(Pieces& out);
void boxes(Pieces& out);
void lowBracket(Pieces& out);
void lowerFrame(Pieces& out);
} // namespace

std::vector<Sweep> bars(){return {crossBeam(),legBar()};}
std::vector<Part> fittings(){
    Pieces result;
    mountings(result);
    boxes(result);
    lowBracket(result);
    lowerFrame(result);
    extension::addKeepers(result);
    return result;
}
void drill(const std::string& name,std::vector<openings::Hole>& holes){
    double s=name.ends_with(" L")?-1.:1.;
    if(name=="Front lower crossmember"){
        for(double h:{-1.,1.})holes.push_back({{179.,h*330.,258.},aft,4.8,61.,36});
    }
    if(name.starts_with("Front lower beam tongue ")||name.starts_with("Front Beam receiver ")){
        double radius=name.starts_with("Front Beam receiver ")?5.25:5.;
        for(bool high:{false,true})
            holes.push_back({{receiverPinX,(mouthEdge-mouthWidth(s)*.5)*s,receiverZ(high)},
                             {0.,s,0.},radius,mouthWidth(s)*.5+3.,48});
    }
    if(name=="Front lower frame rear rail")
        for(double side:{-1.,1.})
            holes.push_back({{686.,283.*side,173.},{0.,0.,1.},5.2,18.,48});
    bool box=name.starts_with("Front extension box ");
    if(box||name.starts_with("Front extension side tab ")){
        for(double x:{304.,356.})holes.push_back({{x,s*585.,505.},{0.,s,0.},5.35,9.,48});
    }
    if(box||name.starts_with("Front beam upper cleat ")){
        for(auto p:Poly{{181.,510.},{181.,566.}})
            holes.push_back({{p.x,s*p.y,552.},{0.,0.,1.},5.6,11.,48});
    }
    if(box){
        for(auto p:Poly{{190.,493.},{209.,466.},{273.,453.},{290.,507.},{329.,507.},{349.,526.}})
            holes.push_back({{p.x,s*485.,p.y},{0.,s,0.},p.x==329.?8.:5.8,10.,48});
        for(auto p:Poly{{222.,516.},{257.,497.},{285.,497.},{337.,526.}})
            holes.push_back({{p.x,s*582.,p.y},{0.,s,0.},p.x==222.?8.:5.35,7.,44});
        for(auto p:Poly{{253.,510.},{291.,510.},{262.,562.},{323.,563.},{345.,507.}})
            holes.push_back({{p.x,s*p.y,549.},{0.,0.,1.},p.y==510.?8.4:5.8,7.,48});
        for(auto p:Poly{{181.,524.},{195.,568.},{279.,562.},{340.,561.},{296.,504.}})
            holes.push_back({{p.x,s*p.y,433.},{0.,0.,1.},p.y==561.?10.1:6.2,7.,48});
    }
    if(name=="Front reinforcement"){
        holes.push_back({{126.,toeY,toeZ},aft,17.,111.,88});
        holes.push_back({{68.,-137.,434.},aft,6.1,24.,40});
        holes.push_back({{68.,137.,434.},aft,7.9,24.,48});
    }
}
void windows(const std::string& name,std::vector<openings::Slot>& slots){
    if(name=="Front reinforcement")trimBeam(slots);
    if(name.starts_with("Front extension box ")){
        double s=name.ends_with(" L")?-1.:1.;
        for(auto v:std::vector<V>{{244.,537.,6.2},{354.,454.,8.6},{318.,526.,6.1}}){
            Plane frame{{v.x,s*484.,v.y},{0.,s,0.}};
            slots.push_back({frame,rect(-11.,-v.z,11.,v.z,2.,4),-7.,7.});
        }
        Plane top{{362.,s*516.,549.},{0.,0.,1.}};
        slots.push_back({top,rect(-5.,-10.,5.,10.,1.5),-8.,8.});
    }
}
static void emit(Model& m,const std::string& group,const Pieces& units,const char* basis){
    for(const auto& p:units){
        try{
            // A profile uses Y as the machining axis. Put its XZ
            // sketch on the datum and keep the transform right-handed.
            auto f=p.datum;
            auto part=profile::mesh(p.section).Transform({f.u,f.normal,-f.v,f.origin});
            bool frame=p.name.starts_with("Front lower frame ")||p.name.starts_with("Front lower beam tongue ");
            bool pin=p.name.starts_with("Front extension forward pin ")||p.name.starts_with("Front extension aft pin ");
            m.add(group,p.name,p.finish,openings::pierce(part,p.name),Print::Skip,
                  frame?"32329688 visual frame study. Steps, seat heights, sections and location inferred":
                  pin||extension::keeper(p.name)?extension::note:basis);
        }catch(const std::exception& e){throw std::runtime_error(p.name+" | "+e.what());}
    }
}

void add(Model& m){
    for(auto& arc:bars())
        m.add("End supports",arc.name,arc.finish,openings::pierce(curve(arc),arc.name),Print::Skip,limits);
    emit(m,"End supports",fittings(),limits);
}
void addReceivers(Model& m){
    emit(m,"Subframes",receivers(),
         "32395141 socket photographs and 32329688 frame study. Diagonals and unequal sockets inferred. Unmeasured hardware, widths and installation");
}
namespace {
P yz(double y,double z,double s){return {s*y,-z};}
Poly shape(Poly p,double s){
    for(auto& c:p)c=yz(c.x,c.y,s);
    if(s>0.)std::reverse(p.begin(),p.end());
    return p;
}
void slot(Recipe& part,Poly loop,double a,double b){
    part.cut.push_back({profile::Feature::Extrusion,std::move(loop),{},a,b});
}
Poly hexagon(double r,double phase){
    Poly p;
    for(int j=0;j<6;++j)p.push_back(polar(r,phase+pi*j/3.));
    return p;
}
// The loose beam in photo 3 is inverted. Locate the wider pair
// above the narrow pair. See tools/rail-study.py for held-out LH and
// RH camera checks. Car-frame offsets and bolt sizes are illustrative.
const std::array<P,4> pads{{{480.,583.},{594.,575.},{490.,402.},{578.,413.}}};
void hardware(Pieces& out,double s){
    int k=0;
    for(P p:pads){
        Plane f{{seat,p.x*s,p.y},aft};
        auto suffix=std::to_string(++k)+hand(s);
        auto& fastener=out.emplace_back(Part{"Front beam bolt "+suffix,Brake,f,{}}).section;
        fastener.turn({{0.,-4.2},{14.1,-4.2},{14.7,-3.7},{14.7,-1.6},{14.,-.34},
                {6.72,-.34},{6.72,26.5},{5.9,27.4},{0.,27.4}},64);
        fastener.extrude(hexagon(11.1,.6*k),-10.45,-3.75);
        auto& socket=out.emplace_back(Part{"Front beam nut "+suffix,Alloy,f,{}}).section;
        socket.turn({{0.,11.4},{13.8,11.4},{14.6,12.1},{14.6,13.7},{14.,14.2},{0.,14.2}},64);
        socket.extrude(hexagon(12.6,.2*k),13.5,23.5);
        socket.bore({{0.,9.},{9.,9.},{9.,11.4},{7.8,12.8},{7.8,22.6},
            {8.7,23.5},{8.7,24.},{0.,24.}},{},60);
    }
}
void mountings(Pieces& out){
    for(double s:{1.,-1.}){
        // The outboard flange is on the upper half of the foot. Only
        // the tow-eye side has the long tab below the square windows.
        Poly edge{{452.,565.},{454.,609.},{462.,621.},{473.,620.},{483.,607.},
                  {513.,581.},{565.,581.},{602.,599.},{617.,605.},{627.,599.},
                  {631.,578.},{631.,512.},{600.,509.},
                  {598.,421.},{593.,398.}};
        Poly sill=s>0.?Poly{{556.,355.},{534.,351.},{471.,391.},{453.,425.}}:
                           Poly{{570.,395.},{556.,407.},{513.,404.},{500.,385.},
                                {472.,383.},{455.,422.}};
        edge.insert(edge.end(),sill.begin(),sill.end());
        auto& plate=out.emplace_back(Part{"Front beam foot"+hand(s),Alloy,forward,{}}).section;
        plate.extrude(shape(roundCorners(edge,7.,5),s),seat,seat+4.2);
        for(auto p:pads)
            slot(plate,shape(rect(p.x-9.5,p.y-9.2,p.x+9.5,p.y+9.2,2.2,4),s),seat-1.,seat+6.);
        for(double y:{496.,548.})plate.bore(axis(5.65,seat-1.,seat+6.),yz(y,447.,s),40);
        for(auto p:Poly{{467.,609.},{617.,593.}})plate.bore(axis(4.45,seat-1.,seat+6.),yz(p.x,p.y,s),36);
        if(s>0.)plate.bore(axis(5.35,seat-1.,seat+6.),yz(543.,366.,s),36);
        auto& back=out.emplace_back(Part{"Front rail landing"+hand(s),Paint,forward,{}}).section;
        Poly shoe{{462.,588.},{468.,602.},{488.,605.},{584.,598.},{609.,594.},
                  {617.,578.},{599.,512.},{596.,452.},{601.,416.},{596.,400.},
                  {586.,393.},{489.,382.},{474.,388.},{470.,404.}};
        back.extrude(shape(roundCorners(shoe,12.,6),s),seat+5.2,seat+10.45);
        // Raised seating lands with a short tapered transition on both
        // sides of the stamping. Keep the receiver a separate part.
        for(auto p:pads){
            const auto c=yz(p.x,p.y,s);
            back.add.push_back({profile::Feature::Turning,
                {{0.,seat+4.54},{15.,seat+4.54},{17.4,seat+5.45},{17.4,seat+10.2},
                 {15.,seat+11.05},{0.,seat+11.05}},c,0.,0.,64});
            back.bore(axis(8.35,seat+3.,seat+12.),c,52);
        }
        auto opening=roundCorners({{481.,550.},{520.,554.},{551.,525.},{545.,467.},
                                   {485.,459.}},14.,8);
        slot(back,shape(opening,s),seat+3.,seat+12.);
        if(s>0.){
            back.bore(axis(5.46,seat+3.,seat+12.),yz(540.,572.,s),40);
            slot(back,shape(rect(542.5,427.,553.5,444.,5.4,8),s),seat+3.,seat+12.);
        }else{
            for(double y:{523.,551.})back.bore(axis(4.55,seat+3.,seat+12.),yz(y,405.,s),36);
            slot(back,shape(rect(548.4,419.,558.6,433.,5.,8),s),seat+3.,seat+12.);
            slot(back,shape(roundCorners({{521.,417.},{524.,421.},{532.,416.},{529.,412.}},
                                       2.1,5),s),seat+3.,seat+12.);
        }
        hardware(out,s);
    }
}

void lowBracket(Pieces& out){
    for(double s:{-1.,1.}){
        auto suffix=hand(s);
        auto& strut=out.emplace_back(Part{"Front lower beam leg"+suffix,Alloy,forward,{}}).section;
        strut.extrude(shape(rect(403.,232.,444.,284.,4.1,5),s),199.,lowerFace-.6);
        slot(strut,shape(rect(406.2,235.,440.8,281.,1.68,4),s),197.,lowerFace+1.);
        Plane shoe{{190.75,424.*s,0.},{1.,-.197*s,0.}};
        auto& cap=out.emplace_back(Part{"Front lower beam shoe"+suffix,Alloy,shoe,{}}).section;
        cap.extrude(shape(roundCorners({{-36.,234.},{-26.,229.},{25.,230.},{37.,244.},
               {37.,281.},{26.,291.},{-26.,291.},{-36.,282.}},6.,4),s),0.,2.8);
        // The removable leg terminates on the forward crossrail.
        // Keep the two established foot diagonals and hardware axes.
        auto& foot=out.emplace_back(Part{"Front lower beam landing"+suffix,Alloy,forward,{}}).section;
        foot.extrude(shape(rect(357.,222.,498.,290.,3.8,5),s),lowerFace,lowerFace+4.2);
        for(double lip:{222.,287.})
            foot.extrude(shape(rect(359.,lip,496.,lip+3.,1.,4),s),lowerFace-6.5,lowerFace+1.);
        for(bool high:{false,true}){
            auto p=lowerSite(s,high);
            if(high)slot(foot,shape(rect(p.x-9.1,p.y-7.1,p.x+9.1,p.y+7.1,6.9,6),s),
                         lowerFace-1.,lowerFace+6.);
            else foot.bore(axis(7.6,lowerFace-1.,lowerFace+6.),yz(p.x,p.y,s),52);
        }
        auto& flange=out.emplace_back(Part{"Front lower beam flange"+suffix,Alloy,forward,{}}).section;
        flange.extrude(shape(rect(406.9,226.,440.,230.8,1.8,4),s),280.,lowerFace-.6);
        slot(flange,shape(rect(409.,227.3,438.,229.6,.94,3),s),278.,lowerFace+1.);
        for(bool high:{false,true}){
            auto p=lowerSite(s,high);
            Plane frame{{lowerFace,s*p.x,p.y},aft};
            std::string prefix=high?"Front lower beam upper ":"Front lower beam lower ";
            auto& screw=out.emplace_back(Part{prefix+"bolt"+suffix,Brake,frame,{}}).section;
            screw.turn({{0.,-4.},{12.7,-4.},{13.3,-3.4},{13.3,-.9},{12.7,-.34},
                        {5.85,-.34},{5.85,23.5},{5.1,24.4},{0.,24.4}},60);
            screw.extrude(hexagon(10.25,.21),-10.6,-3.6);
            auto& lock=out.emplace_back(Part{prefix+"nut"+suffix,Alloy,frame,{}}).section;
            lock.turn({{0.,10.55},{12.35,10.55},{12.95,11.15},{12.95,12.8},{12.3,13.25},{0.,13.25}},60);
            lock.extrude(hexagon(10.5,.62),12.95,21.5);
            lock.bore({{0.,9.8},{7.1,9.8},{7.1,10.55},{6.42,11.3},{6.42,20.85},
                       {7.1,21.5},{7.1,22.5},{0.,22.5}},{},56);
        }
    }
}
// Frame study. The existing curved lower radiator support supplies
// the bottom skin and five forward seats. Register the last pair on
// the rear rail. Shallow sections fit between that skin and the held
// cradle. Their internal construction and the stepped feet are estimates.
void lowerFrame(Pieces& out){
    const Plane across{{0.,0.,0.},{0.,-1.,0.}},up{{0.,0.,0.},{0.,0.,1.}};
    auto member=[&](const std::string& label,const Plane& plane)->Recipe&{
        return out.emplace_back(Part{"Front lower frame "+label,Alloy,plane,{}}).section;
    };
    // Viewed along -Y the machining plane has sketch axes X and -Z.
    auto& front=member("front rail",across);
    front.extrude(shape(rect(324.9,196.9,369.,219.4,2.5,5),1.),-498.,498.);
    front.extrude(shape(rect(324.9,216.,369.,239.,2.4,5),1.),-354.,354.);
    slot(front,shape(rect(328.1,200.1,365.8,216.,1.5,4),1.),-501.,501.);
    slot(front,shape(rect(328.1,222.4,365.8,235.8,1.5,4),1.),-357.,357.);

    // One pressed web with transverse ribs. Leave individual rails
    // removable in the model. The loose assembly appears welded.
    Poly top{{370.,196.},{383.,196.},{399.,190.},{432.,186.5},
             {447.,186.5},{453.,190.7},{467.,190.7},{473.,189.},
             {488.,189.},{511.,184.5},{526.,184.5},{531.,188.7},
             {543.,188.7},{551.,186.6},{585.,186.6},{595.,185.8},
             {609.,181.1},{625.,180.4},{651.,180.4}};
    auto panel=top;
    for(auto it=top.rbegin();it!=top.rend();++it)panel.push_back({it->x,it->y-2.65});
    member("ribbed web",across).extrude(shape(roundCorners(panel,1.05,3),1.),-336.,336.);
    auto& rear=member("rear rail",across);
    rear.extrude(shape(rect(652.,166.8,698.,181.4,2.,4),1.),-392.,392.);
    slot(rear,shape(rect(655.,169.6,695.,178.6,1.,4),1.),-395.,395.);

    for(double s:{-1.,1.}){
        auto suffix=hand(s);
        // In the +Z setup the second sketch axis is -Y.
        auto& edge=member("tapered side"+suffix,up);
        auto side=roundCorners({{370.,340.},{370.,496.},{441.,500.},{463.,477.},
                       {545.,394.},{606.,393.},{651.,393.},{651.,340.}},6.,4);
        auto plan=[&](Poly p){
            for(auto& q:p)q.y*=-s;
            if(s>0.)std::reverse(p.begin(),p.end());
            return p;
        };
        edge.extrude(plan(side),192.3,198.);
        edge.extrude(plan(rect(397.,337.,649.,346.,1.4,4)),185.3,193.);
        edge.extrude(plan(rect(602.,337.,651.,345.,1.4,4)),179.,188.);
        auto channel=roundCorners({{379.,348.},{379.,486.},{438.,490.},{456.,469.},
                         {542.,386.},{603.,385.},{644.,385.},{644.,348.}},5.,4);
        slot(edge,plan(channel),194.8,200.);

        // Keep the original tongue IDs. These now describe the two
        // rear blocks of the wide frame, inside the unequal U sections.
        auto& tongue=out.emplace_back(Part{"Front lower beam tongue"+suffix,Alloy,forward,{}}).section;
        double inside=mouthEdge-mouthWidth(s)+5.55,outside=mouthEdge-5.55;
        tongue.extrude(shape(rect(inside,233.6,outside,287.6,3.,5),s),688.,743.5);
        // The two drills pass through the cheeks. Keep each bore
        // clear of its cell floor and ceiling across the open span.
        for(auto cell:Poly{{236.8,258.},{262.,284.4}})
            slot(tongue,shape(rect(inside+3.4,cell.x,outside-3.4,cell.y,1.4,4),s),694.,746.);
        auto step=roundCorners({{357.,182.2},{393.,182.2},{393.,221.},
              {424.,232.},{424.,243.},{396.,243.},{357.,226.}},3.,5);
        tongue.extrude(shape(step,s),674.,695.);
        slot(tongue,shape(roundCorners({{361.,186.},{389.,186.},{389.,223.},
              {411.,232.},{400.,232.},{361.,223.}},2.,4),s),671.,698.);
    }
}
void boxes(Pieces& out){
    // Two perforated hollow extensions. Reliefs in the flanges leave
    // the face of each extrusion visible behind the vertical wall.
    for(double s:{1.,-1.}){
        auto side=hand(s);
        auto& body=out.emplace_back(Part{"Front extension box"+side,Alloy,forward,{}}).section;
        body.extrude(shape(rect(483.,432.,584.,550.,7.,5),s),165.,seat-1.3);
        for(auto p:Poly{{435.4,483.},{486.3,546.6}})
            slot(body,shape(rect(486.3,p.x,580.7,p.y,4.,4),s),163.,seat);
        auto& crown=out.emplace_back(Part{"Front beam upper cleat"+side,Graphite,forward,{}}).section;
        auto upper=roundCorners({{481.4,530.},{481.4,551.3},{586.,551.3},{586.,530.},
                    {589.,530.},{589.,554.9},{477.9,554.9},{477.9,530.}},1.44,4);
        // Inboard face is relieved beside the towing receiver.
        for(auto& p:upper)if(p.x<500.&&p.y<541.)p.y+=11.;
        crown.extrude(shape(upper,s),121.,209.);
        auto& bottom=out.emplace_back(Part{"Front beam lower cleat"+side,Graphite,forward,{}}).section;
        auto lower=roundCorners({{499.,430.5},{586.,430.5},{586.,444.},
                    {589.,444.},{589.,427.2},{499.,427.2}},1.32,4);
        bottom.extrude(shape(lower,s),120.,209.);
        auto& wing=out.emplace_back(Part{"Front extension side tab"+side,Brake,forward,{}}).section;
        wing.extrude(shape(roundCorners({{585.4,492.},{588.3,492.},{588.3,548.},
                 {585.4,548.}},1.1,4),s),292.,seat-1.);
        // The installed side view shows the two bays of a short hollow
        // outrigger, with an open end above the lower row of fasteners.
        Plane stub{{334.,0.,533.},{0.,s,0.}};
        auto& arm=out.emplace_back(Part{"Front extension outrigger"+side,Alloy,stub,{}}).section;
        arm.extrude(rect(-42.,-13.,42.,13.,2.1,5),588.75,643.);
        for(double k:{-20.7,20.7})
            slot(arm,rect(k-19.1,-10.1,k+19.1,10.1,1.55,4),587.,644.);
        for(double x:{304.,356.}){
            Plane f{{x,0.,505.},{0.,s,0.}};
            auto& stud=out.emplace_back(Part{"Front extension "+std::string(x<316.?"forward":"aft")+" pin"+side,Brake,f,{}}).section;
            stud.turn({{0.,565.},{3.75,565.},{4.38,566.},{4.38,577.},{3.,577.},
                      {3.,580.65},{4.38,580.65},{4.38,589.},{10.7,589.},
                      {11.1,590.},{11.1,591.4},{10.55,592.4},{0.,592.4}},60);
            stud.extrude(hexagon(8.2,.26),592.,597.6);
        }
    }
    Plane receiver{{0.,toeY,toeZ},aft};
    auto& bore=out.emplace_back(Part{"Front tow eye sleeve R",Chrome,receiver,{}}).section;
    bore.turn({{11.3,82.},{18.9,82.},{21.5,84.4},{21.5,90.8},{20.,91.6},
                 {15.1,91.6},{15.1,159.},{14.,160.3},{10.1,160.3},
                 {10.1,83.4}},88);
}
} // namespace
Pieces receivers(){
    Pieces out;
    for(double s:{1.,-1.}){
        const auto end=hand(s);
        // Two stacked holes through a U socket, on the cradle side of
        // the removable joint. Both axial bolt pairs have the same
        // global slope. Mirroring a drilled flange would block one pair.
        auto& channel=out.emplace_back(Part{"Front Beam receiver"+end,Graphite,forward,{}}).section;
        double a=mouthEdge-mouthWidth(s),b=mouthEdge;
        auto section=roundCorners({{a,232.},{a,293.6},{b,293.6},{b,232.},
                     {b-4.4,232.},{b-4.4,288.8},{a+4.4,288.8},{a+4.4,232.}},1.9,5);
        channel.extrude(shape(section,s),702.,744.);
        // End pads belong on the forward bar. Preserve their labels
        // and the existing through paths in the lower leg feet.
        auto& rest=out.emplace_back(Part{"Front Receiver flange"+end,Alloy,forward,{}}).section;
        auto rim=roundCorners({{357.,226.},{363.,220.1},{485.,220.1},{498.,229.},
                              {498.,278.},{490.,289.},{357.,289.}},5.,5);
        rest.extrude(shape(rim,s),lowerFace+4.9,lowerFace+10.2);
        for(bool high:{false,true}){
            auto p=lowerSite(s,high);
            rest.bore(axis(7.7,lowerFace+3.,lowerFace+12.),yz(p.x,p.y,s),52);
        }
        // Complete both bores before appending hardware reallocates out.
        for(bool high:{false,true}){
            // Outboard head, inboard projecting end. Sizes and lock
            // details are schematic. Express axial depth inward.
            Plane location{{receiverPinX,s*mouthEdge,receiverZ(high)},{0.,-s,0.}};
            double w=mouthWidth(s);
            std::string label=high?"Front Receiver upper ":"Front Receiver lower ";
            auto& pin=out.emplace_back(Part{label+"pin"+end,Alloy,location,{}}).section;
            pin.turn({{0.,-3.15},{9.33,-3.15},{9.63,-2.35},{9.63,-1.05},
                      {8.56,-.75},{4.28,-.75},{4.28,w+11.75},{3.28,w+12.75},{0.,w+12.75}},48);
            pin.extrude(hexagon(8.05,.23),-10.75,-2.45);
            auto& nut=out.emplace_back(Part{label+"nut"+end,Graphite,location,{}}).section;
            nut.turn({{0.,w+.75},{9.12,w+.75},{9.12,w+2.75},{0.,w+2.75}},48);
            nut.extrude(hexagon(7.87,.33),w+1.95,w+10.35);
            nut.bore(axis(4.84,w-1.,w+12.),{},48);
        }
    }
    return out;
}
} // namespace p2::impact
