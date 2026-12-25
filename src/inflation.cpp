#include "p2/inflation.hpp"
#include <cmath>

namespace p2::inflation {
Port::Port(const Wheel& wheel,const std::string& design) {
    // Nominal study position, looking into a clear opening between
    // spokes. The illustrated Performance wheel has a fork at 6 o'clock.
    double theta=deg*(design=="radial"?18.:design=="turbine"?23.:design=="split"?36.:-90.);
    V radial{std::cos(theta),0.,std::sin(theta)};
    V out{0.,1.,0.};
    origin=radial*(wheel.rimRadius()-8.5)+out*(wheel.half()-30.);
    u=cross(radial,out);
    v=out*std::cos(62.*deg)-radial*std::sin(62.*deg);
    w=cross(u,v);
}
Solid Port::locate(const Solid& part)const{
    return part.Warp([&](V& p){p=point(p);});
}

profile::Recipe counterbore(){
    profile::Recipe r;
    // A short neck between parallel lands. The outside is accessible
    // through the fork. The larger seat is inside the well.
    r.turn({{0.,-15.},{10.45,-15.},{10.45,-1.8},{5.89,-1.8},
            {5.65,-1.56},{5.65,1.56},{5.89,1.8},{8.55,1.8},{8.55,13.},{0.,13.}},64);
    return r;
}
std::vector<Item> parts(){
    std::vector<Item> result;
    auto part=[&](const std::string& name,Mat mat,Poly section,int n=64){
        auto& p=result.emplace_back(Item{name,mat,{}});
        p.recipe.turn(std::move(section),n);
    };
    // Illustrative compressed shape based on a short rubber snap-in
    // valve, not an identification of Polestar's valve supplier. Relief
    // at each seat represents assembly clearance, not a pneumatic seal.
    part("valve stem",Tyre,{{3.04,-6.8},{6.75,-6.8},{8.3,-6.35},{9.35,-5.48},
        {9.62,-4.28},{9.62,-2.51},{9.15,-1.97},{5.61,-1.97},{5.51,-1.48},
        {5.51,1.48},{5.61,1.97},{7.31,1.97},{7.82,2.55},{7.82,3.66},
        {7.05,5.41},{6.04,6.7},{5.4,8.4},{5.27,11.15},{5.08,13.17},
        {4.73,13.68},{3.04,13.68}});
    // The cap and stem have separate internal and external cylindrical
    // thread envelopes. Internal spring and screw threads are omitted.
    part("valve sleeve",Chrome,{{1.36,-6.15},{2.59,-6.15},{2.89,-5.95},
        {2.89,13.9},{3.84,13.9},{3.84,26.15},{3.45,26.8},{2.69,26.8},
        {2.48,26.54},{2.48,17.12},{1.36,17.12}});
    part("valve core",Graphite,{{.66,17.35},{2.29,17.35},{2.29,19.4},
        {2.10,19.65},{2.10,22.12},{1.87,22.4},{.66,22.4}},40);
    part("valve pin",Chrome,{{0.,15.67},{1.09,15.67},{1.09,16.82},
        {.48,16.82},{.48,24.94},{.67,25.28},{.67,25.78},{0.,25.78}},32);
    // Five interrupted rings. The narrow slots leave the knurl attached
    // to the continuous wall, with no separate tile solids.
    Poly cap{{4.24,14.08},{5.19,14.08},{5.45,14.41},{5.45,18.74},
             {5.34,18.92},{5.18,18.92}};
    for(int i=0;i<5;i++){
        double t=19.10+i*1.62;
        cap.insert(cap.end(),{{5.18,t},{5.48,t+.10},{5.48,t+1.37},{5.18,t+1.48}});
    }
    cap.insert(cap.end(),{{5.18,27.33},{5.33,27.49},{4.59,28.24},
                          {0.,28.24},{0.,27.18},{3.81,27.18},{4.02,26.93},{4.02,14.46}});
    part("valve",Gold,std::move(cap),120);
    for(int i=0;i<24;i++){
        double a=(i+.5)*pi/12.;
        P n=polar(1.,a),t{-n.y,n.x};
        Poly slot;
        for(auto p:Poly{{5.23,-.081},{5.86,-.193},{5.86,.193},{5.23,.081}})
            slot.push_back(n*p.x+t*p.y);
        result.back().recipe.cut.push_back({profile::Feature::Extrusion,slot,{},19.01,27.13});
    }
    return result;
}
Poly innerLiner(const Wheel& tire,bool stock){
    double wall=.5*tire.casingWidth(stock);
    double a=tire.half(),b=tire.section*.5,r=tire.rimRadius(),R=tire.radius(),span=R-r;
    Poly liner;
    for(double side:{-1.,1.}){
        Poly p{{r+.35,a},{r-.18,a-6.65},{r-.62,a-12.2},
               {r-.45,a-13.15},{r+.96,a-15.23},{r+3.25,a-16.32},
               {r+7.4,a-16.33},{r+13.26,a-14.92},{r+.248*span,wall-14.35},
               {r+.415*span,wall-9.6},{r+.568*span,wall-9.37},{R-30,mix(wall,b,.51)-13.4},
               {R-23,b-19.45},{R-18.65,b-30},{R-17.48,b-46},{R-16.9,b-83}};
        if(side<0.)for(P q:p)liner.push_back({q.x,-q.y});
        else liner.insert(liner.end(),p.rbegin(),p.rend());
    }
    return liner;
}
} // namespace p2::inflation
