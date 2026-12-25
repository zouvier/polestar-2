#include "p2/excursion.hpp"
#include "door_latch.hpp"
#include "divider.hpp"
#include "console.hpp"
#include "seat_trim.hpp"
#include "p2/door_check.hpp"
#include "p2/uprights.hpp"
#include "p2/seat.hpp"
#include "p2/headlining.hpp"
#include "p2/seat_tracks.hpp"
#include "p2/mirrors.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace p2::links {
namespace {
constexpr double inf=std::numeric_limits<double>::infinity();
constexpr double tiny=1.e-10;
// If |v - v0| <= delta then unit vector change is at most
// delta / sqrt(|v| |v0|). This follows by expanding the squared chord.
double normalized(double length0,double delta) {
    if(length0<=delta+tiny)return inf;
    return delta/std::sqrt(length0*(length0-delta));
}

// A hood end C is found by two-circle intersection in the side plane.
// Bound the motion of the intersection without approximating it as a
// rotation around an invented hinge. Near tangency require subdivision.
double hoodEndTravel(const Rigid& middle,double radians) {
    const V A=hoodFootA,B=hoodFootB,C=hoodEndA,D=hoodEndB;
    const double r=length(C-A),s=length(D-B);
    const double rho=length(B-A-middle.rotate(D-C));
    const double change=length(D-C)*radians;
    const double lo=rho-change,hi=rho+change;
    if(lo<=std::abs(r-s)+tiny||hi>=r+s-tiny)return inf;
    const double k=r*r-s*s;
    const double x=.5*(rho+k/rho);
    auto slope=[&](double d){return .5*std::abs(1.-k/(d*d));};
    const double dx=change*std::max(slope(lo),slope(hi));
    const double xmax=std::abs(x)+dx;
    if(xmax>=r-tiny)return inf;
    const double dy=dx*(xmax+std::abs(x))/(std::sqrt(r*r-x*x)+std::sqrt(r*r-xmax*xmax));
    return r*normalized(rho,change)+std::hypot(dx,dy);
}
}

