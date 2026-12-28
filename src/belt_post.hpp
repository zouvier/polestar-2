#pragma once
#include "p2/model.hpp"

namespace p2::belt {
// Right-hand, installed millimetres. The post cut-outs and the loose
// hardware share these centres. Only the first hand is authored here.
constexpr V axis{2419.,716.,408.};
constexpr V crown{2516.,559.,1160.};
constexpr P highPivot{2516.,1185.},runnerTop{2516.,1263.};
// Transverse sections of the two X-axis shafts are given in Y,Z.
constexpr P exitAxis{683.,465.},rollerAxis{577.8,1152.6};
constexpr P reelTop{2425.,533.},reelFoot{2416.,346.},heel{2468.,355.};
constexpr P middle{2467.,930.};
constexpr double slope=.195;
constexpr double drop=.303;

// The same sequence drives the portable model and the STEP modules.
// Keep the winding as one ring. No internal lock, threads or load data.
template<class T,class Emit> struct Post {
    using Body=typename T::Body;
    const Emit& add;
    explicit Post(const Emit& emit):add(emit){}

    static Body across(double x0,double x1,double y,double z,double radius,int count=52){
        return T::cylinder(x1-x0,radius,count).Rotate(0.,90.,0.).Translate({x0,y,z});
    }
    static Body stamping(const Poly& outline,double y0,double y1,double roll=.65){
        return T::rolled(outline,-y1,-y0,roll).Rotate(90);
    }
    static Body cylinderY(double r,double y0,double y1,double x,double z,int count){
        return T::cylinder(y1-y0,r,count).Rotate(-90).Translate({x,y0,z});
    }
    static Body pin(P p,double front,double end,double r,double head){
        auto shaft=cylinderY(r,front-.24,end,p.x,p.y,40);
        auto lip=cylinderY(head,front-1.3,front,p.x,p.y,44);
        auto cap=cylinderY(.83*head,front-5.,front-.8,p.x,p.y,6);
        return shaft+lip+cap;
    }

    // The earlier workshop drawing shows a partly recessed box with two
    // fixing ears. Keep the visible frame, shell and winding separate. The
    // remaining internal mechanisms are deliberately absent.
    void cage()const{
        auto xy=[](double a,double b,double r){
            return across(axis.x+a,axis.x+b,axis.y,axis.z,r);
        };
        auto drum=xy(-24.,24.,15.4)+xy(-32.,32.,8.25);
        for(int sign:{-1,1}){
            auto end=xy(24.62,26.1,32.7);
            auto flange=end+xy(25.,31.3,14.);
            if(sign<0)flange=T::mirrorX(flange).Translate({2.*axis.x,0,0});
            drum=drum+flange;
        }
        add("spindle",Alloy,drum);
        add("winding",Belt,xy(-22.,22.,30.9)-xy(-23.,23.,15.96));
        auto rim=roundCorners({{672.,378.},{678.,370.},{731.,370.},{751.,394.},{751.,439.},
                               {737.,484.},{677.,496.},{667.,489.},{667.,462.},{673.,444.}},5.,5);
        auto ear=T::prism(rim,27.1,2.7).Transform({{0.,1.,0.},{0.,0.,1.},{1.,0.,0.},{axis.x,0.,0.}});
        ear=ear-xy(25.,35.,15.);
        auto stud=across(axis.x+24.,axis.x+33.,exitAxis.x,exitAxis.y,4.7);
        ear=ear-stud;
        // Both cheeks are part of the formed support. Turn the base behind
        // the panel and retain a small offset under each external foot.
        auto cup=ear+T::mirrorX(ear).Translate({2.*axis.x,0.,0.});
        cup=cup+T::box({2419.,713.,372.},{58.,67.,2.5});
        cup=cup+T::box({2419.,751.,409.},{58.,2.45,43.});
        cup=cup+T::box({2419.,724.,481.},{58.,19.,2.65});
        auto wing=T::sectionPrism(roundCorners({{2387.,488.},{2387.,496.},{2417.,501.},
            {2417.,541.},{2432.,541.},{2432.,536.},{2440.,536.},{2440.,541.},
            {2444.,541.},{2444.,532.},{2433.,532.},{2433.,501.},{2451.,497.},{2451.,488.}},1.6,4),657.,659.9);
        auto foot=T::sectionPrism(rect(2403.,336.5,2429.,376.,4.),656.1,659.);
        wing=wing-cylinderY(4.2,653.,670.,reelTop.x,reelTop.y,40);
        foot=foot-cylinderY(6.4,653.,670.,reelFoot.x,reelFoot.y,48);
        auto roof=T::box({2419.,679.5,491.5},{62.,42.,2.6});
        auto shoe=T::box({2416.,673.,372.},{23.,30.,2.6});
        add("reel carrier",Brake,cup+roof+shoe+wing+foot);
        auto shaft=across(2387.,2451.,exitAxis.x,exitAxis.y,4.08)+across(2393.,2445.,exitAxis.x,exitAxis.y,8.);
        add("exit spindle",Alloy,shaft);
        // Smooth shell on one side, returned cover on the other.
        auto drumEnd=xy(31.95,38.5,27.5)-xy(29.,34.,10.);
        drumEnd=drumEnd+xy(38.,39.25,15.);
        add("reel cap",Seal,drumEnd);
        auto side=T::prism(roundCorners({{683.,382.},{729.,382.},{742.,396.},
                            {743.,439.},{730.,469.},{700.,471.},{683.,430.}},8.,4),2381.,7.7)
                        .Transform({{0.,1.,0.},{0.,0.,1.},{1.,0.,0.},{0.,0.,0.}});
        side=side-xy(-34.,-29.,14.79);
        side=side-across(2384.,2392.,exitAxis.x,exitAxis.y,6.);
        add("reel flank",Graphite,side);
        auto shield=stamping(roundCorners({{2384.,376.},{2450.,376.},{2454.,407.},
                             {2454.,446.},{2384.,446.}},5.,5),666.,672.,1.8);
        for(int i=0;i<4;++i)shield=shield+T::ovalBox({2419.,665.85,385.+i*5.5},{47.,2.7,2.7},1.);
        add("reel shield",Graphite,shield);
        add("upper reel bolt",Alloy,pin(reelTop,656.55,695.,3.58,7.));
        add("lower reel bolt",Alloy,pin(reelFoot,655.65,696.,5.77,9.));
    }

    void guide()const{
        auto tilt=[](const Body& s){return T::shear(s,0.,-drop,crown);};
        auto way=T::sectionPrism(rect(-15.,9.,15.,113.,4.),31.,34.8);
        for(double a:{-1.,1.}){
            way=way+T::box({13.5*a,27.5,60.},{3.,8.5,99.});
            way=way+T::box({11.5*a,23.9,60.},{6.,2.2,99.});
        }
        for(int j=0;j<4;++j)
            way=way-cylinderY(3.3,27.,37.,0.,42.+j*13.,36);
        way=way-cylinderY(5.6,27.,37.,0.,103.,42);
        way=way-cylinderY(5.6,27.,37.,0.,25.,42);
        add("upper runner",Brake,tilt(way));
        auto slide=T::sectionPrism(rect(-11.5,12.,11.5,39.,2.),25.6,30.4);
        slide=slide-cylinderY(5.5,20.,35.,0.,25.,42);
        add("upper carriage",Alloy,tilt(slide));
        auto dropArm=roundCorners({{-37.,-14.},{-37.,-4.},{-12.,34.},{-8.,36.},{8.,36.},
                                  {12.,34.},{37.,-4.},{37.,-14.},{27.,-14.},{26.,3.},
                                  {19.,10.},{-19.,10.},{-26.,3.},{-27.,-14.}},1.94,5);
        auto lead=stamping(dropArm,12.8,21.7,.72);
        lead=lead-cylinderY(5.6,9.,25.,0.,25.,42);
        lead=tilt(lead);
        lead=lead-cylinderY(10.2,551.,567.7,highPivot.x,highPivot.y,56);
        lead=lead-across(2478.,2553.,rollerAxis.x,rollerAxis.y,3.);
        add("guide yoke",Seal,lead);
        add("guide roller",Graphite,across(2481.,2551.,rollerAxis.x,rollerAxis.y,2.46)
                       +across(2490.8,2541.2,rollerAxis.x,rollerAxis.y,5.67));
        add("guide pivot",Alloy,pin(highPivot,567.38,600.,4.82,8.7));
        add("runner bolt",Brake,pin(runnerTop,555.15,604.,5.,7.85));
        // The second web guide sits below the shoulder anchorage behind the trim.
        auto loop=stamping(rect(-33.,-16.,33.,19.,5.5),652.5,655.6,.8);
        loop=loop+T::ovalBox({0.,640.25,-7.},{61.,3.8,7.},1.15);
        for(double sign:{-1.,1.}){
            loop=loop+T::box({sign*30.,646.5,-5.},{5.,14.,15.});
            loop=loop-cylinderY(4.,650.,661.,sign*15.,10.,36);
            add(sign<0?"middle guide front bolt":"middle guide aft bolt",Alloy,
                  pin({middle.x+sign*15.,middle.y+10.},652.,685.,3.22,6.));
        }
        add("middle guide",Graphite,loop.Translate({middle.x,0.,middle.y}));
    }

    void eye()const{
        // The lower end folds around the eye. A separate shroud covers the
        // fold on both sides. No tensioner, sensing or internal load path.
        P bottom{2472.,376.};
        auto plate=stamping(roundCorners({{2439.,384.},{2439.,370.},{2453.,344.},
                         {2483.,344.},{2505.,370.},{2505.,384.}},4.,6),601.1,610.9);
        plate=plate-T::sectionPrism(rect(2445.,364.,2499.,388.,3.),598.,617.);
        plate=plate-cylinderY(5.9,600.,612.,heel.x,heel.y,48);
        plate=plate-across(2436.,2510.,606.,bottom.y,3.36);
        add("lower eye",Brake,plate);
        add("end cross pin",Alloy,across(2437.,2507.,606.,bottom.y,2.9)+across(2446.,2498.,606.,bottom.y,5.78));
    }

    void anchor()const{
        add("heel spacer",Graphite,cylinderY(8.1,611.5,659.46,heel.x,heel.y,44)-
                                      cylinderY(5.9,606.,662.,heel.x,heel.y,44));
        add("heel bolt",Alloy,pin(heel,600.7,694.,5.2,9.));
    }

    // Seating lands follow the local slope of each skin. The distances
    // are picked from sections of these two model pressings. Spacers and
    // captive collars stand in for unseen hardware. No thread specification.
    void supports()const{
        auto spacer=[&](const char* name,P p,double lo,double hi,double r,double bore,
                        double begin=0.,double end=0.){
            auto shape=T::sleeve(lo,hi,r,bore,begin,end);
            add(name,Brake,shape.Translate({p.x,0.,p.y}));
        };
        spacer("reel upper land",reelTop,660.27,663.17,7.,4.2,0.,.019);
        spacer("reel upper bush",reelTop,666.54,684.53,8.,4.2,.019,.013);
        spacer("reel lower bush",reelFoot,662.46,682.08,9.5,6.35,.038,.013);
        spacer("heel bush",heel,662.92,677.53,8.1,5.8,.011,.011);
        for(bool aft:{false,true}){
            P seat{middle.x+(aft?15.:-15.),middle.y+10.};
            spacer(aft?"middle aft bush":"middle front bush",seat,659.42,674.82,7.1,3.96,-.106,-.111);
        }
        spacer("runner support",runnerTop,563.,569.68,9.8,5.65,-drop,-.296);
        spacer("runner bush",runnerTop,573.,593.44,8.76,5.65,-.296,-.28);
        spacer("runner washer",runnerTop,555.52,558.32,7.82,5.65,0.,-drop);
        spacer("lower track boss",highPivot,586.67,593.73,10.,5.65,-drop,-.316);
        spacer("guide collar",highPivot,573.45,576.62,7.55,5.42,-drop,-drop);
    }
};
} // namespace p2::belt
