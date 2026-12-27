#include "pack_pumps_check.hpp"
#include "../src/front_axle.hpp"
#include <iostream>

namespace {
using namespace packPumpCheck;
// Keep the receiver in the regression. An empty hole in the removable
// foot alone says nothing about the casting, hand or screw head clearance.
void hostTest(const Parts& parts){
    Model front;addFrontAxle(front);
    auto find=[&](const string& name){
        for(auto& p:front.parts)if(p.name=="Front Drive shelf "+name)return exchangeMesh(p);
        throw std::runtime_error("Missing shelf "+name);
    };
    auto shelf=find("casting"),ring=find("ring L");
    auto& frame=parts.at("carrier");
    auto gap=clearance::surfaceSeparation(frame,shelf);
    expect(gap>.169&&gap<.171&&volume(frame^shelf)<1.e-7,"Carrier feet off shelf");
    retained(frame,shelf,-.3*up);
    int index=0;
    for(V p:{V{886.,54.,0.},V{886.,-54.,0.},V{1007.,-132.,0.}}){
        auto& screw=parts.at("carrier screw "+std::to_string(++index));
        expect(volume(annulus(p,4.3,7.85,561.55,596.55)-shelf)<1.e-6&&
               volume(post(p,4.1,558.,599.)^shelf)<1.e-7,"Missing or blocked shelf boss");
        auto radial=clearance::surfaceSeparation(screw,shelf);
        expect(radial>.14&&radial<.17&&volume(screw^shelf)<1.e-7&&
               !clearance::linearContact(screw,shelf,43.*up).found,"M8 fit and release");
        retained(screw,shelf,{.25,0.,0.});
        expect(volume(screw^ring)<1.e-7,"M8 crosses support ring");
    }
    auto blocked=parts.at("carrier screw 1").Translate({-18.,-217.,0.});
    expect(volume(blocked^shelf)<1.e-7&&volume(blocked^ring)>50.,"Alternative bore control");
}
}

int main()try{
    using namespace packPumpCheck;
    Model m;addPackPumps(m);checkLabels(m);
    expect(m.parts.size()==10,"Expected two pump and brace sets and one carrier set");
    Parts parts;
    for(auto& p:m.parts){
        auto a=classify(p);
        string name=p.name.substr(13);
        bool mount=name.starts_with("carrier"),bolt=name.find("screw")!=string::npos;
        bool band=name.starts_with("brace");
        string group=mount?"Battery pump carrier":name.ends_with("110 W")?
                     "Battery pump 110 W":"Battery pump 50 W";
        double dz=mount?(bolt?-14.:-57.):bolt?27.:band?0.:-13.;
        expect(p.group=="Cooling"&&p.name.starts_with("Battery pump ")&&p.op==Print::Skip&&
               a.title==group&&a.role==(bolt?"fastener":mount?"support":band?"brace":"pump")&&
               a.bodyPart==(!bolt&&!band)&&links::track(p).empty()&&
               length(a.apart-V{0.,0.,-286.})<1.e-8&&length(a.stack-dz*up)<1.e-8,
               "Display assignment "+p.name);
        auto s=exchangeMesh(p);
        expect(s.Decompose().size()==1&&!s.NumDegenerateTris()&&s.Volume()>0.,"Closed part "+p.name);
        for(auto& q:m.parts){
            if(q.name>=p.name)continue;
            auto other=exchangeMesh(q);
            V travel=a.stack-classify(q).stack;
            expect(volume(s^other)<1.e-7&&clearance::surfaceSeparation(s,other)>.15,"Installed overlap");
            if(length(travel)>0.)expect(!clearance::linearContact(s,other,travel).found,"Stack contact");
        }
        parts.emplace(name,s);
    }
    test(parts);hostTest(parts);
    for(auto name:{"Battery pump 15 W","Battery pump carrier screw 4","Battery pump brace 50 W R"}){
        Part other{"Cooling",name,Graphite,{},Print::Skip,"Fixture"};
        expect(classify(other).title=="Cooling module","Unrelated cooling part reclassified");
    }
    std::cout<<"Battery pumps, three shelf feet, keyed seats and release strokes passed.\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
