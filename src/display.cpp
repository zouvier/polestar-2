#include "display.hpp"
#include <stdexcept>

// Photo study of removed 32316263 AA units. See tools/display-study.
// All fastening details are illustrative. No pinout or electrical model.
namespace p2::display {
namespace {
using profile::Recipe;
using profile::Feature;
using Parts=std::vector<Piece>;
constexpr double halfW=107.2,halfH=135.9;
constexpr double activeX=.30*11.15*inch,activeZ=.40*11.15*inch;
constexpr double upper=83.6,lower=-87.85,side=50.8;
constexpr double frontSeat=25.72,carrierFace=26.02,carrierRear=28.82;
constexpr double postFace=8.77,castingTip=10.25;
std::string end(double x){return x<0.?" R":" L";}
std::string quadrant(P c){
    return std::string(c.y>0.?" upper":" lower")+end(c.x);
}
const std::array<P,4> seats{{{-side,upper},{side,upper},{-side,lower},{side,lower}}};
const std::array<P,4> outer{{{-77.65,81.9},{73.2,81.9},{-77.65,-102.9},{73.2,-102.9}}};
const std::array<P,5> shield{{{-51.7,43.8},{10.9,43.8},{52.92,11.8},{-51.7,-66.4},{51.7,-66.4}}};
Recipe& part(Parts& out,const std::string& suffix,Mat mat){
    out.push_back({"Centre display"+suffix,mat,{}});
    return out.back().shape;
}
Poly panel(double w,double h,double r,double x=0.,double z=0.,int n=6){
    return rect(x-w/2.,z-h/2.,x+w/2.,z+h/2.,r,n);
}
void pad(Recipe& r,Poly p,double near,double far){
    r.extrude(std::move(p),-far,-near);
}
void slot(Recipe& r,Poly p,double near,double far){
    r.cut.push_back({Feature::Extrusion,std::move(p),{},-far,-near});
}
void peg(Recipe& r,P c,double rad,double near,double far){
    r.pin(rad,-far,-near,c,56);
}
void hole(Recipe& r,P c,double rad,double near,double far){
    r.bore(profile::axis(rad,-far,-near),c,64);
}
void spin(Recipe& r,P c,Poly path,int n=64){
    for(auto& p:path)p.y=-p.y;
    std::reverse(path.begin(),path.end());
    r.add.push_back({Feature::Turning,std::move(path),c,0,0,n});
}
void screw(Parts& out,const std::string& label,P c,double tip,double face,double shank,
           double head,double height,Mat mat){
    auto& r=part(out,label,mat);
    spin(r,c,{{0.,tip},{.72*shank,tip},{shank,tip+.4},
        {shank,face},{head-.24,face},{head,face+.24},{head,face+.23*height},
        {head-.14,face+.33*height},{.86*head,face+.35*height},
        {.85*head,face+.79*height},{.69*head,face+height},{0.,face+height}});
    Poly lobes;
    for(int i=0;i<48;++i){
        double a=i*pi/24.;
        lobes.push_back(c+polar(head*(.385+.073*std::cos(6.*a)),a));
    }
    slot(r,std::move(lobes),face+.49*height,face+height+1.);
}
void lens(Parts& out){
    // Full cover lens with the black mask, LCD and the short home index
    // behind it. The index is below the optical field, under the glass.
    pad(part(out," lens",Optic),panel(211.4,268.8,10.95,0.,0.,13),0.,1.12);
    auto& mask=part(out," surround",Black);
    pad(mask,panel(210.8,268.3,10.7,0.,0.,12),1.34,2.35);
    slot(mask,panel(2.*activeX+.74,2.*activeZ+.74,1.86),1.,2.72);
    slot(mask,panel(26.65,1.38,.58,0.,-125.15),1.,2.72);
    pad(part(out," lower mark",PlaqueWhite),panel(26.,.96,.45,0.,-125.15),1.36,1.86);
    pad(part(out,"",Screen),panel(2.*activeX,2.*activeZ,1.62,0.,0.,9),1.39,3.78);
    auto& back=part(out," backing",Graphite);
    pad(back,panel(204.4,261.1,9.4,0.,0.,9),4.05,5.43);
    for(P c:outer){
        peg(back,c,3.26,3.92,6.02);
        hole(back,c,1.43,3.77,6.22);
    }
    // The narrow rolled edge hides the individual mask and glass edges.
    auto& shell=part(out," case",Black);
    pad(shell,panel(halfW*2.,halfH*2.,12.4,0.,0.,12),.24,6.61);
    slot(shell,panel(212.,269.44,11.37,0.,0.,12),-.44,1.24);
    slot(shell,panel(211.34,268.9,11.,0.,0.,12),.98,2.51);
    slot(shell,panel(206.,263.,9.85,0.,0.,9),2.34,5.76);
    slot(shell,panel(122.,199.2,10.85,0.,-.86),4.84,10.);
    for(P c:outer){
        hole(shell,c,3.71,4.92,6.27);
        hole(shell,c,1.85,5.05,7.22);
    }
    for(P c:outer)
        screw(out," case screw"+quadrant(c),c,4.18,6.78,1.24,2.94,1.44,Graphite);
}
void electronics(Parts& out){
    auto& tray=part(out," receiver tray",Seal);
    pad(tray,panel(128.4,202.4,12.4,0.,-1.),6.95,15.12);
    pad(tray,panel(120.8,197.7,10.3,0.,-.86),5.77,8.03);
    slot(tray,panel(114.3,189.5,8.2,0.,-1.),5.16,13.07);
    slot(tray,panel(57.6,30.4,3.6,-7.4,19.),12.5,16.);
    for(P c:seats){
        peg(tray,c,5.41,postFace,14.42);
        hole(tray,c,2.55,8.6,15.34);
    }
    // Hollow first. Each post then enters the 13.07 wall by .93 mm.
    // Estimate a blind seat using the adjacent post plane and the case
    // screw's .26 mm end relief. Leave the casting through-holes alone.
    auto& posts=out.back().posts;
    for(P c:shield){
        peg(posts,c,3.17,postFace,14.);
        hole(posts,c,1.43,castingTip-.26,15.36);
    }
    // A shallow raised lid separated from the actual rear radio casting.
    auto& casting=part(out," radio casting",Chrome);
    pad(casting,panel(114.4,185.,8.4,0.,-2.1),15.44,16.96);
    slot(casting,panel(94.,94.6,3.8,0.,-10.5),15.,18.);
    for(P c:seats)hole(casting,c,4.92,15.,17.2);
    for(P c:shield)hole(casting,c,1.85,15.,17.2);
    for(double z:{upper,-67.})hole(casting,{0.,z},5.1,15.,17.3);
    auto& cap=part(out," control shield",Alloy);
    pad(cap,panel(98.9,99.2,5.9,0.,-10.5),17.23,20.71);
    slot(cap,panel(95.8,96.2,4.8,0.,-10.5),17.,19.48);
    slot(cap,panel(25.76,24.1,2.55,-21.,19.),19.,21.);
    slot(cap,panel(15.61,20.76,3.95,6.6,19.),19.,21.);
    for(P c:seats){
        auto& stud=part(out," threaded sleeve"+quadrant(c),Alloy);
        spin(stud,c,{{2.45,15.47},{4.21,15.47},{4.46,15.86},
            {4.46,24.84},{4.18,frontSeat},{2.73,frontSeat},{2.3,25.23},{2.3,15.83}});
    }
    for(int i=0;i<int(shield.size());++i)
        screw(out," casting screw "+std::to_string(i+1),shield[i],castingTip,17.18,1.22,2.84,1.72,Alloy);
    for(double z:{upper,-67.}){
        auto& g=part(out,z>0.?" upper locator":" lower locator",Sensor);
        P c{0.,z};
        peg(g,c,4.56,15.46,20.26);peg(g,c,6.11,17.4,18.84);
        pad(g,panel(11.28,4.32,1.,0.,z),18.,23.2);
        pad(g,panel(4.32,11.28,1.,0.,z),18.,23.2);
        hole(g,c,1.26,15.,24.);
    }
}
void connectors(Parts& out){
    P c{-21.,19.};
    auto& box=part(out," rectangular receptacle",Sensor);
    pad(box,panel(24.78,23.28,2.15,c.x,c.y),13.37,23.2);
    slot(box,panel(21.32,19.76,1.33,c.x,c.y),14.86,23.54);
    pad(box,panel(16.,3.46,1.15,c.x,c.y-3.28),14.32,19.95);
    pad(box,panel(2.08,4.65,.58,c.x-8.16,c.y+7.64),14.12,21.6);
    pad(box,panel(2.08,4.65,.58,c.x+8.16,c.y+7.64),14.12,21.6);
    // A keyed outer moulding and concentric coax shells. Deliberately
    // leave both electrical interfaces unassigned.
    auto& sleeve=part(out," signal socket",Sensor);
    c={6.6,19.};
    pad(sleeve,panel(14.79,19.9,3.7,c.x,c.y),13.37,21.72);
    slot(sleeve,panel(13.14,17.73,3.,c.x,c.y),14.78,22.06);
    auto& key=part(out," socket key",Washer);
    pad(key,panel(11.98,16.66,4.75,c.x,c.y),15.11,23.15);
    hole(key,c,5.12,15.,24.);
    slot(key,panel(3.2,3.23,.52,c.x,c.y+7.54),16.88,24.);
    auto& contact=part(out," coax shield",Chrome);
    spin(contact,c,{{1.3,15.24},{4.52,15.24},{4.52,16.17},{3.12,16.37},
                    {3.12,22.3},{2.86,22.59},{1.3,22.59}});
    peg(part(out," coax insert",Gold),c,1.01,15.24,22.95);
}

void bracket(Parts& out){
    auto& r=part(out," carrier",Sensor);
    pad(r,panel(125.8,190.75,10.5,0.,-2.12,9),carrierFace,carrierRear);
    slot(r,panel(60.2,37.8,6.25,-9.55,21.46),25.72,29.5);
    slot(r,panel(26.8,14.06,1.66,0.,upper),25.79,29.65);
    slot(r,panel(20.2,13.8,3.6,0.,-67.),25.79,30.);
    for(P c:seats){
        peg(r,c,7.4,27.,30.16);
        hole(r,c,2.78,25.,30.68);
    }
    // Moulded ribs outside the clamping circles run across the panel.
    for(double x:{-58.,58.})pad(r,panel(1.84,135.25,.8,x,.51),28.,31.36);
    for(double z:{64.,-49.9,-78.2})
        pad(r,panel(116.6,1.6,.68,.0,z),27.93,31.06);
    for(double x:{-14.87,14.87})
        pad(r,panel(1.54,42.9,.64,x,-71.65),27.97,30.84);
    for(double x:{-34.,34.}){
        pad(r,panel(16.8,27.7,2.,x,96.5),27.57,30.32);
        pad(r,panel(14.36,14.57,1.,x,102.),29.21,36.18);
        slot(r,panel(9.46,9.29,.93,x,102.),30.91,36.47);
        pad(r,panel(11.9,10.1,1.6,x,-70.4),28.27,33.15);
        slot(r,panel(9.1,7.33,.86,x,-70.4),29.5,34.);
    }
    for(double x:{-12.35,12.35})pad(r,panel(4.14,15.,1.86,x,-99.3),26.9,30.1);
    pad(r,panel(14.,17.,2.15,0.,-85.45),28.,34.03);
    slot(r,panel(10.9,12.33,.67,0.,-85.45),29.21,34.37);
    for(P c:seats)
        screw(out," carrier screw"+quadrant(c),c,17.24,30.33,2.02,4.96,2.88,Brake);
    for(double x:{-34.,34.}){
        auto& clip=part(out," retaining clip"+end(x),Graphite);
        pad(clip,panel(8.79,8.63,.72,x,102.),31.25,42.96);
        slot(clip,panel(6.45,6.3,.57,x,102.),30.74,43.1);
        slot(clip,panel(3.37,4.06,.75,x,106.),34.,39.);
        pad(clip,panel(9.92,10.,.91,x,102.),42.62,44.83);
        auto& tab=part(out," lower key"+end(x),Seal);
        pad(tab,panel(8.5,6.8,.72,x,-70.4),29.83,43.18);
        pad(tab,panel(10.67,8.,.65,x,-70.4),42.63,45.73);
    }
    auto& latch=part(out," centre latch",Seal);
    pad(latch,panel(10.2,11.65,1.51,0.,-85.45),29.55,36.97);
    slot(latch,panel(5.22,9.56,.56,0.,-85.45),29.,37.54);
    pad(latch,panel(13.5,3.61,.78,0.,-90.85),34.5,37.61);
}
constexpr double dockSpan=64.5,button=51.;
Solid place(const Solid& raw){return raw.Rotate(0.,0.,-90.).Rotate(0.,pitch,0.).Translate(origin);}
void dock(Parts& out){
    // Sectioned dash receiver. The two upper retainers and two lower keys
    // pass through real windows. The central cable path remains open.
    auto& cradle=part(out," dock",Seal);
    out.back().name="Display cradle";
    pad(cradle,panel(111.,188.6,7.7,0.,16.1),36.66,41.82);
    slot(cradle,panel(94.4,122.,7.5,0.,8.3),36.,42.44);
    for(double x:{-34.,34.}){
        slot(cradle,panel(9.6,9.42,.84,x,102.),36.,42.33);
        slot(cradle,panel(9.28,7.56,.85,x,-70.4),36.,42.33);
    }
    pad(cradle,panel(109.1,39.,6.7,0.,22.),40.7,74.66);
    slot(cradle,panel(101.,31.45,3.45,0.,22.),41.94,76.);
    for(double x:{-51.,51.})pad(cradle,panel(4.4,109.,1.6,x,6.),40.87,60.84);
    for(double x:{-dockSpan,dockSpan}){
        double sign=x>0.?1.:-1.;
        pad(cradle,panel(24.9,18.2,5.1,x-3.2*sign,20.),67.34,74.66);
        pad(cradle,panel(7.5,15.6,1.62,54.6*sign,20.),51.9,70.1);
        hole(cradle,{x,20.},3.14,65.,80.);
    }
    // A trial pair of compression sleeves and a grommet pass through the
    // soft covering. Clamp along the tilted axis onto the recessed metal.
    for(double x:{-dockSpan,dockSpan}){
        P c{x,20.};
        auto& collar=part(out," dash spacer"+end(x),Chrome);
        spin(collar,c,{{3.1,74.96},{7.11,74.96},{7.11,77.89},{6.35,78.37},
             {6.35,106.52},{7.,106.94},{7.,109.08},{3.1,109.08}});
        auto& nut=part(out," dash nut"+end(x),Brake);
        spin(nut,c,{{2.76,112.69},{6.85,112.69},{6.85,114.61},{5.2,115.28},
             {5.2,119.82},{4.86,120.3},{2.76,120.3}});
        auto& bolt=part(out," dash bolt"+end(x),Alloy);
        spin(bolt,c,{{0.,62.8},{4.25,62.8},{5.06,63.35},{5.06,65.91},
             {6.,66.04},{6.,67.05},{2.5,67.05},{2.5,121.15},{2.17,121.63},{0.,121.63}});
        Poly recess;
        for(int i=0;i<6;++i)recess.push_back(c+polar(2.4,i*pi/3.));
        slot(bolt,std::move(recess),62.,65.54);
    }
    auto& conduit=part(out," cable sleeve",Seal);
    pad(conduit,panel(73.13,30.,5.,0.,20.),77.,120.83);
    pad(conduit,panel(80.,36.45,6.,0.,20.),75.08,77.74);
    pad(conduit,panel(78.7,34.4,7.,0.,20.),119.34,121.27);
    slot(conduit,panel(68.83,25.83,3.31,0.,20.),74.,124.);
    // Snap buttons pass through the back wall of the lower turned trim
    // and the upper stack skirt. The lip has to pass the far side of
    // the inclined stack wall before the split head can expand.
    for(double x:{-button,button}){
        P c{x,-117.};
        auto& p=part(out," shroud button"+end(x),Graphite);
        spin(p,c,{{0.,23.84},{3.57,23.84},{4.08,24.51},{4.08,26.19},
             {2.2,26.19},{2.2,29.87},{4.12,29.87},{4.12,40.59},
             {2.21,40.59},{2.21,50.42},{3.45,50.42},{3.45,50.87},{1.96,54.83},{0.,54.83}});
        slot(p,panel(1.26,8.2,.39,c.x,c.y),44.35,55.2);
    }
}
} // namespace
std::vector<Piece> profiles(){
    Parts out;
    out.reserve(56);
    lens(out);electronics(out);connectors(out);bracket(out);dock(out);
    return out;
}
Solid pierce(const Solid& original,Host type){
    Recipe tools;
    if(type==Host::Hem||type==Host::Stack){
        for(double x:{-button,button})peg(tools,{x,-117.},2.62,25.,55.);
    }else{
        pad(tools,panel(74.06,30.92,5.35,0.,20.),64.,130.);
        for(double x:{-dockSpan,dockSpan}){
            P c{x,20.};
            if(type==Host::Facing)peg(tools,c,7.76,65.,125.);
            else{
                peg(tools,c,3.16,99.,124.);
                peg(tools,c,7.56,99.,109.35);
                peg(tools,c,7.42,112.41,124.);
            }
        }
    }
    return checked(original-place(profile::collect(tools.add)),"display receiving holes");
}
void install(Model& model){
    for(const auto& p:profiles()){
        try{
            auto s=profile::mesh(p.shape);
            if(!p.posts.add.empty()){
                s=(s+profile::collect(p.posts.add))-profile::collect(p.posts.cut);
                if(s.Decompose().size()!=1)throw std::runtime_error("Disconnected display post");
            }
            model.add("Cockpit",p.name,p.finish,place(s),Print::Skip,
                "11.15 inch nominal display. Removed display photos constrain proportions. "
                "Case, fastener positions, detail and vehicle placement inferred. No fit measurement.");
        }catch(const std::exception& e){
            throw std::runtime_error(p.name+" | "+e.what());
        }
    }
}
}
