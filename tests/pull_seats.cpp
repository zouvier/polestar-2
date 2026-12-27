// Standalone p2core regression. Millimetres in the installed vehicle frame.
// Check geometry from the actual solids, including intentionally bad poses.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/pulls.hpp"
#include "p2/panels.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
void require(bool ok,const std::string& what){
    if(!ok)throw std::runtime_error(what);
}
bool clashes(const Solid& a,const Solid& b){
    auto s=a^b;
    require(s.Status()==Solid::Error::NoError,"Intersection failed");
    return !s.IsEmpty()&&s.Volume()>1.e-6;
}
double stop(const Solid& a,const Solid& b,V axis){
    auto hit=clearance::linearContact(a,b,axis);
    require(hit.found,"Missing stop");
    return hit.fraction*length(axis);
}
std::vector<double> hits(const Solid& s,V o,V axis,double lo,double hi){
    std::vector<double> out;
    for(auto h:s.RayCast(o+lo*axis,o+hi*axis)){
        double d=lo+h.distance*(hi-lo);
        if(out.empty()||d-out.back()>1.e-5)out.push_back(d);
    }
    return out;
}
void verify(const Model& m,bool front,bool right){
    std::string door=front?"Front door ":"Rear door ",side=right?" R":" L";
    auto f=pulls::seat(front,right);
    auto n=f.normal;
    auto part=[&](std::string name)->const Solid&{
        auto label=door+name+side;
        for(auto& p:m.parts)if(p.name==label){
            require(classify(p).role=="handle"&&p.op==Print::Skip&&
                    links::track(p)==fileId(door+side),label+" assignment");
            return p.solid;
        }
        throw std::runtime_error("Missing "+label);
    };
    const auto& socket=part("pivot socket");
    const auto& carrier=part("pull carrier");
    const auto& grip=part("pull");
    for(int sign:{-1,1}){
        std::string name=sign>0?"upper carrier pilot":"lower carrier pilot";
        const auto& pin=part(name);
        V o=f.at({-104.,sign*27.},0.);
        auto check=[&](bool ok,const char* msg){require(ok,door+name+side+" "+msg);};
        for(int i=0;i<32;++i){
            double a=(i+.39)*2.*pi/32.;
            V r=std::cos(a)*f.u+std::sin(a)*f.v;
            auto radius=[&](const Solid& s,double d,double expect){
                auto h=hits(s,o+d*n,r,0.,7.);
                check(!h.empty()&&std::abs(h.front()-expect)<.035,"pilot or receiver radius");
            };
            radius(pin,-25.,5.5);radius(pin,-20.,2.96);radius(carrier,-20.,3.25);
            radius(pin,-11.,2.5);radius(socket,-11.,2.75);
            auto axial=[&](const Solid& s,double off){return hits(s,o+off*r,n,-30.,0.);};
            auto flange=axial(pin,4.8),ear=axial(carrier,4.8),saddle=axial(socket,4.8);
            auto shaft=axial(pin,1.),full=axial(pin,2.48);
            check(flange.size()==2&&ear.size()==2&&saddle.size()==2&&
                  shaft.size()==2&&full.size()==2,"broken seat or register");
            check(std::abs(ear.front()-flange.back()-.22)<.002&&
                  std::abs(ear.back()-ear.front()-8.2)<.002&&
                  std::abs(saddle.front()-ear.back()-.35)<.002,"opposed bearing lands");
            check(std::abs(shaft.back()-flange.back()-16.)<.002&&
                  full.back()-saddle.front()>6.65&&saddle.back()-shaft.back()>5.5,"short or exposed pilot");
        }
        check(std::abs(stop(pin,carrier,n)-.22)<.002,"flange stop");
        for(const auto* mate:{&carrier,&socket}){
            check(!clashes(pin,*mate)&&clashes(pin.Translate(.55*f.u),*mate),"displaced pilot");
            check(!clearance::linearContact(pin,*mate,-17.*n).found&&
                  !clearance::linearContact(pin.Translate(-17.*n),*mate,17.*n).found,"entry / exit");
        }
    }
    for(std::string name:{"pull pivot","release finger","pull locator","pull stud"}){
        const auto& tongue=part(name);
        auto check=[&](bool ok,const char* msg){require(ok,door+name+side+" "+msg);};
        check(!clashes(tongue,grip)&&std::abs(stop(tongue,grip,n)-.28)<.002,"blind seat");
        check(clashes(tongue.Translate(.45*n),grip),"overtravel");
        // A shallow pocket or just two opposed faces cannot pass these
        // tests. The walls still guide all four directions 5 mm off seat.
        for(auto d:{f.u,-f.u,f.v,-f.v}){
            double gap=stop(tongue,grip,d);
            check(gap>.25&&gap<.30,"transverse relief");
            check(clashes(tongue.Translate(.5*d-5.*n),grip),"missing wall");
            check(!clashes(tongue.Translate(.5*d-7.*n),grip),"trapped tongue");
        }
        check(!clearance::linearContact(grip,tongue,7.*n).found&&
              !clearance::linearContact(grip.Translate(7.*n),tongue,-7.*n).found,"undercut");
    }
    std::cout<<door<<side.back()<<" two pilots, four guided roots and displacement controls passed\n";
}
// Use the same four pierced skins as the panel exporter. A common
// displacement leaves mutual clearance within a moving group unchanged.
void verifyReturns(const Model& m,const Solid& panel,bool front,bool right){
    std::string door=front?"Front door ":"Rear door ",side=right?" R":" L";
    auto f=pulls::seat(front,right);
    auto n=f.normal;
    auto find=[&](std::string name)->const Part&{
        for(const auto& p:m.parts)if(p.name==door+name+side)return p;
        throw std::runtime_error("Missing "+door+name+side);
    };
    const auto& carrier=find("pull carrier").solid;
    const std::array bracket={&carrier,&find("pivot socket").solid,&find("release socket").solid,
                              &find("upper carrier pilot").solid,&find("lower carrier pilot").solid};
    // Suppress just the returns. The five original parts must regain
    // their unopposed inward path against this skin and the other pulls.
    for(auto member:bracket){
        auto clear=[&](const Solid& other){return !clearance::linearContact(*member,other,-9.*n).found;};
        require(clear(panel),door+"unexpected sheet stop");
        for(const auto& p:m.parts){
            if(p.group!="Handles"||links::track(p)!=fileId(door+side))continue;
            if(std::find(bracket.begin(),bracket.end(),&p.solid)==bracket.end())
                require(clear(p.solid),"Unexpected stop on "+p.name);
        }
    }
    for(bool pivot:{true,false})for(int sign:{-1,1}){
        std::string name=sign>0?"upper ":"lower ";
        name+=pivot?"pivot retainer":"release retainer";
        const auto& part=find(name);
        const auto& clip=part.solid;
        const auto& blade=find(pivot?"pull pivot":"release finger").solid;
        const auto& socket=find(pivot?"pivot socket":"release socket").solid;
        const auto& seal=find(pivot?"pull front seal":"pull rear seal").solid;
        auto check=[&](bool ok,const char* msg){require(ok,part.name+" "+msg);};
        check(part.group=="Door hardware"&&classify(part).role=="hardware"&&
              links::track(part)==fileId(door+side)&&part.op==Print::Skip,"assignment");
        // Cut both contact lands at three stations. Include the sheet,
        // outer seal and rear carrier in every ray, in installed order.
        for(double t:{-.65,.017,.65}){
            double u=pivot?-98.05+t*10.2:61.35+t*5.15;
            V o=f.at({u,sign*(pivot?12.6:17.2)},0.);
            auto axial=[&](const Solid& s){return hits(s,o,n,-27.,3.2);};
            auto c=axial(clip),p=axial(panel),a=axial(carrier),g=axial(seal);
            check(c.size()==4&&p.size()==2&&a.size()==2&&g.size()==2,"broken land");
            auto normal=[&](const Solid& s,size_t index){
                auto ray=s.RayCast(o-27.*n,o+3.2*n);
                check(index<ray.size(),"missing bearing face");
                return dot(ray[index].normal,n);
            };
            check(normal(clip,1)>.999&&normal(carrier,0)<-.999&&
                  normal(clip,2)<-.999&&normal(panel,1)>.995,"bearing normals");
            check(std::abs(c[1]-c[0]-.48)<.002&&std::abs(c[3]-c[2]-.48)<.002&&
                  std::abs(a[0]-c[1]-.28)<.002&&std::abs(g[0]-c[3]-.17)<.002&&
                  c[2]-p[1]>.15&&c[2]-p[1]<.2,"return or sheet depth");
        }
        for(const auto* mate:{&panel,&carrier,&socket,&blade,&seal})
            check(!clashes(clip,*mate),"overlap at rest");
        // Test each leg independently. The five-part bracket encounters
        // the rear leg. Including the returns must still stop at the skin.
        double back=stop(carrier,clip,-9.*n),outer=stop(clip,panel,-9.*n);
        check(std::abs(back-.28)<.002&&outer>.15&&outer<.19&&back+outer<.48,"free retreat");
        check(clashes(carrier.Translate(-.4*n),clip)&&clashes(clip.Translate(-.3*n),panel),
              "missed axial overtravel");
        check(clashes(clip.Translate(.3*n),seal),"missed seal intrusion");
        // Disable one leg at a time without removing the web. Neither
        // shortened part may provide both contacts.
        double datum=dot(f.origin,n);
        auto noBack=clip.TrimByPlane(n,datum-22.);
        auto noFront=clip.TrimByPlane(-n,-datum+2.);
        check(!noBack.IsEmpty()&&!noFront.IsEmpty()&&
              !clearance::linearContact(carrier,noBack,-9.*n).found&&
              !clearance::linearContact(noFront,panel,-9.*n).found&&
              std::abs(stop(carrier,noFront,-n)-back)<.002&&
              std::abs(stop(noBack,panel,-n)-outer)<.002,"missing-leg controls");
        V shift=-sign*(pivot?5.:6.4)*f.v;
        double capture=stop(clip,blade,shift);
        check(capture>.5&&capture<1.&&clashes(clip.Translate(.3*shift),blade),"missing key");
        auto displaced=clip.Translate((capture-.01)*normalize(shift));
        check(stop(displaced,panel,-n)<.19&&stop(carrier,displaced,-n)<.3,"lost overlap at key");
        check(std::abs(stop(clip,carrier,n)-back)<.002,"premature axial release");
        // After the grip and tongue leave, shift the return into the
        // opening before withdrawing it. Test both directions at both
        // stages against unchanged seats and aperture edges.
        auto free=clip.Translate(shift);
        V out=28.*n;
        for(const auto* mate:{&panel,&carrier,&socket,&seal}){
            auto clear=[&](const Solid& a,V d){return !clearance::linearContact(a,*mate,d).found;};
            check(clear(clip,shift)&&clear(free,-shift)&&clear(free,out)&&
                  clear(free.Translate(out),-out),"release or return obstructed");
        }
    }
    std::cout<<door<<side.back()<<" four formed returns, carrier and sheet stops, release controls passed\n";
}
}
int main()try{
    p2::Model m;p2::pulls::add(m);
    p2::checkLabels(m);
    size_t handles=0;
    for(const auto& p:m.parts)if(p.group=="Handles")++handles;
    require(handles==52&&m.parts.size()==68,"Handle and return inventory");
    for(bool front:{true,false})for(bool right:{true,false})verify(m,front,right);
    p2::Model fittings;
    auto panels=p2::bodyPanelPatches(p2::buildSkin());
    for(bool front:{true,false})for(bool right:{true,false}){
        std::string name=front?"Front door ":"Rear door ";
        name+=right?"R":"L";
        const auto it=std::find_if(panels.begin(),panels.end(),[&](const auto& p){return p.name==name;});
        require(it!=panels.end(),"Missing "+name);
        auto panel=p2::openings::finish(fittings,name,p2::adaptiveBand(it->faces,.039));
        verifyReturns(m,panel,front,right);
    }
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<"\n";
    return 1;
}
