#include "p2/mirrors.hpp"
#include "p2/pack_modules.hpp"
#include "pack_pumps.hpp"
#include "body_lamp_lead.hpp"
#include "lid_lamp_lead.hpp"
#include "p2/pulls.hpp"
#include "p2/model.hpp"
#include "p2/panels.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <algorithm>

namespace p2 {
namespace {
void lowerTrim(Model& model,const Skin& skin) {
    addCladding(model,skin);addFascias(model,skin);
    addUnderbody(model);addPack(model);addPackModules(model);addChassis(model);
    addPackPumps(model);
}
// Two faceted, paint-matched halves. A separate folded crest runs up
// each leg. Keep the fixed nose emblem forward of the hood opening.
void emblems(Model& model,const Skin& skin){
    auto emblem=[&](bool front,int side){
        Project surface{skin.raw,front?View::Top:View::Tail};
        auto at=[&](double a,double b,double h){
            double f=side*(front?1.:.86);
            P uv=front?P{92.+a*f*.91,-b*f}:P{b*f,918.+a*f};
            auto q=surface.point(uv,h);
            if(!front)q.x-=liftbackRelief(q.y,q.z)-1.8;
            return q;
        };
        Net net;
        // Each of the two legs shares the root section and ends with
        // a fine rectangular bevel. The contact face follows the panel.
        for(int axis:{0,1}){
            Loop previous;
            for(double t:{0.,.19,.38,.56,.73,.87,.985,1.}){
                double a=mix(.76,53.,t),b=mix(12.1,3.1,t);
                double c=mix(12.1,53.,t),d=mix(5.7,52.95,t);
                double crown=mix(7.4,3.75,t);
                auto point=[&](double x,double y,double h){
                    return axis?at(y,x,h):at(x,y,h);
                };
                Loop ring{point(a,.76,1.),point(a,.76,3.4),point(d,mix(5.7,1.86,t),crown),
                          point(c,b,3.4),point(c,b,1.)};
                if(!t)ring[0]=point(.76,.76,1.);
                if(!previous.empty())for(size_t i=0;i<ring.size();i++){
                    auto j=(i+1)%ring.size();
                    net.quad(previous[i],previous[j],ring[j],ring[i],axis);
                }
                if(t==1.){
                    for(size_t i=1;i+1<ring.size();i++)
                        net.quad(ring[0],ring[i],ring[i+1],ring[0],axis);
                }
                previous=ring;
            }
        }
        auto name=std::string(front?"Nose star ":"Hatch star ")+(side>0?"A":"B");
        model.add("Badges",name,Paint,net.solid(name));
    };
    for(bool front:{true,false})for(int side:{1,-1})emblem(front,side);
}

// All light and trim shapes are reconstructed contours. In particular the
// sensor cover is a visual landmark. It is not an ADAS exclusion volume.
void forebody(Model& m,const Skin& skin) {
    addOptics(m,skin);
    addInserts(m,skin);
}

} // namespace
Model buildExterior(const Skin& skin){
    Model m;
    addBodyPanels(m,skin);addDoorMarkings(m);
    addClosures(m,skin);addStructure(m,skin);
    lowerTrim(m,skin);addGlazing(m,skin);mirrors::add(m);pulls::add(m);
    addCompartments(m,skin);emblems(m,skin);forebody(m,skin);
    pod::addBodyLeads(m);
    pod::addLidLeads(m);
    return m;
}
} // namespace p2
