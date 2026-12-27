#pragma once
#include "wheel_speed_seats.hpp"

// Local plug and jacket sections only. Registration follows the estimated
// sensor mouths. There is no assignment beyond the two cut markers.
namespace p2::pickup::lead {

// In the pickup frame +Z leaves the socket and -Y points inboard.
// Neither the two recesses nor the external guide assign any terminals.
inline constexpr auto label="plug and lead section";

template<class Tools> struct Plug {
    using Body=typename Tools::Body;
    static Body mould(double x,double y,double r,double lo,double hi,double blend){
        return Tools::plate(-x,-y,x,y,r,7,lo,hi,blend);
    }
    static Body insert(){
        auto core=mould(5.82,4.07,1.47,15.92,30.1,.48);
        auto bands=mould(5.98,4.23,1.61,22.61,23.76,.25)
                  +mould(5.98,4.23,1.61,24.43,25.57,.25);
        auto recess=mould(1.71,2.14,.83,14.7,22.2,.32);
        auto entry=mould(2.03,2.46,1.14,14.5,16.67,.24);
        auto cut=recess+entry;
        return (core+bands)-(cut.Translate({-2.64,0.,0.})+cut.Translate({2.64,0.,0.}));
    }

    static Body keeper(){
        // Slope the entry away from the screw's independent 12.4 mm
        // test stroke. The shoulder stays 0.42 below the bridge. This
        // models a rigid stop only. Flex and holding force are unknown.
        Poly side{{-6.62,18.82},{-6.98,18.82},{-7.42,19.40},{-8.48,19.85},{-8.48,20.18},
                  {-7.48,20.18},{-7.48,25.55},{-9.78,29.91},{-9.78,33.85},
                  {-9.06,34.64},{-5.45,34.64},{-5.45,32.14},{-8.45,32.14},
                  {-8.45,30.02},{-6.62,26.05}};
        auto beam=Tools::tongue(side)
                  .Transform({{0.,1.,0.},{0.,0.,1.},{1.,0.,0.},{0.,0.,0.}});
        auto pad=mould(3.42,1.04,.78,29.78,34.76,.4).Translate({0.,-9.55,0.});
        std::vector<Body> pieces{beam,pad};
        for(double z:{30.84,32.24,33.64})
            pieces.push_back(mould(2.94,.48,.44,z-.38,z+.38,.25).Translate({0.,-10.53,0.}));
        return Tools::join(pieces);
    }

    static Body housing(bool front){
        auto stop=mould(7.94,6.22,2.93,27.82,29.93,.42);
        // The rear cable leaves a shallow right-angle housing on the -X
        // side, clear of the -Y keeper. Leave the two registers and stop
        // unchanged. The depth is limited by the swept rear rim, in display.
        auto back=mould(7.41,5.93,2.68,29.3,front?36.86:33.62,.8);
        auto rim=mould(7.74,6.13,2.89,front?34.16:31.31,front?35.61:32.76,.35);
        if(front){
            auto scallop=mould(1.2,2.21,.96,30.34,33.77,.48);
            for(double hand:{-1.,1.})
                back=back-scallop.Translate({hand*7.73,0.,0.});
        }
        return Tools::join({insert(),stop,back,rim,keeper()});
    }
};

struct Bend {
    bool front;
    double angle()const{return (front?68.:64.)*deg;}
    double radius()const{return front?32.:36.;}
    V inward()const{
        double a=(front?10.:0.)*deg;
        return {std::sin(a),-std::cos(a),0.};
    }
};

inline Bands jacket(Bend b){
    // Each section follows the tangent. The bell, four flexible ribs,
    // sweep and cut witness form one continuous surface.
    Bands net;
    V z{0.,0.,1.},in=b.inward(),side=cross(z,in);
    auto ring=[&](V p,double r,double a=0.){
        V second=-in*std::cos(a)+z*std::sin(a);
        auto& row=net.emplace_back();
        for(int i=0;i<32;++i){
            auto q=polar(r,2.*pi*i/32.);
            row.push_back(p+q.x*side+q.y*second);
        }
    };
    auto bell=b.front?Poly{{5.54,36.14},{5.54,37.55},{5.28,38.25},{4.45,39.05},{3.78,39.45}}:
                      Poly{{3.62,5.64},{3.62,8.24},{3.59,8.69},{3.21,9.08},{2.94,9.45}};
    for(auto p:bell)ring(z*p.y,p.x);
    for(int i=0;i<4;++i){
        double station=(b.front?39.81:9.81)+2.36*i;
        double r=b.front?4.58-.31*i:3.74-.08*i;
        for(auto p:Poly{{r-.86,0.},{r-.16,.26},{r,.47},{r,1.06},
                        {r-.16,1.29},{r-1.,1.68}})
            ring(z*(station+p.y),p.x);
    }
    constexpr double cable=2.56;
    ring(z*(b.front?49.1:19.1),cable);
    V toe=z*(b.front?53.:23.);
    auto arc=[&](double a){
        return toe+b.radius()*(z*std::sin(a)+in*(1.-std::cos(a)));
    };
    for(int j=0;j<=32;++j){
        double a=b.angle()*j/32.;
        ring(arc(a),cable,a);
    }
    V end=arc(b.angle()),t=z*std::cos(b.angle())+in*std::sin(b.angle());
    // Twin witness bands and a flush, solid section face. These mark
    // the limit of the study, never an electrical termination or clip.
    for(auto p:Poly{{cable,6.4},{2.91,6.75},{2.91,7.49},{cable,7.84},
                    {cable,8.59},{2.91,8.94},{2.91,9.68},{cable,10.03},{cable,12.}})
        ring(end+p.y*t,p.x,b.angle());
    // Rotate the whole rear boot and bend about local Y. Its axis
    // runs down the leading side, then turns inboard at constant Z.
    if(!b.front)for(auto& row:net)for(auto& p:row)p={-p.z,p.y,31.5+p.x};
    return net;
}

struct Mesh : mounts::MeshTools {
    static Body tongue(const Poly& side){
        return roundedPlate(roundCorners(side,.18,4),-2.18,2.18,.12,3);
    }
};

inline void addSections(Model& model,Seat seat){
    bool front=seat.axle.isFront;
    auto plug=Plug<Mesh>::housing(front)+loftRings(jacket({front}));
    auto piece=seat.local(plug).Translate(seat.origin());
    piece=piece.WithPrecision(3.e-7).RemoveDegenerates().WithPrecision(piece.GetPrecision());
    model.both("Suspension",seat.prefix()+label,Black,piece,Print::Skip,
               "Estimated local mate. Twin bands mark the cut. Termination, pinout and onward route unknown");
}
} // namespace p2::pickup::lead
