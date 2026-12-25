#include "door_latch.hpp"
#include "bonnet_catch.hpp"
#include "divider.hpp"
#include "console.hpp"
#include "seat_trim.hpp"
#include "p2/door_check.hpp"
#include "p2/uprights.hpp"
#include "p2/seat.hpp"
#include "p2/headlining.hpp"
#include "p2/seat_tracks.hpp"
#include "p2/linkages.hpp"
#include "p2/mirrors.hpp"
#include "p2/assembly.hpp"
#include <cmath>
#include <stdexcept>
#include <set>

namespace p2::links {
namespace {
Json xyz(V p){return {p.x,p.y,p.z};}
Rigid product(Rigid t,Rigid m){
    return {t.w*m.q+m.w*t.q+cross(t.q,m.q),t.w*m.w-dot(t.q,m.q),t.apply(m.shift)};
}
Rigid about(V pivot,V axis,double angle){
    Rigid t;
    t.q=normalize(axis)*std::sin(.5*angle*deg);
    t.w=std::cos(.5*angle*deg);
    t.shift=pivot-t.rotate(pivot);
    return t;
}
// An axial joint has a stationary socket and one carried by the closure.
// Give the plunger and barrel the same angular change but anchor each
// at its own end. This avoids a length change of either solid.
Rigid strut(V base,V end,V nextEnd,bool plunger){
    auto a=normalize(end-base),b=normalize(nextEnd-base);
    double d=std::clamp(dot(a,b),-1.,1.);
    if(d<-.999999)throw std::logic_error("Reversed support");
    Rigid t;
    t.w=std::sqrt((1.+d)*.5);
    t.q=cross(a,b)/(2.*t.w);
    t.shift=plunger?nextEnd-t.rotate(end):base-t.rotate(base);
    return t;
}
// With the lid angle given, its two pivots must remain a rotated
// chord apart. Translate one circle by that chord, then intersect it
// with the other. Keep the branch containing the closed joint.
Rigid bonnet(double angle){
    auto m=about(V{0.},{0.,1.,0.},angle);
    auto A=hoodFootA,B=hoodFootB,C=hoodEndA,D=hoodEndB;
    V chord=D-C,axis=B-A-m.rotate(chord);
    double separation=length(axis);
    if(separation<1.e-9)throw std::logic_error("Singular hinge axis");
    auto u=axis/separation,v=cross(u,V{0,1,0});
    double x=(dot(C-A,C-A)-dot(D-B,D-B)+sqr(separation))/(2.*separation);
    double h2=dot(C-A,C-A)-x*x;
    if(h2<=0.)throw std::logic_error("Hood hinge past limit");
    double branch=dot(cross(B-A-chord,V{0,1,0}),C-A);
    m.shift=A+x*u+std::copysign(std::sqrt(h2),branch)*v-m.rotate(C);
    if(std::abs(length(m.apply(C)-A)-length(C-A))>1.e-7||
       std::abs(length(m.apply(D)-B)-length(D-B))>1.e-7)
        throw std::logic_error("Hood arm changed length");
    return m;
}
void check(const std::string& name,double angle){
    auto it=channels().find(name);
    if(it==channels().end())throw std::invalid_argument("Unknown motion "+name);
    if(!(angle>=0.&&angle<=it->second.maximum))throw std::invalid_argument("Value outside study range for "+name);
}
V hand(V p,bool left){return left?mirrorY(p):p;}
} // namespace

V Rigid::rotate(V p)const{return p+2.*cross(q,cross(q,p)+w*p);}
V Rigid::apply(V p)const{return rotate(p)+shift;}
manifold::mat3x4 Rigid::matrix()const{
    return {rotate({1,0,0}),rotate({0,1,0}),rotate({0,0,1}),shift};
}
Json Rigid::json()const{return {{"q",{q.x,q.y,q.z,w}},{"mm",xyz(shift)}};}

const std::map<std::string,Motion>& channels(){
    static const std::map<std::string,Motion> list{
        {"divider",{"Grocery divider",divider::travel,"Recessed hinges and folding side straps. Estimated positions and angle."}},
        {"usb-inner",{"USB media lid",tunnel::usbTravel,"Approximate fold of the cover with white-ringed port.","deg"}},
        {"usb-outer",{"USB charging lid",tunnel::usbTravel,"Approximate fold of the passenger-side USB cover.","deg"}},
        {"mirror-l",{"Mirror fold L",mirrors::trialFold,"Estimated housing fold. Fixed camera. Neither pivot nor stop measured.","deg","front-door-l"}},
        {"mirror-r",{"Mirror fold R",mirrors::trialFold,"Estimated housing fold. Fixed camera. Neither pivot nor stop measured.","deg","front-door-r"}},
        {"front-window-l",{"Front window L",100.,"Estimated cylindrical path. Percentage of trial stroke.","%","front-door-l"}},
        {"front-window-r",{"Front window R",100.,"Estimated cylindrical path. Percentage of trial stroke.","%","front-door-r"}},
        {"rear-window-l",{"Rear window L",100.,"Partial lowering per earlier owner accounts. Stroke estimated.","%","rear-door-l"}},
        {"rear-window-r",{"Rear window R",100.,"Partial lowering per earlier owner accounts. Stroke estimated.","%","rear-door-r"}},
        {"front-door-l",{"Front door L",67.,"Earlier LRDM measured opening angle. Hinge line inferred."}},
        {"front-door-r",{"Front door R",67.,"Earlier LRDM measured opening angle. Hinge line inferred."}},
        {"rear-door-l",{"Rear door L",65.,"Two photo estimates. Stop, brackets and hinge line unverified."}},
        {"rear-door-r",{"Rear door R",65.,"Two photo estimates. Stop, brackets and hinge line unverified."}},
        {"armrest",{"Console lid",tunnel::liftDegrees,"Estimated axis and lift. The arm pad follows the lid."}},
        {"armrest-slide",{"Armrest slide",100.,"Forward along the lid. Provisional travel and runner profiles.","%","armrest"}},
        {"cup-insert",{"Cup holder lift",100.,"Removable holder and clip model. Raise the console lid fully first.","%"}},
        {"front-seat-l",{"Front seat L",100.,"Rearward from the forward study position along the runners. Stroke is provisional.","%"}},
        {"front-seat-r",{"Front seat R",100.,"Rearward from the forward study position along the runners. Stroke is provisional.","%"}},
        {"visor-l",{"Left visor",100.,"Lower to 50%, then swing to side. Estimated hinges and stops.","%"}},
        {"visor-r",{"Right visor",100.,"Lower to 50%, then swing to side. Estimated hinges and stops.","%"}},
        {"vanity-l",{"Left vanity lid",overhead::visor::lid,"Trial lid hinge with visor down in front.","deg","visor-l"}},
        {"vanity-r",{"Right vanity lid",overhead::visor::lid,"Trial lid hinge with visor down in front.","deg","visor-r"}},
        {"thigh-l",{"Thigh support L",100.,"Manual extension on the left front seat. Trial stroke along the guides.","%","front-seat-l"}},
        {"thigh-r",{"Thigh support R",100.,"Manual extension on the right front seat. Trial stroke along the guides.","%","front-seat-r"}},
        {"backrest-l",{"Left backrest",seat::fold,"Narrow side. Independent fold about a provisional transverse pivot."}},
        {"backrest-r",{"Right backrest",seat::fold,"Wide side. Close the ski passage first. Pivot and rotation estimated."}},
        {"passage",{"Ski passage",100.,"With the wide backrest upright. A coordinated display of the armrest, hatch and head restraint.","%","backrest-r"}},
        {"charge-flap",{"Charge door",98.,"Approximate concealed hinge and relief. No insertion or clearance datum."}},
        {"hood",{"Hood",58.,"Four-bar estimate based on donor images. No measured pivots or opening specification."}},
        {"liftback",{"Liftback",60.,"Trial hinge and shelf motion. Earlier measured open latch height is a comparison only."}}
    };
    return list;
}
std::string track(const Part& p){
    auto& n=p.name;
    std::string side=n.ends_with(" L")?"-l":"-r";
    if(p.group=="Overhead"&&n.starts_with("Visor ")){
        if(n.starts_with("Visor retainer ")||n.starts_with("Visor hinge plate "))return "";
        if(n.starts_with("Visor hinge elbow "))return "visor"+side+"/elbow";
        return (n.starts_with("Visor vanity lid ")?"vanity":"visor")+side;
    }
    if(p.group=="Mirrors"&&mirrors::folds(n))return "mirror"+side;
    if(p.group=="Centre console"){
        if(n=="Charging cover inner")return "usb-inner";
        if(n=="Charging cover outer")return "usb-outer";
        if(tunnel::onSlide(n))return "armrest-slide";
        if(tunnel::onLid(n))return "armrest";
        if(tunnel::onInsert(n))return "cup-insert";
    }
    if(p.group=="Front seats"&&seat::onExtension(n))return "thigh"+side;
    if(p.group=="Front seats")return tracks::moves(n)?"front-seat"+side:"";
    if(p.group=="Backrest R")return "backrest-r";
    if(p.group=="Backrest L")return "backrest-l";
    if(p.group=="Centre restraint")return "passage/head";
    if(p.group=="Door hardware"&&n.find("door latch fork ")!=std::string::npos)
        return (n.starts_with("Front")?"front-door":"rear-door")+side+"/fork";
    if(p.group=="Door hardware"&&n.find("door check ")!=std::string::npos){
        std::string door=n.starts_with("Front")?"front-door":"rear-door";
        if(n.find("strap")!=std::string::npos)return door+side+"/strap";
        if(n.find("swivel")!=std::string::npos)return door+side+"/guide";
    }
    if(p.group=="Ski hatch")return "passage/cover";
    if(p.group=="Rear armrest")return "passage";
    if(p.group=="Bonnet hardware"){
        if(n.find("strut lower eye")!=std::string::npos)return "hood/rod"+side;
        if(n.find("strut upper eye")!=std::string::npos)return "hood/case"+side;
        if(n.find("upper")!=std::string::npos)return "hood";
        if(n.find("forward link")!=std::string::npos)return "hood/forward";
        if(n.find("aft link")!=std::string::npos)return "hood/aft";
        if(n.find("strut rod")!=std::string::npos)return "hood/rod"+side;
        if(n.find("strut case")!=std::string::npos||n.find("strut guide")!=std::string::npos)return "hood/case"+side;
        return "";
    }
    if(p.group=="Hatch linkage"){
        if(n.find("upper")!=std::string::npos)return "liftback";
        if(n.find("base eye")!=std::string::npos)return "liftback/barrel"+side;
        if(n.find("top eye")!=std::string::npos)return "liftback/plunger"+side;
        if(n.find("barrel")!=std::string::npos||n.find("guide")!=std::string::npos)return "liftback/barrel"+side;
        if(n.find("plunger")!=std::string::npos)return "liftback/plunger"+side;
        return "";
    }
    if(p.group=="Cargo"){
        if(n.starts_with("Backrest carpet lip"))return "backrest"+side+"/carpet";
        if(n.starts_with("Divider lower strap")||n.starts_with("Divider strap crease"))return "divider/base";
        if(n.starts_with("Divider upper strap"))return "divider/upper";
        if(n=="Grocery divider"||n.starts_with("Divider "))return "divider";
    }
    if(n.starts_with("Parcel shelf"))return "liftback/shelf";
    const auto assembly=classify(p).title;
    if(p.group=="Side glass"||(p.group=="Window lifts"&&n.find(" carriage ")!=std::string::npos))
        return (assembly.starts_with("Front")?"front-window":"rear-window")+side;
    if(assembly=="Charge flap L")return "charge-flap";
    if(assembly=="Hood")return "hood";
    if(assembly=="Liftback")return "liftback";
    if(assembly.starts_with("Front door "))return "front-door"+side;
    if(assembly.starts_with("Rear door "))return "rear-door"+side;
    return "";
}
std::string channel(std::string_view id){return std::string(id.substr(0,id.find('/')));}
Rigid transform(std::string_view id,double setting){
    if(id.empty())return {};
    auto name=channel(id);
    check(name,setting);
    if(setting==0.)return {};
    if(name.starts_with("visor-")||name.starts_with("vanity-")){
        namespace v=overhead::visor;
        const bool left=name.ends_with("-l");
        // An axis is an axial vector. Reverse the sign of an angle on
        // reflection. Swing starts only once the panel hangs down.
        auto local=[&](V centre,V line,double turn){
            return about(hand(centre,left),hand(line,left),left?-turn:turn);
        };
        if(name.starts_with("vanity-"))return local(v::vanity,v::across,-setting);
        auto swing=local(v::pivot,v::normal,v::side*std::max(0.,setting-v::front)/(100.-v::front));
        if(id==name+"/elbow")return swing;
        if(id!=name)throw std::invalid_argument("Unknown visor track");
        auto drop=local(v::roller,v::across,v::drop*std::min(1.,setting/v::front));
        return product(swing,drop);
    }
    if(name.starts_with("mirror-")){
        bool left=name.ends_with("-l");
        return about(hand(mirrors::hinge,left),{0.,0.,1.},left?setting:-setting);
    }
    if(name.find("-window-")!=std::string::npos){
        bool left=name.ends_with("-l");
        const auto& pane=name.starts_with("front")?frontGlass:rearGlass;
        double distance=pane.arc*setting/100.;
        auto u=hand(pane.direction(),left);
        auto drop=about(hand(pane.center(),left),u,(left?1.:-1.)*distance/(pane.radius*deg));
        drop.shift+=u*(pane.slide*distance);
        return drop;
    }
    if(name.starts_with("front-door-")||name.starts_with("rear-door-")){
        bool left=name.ends_with("-l");
        const auto& hinge=name.starts_with("front")?frontPin:rearPin;
        auto swing=about(hand(hinge.reference,left),hand(hinge.slope,left),left?-setting:setting);
        if(id.ends_with("/fork")){
            // Model the throat following the outboard leg until it clears
            // the finger tips. The pawl and release controls are not simulated.
            auto f=posts::catchFrame(name.starts_with("rear"));
            V x=hand(f[0],left),y=hand(f[1],left),z=hand(f[2],left);
            V pin=hand(f[3],left)+y*latch::post+z*latch::throwArm;
            V leg=pin-x*latch::leg(name.starts_with("rear"))-z*latch::throwArm;
            V d=leg-swing.apply(pin);
            double a=std::atan2(-dot(d,swing.rotate(y)),-dot(d,swing.rotate(z)))/deg;
            return product(swing,about(pin,x,(left?1.:-1.)*std::clamp(a,0.,61.)));
        }
        if(id.ends_with("/strap")||id.ends_with("/guide")){
            auto check=stays::locate(name.starts_with("rear"));
            V pivot=hand(check.anchor(),left),throat=hand(check.throat(),left);
            return strut(pivot,throat,swing.apply(throat),id.ends_with("/guide"));
        }
        return swing;
    }
    if(name=="divider"){
        auto lid=about(divider::pivot,{0.,-1.,0.},setting);
        if(id==name)return lid;
        const V a=divider::floorEye,b=divider::lidEye,c=divider::crease(b);
        const V end=lid.apply(b),bend=divider::crease(end);
        if(id=="divider/base")return strut(a,c,bend,false);
        if(id!="divider/upper")throw std::invalid_argument("Unknown grocery divider track");
        auto turn=strut(b,c,b+(bend-end),false);
        turn.shift+=end-b;
        return turn;
    }
    if(name=="usb-inner"||name=="usb-outer")return about(tunnel::usbPivot(name=="usb-inner"),{0.,-1.,0.},setting);
    if(name=="armrest")return about(tunnel::pivot,{0.,1.,0.},setting);
    if(name=="armrest-slide"){
        Rigid t;
        t.shift={-tunnel::forward*(setting/100.),0.,0.};
        return t;
    }
    if(name=="cup-insert"){
        Rigid t;
        t.shift={0.,0.,tunnel::insertTravel*(setting/100.)};
        return t;
    }
    if(name.starts_with("thigh-")){
        Rigid t;
        t.shift={-seat::extensionStroke*(setting/100.),0.,0.};
        return t;
    }
    if(name.starts_with("front-seat-")){
        Rigid t;
        t.shift={tracks::stroke*(setting/100.),0.,0.};
        return t;
    }
    if(name=="backrest-l"||name=="backrest-r"){
        if(id==name+"/carpet")
            return about(seat::carpetLine,{0.,1.,0.},setting*(seat::carpetEnd-seat::carpetStart)/seat::fold);
        return about(seat::axis,{0.,-1.,0.},setting);
    }
    if(name=="passage"){
        if(id=="passage/head")return about(seat::headAxis,{0.,-1.,0.},
            setting*.01*seat::headTravel/(seat::postRadius*deg));
        if(id=="passage/cover")return about(seat::passAxis,{0,1,0},setting*seat::passDrop/100.);
        return about(seat::armAxis,{0,-1,0},setting*seat::armDrop/100.);
    }
    if(name=="charge-flap")return about(portAxis,-portUp,setting);
    if(name=="hood"){
        auto lid=bonnet(setting);
        if(id==name)return lid;
        if(id=="hood/forward")return strut(hoodFootA,hoodEndA,lid.apply(hoodEndA),false);
        if(id=="hood/aft")return strut(hoodFootB,hoodEndB,lid.apply(hoodEndB),false);
        bool left=id.ends_with("-l");
        auto a=hand(springBase,left),b=hand(springHead,left);
        return strut(a,b,lid.apply(b),id.starts_with("hood/case"));
    }
    if(name=="liftback"){
        auto lid=about(gateAxis,{0,-1,0},setting);
        if(id==name)return lid;
        if(id=="liftback/shelf")return about(shelfAxis,{0,-1,0},.76*setting);
        bool left=id.ends_with("-l");
        auto a=hand(driveBase,left),b=hand(driveHead,left);
        return strut(a,b,lid.apply(b),id.starts_with("liftback/plunger"));
    }
    throw std::logic_error("Unassigned motion");
}
Rigid resolve(std::string_view id,const Settings& settings){
    if(id.empty())return {};
    auto name=channel(id);
    auto& parent=channels().at(name).parent;
    auto value=settings.find(name);
    Rigid m=value==settings.end()?Rigid{}:transform(id,value->second);
    if(parent.empty())return m;
    Rigid t=resolve(parent,settings);
    return product(t,m);
}
Json keyframes(){
    // Inspection tracks are generated by the same code as the CLI so
    // viewers do not have to implement another set of linkages.
    Json report{{"fit_verified",false},{"axes","source X rearward, Y right, Z up"},
               {"notice","Illustrative motion. No vehicle clearance or installed pivot claim."}};
    report["checks"]["hood_locks"]={
        {"left_mm",xyz(bonnetCatch::barMidpoint(true))},
        {"right_mm",xyz(bonnetCatch::barMidpoint(false))},
        {"normal",xyz(bonnetCatch::deckNormal())},{"released",true}};
    // Each check publishes two tracks and a closed reference point
    // they should keep coincident. All points are model estimates.
    auto joint=[&](std::string id,std::string a,std::string b,V at){
        report["checks"]["joints"][id]={{"a",a},{"b",b},{"point_mm",xyz(at)}};
    };
    // Local joint closure is measured in the parent door's frame.
    for(bool left:{false,true}){
        std::string id=left?"mirror-l":"mirror-r";
        joint(id+"-base",id,"",hand(mirrors::hinge,left));
        joint(id+"-axis",id,"",hand(mirrors::hinge+V{0,0,40},left));
    }
    for(std::string id:{"front-door","rear-door"}){
        for(bool left:{false,true}){
            auto name=id+(left?"-l":"-r");
            // Sample the brief roll-out from the actual linkage separately.
            // One degree of door travel can miss most of the contact region.
            auto frame=posts::catchFrame(id=="rear-door");
            auto spindle=hand(frame[3]+frame[1]*latch::post+frame[2]*latch::throwArm,left);
            joint(name+"-rotor",name,name+"/fork",spindle);
            for(const auto& part:{name,name+"/fork"}){
                auto& release=report["checks"]["release"][part];
                for(int step=0;step<=350;step++)
                    release.push_back(transform(part,step*.01).json());
            }
            // During a close look at the latch the rest of the door
            // still moves. Sample the sliding check and its guide at
            // the same hundredth-degree positions as the release fork.
            for(const auto& part:{name+"/strap",name+"/guide"}){
                auto& table=report["checks"]["release_followers"][part];
                for(int step=0;step<=350;step++)
                    table.push_back(transform(part,step*.01).json());
            }
            joint(name+"-low",name,"",hand(posts::mount(id=="rear-door",false).pin,left));
            joint(name+"-high",name,"",hand(posts::mount(id=="rear-door",true).pin,left));
            auto check=stays::locate(id=="rear-door");
            auto anchor=hand(check.anchor(),left),guide=hand(check.throat(),left);
            joint(name+"-check-pin",name+"/strap","",anchor);
            joint(name+"-guide",name+"/guide",name,guide);
            report["checks"]["sliders"][name+"-check"]={{"base",name+"/strap"},
                    {"end",name+"/guide"},{"from_mm",xyz(anchor)},{"to_mm",xyz(guide)}};
        }
    }
    for(std::string back:{"backrest-l","backrest-r"}){
        auto sign=back.ends_with("-l")?-1.:1.;
        joint(back+"-crease",back+"/carpet","",seat::carpetLine+V{0.,sign*319.,0.});
        joint(back+"-hinge",back,"",seat::axis+V{0.,sign*496.,0.});
        joint(back+"-pivot",back,"",seat::axis+V{0.,-154.,0.});
    }
    for(bool inner:{true,false}){
        std::string id=inner?"usb-inner":"usb-outer";
        auto p=tunnel::usbPivot(inner);
        joint(id+"-pin-start",id,"",p+V{0.,-11.,0.});
        joint(id+"-pin-end",id,"",p+V{0.,11.,0.});
    }
    for(bool left:{true,false}){
        V side{0.,(left?-1.:1.)*divider::bandStation,0.};
        std::string s=left?"-l":"-r";
        joint("divider-hinge"+s,"divider","",divider::pivot+V{0.,(left?-1.:1.)*divider::bearingStation,0.});
        joint("divider-to-floor"+s,"divider/base","",divider::floorEye+side);
        joint("divider-to-board"+s,"divider/upper","divider",divider::lidEye+side);
        joint("divider-fold"+s,"divider/base","divider/upper",divider::crease(divider::lidEye)+side);
    }
    joint("console","armrest","",tunnel::pivot);
    report["requires_open"]=Json::array({{{"move","cup-insert"},{"first","armrest"}}});
    report["insert_travel_mm"]=tunnel::insertTravel;
    report["armrest_stroke_mm"]=tunnel::forward;
    report["checks"]["sliders"]["armrest-slide"]={{"base",""},{"end","armrest-slide"},
        {"from_mm",xyz({2347.,50.,627.7})},{"to_mm",xyz({2195.,50.,627.7})}};
    joint("arm","passage","",seat::armAxis);
    joint("passage-hinge","passage/cover","",seat::passAxis);
    joint("gate","liftback","",gateAxis);
    joint("shelf","liftback/shelf","",shelfAxis);
    joint("flap","charge-flap","",portAxis);
    joint("base-a","hood/forward","",hoodFootA);
    joint("base-b","hood/aft","",hoodFootB);
    joint("end-a","hood/forward","hood",hoodEndA);
    joint("end-b","hood/aft","hood",hoodEndB);
    for(bool left:{false,true}){
        std::string suffix=left?"-l":"-r";
        auto drive=[&](std::string name,std::string in,std::string out,V a,V b){
            a=hand(a,left);b=hand(b,left);
            in=name+"/"+in+suffix;out=name+"/"+out+suffix;
            joint(name+"-base"+suffix,in,"",a);
            joint(name+"-head"+suffix,out,name,b);
            report["checks"]["sliders"][name+suffix]={{"base",in},{"end",out},
                        {"from_mm",xyz(a)},{"to_mm",xyz(b)}};
        };
        drive("hood","rod","case",springBase,springHead);
        drive("liftback","barrel","plunger",driveBase,driveHead);
    }
    for(bool left:{false,true}){
        std::string suffix=left?"-l":"-r",front="front-seat"+suffix;
        for(double y:{tracks::inboard,tracks::outboard}){
            auto tag=front+(y==tracks::inboard?"-inner":"-outer");
            V foot=hand({tracks::leading+22.,y,tracks::driveZ},left);
            V gear=hand({tracks::driveX,y,tracks::driveZ},left);
            report["checks"]["sliders"][tag]={{"base",""},{"end",front},
                           {"from_mm",xyz(foot)},{"to_mm",xyz(gear)}};
        }
        // Slider axes in seat coordinates. resolve() applies the complete
        // parent translation after the local motion has been checked.
        for(double offset:{-49.,49.}){
            auto label="thigh"+suffix+(offset<0.?"-inner":"-outer");
            V guide=hand({1945.,tracks::mid+offset,424.7},left);
            V blade=hand({1805.,tracks::mid+offset,424.7},left);
            report["checks"]["sliders"][label]={{"base",""},{"end","thigh"+suffix},
                      {"from_mm",xyz(guide)},{"to_mm",xyz(blade)}};
        }
        report["fold_limits"].push_back({{"fold","backrest"+suffix},{"seat",front},{"max",tracks::foldLimit}});
    }
    report["seat_stroke_mm"]=tracks::stroke;
    report["thigh_stroke_mm"]=seat::extensionStroke;
    report["exclusive"]=Json::array({Json::array({"passage","backrest-r"})});
    std::set<std::string> ids{"backrest-l/carpet","backrest-r/carpet","divider/base","divider/upper","passage/head","passage/cover","hood/forward","hood/aft","hood/rod-r","hood/rod-l","hood/case-r","hood/case-l",
                              "liftback","liftback/shelf","liftback/barrel-l","liftback/barrel-r",
                              "liftback/plunger-l","liftback/plunger-r"};
    for(auto& [name,s]:channels()){
        auto& row=report["channels"][name];
        row={{"title",s.label},{"max",s.maximum},{"unit",s.unit},{"parent",s.parent},{"basis",s.basis}};
        ids.insert(name);
        if(name.starts_with("visor-")){
            ids.insert(name+"/elbow");
            report["visor_limits"].push_back({{"visor",name},{"lid","vanity"+name.substr(5)},
                                               {"front",overhead::visor::front}});
        }
        if(name.starts_with("front-door-")||name.starts_with("rear-door-")){
            ids.insert(name+"/strap");ids.insert(name+"/guide");ids.insert(name+"/fork");
        }
    }
    for(auto& id:ids){
        auto name=channel(id);
        double limit=channels().at(name).maximum;
        auto& keys=report["tracks"][id];
        int steps=int(std::ceil(limit));
        for(int k=0;k<=steps;++k)keys.push_back(transform(id,k*limit/steps).json());
        // The hood carries two loops, the liftback carries a lock. Sample
        // their support hardware at the same rate as the short withdrawal.
        if(name=="liftback"||name=="hood"){
            auto& table=report["checks"][name=="hood"?"hood_passage":"gate_passage"][id];
            for(int k=0;k<=350;++k)table.push_back(transform(id,k*.01).json());
        }
    }
    return report;
}
// Browser playback is more finely sampled than the editable whole-unit
// tracks. Use each linkage's analytic solution, including moving followers.
// The integer poses are the same records used for C++ clearance checks.
Json playback(const Json& tracks){
    constexpr int rate=10;
    Json out={{"steps_per_unit",rate},{"fit_verified",false},
              {"basis","Sampling resolution of model transforms, not a physical tolerance"}};
    for(auto& [id,keys]:tracks.items()){
        int units=int(keys.size())-1;
        if(units<=0||units!=channels().at(channel(id)).maximum)
            throw std::logic_error("Unexpected travel for "+id);
        auto& curve=out["tracks"][id];
        for(int k=0;k<=units*rate;++k){
            Rigid t=transform(id,double(k)/rate);
            curve.push_back({t.q.x,t.q.y,t.q.z,t.w,t.shift.x,t.shift.y,t.shift.z});
        }
    }
    return out;
}
void validatePose(const Settings& settings){
    for(const auto& [name,value]:settings)check(name,value);
    if(settings.contains("passage")&&settings.at("passage")>0.&&
       settings.contains("backrest-r")&&settings.at("backrest-r")>0.)
        throw std::invalid_argument("Close the ski passage before folding the right backrest");
    if(settings.contains("cup-insert")&&settings.at("cup-insert")>0.&&
       (!settings.contains("armrest")||settings.at("armrest")!=tunnel::liftDegrees))
        throw std::invalid_argument("Open the console lid fully before lifting the cup holder");
    for(std::string side:{"-l","-r"}){
        std::string visor="visor"+side,lid="vanity"+side;
        if(settings.contains(lid)&&settings.at(lid)>0.&&
           (!settings.contains(visor)||settings.at(visor)!=overhead::visor::front))
            throw std::invalid_argument("Set "+visor+" to the forward shade position before opening "+lid);
        std::string front="front-seat"+side,back="backrest"+side;
        if(settings.contains(front)&&settings.at(front)>tracks::foldLimit&&
           settings.contains(back)&&settings.at(back)>0.)
            throw std::invalid_argument("Move "+front+" to "+std::to_string(int(tracks::foldLimit))+
                                        "% or less before folding "+back);
    }
}
Json pose(Model& m,const Settings& settings){
    validatePose(settings);
    Settings angles,percent;
    for(auto& [name,d]:settings){
        (channels().at(name).unit=="deg"?angles:percent).emplace(name,d);
    }
    std::map<std::string,Rigid> cache;
    size_t moved=0;
    for(auto& p:m.parts){
        auto id=track(p);
        if(id.empty())continue;
        if(!cache.contains(id))cache.emplace(id,resolve(id,settings));
        auto& t=cache.at(id);
        if(t.w==1.&&length(t.shift)==0.&&length(t.q)==0.)continue;
        p.solid=p.solid.Transform(t.matrix());
        for(auto& pt:p.hemVertices)pt=t.apply(pt);
        if(p.tone){
            auto inverse=t;
            inverse.q=-inverse.q;
            p.tone=[inverse,local=std::move(p.tone)](V point,V normal){
                return local(inverse.rotate(point-inverse.shift),inverse.rotate(normal));
            };
        }
        ++moved;
    }
    Json stats{{"fit_verified",false},{"moving_components",moved},{"angles_deg",angles},{"stroke_percent",percent},
          {"purpose","Inspection only. Pivots and travel inferred."}};
    auto angle=[&](const std::string& name){return angles.contains(name)?angles.at(name):0.;};
    auto gate=transform("liftback",angle("liftback"));
    stats["drive_span_mm"]=length(gate.apply(driveHead)-driveBase);
    stats["hood_spring_span_mm"]=length(transform("hood",angle("hood")).apply(springHead)-springBase);
    return stats;
}
} // namespace p2::links