Excursion::Excursion(const std::string& track,const std::string& sweep,const Settings& fixed,V lo,V hi){
    if(!channels().contains(sweep)||fixed.contains(sweep))
        throw std::invalid_argument("Expected one free sweep channel");
    std::string key=track;
    for(int i=0;i<8;++i)corners[i]={i&1?hi.x:lo.x,i&2?hi.y:lo.y,i&4?hi.z:lo.z};
    // Carry the installed corners through any constant child transforms.
    // Constant transforms above the swept axis are isometries.
    while(!key.empty()){
        auto control=channel(key);
        if(control==sweep){driver=key;return;}
        const auto& parent=channels().at(control).parent;
        if(!parent.empty()&&fixed.contains(control)){
            Rigid offset=transform(key,fixed.at(control));
            for(auto& v:corners)v=offset.apply(v);
        }
        key=parent;
    }
}
double Excursion::radius(V origin)const{
    double r=0.;
    for(V p:corners)r=std::max(r,length(p-origin));
    return r;
}
double Excursion::radius(V origin,V axis)const{
    double r=0.;
    auto u=normalize(axis);
    for(V p:corners)r=std::max(r,length(cross(p-origin,u)));
    return r;
}
double Excursion::stay(V anchor,V end,V moved,double travel,bool sliding)const{
    // strut() normalizes the quaternion (1 + dot(a,b), cross(a,b)).
    // For unit a, the change in the unnormalized quaternion has the
    // same norm as the change in b. Bound both normalizations separately.
    const double d=length(moved-anchor);
    double db=normalized(d,travel);
    if(!std::isfinite(db))return inf;
    auto a=normalize(end-anchor),b=normalize(moved-anchor);
    const double cosine=std::clamp(dot(a,b),-1.,1.);
    if(cosine-db<=-.999999)return inf;
    double dq=normalized(std::sqrt(2.+2.*cosine),db);
    if(!std::isfinite(dq))return inf;
    double angle=std::min(2.,2.*dq);
    return sliding?travel+angle*radius(end):angle*radius(anchor);
}
double Excursion::bound(double centre,double half)const{
    if(driver.empty())return 0.;
    auto name=channel(driver);
    if(!(half>=0.&&centre-half>=-tiny&&centre+half<=channels().at(name).maximum+tiny))
        throw std::invalid_argument("Sweep bound outside motion domain");
    if(half==0.)return 0.;
    // A side suffix belongs to a door channel, but to a stay subtrack for lids.
    auto left=name.ends_with("-l")||driver.ends_with("-l");
    auto hand=[&](V p){return left?mirrorY(p):p;};
    double angle=half*deg;
    V yAxis{0,1,0};
    if(name.starts_with("mirror-"))return angle*radius(hand(mirrors::hinge),{0,0,1});
    if(name.find("-window-")!=std::string::npos){
        const auto& pane=name.starts_with("front")?frontGlass:rearGlass;
        double span=half*pane.arc/100.;
        double arc=span*radius(hand(pane.center()),hand(pane.direction()))/pane.radius;
        return std::hypot(arc,span*pane.slide);
    }
    if(name.starts_with("front-door-")||name.starts_with("rear-door-")){
        bool rear=name.starts_with("rear");
        const auto& line=rear?rearPin:frontPin;
        auto a=hand(line.reference),u=normalize(hand(line.slope));
        if(driver==name)return angle*radius(a,u);
        auto swing=transform(name,centre);
        if(driver.ends_with("/fork")){
            auto frame=posts::catchFrame(rear);
            V x=hand(frame[0]),y=hand(frame[1]),z=hand(frame[2]);
            V pin=hand(frame[3])+y*latch::post+z*latch::throwArm;
            V leg=pin-x*latch::leg(rear)-z*latch::throwArm;
            V rel=leg-swing.apply(pin);
            double dy=-dot(rel,swing.rotate(y)),dz=-dot(rel,swing.rotate(z));
            // In the co-rotating door frame only the fixed striker moves.
            // If the disk of possible directions crosses atan2's cut, use
            // the entire 61 degree fork travel rather than a local bound.
            double span=angle*length(cross(leg-a,u));
            double r=std::hypot(dy,dz);
            double turn=61.*deg;
            if(span+tiny<r){
                auto da=std::asin(span/r);
                if(std::abs(std::atan2(dy,dz))+da<std::numbers::pi-tiny)
                    turn=std::min(turn,da);
            }
            return angle*(length(cross(pin-a,u))+radius(pin))+turn*radius(pin,x);
        }
        if(driver.ends_with("/strap")||driver.ends_with("/guide")){
            auto check=stays::locate(rear);
            V pivot=hand(check.anchor()),throat=hand(check.throat());
            double travel=angle*length(cross(throat-a,u));
            return stay(pivot,throat,swing.apply(throat),travel,driver.ends_with("/guide"));
        }
    }
    if(name=="divider"){
        if(driver==name)return angle*radius(divider::pivot,yAxis);
        // Each run turns with the chord plus its own triangle angle.
        // Cosine-law extrema over the chord interval occur only at the
        // endpoints or at a right angle on the opposite end of the strap.
        const bool upper=driver=="divider/upper";
        if(!upper&&driver!="divider/base")throw std::invalid_argument("Divider strap");
        const V a=divider::floorEye,b=divider::lidEye;
        double r=divider::baseRun,s=divider::lidRun;
        if(upper)std::swap(r,s);
        double shift=angle*length(cross(b-divider::pivot,yAxis));
        double d=length(transform(name,centre).apply(b)-a);
        double lo=std::max(d-shift,std::abs(r-s)),hi=std::min(d+shift,r+s);
        auto beta=[&](double v){return std::acos(std::clamp((r*r+v*v-s*s)/(2.*r*v),-1.,1.));};
        double alpha=beta(d);
        double delta=std::max(std::abs(beta(lo)-alpha),std::abs(beta(hi)-alpha));
        if(r>s){
            double right=std::sqrt(r*r-s*s);
            if(right>lo&&right<hi)delta=std::max(delta,std::abs(beta(right)-alpha));
        }
        double turn=shift>=d?pi:std::asin(shift/d);
        return (upper?shift:0.)+2.*std::sin(.5*std::min(pi,turn+delta))*radius(upper?b:a,yAxis);
    }
    if(name=="usb-inner"||name=="usb-outer")return angle*radius(tunnel::usbPivot(name=="usb-inner"),yAxis);
    if(name=="armrest")return angle*radius(tunnel::pivot,yAxis);
    if(name=="armrest-slide")return half*tunnel::forward/100.;
    if(name=="cup-insert")return half*tunnel::insertTravel/100.;
    if(name.starts_with("visor-")||name.starts_with("vanity-")){
        namespace v=overhead::visor;
        if(name.starts_with("vanity-"))return angle*radius(hand(v::vanity),hand(v::across));
        if(driver==name+"/elbow")return angle*v::side/(100.-v::front)*radius(hand(v::pivot),hand(v::normal));
        // The two fixed axes meet at the bend, so rotation preserves the
        // radius to that point throughout the change of axis.
        return angle*std::max(v::drop/v::front,v::side/(100.-v::front))*radius(hand(v::roller));
    }
    if(name.starts_with("thigh-"))return half*seat::extensionStroke/100.;
    if(name.starts_with("front-seat-"))return half*tracks::stroke/100.;
    if(name.starts_with("backrest-")){
        if(driver==name+"/carpet")
            return angle*radius(seat::carpetLine,yAxis)*std::abs(seat::carpetEnd-seat::carpetStart)/seat::fold;
        if(driver!=name)throw std::invalid_argument("Backrest track");
        return angle*radius(seat::axis,yAxis);
    }
    if(name=="passage"){
        // The 71 mm trial is arc length at the post centreline. An
        // attached point can be farther from the axis than the post.
        if(driver=="passage/head")
            return half*.01*seat::headTravel*radius(seat::headAxis,yAxis)/seat::postRadius;
        if(driver=="passage/cover")return angle*radius(seat::passAxis,yAxis)*seat::passDrop/100.;
        if(driver==name)return angle*radius(seat::armAxis,yAxis)*seat::armDrop/100.;
    }
    if(name=="charge-flap")return angle*radius(portAxis,portUp);
    if(name=="hood"){
        auto lid=transform(name,centre);
        double dc=hoodEndTravel(lid,angle);
        if(!std::isfinite(dc))return inf;
        if(driver==name)return dc+angle*radius(hoodEndA,yAxis);
        if(driver=="hood/forward")return stay(hoodFootA,hoodEndA,lid.apply(hoodEndA),dc,false);
        if(driver=="hood/aft")return stay(hoodFootB,hoodEndB,lid.apply(hoodEndB),dc+angle*length(hoodEndB-hoodEndA),false);
        V end=hand(springHead);
        double travel=dc+angle*length(cross(end-hoodEndA,yAxis));
        return stay(hand(springBase),end,lid.apply(end),travel,driver.starts_with("hood/case"));
    }
    if(name=="liftback"){
        if(driver==name)return angle*radius(gateAxis,yAxis);
        if(driver=="liftback/shelf")return .76*angle*radius(shelfAxis,yAxis);
        auto lid=transform(name,centre);
        V end=hand(driveHead);
        double travel=angle*length(cross(end-gateAxis,yAxis));
        return stay(hand(driveBase),end,lid.apply(end),travel,driver.starts_with("liftback/plunger"));
    }
    throw std::logic_error("No motion bound for "+driver);
}
} // namespace p2::links
