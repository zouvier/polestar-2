#include "console.hpp"
#include "p2/surface.hpp"
#include <stdexcept>

namespace p2::tunnel {
namespace {
using Recipe=profile::Recipe;
constexpr double ySleeve=32.2;
constexpr double next=1939.5,first=1829.5;
constexpr auto study="Loose MY24 selector. Ratios from donor images. Blind depths, axes and clearances are estimates";
using Shapes=std::vector<Solid>;
void add(Model& model,const std::string& name,Mat mat,Solid shape){
    auto part=shape.WithPrecision(5e-6).RemoveDegenerates().WithPrecision(shape.GetPrecision());
    if(part.Decompose().size()!=1)throw std::runtime_error("Separated selector component: "+name);
    model.add("Centre console",name,mat,part,Print::Skip,study);
}
Poly rectangle(double x0,double x1,double y0,double y1,double r){
    return rect(x0,y0,x1,y1,r,6);
}
Solid block(double x0,double x1,double half,double lo,double hi,double r=2.2,double e=.63){
    return roundedPlate(rectangle(x0,x1,-half,half,r),lo,hi,e,4);
}
Solid drum(double x,double y,double radius,double lo,double hi,int n=56){
    return Solid::Cylinder(hi-lo,radius,radius,{n}).Translate({x,y,lo});
}
Poly hexagon(P p,double r){
    Poly h;
    for(int i=0;i<6;++i)h.emplace_back(p+polar(r,i*pi/3.));
    return h;
}
// X and Y above are the drawing axes. A positive roll maps the profile
// axis to +Z and its second sketch coordinate to -Y before the deck tilt.
void plate(Recipe& shape,Poly p,double lo,double hi){
    for(auto& v:p)v.y=-v.y;
    std::reverse(p.begin(),p.end());
    shape.extrude(std::move(p),lo,hi);
}
// A common uniform factor includes relief depths. Native turnings
// store radius and axial ordinates, extrusions store spans separately.
void registerPlate(Recipe& recipe){
    for(auto batch:{&recipe.add,&recipe.cut})for(auto& feature:*batch){
        for(auto& p:feature.outline)p*=panelScale;
        feature.center*=panelScale;
        feature.in*=panelScale;
        feature.out*=panelScale;
    }
}

void webs(Model& m){
    // Stiffening pockets on either side of the gear gate. Keep a web
    // between the depressions and the gloss face. The rear island clears
    // the two clip windows and ends before the rolled lip.
    auto skin=prism(panelEdge(-3.2),590.75,5.95)
              ^box({1913.,38.,593.5},{212.,75.2,18.});
    auto rib=skin-block(1816.1,1950.3,41.,587.,599.,10.7)
        -block(1805.,1822.,29.,587.,599.,6.1);
    Shapes pockets;
    const double ry=10.25;
    for(int i=0;i<=21;++i)for(int j=0;j<=5;++j){
        const double x=1813.+i*ry*std::sqrt(.75);
        const double y=6.1+j*ry+(i%2)*ry*.5;
        if(x<1955. && y<46.8)continue;
        if(y>selectorWidth(x)-9.7 || x>2008.)continue;
        pockets.push_back(prism(hexagon({x,y},5.23),589.,6.15));
    }
    rib=rib-unite(pockets);
    auto outer=prism(panelEdge(-1.6),588.4,8.26)-prism(panelEdge(-3.9),587.,12.);
    outer=outer^box({1891.,44.,593.},{259.,87.3,16.});
    auto web=outer+rib;
    // Isolated seats above the four sleeves. These are blind, so that
    // no bore emerges through the switch surface visible to the driver.
    for(double x:{first,next}){
        auto seat=drum(x,ySleeve,8.8,578.65,596.63)
          +roundedPlate(rectangle(x-4.1,x+4.1,ySleeve,47.8,2.),583.6,596.67,.55);
        seat=seat-drum(x,ySleeve,4.24,575.,593.7)
          -block(1836.97,1944.03,33.03,575.,598.,14.03,.45);
        web=web+seat;
    }
    for(double x:{1879.6,1988.5}){
        double y=x<1900.?47.2:21.1;
        auto window=roundedPlate(rectangle(x-10.,x+10.,y-5.6,y+5.6,1.52),578.,592.5,.55);
        window=window-roundedPlate(rectangle(x-7.7,x+7.7,y-3.85,y+3.85,.9),576.,595.7,.36);
        web=web+window;
    }
    add(m,"Selector web R",Sill,web);
    add(m,"Selector web L",Sill,mirror(web));
}

// Approximate exposed head. The shank, thread, torque and mating fastener
// cannot be recovered from the dismantled component view.
Solid head(P p,double base,double r){
    auto piece=revolved({{0.,0.},{.72*r,0.},{.94*r,.48},{r,1.24},
                         {r,2.3},{r*.94,2.5},{0.,2.5}},48).Rotate(90.);
    Poly drive;
    for(int i=0;i<12;i++)drive.emplace_back(polar(r*(i%2?.29:.52),i*30.*deg));
    return (piece-prism(roundCorners(drive,.22,2),-.65,1.91)).Translate({p.x,p.y,base});
}

void selectorCase(Model& m){
    // The wide flange steps inward ahead of the two front ferrules,
    // then narrows again around the rear pair. The stalk boss is offset
    // toward the display. Keep a separate side receptacle and raised rim.
    Poly path{{1817.5,-13.3},{1836.3,-13.3},{1841.3,-19.1},
       {1841.3,-29.1},{1893.8,-29.1},{1898.9,-26.3},{1914.4,-26.3},
       {1926.8,-19.3},{1943.4,-17.9},{1943.4,17.9},{1926.8,19.3},
       {1914.4,26.3},{1898.9,26.3},{1893.8,29.1},{1841.3,29.1},
       {1841.3,19.1},{1836.3,13.3},{1817.5,13.3}};
    auto tray=roundedPlate(roundCorners(path,3.3,5),564.15,573.74,1.14);
    auto shell=block(1843.,1897.6,24.7,558.4,566.6,4.7)
               +block(1848.,1895.4,21.,556.6,563.6,3.6);
    auto socket=block(1819.5,1837.1,12.3,559.3,566.,2.2);
    auto tail=block(1896.,1921.2,16.2,559.1,566.4,6.3);
    auto trayBottom=tray+shell+socket+tail;
    trayBottom=trayBottom-block(1820.2,1836.4,11.55,553.,571.71,1.7,.32)
                   -block(1849.3,1894.1,19.7,551.,564.,2.3,.43)
                   -block(1899.2,1918.7,13.5,552.,569.8,5.8);
    // Rear honeycomb, retaining lug and the two lateral pressure rails.
    Shapes cells;
    for(double sign:{-1.,1.}){
        for(double x:{1901.,1912.})cells.push_back(prism(hexagon({x,sign*21.1},4.53),562.,8.));
        for(double x:{1927.,1938.})cells.push_back(prism(hexagon({x,sign*10.2},5.38),562.,8.));
        auto runner=block(1847.,1892.6,2.2,559.7,563.7,1.3).Translate({0.,sign*27.35,0.});
        add(m,sign>0?"Selector rail R":"Selector rail L",Sill,runner);
    }
    trayBottom=trayBottom-unite(cells)-drum(1936.,0.,4.34,561.,570.);
    add(m,"Selector housing",Sill,trayBottom);
    add(m,"Selector tail seat",Graphite,drum(1936.,0.,3.98,560.3,569.63)-drum(1936.,0.,2.25,559.,565.));
    auto connector=block(1820.7,1835.9,11.12,557.6,571.42,1.71)
        -block(1822.2,1834.4,9.68,556.,567.62,1.21,.33)
        -block(1818.9,1825.,3.9,556.,563.33,.82,.32);
    add(m,"Selector socket",Graphite,connector);
    // Keyed insert with blind recesses. No inference about pin functions.
    auto key=block(1823.3,1833.3,8.7,559.9,567.27,1.05,.38);
    Shapes recess;
    for(double x:{1825.1,1828.3,1831.5})for(int row=-2;row<=2;row++){
        // Small moulding radii break up the long diagonals on the lands
        // between adjacent recesses after float conversion in STL.
        double y=3.28*row;
        recess.push_back(prism(rect(x-.735,y-.97,x+.735,y+.97,.22,4),558.08,4.64));
    }
    add(m,"Selector socket insert",Seal,key-unite(recess));
    auto boss=block(1849.9,1893.5,19.1,550.3,563.56,2.6);
    auto slot=prism(ellipse({1871.7,0.},{13.9,7.8},56),548.,20.);
    boss=boss-slot;
    Shapes wells;
    for(double sign:{-1.,1.}){
        for(double x:{1855.6,1887.8})wells.push_back(drum(x,sign*11.,4.24,548.,555.));
        for(double x:{1863.,1871.7,1880.4})wells.push_back(prism(hexagon({x,sign*13.8},3.82),548.2,6.84));
        wells.push_back(prism(hexagon({1871.7+sign*18.,0.},3.31),548.2,6.84));
    }
    add(m,"Selector pivot cover",Graphite,boss-unite(wells));
    auto bulb=Solid::Sphere(1.,{40}).Scale({10.2,6.8,5.88}).Translate({1871.7,0.,556.8});
    add(m,"Selector pivot boot",Seal,bulb);
    add(m,"Selector pivot screw L",Alloy,head({1887.8,-11.},552.,3.78));
    add(m,"Selector pivot screw R",Alloy,head({1855.6,11.},552.,3.78));
}

void retainingClips(Model& m){
    // Bent spring and two short retaining returns inside each clip window.
    for(int sign:{-1,1})for(int i=0;i<2;i++){
        const double x=i?1988.5:1879.6,y=sign*(i?21.1:47.2);
        Poly bent{{-6.7,590.35},{-6.7,578.2},{-5.2,576.4},{3.7,576.4},
            {5.9,577.2},{7.05,582.4},{5.92,587.7},{4.9,587.7},{5.99,582.45},
            {5.1,578.1},{3.4,577.4},{-4.7,577.4},{-5.7,578.6},{-5.7,590.35}};
        auto spring=roundedPlate(roundCorners(bent,.4,3),-2.86,2.86,.22).Rotate(90.);
        auto ridge=box({.48,0.,577.64},{3.15,3.44,3.01});
        auto shape=(spring-ridge).Translate({x,y,0.});
        add(m,std::string("Selector retainer ")+(i?"rear":"side")+(sign>0?" R":" L"),Alloy,shape);
    }
}

void controlCassette(Model& m){
    // The detached audio strip carries a second case and a short central
    // receptacle. Leave room ahead of it for the USB housing on the tray.
    auto shell=block(1767.2,1807.8,75.3,567.,580.4,4.1)
         +block(1768.8,1805.5,49.,562.,569.,3.5);
    for(int side:{-1,1}){
        for(double x:{1772.,1802.6}){
            double y=side*(x<1780.?60.7:49.4);
            auto name=std::string("Audio fixing ")+(x<1780.?"front":"rear")+(side<0?" L":" R");
            add(m,name,Graphite,head({x,y},566.18,3.15));
            shell=shell+drum(x,y,6.,564.8,579.6)-drum(x,y,3.6,564.,569.);
        }
        auto cover=block(1770.,1804.8,12.1,565.,566.7,2.,.41).Translate({0.,side*62.3,0.});
        cover=cover-drum(1772.,side*60.7,6.4,562.,571.)-drum(1802.6,side*49.4,6.4,562.,571.);
        add(m,side>0?"Audio return R":"Audio return L",Graphite,cover);
    }
    shell=shell-block(1778.,1801.,10.4,556.,570.,1.6);
    add(m,"Audio switch housing",WheelWell,shell);
    auto plug=block(1778.47,1800.53,9.92,558.,569.57,1.28,.45)
        -block(1781.,1798.,6.82,556.,566.,.94,.26)
        -block(1796.,1802.,2.2,556.,563.6,.56,.16);
    add(m,"Audio switch socket",Seal,plug);
    auto blade=block(1784.6,1794.4,1.1,560.8,565.54,.52,.28);
    add(m,"Audio socket key",Graphite,blade);
}
} // namespace

// Both views of the loose plate show progressive taper, a near straight
// forward lip and a longer turn at the cup end than at the screen end.
double selectorWidth(double x){
    double t=std::clamp(x-1751.,0.,270.);
    return 89.-.08*t-.00029*t*t;
}
Poly panelEdge(double offset){
    Poly p;
    const double nose=1751.-offset,back=2029.+offset;
    constexpr double r=3.8;
    const P center{nose+r,-selectorWidth(nose+r)-offset+r};
    for(int i=0;i<=10;++i)p.push_back(center+polar(r,(-180.+94.7*i/10.)*deg));
    for(int i=1;i<=28;i++){
        double x=mix(nose+r+.3,2003.,i/28.);
        p.push_back({x,-selectorWidth(x)-offset});
    }
    P a=p.back(),b=a+P{18.,4.1},c{back,-38.-offset},d{back,-23.};
    for(int i=1;i<=18;i++){
        double t=i/18.,u=1.-t;
        p.push_back(a*(u*u*u)+b*(3.*u*u*t)+c*(3.*u*t*t)+d*(t*t*t));
    }
    for(auto i=p.size();i>0;--i)p.push_back({p[i-1].x,-p[i-1].y});
    return p;
}

void selectorDetails(std::vector<Piece>& parts){
    // One lower frame and four turned sleeves are real, independent
    // solids. These sketches feed both the native BRep and the display mesh.
    // The assumed spacing is only a photo ratio at the current panel scale.
    Recipe frame;
    Poly flank{{1816.,-16.},{1821.,-21.},{1821.,-30.},{1829.,-33.8},
      {1838.,-33.8},{1844.,-30.8},{1919.,-30.8},{1929.,-34.5},
      {1939.5,-34.5},{1946.8,-26.},{1946.8,26.},{1939.5,34.5},
      {1929.,34.5},{1919.,30.8},{1844.,30.8},{1838.,33.8},
      {1829.,33.8},{1821.,30.},{1821.,21.},{1816.,16.}};
    plate(frame,roundCorners(flank,3.,4),574.1,578.25);
    for(double x:{first,next})for(int sign:{-1,1}){
        double y=sign*ySleeve;
        frame.pin(9.36,574.1,578.25,{x,-y},56);
        frame.bore(profile::axis(5.29,569.,581.),{x,-y},128);
        Recipe sleeve;
        sleeve.turn({{3.6,571.62},{3.97,571.25},{6.52,571.25},{6.96,571.69},
           {6.96,573.47},{6.79,573.75},{5.08,573.75},{5.08,578.34},
           {4.83,578.56},{3.89,578.56},{3.6,578.32}},128);
        registerPlate(sleeve);
        auto name=std::string("Selector sleeve ")+(x==first?"front":"rear")+(sign<0?" L":" R");
        parts.push_back({name,Alloy,deckPoint({x,y,0.}),deckRise,std::move(sleeve)});
    }
    registerPlate(frame);
    parts.push_back({"Selector carrier",Graphite,deckPoint({}),deckRise,std::move(frame)});
}

void selectorFrame(Model& controls){
    webs(controls);
    controlCassette(controls);
    selectorCase(controls);
    retainingClips(controls);
}
} // namespace p2::tunnel
