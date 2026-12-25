#include "p2/scuttle.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <stdexcept>

namespace p2::scuttle {
namespace {
using profile::axis;
using profile::Recipe;
using Units=std::vector<Module>;

// Local sketch axes. In the X fixture, U,V correspond to -Y,+Z.
// For the Z fixture use -X,+Y. Keeping a right-handed transformation
// makes the separate solids identical in the two export paths.
constexpr V X{1.,0.,0.},Y{0.,1.,0.},Z{0.,0.,1.};
Recipe& part(Units& units,std::string label,Mat mat,V origin,char axis='y'){
    manifold::mat3x4 frame{X,Y,Z,origin};
    if(axis=='x')frame={-Y,X,Z,origin};
    if(axis=='z')frame={-X,Z,Y,origin};
    return units.emplace_back(Module{std::move(label),mat,frame,{}}).body;
}
Poly regular(double r,int n=6,P c={},double angle=0.){
    Poly p;
    for(int j=0;j<n;j++)p.push_back(c+polar(r,angle+2.*pi*j/n));
    return p;
}
void punch(Recipe& r,Poly p,double a,double b){
    r.cut.push_back({profile::Feature::Extrusion,std::move(p),{},a,b});
}

// 32373710 BLH, label and exposed housings of a US 2024 take-off.
// The two diagonal fasteners follow that flange. Dimensions, absolute
// installation pose and internal extent are not known. No fluid circuit.
constexpr V hub{0.,-272.,699.};
void interface(Units& parts){
    auto& base=part(parts,"Brake unit flange",Alloy,hub,'x');
    base.extrude(rect(-61.,-52.,61.,52.,10.,7),1129.2,1145.2);
    base.bore(axis(36.7,1125.,1148.),{},80);
    for(double s:{-1.,1.}){
        auto c=P{-pushPin.x*s,pushPin.y*s};
        base.bore(axis(4.94,1126.,1148.),c,56);
        base.bore(axis(8.9,1143.,1148.),c,56);
    }
    auto& seal=part(parts,"Brake unit flange gasket",Seal,hub,'x');
    seal.extrude(rect(-60.,-51.,60.,51.,9.,7),1145.9,1151.7);
    seal.bore(axis(37.6,1143.,1153.),{},80);
    for(double s:{-1.,1.})seal.bore(axis(9.1,1142.,1154.),{-pushPin.x*s,pushPin.y*s},56);
    for(double s:{-1.,1.}){
        std::string hand=s>0.?" lower":" upper";
        V c=hub+V{0.,pushPin.x*s,pushPin.y*s};
        double shoulder=s<0.?1158.7:1161.85;
        auto& stud=part(parts,"Brake unit stud"+hand,Chrome,c,'x');
        stud.turn({{0.,1129.},{4.1,1129.},{4.1,1143.72},{8.2,1143.72},{8.2,1145.83},
              {6.6,1146.7},{4.1,1146.7},{4.1,shoulder+12.5},{3.32,shoulder+13.4},{0.,shoulder+13.4}},56);
        auto& nut=part(parts,"Brake unit stud collar"+hand,Brake,c+X*(shoulder-1174.5),'x');
        nut.turn({{0.,1174.5},{9.74,1174.5},{10.5,1175.4},{10.5,1176.6},
                  {8.54,1177.45},{0.,1177.45}},56);
        nut.extrude(regular(8.6,6,{},s*.38),1176.,1182.5);
        nut.bore(axis(4.59,1173.,1184.),{},48);
    }
    auto& seat=part(parts,"Brake unit input sleeve",Brake,hub,'x');
    seat.turn({{15.6,1128.5},{35.,1128.5},{35.8,1129.4},{35.8,1137.5},{33.,1141.},
               {24.,1141.},{21.,1143.},{16.,1143.},{15.6,1142.}},80);
    auto& boot=part(parts,"Brake unit bellows",Black,hub,'x');
    Poly outline{{8.4,1143.8},{19.8,1143.8},{20.6,1145.},{20.6,1147.},{19.,1148.}};
    for(int j=0;j<5;++j){
        double u=1148.+10.*j;
        for(P q:Poly{{15.7,2.},{15.7,3.5},{20.86,5.2},{21.2,7.2},{20.2,8.9},{19.,10.}})
            outline.emplace_back(q.x,u+q.y);
    }
    for(P q:Poly{{18.7,1199.9},{18.7,1202.},{8.4,1202.}})outline.push_back(q);
    boot.turn(outline,64);
    part(parts,"Brake unit input ring",Paint,hub,'x').turn(
            {{8.2,1202.6},{18.81,1202.6},{19.7,1203.6},{19.7,1211.9},
             {18.7,1213.2},{8.2,1213.2}},72);
    part(parts,"Brake unit input seal",Seal,hub,'x').turn(
            {{8.7,1213.8},{18.48,1213.8},{18.48,1216.9},{17.,1218.6},{8.7,1218.6}},64);
    auto& pin=part(parts,"Brake unit pushrod",Chrome,hub,'x');
    pin.turn({{0.,1129.},{6.7,1129.},{6.7,1217.},{7.25,1219.6},{7.25,1226.8},
              {5.2,1227.8},{4.14,1230.},{4.14,1267.},{4.96,1268.},{0.,1268.}},64);
    pin.extrude(regular(10.6,6,{},.43),1219.4,1225.7);
    Poly ball{{0.,1265.1}};
    for(int j=0;j<=22;++j){
        double angle=(-57.+147.*j/22.)*deg;
        ball.emplace_back(j==22?0.:8.33*std::cos(angle),1273.+8.33*std::sin(angle));
    }
    pin.turn(ball,64);
}
// The two broad covers have different profiles and different depths.
// Keep the stepped aluminium barrel and the pressed closure opposite it
// individually addressable. The sockets are blind visual recesses.
void hydraulics(Units& u){
    const Poly rim=roundCorners({{965.,598.},{1126.,598.},{1126.,741.},
                     {989.,741.},{965.,719.}},8.,6);
    auto& block=part(u,"Brake unit body",Alloy,{});
    block.extrude(rim,-298.,-228.);
    block.extrude(rect(1006.,598.,1126.,637.,10.,5),-243.,-195.);
    block.pin(22.,-205.,-193.,{1087.,620.},64);
    block.bore(axis(11.,-196.,-190.),{1087.,620.},48);
    block.bore(axis(4.2,-225.,-190.),{1087.,620.},40);
    // Four recessed seats and a relieved edge at the motor.
    for(double x:{1031.,1104.})for(double z:{655.,727.})
        block.bore(axis(4.6,-250.,-225.),{x,z});
    block.bore(axis(31.,-235.,-225.),{1067.5,691.},72);
    for(int i=0;i<5;++i){
        double z=609.+26.7*i;
        block.pin(10.,-232.,-220.,{981.,z});
        block.bore(axis(5.4,-243.,-218.),{981.,z});
        block.bore(axis(7.15,-222.,-218.),{981.,z});
    }
    auto& mount=part(u,"Brake unit end casting",Graphite,{});
    mount.extrude(roundCorners({{1011.,643.},{1024.,640.},{1104.,640.},{1118.,654.},
                   {1118.,725.},{1105.,739.},{1030.,739.},{1011.,721.}},8.,6),-226.9,-219.);
    mount.bore(axis(29.,-230.,-214.),{1067.5,691.},72);
    for(double x:{1031.,1104.})for(double z:{655.,727.})
        mount.bore(axis(4.5,-232.,-216.),{x,z});
    auto& motor=part(u,"Brake unit barrel",Chrome,{1067.5,0.,691.});
    motor.turn({{0.,-217.9},{33.5,-217.9},{36.5,-215.},{36.7,-211.},
               {34.8,-208.},{34.8,-163.},{34.3,-161.},{32.2,-159.},
               {26.,-156.},{25.,-153.9},{25.,-141.},{23.,-139.},
               {20.,-138.},{0.,-138.}},96);
    motor.bore({{0.,-146.},{12.,-146.},{15.,-143.},{15.,-135.},{0.,-135.}},{},68);
    auto& band=part(u,"Brake unit barrel band",Graphite,{1067.5,0.,691.});
    band.turn({{35.4,-195.},{35.97,-195.},{35.97,-174.},{35.4,-174.}},96);
    int j=0;
    for(double x:{1031.,1104.})for(double z:{655.,727.}){
        auto& stud=part(u,"Brake unit case screw "+std::to_string(++j),Brake,{x,0.,z});
        stud.turn({{0.,-246.},{3.6,-246.},{3.6,-218.3},{6.6,-218.3},
                   {6.6,-214.5},{5.2,-213.2},{0.,-213.2}},48);
        punch(stud,regular(3.,6,{},.33*j),-215.85,-211.);
    }
    auto& bezel=part(u,"Brake unit control case",Black,{});
    auto cover=[](double d){
        return roundCorners({{964.+d,591.+d},{1125.-d,591.+d},{1125.-d,740.-d},
                {1001.+.4142*d,740.-d},{964.+d,703.-.4142*d}},std::max(3.,11.-d),6);
    };
    bezel.extrude(cover(0.),-325.,-299.);
    punch(bezel,cover(4.),-327.,-316.);
    for(int k=0;k<9;++k){
        double x=1006.+k*13.2;
        punch(bezel,rect(x,733.,x+9.6,741.,1.,3),-319.,-306.);
    }
    auto& shell=part(u,"Brake unit formed cover",Alloy,{});
    shell.extrude(cover(5.),-327.,-317.);
    shell.extrude(cover(9.),-329.5,-326.);
    shell.extrude(rect(984.,653.,1106.,669.,7.),-332.,-328.);
    shell.extrude(rect(1050.,602.,1066.,726.,7.),-332.,-328.);
    shell.pin(32.,-336.,-323.,{1060.,666.},64);
    shell.bore(axis(22.8,-341.,-314.),{1060.,666.},64);
    part(u,"Brake unit cover dome",Chrome,{1060.,0.,666.}).turn(
             {{0.,-384.},{14.,-384.},{21.,-382.},{23.7,-378.},{24.,-374.},
              {24.,-343.},{27.1,-339.9},{30.4,-338.},{30.4,-337.},{0.,-337.}},80);
    auto& socket=part(u,"Brake unit socket",Seal,{0.,-312.,656.},'x');
    socket.extrude(rect(-11.6,-46.,11.6,46.,4.6),943.,962.);
    socket.extrude(rect(-12.6,-47.,12.6,47.,5.),940.,946.);
    punch(socket,rect(-8.1,-42.,8.1,42.,3.9),937.,958.);
    for(int i=0;i<3;++i)
        socket.extrude(rect(-6.6,-26.+26.*i,6.6,-24.6+26.*i,.4),945.,960.);
}

// Shallow white saddle with separate lid, remote filler and pressed
// carrier. The hose and flange are external references only.
void reservoirs(Units& u){
    auto& tank=part(u,"Brake unit saddle tank",Paint,{});
    tank.extrude(roundCorners({{970.,759.},{978.,756.},{1006.,754.},
           {1014.,742.9},{1027.,742.9},{1038.,751.},{1082.,751.},
           {1091.,742.5},{1106.,742.5},{1112.,752.},{1112.,783.},
           {976.,783.}},4.8,5),-296.,-227.);
    // Keyed cap edge and two return catches.
    tank.extrude(rect(982.,767.,1110.,783.,5.),-305.,-290.);
    tank.pin(8.6,-235.,-216.,{1050.,769.});
    tank.bore(axis(5.8,-231.,-214.),{1050.,769.});
    auto& lid=part(u,"Brake unit saddle tank lid",Paint,{1055.,-271.,0.},'z');
    auto edge=roundCorners({{-62.,-40.},{42.,-40.},{85.,-18.},{90.,22.},
               {77.,48.},{-22.,48.},{-56.,25.}},11.,6);
    lid.extrude(edge,783.9,790.5);
    lid.extrude(roundCorners({{-56.,-33.},{39.,-33.},{78.,-13.},{81.,22.},
               {71.,41.},{-21.,41.},{-49.,21.}},9.),789.,794.7);
    lid.pin(21.,794.,795.67,{-7.,8.},72);
    lid.pin(8.7,790.,795.35,{57.,14.},40);
    lid.bore(axis(6.3,791.,797.),{57.,14.},40);
    for(double x:{1006.,1081.}){
        auto& catchTab=part(u,std::string("Brake unit lid tab ")+(x<1010.?"front":"rear"),Paint,{x,0.,0.});
        catchTab.extrude(rect(-6.,767.,6.,791.,2.4),-314.8,-312.5);
        punch(catchTab,rect(-2.2,771.,2.2,781.,1.),-318.,-311.);
    }
    auto& carrier=part(u,"Brake unit reservoir stay",Black,{});
    carrier.extrude(roundCorners({{815.,733.},{879.,733.},{914.,722.},
           {936.,721.},{940.,744.},{978.,746.},{978.,751.},
           {936.,751.},{931.,726.},{913.,727.},{881.,739.},{815.,739.}},2.4,5),-295.,-259.);
    carrier.extrude(roundCorners({{830.,726.},{873.,727.},{921.,713.},{930.,713.},
               {934.,723.},{917.,724.},{878.,736.},{830.,736.}},2.6),-293.,-289.);
    auto& cup=part(u,"Brake unit filler cradle",WheelWell,{863.,-275.,0.},'z');
    cup.extrude(rect(-48.,-42.,49.,40.,18.,7),739.9,757.);
    punch(cup,rect(-43.6,-38.,44.6,36.,14.,7),744.,760.);
    for(double side:{-1.,1.}){
        cup.extrude(rect(-11.,side*45.-8.,11.,side*45.+8.,3.),740.,748.);
        cup.bore(axis(3.7,738.,751.),{0.,side*47.5});
    }
    auto& bottle=part(u,"Brake unit filler reservoir",Paint,{863.,-275.,0.},'z');
    bottle.extrude(rect(-42.5,-36.,43.,34.,13.,7),745.,783.);
    bottle.extrude(rect(-45.,-38.,45.,36.,14.,7),777.,781.);
    bottle.extrude(rect(-38.,-32.,39.,31.,17.,7),781.,788.);
    bottle.turn({{0.,785.},{24.,785.},{22.,791.},{21.,794.},{21.,797.},{0.,797.}},80);
    bottle.bore(axis(16.,767.,799.),{},68);
    for(double side:{-1.,1.}){
        bottle.extrude(rect(-8.,side*40.-14.,8.,side*40.+14.,4.),760.,765.);
        bottle.bore(axis(4.,758.,767.),{0.,side*47.5});
        V tab{863.,-275.+side*47.5,0.};
        std::string suffix=side>0.?" inboard":" outboard";
        auto& pad=part(u,"Brake unit cradle spacer"+suffix,Seal,tab,'z');
        pad.turn({{3.89,748.55},{4.44,748.55},{4.72,749.4},{4.72,758.6},
                  {4.33,759.3},{3.89,759.3}},48);
        auto& pin=part(u,"Brake unit filler pin"+suffix,Graphite,tab,'z');
        pin.turn({{0.,734.},{2.55,734.},{3.04,734.8},{3.04,765.7},
                  {4.56,765.7},{4.56,766.9},{0.,766.9}},48);
        pin.extrude(regular(3.99),766.5,769.9);
    }
    auto& cap=part(u,"Brake unit reservoir cap",Black,{863.,-275.,0.},'z');
    cap.turn({{0.,798.},{22.,798.},{22.,791.9},{27.9,791.9},{28.5,793.},
              {28.5,805.},{26.5,807.},{0.,807.}},96);
    for(int j=0;j<30;++j)cap.pin(1.62,793.,805.,polar(28.23,j*pi/15.),12);
    auto& band=part(u,"Brake unit cap marking",Gold,{863.,-275.,0.},'z');
    band.turn({{20.,807.45},{23.,807.45},{23.,807.91},{20.,807.91}},96);
    auto& feed=part(u,"Brake unit fill tube",Seal,{0.,-273.,770.},'x');
    feed.turn({{6.8,908.96},{10.5,908.96},{10.5,920.},{8.92,922.},{8.92,953.},
               {10.2,954.},{10.2,967.2},{6.8,967.2}},48);
}
// Case 32329716 supplies a pattern for the shell and the two pairs of
// penetrations. Interchange with the MY24 heater is unconfirmed. The
// opening in the dash panel governs the mock-up, not a service datum.
constexpr V pipePlane{0.,0.,654.};
void air(Units& u){
    auto foot=[](double d){
        return roundCorners({{-50.-d,47.+d},{-12.-d,47.+d},
            {7.+d,42.+d},{49.+d,13.+d},{49.+d,-37.-d},
            {37.+d,-49.-d},{-50.-d,-49.-d}},13.+d*.52,7);
    };
    auto& boot=part(u,"Heater pass through",Seal,pipePlane,'x');
    boot.extrude(foot(13.),1134.,1147.);
    boot.extrude(foot(21.),1144.,1152.);
    boot.extrude(foot(0.),1127.,1152.);
    boot.extrude(foot(-6.5),1147.,1186.);
    auto hoses=[](Recipe& r,double amount){
        for(double z:{-27.,2.})
            r.bore(axis(9.61+amount,1100.,1203.),{19.,z},52);
        punch(r,rect(-34.-amount,-24.-amount,-6.+amount,26.+amount,6.+amount,6),1102.,1203.);
    };
    hoses(boot,0.);
    auto& frame=part(u,"Heater pass through surround",WheelWell,pipePlane,'x');
    frame.extrude(foot(11.8),1129.,1133.2);
    punch(frame,foot(1.3),1123.,1141.);
    auto& bead=part(u,"Heater pass through bead",Seal,pipePlane,'x');
    bead.extrude(foot(-.85),1123.1,1126.2);
    punch(bead,foot(-6.),1122.,1129.);
    auto& block=part(u,"Heater valve block",Alloy,pipePlane,'x');
    block.extrude(rect(-33.,-23.,-7.,25.,5.3,7),1110.,1199.3);
    block.extrude(rect(-37.,-26.,-4.,28.,6.),1112.,1118.);
    for(auto c:{P{-20.,-12.5},P{-20.,14.}}){
        double r=c.y<0.?7.15:5.67;
        block.bore({{0.,1101.},{r+2.,1101.},{r+2.,1114.},{r,1115.},
                    {r,1203.},{0.,1203.}},c,48);
    }
    block.bore(axis(2.5,1105.,1128.),{-15.,1.},32);
    for(double z:{-27.,2.}){
        std::string pos=z<0.?" lower":" upper";
        V loc=pipePlane+V{0.,-19.,z};
        auto& hose=part(u,"Heater pipe"+pos,Alloy,loc,'x');
        hose.turn({{6.54,1081.},{7.63,1081.},{8.3,1082.7},{8.3,1085.},
                  {8.95,1086.},{8.95,1088.},{8.25,1089.},{8.25,1199.3},
                  {6.54,1199.3}},64);
        auto& well=part(u,"Heater pipe lip"+pos,Seal,loc,'x');
        well.turn({{9.35,1119.},{10.35,1119.},{11.92,1121.},{12.2,1126.2},
                   {9.35,1126.2}},56);
    }
    auto& neck=part(u,"Heater core socket",Black,pipePlane,'x');
    neck.extrude(foot(-6.2),1186.8,1196.);
    neck.extrude(foot(.9),1194.8,1199.);
    hoses(neck,.33);
}
// 31497510. Seven circumferential samples at different radii agree on
// 43 edges (tools/blower-count.py). Replacement listings vary from 143
// to 145 mm. The wheel adopts the midpoint. Its pitch, wall, motor and
// position are a reconstruction. There is no implied electrical model.
constexpr V fan{1296.,328.,-211.};
void blower(Units& u){
    auto& drum=part(u,"Blower wheel",Paint,fan,'z');
    drum.turn({{4.65,819.},{28.,819.},{39.,813.},{47.,805.1},{53.,804.2},
               {70.6,804.2},{71.2,805.6},{71.2,808.1},{53.7,808.1},
               {48.,809.3},{41.5,816.},{29.,823.},{9.6,825.},
               {7.2,826.1},{4.65,826.1}},136);
    drum.turn({{68.1,864.5},{71.8,864.5},{72.,866.3},{72.,868.3},
              {68.45,868.3},{68.1,867.}},154);
    for(int i=0;i<43;++i){
        double t=2.*pi*i/43.;
        // The upper edge bends back near the rim. Give both edges
        // their own chords so the openings remain open in solid CAD.
        Poly blade;
        for(int j=0;j<2;++j)for(int k=0;k<=5;++k){
            double a=(j?5-k:k)/5.;
            double r=mix(54.7,70.1,a);
            double angle=t+(.25-2.14*a+3.42*sqr(a)+.88*a*sqr(a))*deg;
            blade.push_back(polar(r,angle)+polar((j?.73:-.73),angle+pi*.5));
        }
        drum.extrude(blade,806.6,866.2);
    }
    auto& rotor=part(u,"Blower shaft",Chrome,fan,'z');
    rotor.turn({{0.,798.3},{3.7,798.3},{3.7,826.8},{5.8,826.8},
               {5.8,828.2},{4.,829.},{0.,829.}},48);
    auto& flange=part(u,"Blower carrier",Black,fan,'z');
    flange.turn({{5.,793.8},{79.9,793.8},{79.9,788.8},{83.6,788.8},
               {83.6,798.8},{75.7,798.8},{75.7,801.6},{51.4,801.6},
               {42.,803.1},{34.,808.7},{26.,813.8},{5.,813.8}},128);
    flange.bore(axis(5.2,790.,817.),{},44);
    for(int i=0;i<21;++i){
        double t=i*2.*pi/21.;
        P a=polar(1.11,t+.5*pi),r=polar(1.,t);
        flange.extrude({r*42.-a,r*81.-a,r*81.+a,r*42.+a},789.3,795.1);
    }
    for(int i=0;i<3;++i){
        double t=.44+i*2.*pi/3.;
        P tab=polar(85.4,t);
        flange.pin(11.,784.4,798.6,tab,52);
        flange.bore(axis(3.47,781.,801.),tab,36);
    }
    auto& motor=part(u,"Blower motor cover",WheelWell,fan,'z');
    motor.turn({{0.,751.6},{28.,751.6},{30.3,753.6},{32.,762.},{39.,767.},
                {39.,786.8},{40.4,789.},{40.4,792.6},{0.,792.6}},96);
    for(int i=1;i<12;++i){
        double t=i*2.*pi/12.;
        P a=polar(1.44,t+.5*pi),r=polar(1.,t);
        motor.extrude({r*37.-a,r*45.-a,r*45.+a,r*37.+a},769.2,788.4);
    }
    motor.extrude(rect(25.,-12.,91.,13.4,6.,6),759.4,784.4);
    punch(motor,rect(78.,-8.5,95.,9.6,3.),764.,786.);
    auto& id=part(u,"Blower nameplate",Paint,fan,'z');
    id.extrude(rect(-15.,-11.,15.,11.,2.),750.85,751.21);
}
// Open tangential outlet on the inboard side, three real through bores
// on the common carrier axes. All pieces are independently removable.
Poly scroll(double d,bool cut){
    double stop=cut?-199.:-186.;
    Poly p{{96.+d,stop},{10.-d,stop},{10.-d,-82.-d}};
    for(int i=0;i<=42;++i){
        double t=i/42.,a=-pi/2.-t*1.5*pi;
        p.push_back(polar(82.+14.*ease(t)+d,a));
    }
    return p;
}
void blowerCase(Units& u){
    auto& lower=part(u,"Climate scroll lower",WheelWell,fan,'z');
    lower.extrude(scroll(0.,false),799.72,836.6);
    lower.extrude(scroll(3.,false),834.1,837.1);
    punch(lower,scroll(-3.4,true),803.6,841.);
    lower.bore(axis(77.28,796.,807.),{},139);
    for(int i=0;i<3;++i){
        P tab=polar(85.4,.44+i*2.*pi/3.);
        lower.pin(9.7,799.61,805.2,tab,52);
        lower.bore(axis(3.6,797.,808.),tab,41);
    }
    auto& upper=part(u,"Climate scroll upper",Black,fan,'z');
    upper.extrude(scroll(0.,false),838.,873.9);
    upper.extrude(scroll(3.,false),837.9,840.8);
    punch(upper,scroll(-3.4,true),833.,870.2);
    upper.bore(axis(65.6,868.,879.),{},120);
    upper.turn({{65.65,872.9},{71.,872.9},{71.,877.2},{65.65,877.2}},108);
    auto& flange=part(u,"Climate outlet collar",Seal,{fan.x,0.,fan.z});
    flange.extrude(rect(-98.,797.,-8.,875.9,5.),134.,141.2);
    punch(flange,rect(-92.,804.,-14.,870.,4.),133.,143.);
    for(int i=0;i<3;++i){
        P c=polar(85.4,.44+i*2.*pi/3.);
        auto& pin=part(u,"Climate fan screw "+std::to_string(i+1),Graphite,fan+V{-c.x,c.y,0.},'z');
        pin.turn({{0.,780.},{4.,780.},{5.,781.},{5.,782.},{5.88,782.},
                  {5.88,783.71},{2.77,783.71},{2.77,804.1},{2.27,805.},{0.,805.}},40);
        punch(pin,regular(2.26),778.9,782.5);
    }
}
// Split tub, open passenger-side feed, top outlet, separate end plates.
// Case proportions follow a loose heater rather than a packing block.
// Omit internal fluid routing and flaps that cannot be seen on the donor.
void heater(Units& u){
    constexpr V foot{0.,0.,0.};
    auto& tub=part(u,"Climate lower tub",Black,foot,'z');
    auto edge=[](double d){
        return roundCorners({{-1424.-d,-111.-d},{-1409.-d,-124.-d},{-1242.+d,-124.-d},
               {-1207.+d,-93.-d},{-1207.+d,92.+d},{-1240.+d,121.+d},
               {-1399.-d,121.+d},{-1424.-d,107.+d}},11.+d,5);
    };
    tub.extrude(edge(0.),536.,734.);
    tub.extrude(edge(-5.2),529.,543.);
    tub.extrude(edge(3.8),727.,735.2);
    tub.extrude(edge(1.8),556.,560.);
    for(double y:{-83.,-45.,0.,45.,83.}){
        for(double x:{-1425.,-1207.})
            if(x<-1300.||std::abs(y)>60.)
                tub.extrude(rect(x-3.6,y-1.3,x+3.55,y+1.3,.77),555.,728.);
    }
    punch(tub,edge(-4.),541.,741.);
    // The service opening is a separate moulded hatch. Its inlet and
    // ferrule face the firewall. Two terminal pipes end inside it.
    punch(tub,rect(-1217.,-61.,-1195.,61.,4.),587.,719.);
    auto& boss=part(u,"Heater core rim",WheelWell,foot,'x');
    boss.extrude(rect(-69.,577.,69.,725.,13.,6),1199.8,1206.);
    punch(boss,rect(-57.,593.,57.,713.,10.),1193.,1210.);
    auto& core=part(u,"Heater cassette",Graphite,foot,'x');
    core.extrude(rect(-56.,594.,56.,712.,9.),1200.1,1261.);
    core.extrude(rect(-76.,562.,76.,719.,11.,6),1216.,1256.);
    core.bore(axis(6.2,1196.,1223.),{19.,627.},52);
    core.bore(axis(6.2,1196.,1223.),{19.,656.},52);
    for(auto c:{P{-20.,641.5},P{-20.,668.}})
        core.bore(axis(5.5,1196.,1223.),c,48);
    for(int i=-8;i<=8;i++){
        double y=i*7.1;
        punch(core,rect(y-1.8,570.,y+1.8,703.,1.),1253.,1264.);
    }
    auto& bonnet=part(u,"Climate distribution box",WheelWell,foot);
    bonnet.extrude(roundCorners({{1226.,736.},{1426.,736.},{1426.,805.},
            {1406.,846.},{1377.,866.},{1355.,882.},{1250.,882.},
            {1236.,857.},{1236.,824.},{1226.,800.}},6.,5),-120.,120.);
    punch(bonnet,roundCorners({{1231.,727.},{1421.,727.},{1421.,804.},
            {1403.,842.},{1374.,862.},{1354.,877.},{1253.,877.},
            {1241.,856.},{1241.,822.},{1231.,797.}},6.,5),-115.,115.);
    punch(tub,rect(-1290.,109.,-1226.,132.,4.),594.,657.);
    punch(bonnet,rect(1262.,874.,1344.,888.,1.),-92.,92.);
    // Triple rectangular port visible on the 32329716 case. Its lip
    // and gasket are separate cabin components. The width ratio comes
    // from the dismantled assembly. Location is a model estimate.
    for(double s:{-1.,0.,1.}){
        double y=s*81.,w=s?19.7:47.7;
        punch(bonnet,rect(1417.,753.7,1430.,790.3,2.),y-w,y+w);
    }
    for(double s:{-1.,1.}){
        double a=s>0.?121.2:-129.7;
        auto& end=part(u,std::string("Climate end plate ")+(s>0.?"R":"L"),Black,foot);
        end.extrude(roundCorners({{1229.,751.},{1270.,743.},{1406.,743.},{1419.,785.},
                 {1394.,822.},{1355.,841.},{1330.,875.},{1248.,875.},
                 {1238.,861.}},6.,5),a,a+8.5);
        P c{1366.,785.};
        end.pin(25.,a-1.,a+9.55,c,62);
        end.bore(axis(9.1,a-3.,a+12.),c,44);
        auto& link=part(u,std::string("Climate flap gear ")+(s>0.?"R":"L"),WheelWell,foot);
        link.pin(7.7,a-1.1,a+9.6,c,42);
        link.pin(14.7,s>0.?a+10.6:a-4.3,s>0.?a+13.2:a-1.8,c,52);
        link.pin(6.6,s>0.?a+8.:a-2.8,s>0.?a+11.5:a+1.,c,42);
    }
    auto& feed=part(u,"Climate blower neck",Black,foot);
    feed.extrude(roundCorners({{1212.,585.},{1297.,585.},{1297.,664.},
            {1212.,664.},{1198.,648.},{1198.,600.}},5.,5),125.,133.3);
    punch(feed,rect(1225.,593.,1289.,659.,4.),123.,135.);
    auto& slot=part(u,"Climate demister outlet",Black,foot,'z');
    slot.extrude(rect(-1352.,-106.,-1255.,106.,11.),882.9,900.);
    slot.extrude(rect(-1355.,-108.,-1252.,108.,12.),897.,901.);
    for(double y:{-1.,1.})
        punch(slot,rect(-1344.,y*47.-45.,-1262.,y*47.+45.,5.),881.,905.);
}
// MANN CU 29 010. Published 247 x 289 x 30 replacement envelope. The
// loose part image shows 49 dark valleys. The fold section, clearances,
// carrier, glovebox depth and installed orientation remain inferred.
constexpr V filterOrigin{1193.,327.,673.};
void filter(Units& u){
    auto& element=part(u,"Climate air filter",Fabric,filterOrigin,'x');
    element.extrude(rect(-144.5,0.,144.5,30.,1.3),0.,2.6);
    element.extrude(rect(-144.5,0.,144.5,30.,1.3),244.4,247.);
    for(double y:{-143.,143.})element.extrude(rect(y-1.5,.2,y+1.5,29.8,.72),1.,246.);
    Poly pleat;
    for(int i=0;i<=98;i++){
        double y=mix(-142.5,142.5,i/98.);
        pleat.push_back({y,i%2?.62:25.55});
    }
    for(int i=98;i>=0;i--)
        pleat.push_back({pleat[i].x,pleat[i].y+3.89});
    element.extrude(pleat,1.9,245.3);

    auto& cradle=part(u,"Climate air filter pan",Black,filterOrigin,'z');
    cradle.extrude(rect(-250.,-151.,5.,151.,6.),-5.97,-2.6);
    cradle.extrude(rect(-250.,-150.5,5.,150.5,6.),-3.5,32.2);
    punch(cradle,rect(-254.,-146.5,1.37,146.5,3.),-2.66,35.);
    cradle.bore(axis(65.1,-10.,2.),{-103.,1.},116);
    auto& latch=part(u,"Climate air filter hatch",WheelWell,filterOrigin,'x');
    latch.extrude(rect(-151.,-5.9,151.,32.3,5.),250.9,255.5);
    latch.extrude(rect(-130.,-1.8,130.,28.,6.),253.,259.);
    punch(latch,rect(-126.,1.4,126.,24.8,5.),255.1,264.);
    for(double side:{-1.,1.}){
        std::string s=side<0.?" R":" L";
        auto& clip=part(u,"Climate hatch clip"+s,Graphite,filterOrigin+V{0.,side*118.,0.});
        clip.extrude(roundCorners({{237.,-7.},{256.,-7.},{261.,-13.},
                     {261.,-3.},{259.,-3.},{259.,-6.},{257.,-4.},{257.,-2.},
                     {262.,-2.},{263.,-3.},{263.,-14.},{259.,-15.},
                     {255.,-9.},{237.,-9.}},.48,4),-8.,8.);
    }
}
void intake(Units& u){
    auto& hood=part(u,"Climate inlet hood",WheelWell,{});
    hood.extrude(roundCorners({{1188.,706.},{1443.,706.},{1443.,726.},{1300.,733.},
              {1269.,747.},{1259.,789.},{1245.,804.},{1188.,804.}},8.,7),176.,478.);
    punch(hood,roundCorners({{1210.,696.},{1439.,696.},{1439.,722.},{1298.,729.},
              {1265.,743.},{1255.,786.},{1243.,800.},{1174.,800.},{1174.,732.},
              {1193.,732.},{1193.,712.},{1210.,712.}},6.),181.,473.);
    auto& mask=part(u,"Climate inlet bulkhead",Black,{0.,291.5,765.},'x');
    mask.extrude(rect(-180.,-32.,109.,34.,5.),1187.85,1191.9);
    punch(mask,rect(-106.,-25.,106.,25.,6.,7),1183.,1194.);
    // Thin ribs stand above the opening. A long land ahead of the
    // passenger glovebox is interrupted by the service lid.
    for(int i=0;i<10;++i){
        double y=192.+i*30.;
        hood.extrude(roundCorners({{1219.,802.},{1224.,807.},{1249.,807.},
             {1263.,789.},{1271.,748.},{1299.,735.},{1358.,733.},
             {1362.,727.},{1298.,731.},{1267.,747.},{1257.,788.},{1244.,802.}},2.),y,y+3.);
    }
    constexpr V centre{0.,291.5,765.};
    auto& inlet=part(u,"Climate inlet duct",Black,centre,'x');
    inlet.extrude(rect(-110.,-29.,110.,29.,9.,7),1111.,1187.);
    inlet.extrude(rect(-120.,-35.,120.,35.,13.,8),1111.,1120.);
    punch(inlet,rect(-106.,-25.,106.,25.,6.,7),1106.,1192.);
    auto& seal=part(u,"Climate inlet seal",Seal,centre,'x');
    seal.extrude(rect(-124.,-43.,124.,43.,16.,7),1141.,1154.);
    punch(seal,rect(-111.,-30.,111.,30.,10.,7),1139.,1158.);
    auto& screen=part(u,"Climate inlet grid",Black,centre,'x');
    screen.extrude(rect(-119.,-34.,119.,34.,12.,6),1107.,1110.1);
    // Stagger equal-sided cells in the smaller of the two mouths.
    for(int i=-1;i<=1;++i)for(int j=-7;j<=7;++j){
        double v=12.32*i,u=14.22*j+7.11*(i!=0);
        if(std::abs(u)>100.)continue;
        punch(screen,regular(7.19,6,{u,v},pi/6.),1104.,1113.);
    }
}
} // namespace

std::vector<Module> modules(){
    Units units;
    interface(units);
    hydraulics(units);
    reservoirs(units);
    air(units);
    blower(units);
    blowerCase(units);
    heater(units);
    filter(units);
    intake(units);
    return units;
}
void addModules(Model& m){
    for(auto& p:modules()){
        try{
            auto solid=profile::mesh(p.body).Transform(p.placement);
            m.add("Bulkhead fittings",p.label,p.mat,solid,Print::Skip,
                  "Exterior geometry inferred from donor images. No functional or mounting information");
        }catch(const std::exception& e){throw std::runtime_error(p.label+" | "+e.what());}
    }
}
} // namespace p2::scuttle
