#include "drive_pump.hpp"
#include "pump_brace.hpp"

namespace p2::drivePump {
namespace {
// MY24 drive cooling, items 1 to 3. Inferred split retainer, an
// axial mouth and a tangent takeoff. The existing end cans and returns
// stay independent. Vehicle mm. No flow, terminal or measured fit.
constexpr V center{780.,-290.,510.};
constexpr double face=-42.,tangent=-30.,rise=21.,socketEnd=48.;
constexpr double shoe=6.,gap=.3,headGap=.25;
struct Land {double x,y,z,depth;};
constexpr Land lands[]={{786.,-148.,538.,2.},{814.,-137.,538.,4.}};
constexpr double bearing(Land a){return a.y-gap-shoe-headGap;}

Solid axial(const Poly& section,int n=80){
    return revolved(section,n).Rotate(0.,0.,-90.);
}
Solid alongX(double r,double a,double b,double y=0.,double z=0.,int n=48){
    return cylinderY(r,a,b,-y,z,n).Rotate(0.,0.,-90.);
}
// Outside lip, retaining bead, straight land and wider hose stop.
Poly neck(double mouth,double root){
    return {{0.,mouth},{10.,mouth},{10.5,mouth+.7},{10.5,mouth+2.2},
        {11.6,mouth+3.8},{11.6,mouth+5.1},{10.5,mouth+6.},{10.5,mouth+20.},
        {12.6,mouth+20.6},{12.6,mouth+23.},{12.,mouth+24.},{12.,root},{0.,root}};
}
Solid socket(){
    // Keyed blind receptacle with a recessed floor and external latch ramp.
    auto shell=sectionPrism(rect(-10.,-7.,10.,7.,3.),22.,socketEnd)
        .Rotate(0.,0.,-90.).Translate({0.,-30.,-19.});
    auto root=sectionPrism(rect(-11.,-8.,11.,8.,3.),20.,31.)
        .Rotate(0.,0.,-90.).Translate({0.,-30.,-19.});
    auto opening=sectionPrism(rect(-7.6,-4.8,7.6,4.8,1.7),32.,51.)
        .Rotate(0.,0.,-90.).Translate({0.,-30.,-19.});
    auto key=box({41.,-34.,-14.4},{20.,3.5,2.});
    auto latch=sectionPrism({{35.,-12.7},{35.,-10.},{38.,-10.},{43.,-12.7}},-32.,-26.);
    return (shell+root+latch)-(opening+key);
}
P fastener(int i){
    return polar(32.5,(50.+120.*i)*deg);
}
Solid pump(){
    constexpr double r=pumpBrace::barrel;
    auto motor=axial({{0.,-18.},{35.8,-18.},{36.8,-16.8},{36.8,-12.},
        {35.7,-11.},{r,-11.},{r,11.},{35.9,11.},{36.8,11.9},{36.8,14.},
        {35.8,15.},{33.,15.},{33.,17.},{34.5,17.},{34.5,24.5},
        {33.7,26.},{31.,26.},{31.,29.},{29.,32.},{22.,32.},
        {21.,33.},{17.,33.},{16.,31.},{0.,31.}});
    auto scroll=axial({{0.,face},{16.,face},{27.,-39.5},{33.,-37.5},
        {36.,-35.},{37.5,-32.},{37.5,-21.},{39.,-20.2},{39.,-18.5},
        {37.5,-17.5},{34.,-17.5},{0.,-17.5}});
    std::vector<Solid> casting{motor,scroll,axial(neck(-72.,-38.),56),
        revolved(neck(-65.,0.),56).Translate({tangent,0.,rise}),socket(),
        ovalBox({0.,34.,0.},{9.,6.,8.},1.,12)};
    std::vector<Solid> tools;
    // The cover and motor share one exterior moulding in this study.
    // The three cap screw envelopes terminate in separate blind seats.
    for(int i=0;i<3;++i){
        auto p=fastener(i);
        casting.push_back(alongX(5.5,face,-21.,p.x,p.y,36));
        tools.push_back(alongX(1.92,face-1.,face+14.,p.x,p.y,32));
    }
    for(int i=0;i<9;++i){
        if(i==3)continue;
        auto rib=sectionPrism({{-39.,13.},{-44.,13.},{-43.,16.},{-39.,32.},
                              {-35.,33.},{-36.,19.}},-1.25,1.25);
        casting.push_back(rib.Rotate(40.*i-72.));
    }
    // The connected recess stays clear of the screw cylinders. Both
    // apertures are cut after forming the necks, face webs and shoulders.
    tools.push_back(axial({{0.,-37.},{20.,-37.},{26.,-34.},{26.,-23.},
                           {23.,-21.},{0.,-21.}}));
    tools.push_back(alongX(7.9,-74.,-29.,0.,0.,56));
    tools.push_back(cylinderY(7.9,-68.,0.,tangent,rise,56));
    return checked(unite(casting)-unite(tools),"Drive coolant pump");
}
Solid coverScrew(){
    auto blank=axial({{0.,-3.8},{3.,-3.8},{3.85,-3.1},{3.85,-.55},{3.5,0.},
                      {1.7,0.},{1.7,12.4},{1.25,13.},{0.,13.}},32);
    return blank-alongX(1.85,-4.2,-1.65,0.,0.,6);
}
Solid carrier(){
    // Fixed half of the band, including the blind clocking keyway and
    // the mortise opposite the tongue on the removable half.
    auto half=axial({{35.,-9.8},{35.7,-10.5},{39.,-10.5},{40.,-9.5},
                     {40.,9.5},{39.,10.5},{35.7,10.5},{35.,9.8}})
             ^box({0.,25.4,0.},{24.,50.,84.});
    auto lug=sectionPrism(rect(-10.5,-54.,10.5,-36.,4.),.4,17.8);
    auto hook=sectionPrism(rect(-10.5,33.,10.5,41.6,2.),.4,13.);
    auto ring=(half+lug+hook)-alongX(35.,-12.,12.,0.,0.,80);
    ring=ring-box({0.,4.6,37.1},{14.8,10.8,3.8})
             -cylinderY(3.2,-1.,16.1,0.,pumpBrace::boltZ,40)
             -box({0.,33.8,0.},{9.8,7.2,8.8});
    return ring.Translate(center);
}
Solid bracket(){
    // Step around the existing 11 mm return. Both feet sit a fraction
    // off their respective machined planes and retain individual bores.
    auto outline=roundCorners({{778.,-148.3},{796.,-148.3},{803.,-137.3},
        {822.,-137.3},{822.,-143.3},{806.5,-143.3},{799.5,-154.3},
        {778.,-154.3}},1.85,4);
    auto foot=roundedPlate(outline,529.5,546.5,.75);
    // Two flat pads seat in shallow reliefs through the case radii.
    // Preserve annular material all the way to each pilot.
    for(auto p:lands){
        foot=foot+cylinderY(6.85,p.y-1.2,p.y+p.depth-gap,p.x,p.z,48);
        foot=foot-cylinderY(3.45,p.y-9.,p.y+p.depth+1.,p.x,p.z,44);
    }
    // The flanged web climbs from the curved half to the stepped feet.
    // Keep the edge returns deep at the root, shallow near the screws.
    Bands web;
    auto station=[&](double x,double y,double z,double d,double w){
        Loop& row=web.emplace_back();
        for(P p:Poly{{-w,-d},{w,-d},{w,-d+3.},{2.,-d+3.},{2.,d-3.},
                     {w,d-3.},{w,d},{-w,d},{-w,d-3.},{-2.,d-3.},{-2.,-d+3.},{-w,-d+3.}})
            row.push_back({x+p.x,y,z+p.y});
    };
    station(780.,-259.,524.,13.,9.);
    station(782.,-247.,529.,10.,8.);
    station(793.,-233.,536.,8.,7.);
    station(809.,-206.,539.,8.,6.);
    station(810.,-185.,539.,8.,5.);
    station(801.,-176.5,538.,8.,4.5);
    station(801.,-169.,538.,8.,4.5);
    station(798.,-151.,538.,7.5,4.5);
    auto arm=loftRings(web);
    for(auto p:Poly{{-233.,536.},{-211.,539.},{-193.,539.}})
        arm=arm-alongX(3.6,768.,821.,p.x,p.y,32);
    // The recess for the motor key runs to the back of the ring.
    return checked((carrier()+arm+foot)
        -alongX(35.,767.,793.,center.y,center.z,80)
        -box(center+V{0.,33.8,0.},{9.8,7.2,8.8}),"Drive pump bracket");
}
} // namespace
Solid seat(const Solid& casework){
    auto result=casework;
    for(auto p:lands){
        double x=p.x-Car::front;
        result=result-cylinderY(7.25,p.y-1.,p.y+p.depth,x,p.z,48)
                     -cylinderY(3.2,p.y-1.,bearing(p)+25.65,x,p.z,40);
    }
    return checked(result,"Drive pump seats");
}
void add(Model& m){
    auto put=[&](const std::string& name,Mat mat,Solid s){
        m.add("Drivetrain","Front drive coolant pump "+name+" L",mat,s,Print::Skip,
              "MY24 drive cooling layout. Pump position, mounts, openings and smooth fasteners estimated. No fit, flow or electrical data");
    };
    put("50 W",Graphite,pump().Translate(center));
    put("50 W brace",WheelWell,pumpBrace::band().Translate(center));
    put("50 W closure screw",Alloy,pumpBrace::closure().Translate(center));
    put("bracket",Chrome,bracket());
    int i=0;
    for(auto p:lands)put("mount screw "+std::to_string(++i),Alloy,
        pumpBrace::screw().Translate({p.x,bearing(p),p.z}));
    for(i=0;i<3;++i){
        auto p=fastener(i);
        put("cover screw "+std::to_string(i+1),Alloy,coverScrew().Translate(center+V{face-.2,p.x,p.y}));
    }
}
} // namespace p2::drivePump
