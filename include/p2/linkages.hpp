#pragma once
#include "p2/model.hpp"
#include <string_view>

namespace p2::links {
// Virtual check positions for fit studies in this reconstruction only.
// All coordinates and travel angles need a survey before vehicle use.
inline const V gateAxis{3488.,0.,1387.};
inline const V driveBase{3658.,562.,1268.};
inline const V driveHead{4096.,562.,1112.};
// Planar eye centres. The estimate aligns the lower pin with the upper.
inline const V springBase{690.,784.,838.};
inline const V springHead{1006.,784.,899.};
// XZ locations in the trial side linkage. Both sides turn about Y.
inline const V hoodFootA{1130.,0.,874.},hoodFootB{1232.,0.,878.};
inline const V hoodEndA{1275.25,0.,928.},hoodEndB{1326.,0.,941.};
// The lid, pin and socket are located together in a tilted frame.
inline const V portFixture{3549.,-896.,936.};
inline const V portAxis{3548.,-829.,927.};
inline const double portYaw=3.75*deg, portTilt=23.6*deg;
inline const V portU{std::cos(portYaw),std::sin(portYaw),0.};
inline const V portUp{-portU.y*std::sin(portTilt),portU.x*std::sin(portTilt),std::cos(portTilt)};
inline manifold::mat3x4 inletFrame(){
    V out=cross(portUp,portU);
    return {portU,out,portUp,portAxis-portU*portFixture.x-out*portFixture.y-portUp*portFixture.z};
}
inline const V shelfAxis{3475.,0.,1127.};

struct HingeLine {
    V reference;
    V slope;
    V at(double z) const{return reference+slope*((z-reference.z)/slope.z);}
};
inline const HingeLine frontPin{{1424.,842.,650.},{62.,14.,1000.}};
inline const HingeLine rearPin{{2491.,852.,650.},{89.8,17.,1000.}};

// A cylindrical trial pane can rotate down into the cavity without
// flexing. The slide and radius are estimates from the aperture.
struct Window {
    double x,y,radius,angle,gradient,arc,slide;
    V direction()const{return normalize(V{1.,gradient,0.});}
    V center()const{
        auto u=direction();
        return V{x,y,1060.}-V{-u.y,u.x,0.}*(radius*std::cos(angle))
                         -V{0.,0.,radius*std::sin(angle)};
    }
    double breadth(P p)const{
        double d=p.y-1060.+radius*std::sin(angle);
        return y+gradient*(p.x-x)
                +(std::sqrt(radius*radius-d*d)-radius*std::cos(angle))/direction().x;
    }
};
inline const Window frontGlass{2449.,773.8,1720.,.2885,.051,380.,-.314};
inline const Window rearGlass{2524.,774.15,1640.,.2915,-.021,192.,-.039};
struct Motion {
    std::string label;
    double maximum;
    std::string basis;
    std::string unit="deg";
    std::string parent={};
};
struct Rigid {
    // Quaternion (vector first, scalar last) followed by a global translation
    // in the original millimetre vehicle frame. Unit quaternions only.
    V q{0.};
    double w=1.;
    V shift{0.};
    V rotate(V p) const;
    V apply(V p) const;
    manifold::mat3x4 matrix() const;
    Json json() const;
};
using Settings=std::map<std::string,double>;
const std::map<std::string,Motion>& channels();
std::string track(const Part& part);
std::string channel(std::string_view track);
Rigid transform(std::string_view track,double setting);
Json keyframes();
Json playback(const Json& tracks);
Rigid resolve(std::string_view track,const Settings&);
void validatePose(const Settings&);
Json pose(Model&,const Settings&);
} // namespace p2::links
