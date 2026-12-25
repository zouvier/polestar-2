#include "divider.hpp"
#include "p2/surface.hpp"

namespace p2::divider {
namespace {
constexpr auto basis="From the US bag-holder illustration and open and closed photos. "
    "Carpet, anchor points, hinge stack and folding webbing are illustrative. No load or mounting data";
Poly outline(double a,double front=3877.){
    // The shallow U surrounds the recessed finger grip on the fixed deck.
    Poly p{{front-a,-385.-a},{front-a,385.+a},{4282.+a,385.+a},
        {4295.+a,88.-a},{4157.+a,69.-a},{4157.+a,-69.+a},
        {4295.+a,-88.+a},{4282.+a,-385.-a}};
    auto trimmed=roundCorners(p,26.);
    // A smaller leading fillet keeps the fore corners of the pocket out
    // of the swept volume of the wider trailing section of the board.
    auto leading=roundCorners(p,9.);
    std::copy_n(leading.begin(),10,trimmed.begin());
    return trimmed;
}
Solid ribbon(V root){
    // Converging layers at the fold. End before the theoretical crease to
    // preserve two separate closed shells in both the CAD and mesh exports.
    const V tip=crease(lidEye),d=normalize(root-tip);
    Poly profile;
    for(auto p:Poly{{1.20,-.018},{24.,-.37},{length(root-tip)-1.5,-.37},
                    {length(root-tip)-1.5,.37},{24.,.37},{1.20,.018}}){
        auto v=tip+p.x*d+p.y*cross(d,V{0.,1.,0.});
        profile.push_back({v.x,v.z});
    }
    return sectionPrism(profile,bandStation-8.5,bandStation+8.5);
}
}
void build(Model& m){
    auto add=[&](std::string name,Mat mat,Solid s){
        m.add("Cargo",name,mat,s,Print::Skip,basis);
    };
    auto pair=[&](std::string name,Mat mat,Solid s){
        m.both("Cargo",name,mat,s,Print::Skip,basis);
    };
    // Independent floor, underside liner and the movable board. A shaped
    // recess under the board leaves the storage tub covered with it up.
    auto deck=roundedPlate(rect(3370,-469.5,4390,469.5,17),635.,667.,8.);
    auto finger=prism(rect(4100,-84,4355,84,18.),645.,35.);
    m.add("Cargo","Load floor",Fabric,(deck-prism(outline(3.),630.,43.))-finger,Print::Skip,
        "US MY24 floor extents. Station, hatch details, radii and height estimated");
    auto surround=roundedPlate(rect(4181,-68,4352,68,20),645.8,658.8,4.);
    auto sink=prism(rect(4224,-53,4335,53,14),649.,17.);
    add("Floor pull recess",Sill,surround-sink);
    add("Floor pull",Graphite,roundedPlate(rect(4300,-51,4333,51,8),657.,666.7,3.));
    add("Hatch carpet well",Fabric,roundedPlate(rect(3850,-403,4314,403,29),628.,632.,1.6));

    auto pocket=prism(rect(3868,206.5,3899,241.5,4.),639.,25.);
    auto board=roundedPlate(outline(0),654.5,666.7,4.);
    add("Grocery divider",Fabric,(board-pocket)-pocket.Mirror({0,1,0}));
    add("Divider inset",Fabric,roundedPlate(outline(-13.,3890.),650.,654.,1.75));
    m.parts.back().tone=[](V,V)->uint8_t{return 208;};

    // Twin hinge cartridges. The moving fork clears the single stationary
    // knuckle, with the common pin below the unbroken carpet surface.
    auto hinge=[&](std::string name,Mat mat,Solid s){pair(name,mat,s.Translate({0.,bearingStation-201.5,0.}));};
    auto shaft=[](double r,double y0,double y1){
        return cylinderY(r,y0,y1,pivot.x,pivot.z,36);
    };
    auto bore=shaft(2.45,180.,222.);
    auto lower=sectionPrism(roundCorners({{3883.,658.5},{3883.,633.},{3907.,633.},
        {3907.,636.},{3889.,636.},{3889.,658.5}},1.2),196.5,206.5);
    hinge("Hatch fixed knuckle",Graphite,(lower+shaft(4.45,196.3,206.7))-bore);
    auto wing=[](double first,double last){
        return sectionPrism(roundCorners({{3883.,658.5},{3883.,655.},{3894.,644.5},{3921.,644.5},
                {3921.,648.5},{3896.,648.5},{3889.,656.},{3889.,658.5}},1.35),first,last);
    };
    auto bridge=roundedPlate(rect(3908.,187.,3926.,216.,4.),644.5,648.5,1.3);
    auto fork=bridge+wing(187.,195.6)+wing(207.4,216.);
    hinge("Divider fork",Black,(fork+shaft(4.45,187.,195.6)+shaft(4.45,207.4,216.))-bore);
    hinge("Hatch pivot pin",Alloy,shaft(2.05,186.,217.));
    hinge("Hatch pivot head",Graphite,shaft(3.6,217.25,218.45));

    // Underside service faces. The two hooks stay hidden when stowed.
    auto socket=roundedPlate(rect(4161.,124.,4209.,158.,6.),645.8,649.4,1.55);
    auto web=sectionPrism(roundCorners({{4166.,648.},{4174.,648.},{4174.,640.},{4185.,640.},
        {4188.,644.},{4194.,644.},{4190.,635.},{4166.,635.}},1.65),131.,151.);
    pair("Divider hook",Sill,(socket+web).Translate({57.,23.,0.}));
    pair("Divider band seat",Black,roundedPlate(rect(3964.,283.,3993.,307.,4.),641.8,649.25,2.));
    add("Divider elastic band",Sill,roundedPlate(rect(3969.,-294.,3988.,294.,2.),639.5,641.1,.7));

    pair("Hatch lower anchor",Black,roundedPlate(rect(4241.5,305.,4264.,341.,5.),632.5,638.5,1.7));
    pair("Divider upper anchor",Sill,roundedPlate(rect(4121.5,305.,4148.,341.,5.),639.25,649.4,2.5));
    auto bend=crease(lidEye);
    pair("Divider strap crease",Graphite,cylinderY(1.12,bandStation-8.5,bandStation+8.5,bend.x,bend.z,20));
    pair("Hatch lower webbing return",Black,cylinderY(1.31,bandStation-9.,bandStation+9.,floorEye.x,floorEye.z,20));
    pair("Divider upper webbing return",Black,cylinderY(1.31,bandStation-9.,bandStation+9.,lidEye.x,lidEye.z,20));
    pair("Divider lower strap",Graphite,ribbon(floorEye));
    pair("Divider upper strap",Graphite,ribbon(lidEye));
}
}
