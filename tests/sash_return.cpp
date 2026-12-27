// Standalone p2core regression for the post guide and inner waist ends.
// Vehicle mm. The checks describe the reconstruction, not seal compression.
#include "p2/assembly.hpp"
#include "p2/closures.hpp"
#include "p2/linkages.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
void require(bool ok,const std::string& message){
    if(!ok)throw std::runtime_error(message);
}

void check(const Model& model,bool front,bool right){
    std::string door=front?"Front door ":"Rear door ",suffix=right?" R":" L";
    std::string track=fileId(door+suffix);
    std::string window=std::string(front?"front-window-":"rear-window-")+(right?"r":"l");
    auto shape=[&](const std::string& name)->const Solid&{
        std::string label=door+name+suffix;
        for(auto& p:model.parts)if(p.name==label){
            require(links::track(p)==(name=="glass"?window:track),label+" travel");
            require(p.op==Print::Skip&&p.solid.Status()==Solid::Error::NoError&&
                    p.solid.Decompose().size()==1,label+" must be a separate closed solid");
            return p.solid;
        }
        throw std::runtime_error("Missing "+label);
    };
    auto& run=shape("glass run");
    auto& wipe=shape("glass wiper");
    auto& trim=shape("B post applique");
    auto& metal=shape("sash outer pressing");
    auto& belt=shape("waist return");
    auto& pane=shape("glass");
    auto hit=[&](const Solid& s,double x,double z){
        return !s.RayCast({x,right?870.:-870.,z},{x,right?620.:-620.,z}).empty();
    };
    // Sample the two reveals independently of the cabin and opposite door.
    // Removing or misplacing a guide must expose each of these intervals.
    constexpr double z=1132.9375;
    Poly openings=front?Poly{{2428.800,2429.225},{2432.980,2433.350}}:
                        Poly{{2600.405,2600.745},{2604.315,2604.725}};
    for(auto span:openings){
        for(int i=1;i<8;i++){
            double x=mix(span.x,span.y,i/8.);
            require(hit(run,x,z),track+" open glass run at "+std::to_string(x));
            require(!hit(wipe,x,z)&&!hit(trim,x,z)&&!hit(pane,x,z),track+" lost joint control");
        }
        double mid=(span.x+span.y)*.5;
        require(!hit(run,mid+9.,z),track+" over-wide guide");
    }
    Poly ends=front?Poly{{2407.,1013.75},{2410.,1028.125}}:
                    Poly{{2569.5625,1021.5625},{2569.9375,1037.1875}};
    for(auto xz:ends){
        require(hit(belt,xz.x,xz.y),track+" inner waist end");
        require(!hit(belt,xz.x+(front?18.:-18.),xz.y),track+" extended beyond the sash foot");
    }
    auto gap=[&](const Solid& a,const Solid& b,double least,double most,const char* label){
        double d=a.MinGap(b,most+1.);
        require(d>least&&d<most,track+" "+label+" gap "+std::to_string(d));
    };
    gap(run,wipe,.12,.45,"wiping lip");
    gap(run,trim,.25,1.,"post reveal");
    gap(run,metal,.20,.55,"shoulder");
    gap(belt,shape("window ledge"),.75,1.5,"card");
    if(!front)gap(trim,metal,.24,.31,"post land");
    gap(run,pane,.65,1.,"guide to glass");
    gap(wipe,pane,.65,1.,"wiper to glass");
    // Travel is local to the leaf. Keep the viewing aperture open as
    // the pane drops, and detect a deliberate sweep into the wiping lip.
    double x=front?2200.:2850.;
    for(double pct:{0.,25.,50.,75.,100.}){
        auto glass=pane.Transform(links::transform(window,pct).matrix());
        for(auto seal:{&run,&wipe,&belt})
            require(glass.MinGap(*seal,1.)>.15,track+" pane travel "+std::to_string(pct));
        if(pct==0.||pct==100.)
            require(hit(glass,x,1240.)==(pct==0.),track+" lost window excursion");
    }
    auto challenge=pane.Translate({0.,right?1.6:-1.6,0.})^wipe;
    require(challenge.Status()==Solid::Error::NoError&&challenge.Volume()>1.,track+" missed offset pane");
    std::cout<<track<<" guide, waist and pane checks passed\n";
}

// Check the actual outline of each moving trim independently. The
// estimated reveal is the projected X width. Check 3D clearance separately.
void checkReveal(const Model& model,bool right){
    std::string hand=right?" R":" L";
    auto part=[&](std::string name)->const Solid&{
        for(auto& p:model.parts)if(p.name==name+hand)return p.solid;
        throw std::runtime_error("Missing "+name+hand);
    };
    auto& front=part("Front door B post applique");
    auto& rear=part("Rear door B post applique");
    auto& a=part("Front door sash outer pressing");
    auto& b=part("Rear door sash outer pressing");
    auto split=[&](double z,const Solid& lead,const Solid& trail,double limit){
        auto hit=[&](const Solid& s,double x){
            return !s.RayCast({x,right?860.:-860.,z},{x,right?620.:-620.,z}).empty();
        };
        auto edge=[&](const Solid& s,bool leading){
            double datum=2480.+.23*(z-1006.);
            double lo=datum-12.,hi=datum+12.;
            require(hit(s,lo)==leading&&hit(s,hi)!=leading,"Missing post edge"+hand);
            for(int i=0;i<16;++i){
                double x=(lo+hi)*.5;
                if(hit(s,x)==leading)lo=x;
                else hi=x;
            }
            return (lo+hi)*.5;
        };
        double x=edge(lead,true),y=edge(trail,false);
        require(y-x>2.20&&y-x<limit,"Post reveal"+hand+" at "+std::to_string(z));
        for(double t:{.1,.5,.9}){
            double u=mix(x,y,t);
            require(!hit(a,u)&&!hit(b,u),"Exposed post pressing"+hand);
        }
        return (x+y)*.5;
    };
    double bottom=split(1040.,front,rear,2.30);
    for(int z=1050;z<1340;z+=10)split(z,front,rear,2.30);
    double rise=split(1340.,front,rear,2.30)-bottom;
    require(rise>69.5&&rise<71.,"Post rake"+hand);
    split(1034.,front,part("Rear door belt moulding"),2.40);
    split(1355.,part("Front door header reveal strip"),part("Rear door header reveal strip"),2.55);
    require(front.MinGap(rear,3.)>2.,"Crowded post trims"+hand);
}
} // namespace

int main()try{
    p2::Model model;
    p2::addDoorSashes(model,p2::buildSkin());
    p2::addDoorCards(model);
    for(bool right:{false,true})for(bool front:{true,false})check(model,front,right);
    for(bool right:{false,true})checkReveal(model,right);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
