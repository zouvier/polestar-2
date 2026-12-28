#include "p2/appearance.hpp"
#include "p2/assembly.hpp"
#include "p2/linkages.hpp"
#include "p2/openings.hpp"
#include "p2/rolling.hpp"
#include "cockpit_frame.hpp"
#include "display.hpp"
#include "extension_keeper.hpp"
#include <cctype>
#include <algorithm>
#include <stdexcept>

namespace p2 {
Solid exchangeMesh(const Part& p){
    // Keep the ruled returns and the cubic skin grids intact. Collapsing
    // nearly coplanar edges here can connect points on opposite bends.
    // Re-triangulate very narrow boolean edges at the pierced openings
    // before serializing positions to float32.
    if(p.name=="Front bumper cover"||p.name=="Rear bumper cover"||
       p.name.starts_with("Front fender ")||p.name.starts_with("Rear quarter and roof rail ")||
       p.name.starts_with("Front door inner pressing ")||p.name.starts_with("Rear door inner pressing ")||
       p.name.find(" door sash outer pressing ")!=std::string::npos||
       p.name=="Front door R"||p.name=="Front door L"||p.name=="Rear door R"||p.name=="Rear door L")
        return checked(p.solid.WithPrecision(8.e-7).RemoveDegenerates(),p.name);
    if(p.group=="Panels"||p.group=="Closure structure"||p.group=="Door frames"||p.group=="Door structure"||
       p.group=="Markings")
        return p.solid;
    return checked(p.solid.WithPrecision(2.e-7).RemoveDegenerates(),p.name);
}
std::string fileId(std::string t){
    std::string s;
    for(unsigned char c:t){
        if(std::isalnum(c))s+=char(std::tolower(c));
        else if(!s.empty()&&s.back()!='-')s+='-';
    }
    if(s.ends_with('-'))s.pop_back();
    if(s.empty())throw std::logic_error("Component needs a name");
    return s;
}
std::string Catalogue::next(const Part& p){
    auto label=p.name;
    // Earlier previews used shorter envelope heights in the centre. Keep
    // their stable catalogue IDs while correcting the human-readable name.
    if((p.group=="Battery modules"||p.group=="Battery thermal")&&label.starts_with("Forward centre "))
        label.insert(14," reduced");
    auto key=fileId(p.group+" "+label);
    int serial=++counts[key];
    return serial==1?key:key+"-"+std::to_string(serial);
}

// STEP products are addressed by their label. A mesh can also re-use
// that label without receiving a native solid. Catch ambiguities before
// building the assemblies, including accidental collisions across classes.
void checkLabels(const Model& model){
    std::map<std::string,std::string> labels;
    Catalogue ids;
    for(const auto& p:model.parts){
        auto id=ids.next(p);
        // A named production component must be handleable as one piece.
        // A single GLB node can otherwise silently collect loose meshes.
        if(p.solid.Decompose().size()!=1)
            throw std::invalid_argument("Disconnected geometry in "+id);
        auto [it,unique]=labels.emplace(p.name,id);
        if(!unique)throw std::invalid_argument("Repeated component label "+p.name+
                      " in "+it->second+" and "+id);
    }
}

static int fanScrewHand(const Part& part){
    if(part.group!="Cooling")return 0;
    const std::string_view name=part.name;
    if(name=="Fan tab screw lower L"||name=="Fan tab screw upper L")return -1;
    if(name=="Fan tab screw lower R"||name=="Fan tab screw upper R")return 1;
    return 0;
}

// Only the seven estimated 94/512 pieces withdraw as one latched unit.
// Their selection groups and component names remain independent.
static bool frontParkingJoint(const Part& part){
    const auto& n=part.name;
    if(part.group=="Front bumper")
        return n=="Parking transfer takeoff"||n=="Parking transfer lead"||n=="Parking transfer shell";
    return part.group=="End supports"&&
        (n=="Front extension parking holder L"||n=="Front extension parking guide L"||
         n=="Front extension parking socket L"||n=="Front extension parking lead L");
}

Assignment classify(const Part& part){
    const auto& name=part.name;const auto& group=part.group;
    auto is=[&](std::string_view head){return name.starts_with(head);};
    auto has=[&](std::string_view word){return name.find(word)!=std::string::npos;};
    int side=name.ends_with(" L")?-1:name.ends_with(" R")?1:0;
    std::string end=side<0?" L":side>0?" R":"";
    bool front=is("Front");
    bool skin=group=="Panels";
    auto item=[](std::string title,std::string role,V apart,V stack=V(0.),bool body=false){
        return Assignment{std::move(title),std::move(role),apart,stack,body};
    };
    if(frontParkingJoint(part)){
        bool body=group=="End supports";
        return item(body?"Front crash box L":"Front bumper",body?"support":"insert",
                    {-570.,0.,-83.},{-15.,0.,0.},body);
    }
    if(group=="Roof hardware"||has(" roof carrier doubler ")){
        bool insert=group=="Roof hardware";
        return item(std::string(front?"Front":"Rear")+" roof receivers"+end,insert?"insert":"support",
            {front?-42.:42.,side*305.,232.},{0.,side*(insert?140.:-46.),0.});
    }
    if(group=="Clearance study")return item(group,"inspection",V(0.));
    // These parts are fixed to the body even while the bonnet moves.
    if(group=="End supports"&&is("Hood safety "))
        return item("Front latch","hardware",{-170.,0.,115.},{0.,0.,has("lever")?75.:0.});
    if(group=="End supports"&&(is("Front headlamp bridge")||is("Front lamp ")||
                              is("Headlamp saddle ")||is("Headlamp cross saddle")||is("Lamp corner ")))
        return item("Lamp carrier"+end,has("saddle ")||is("Lamp corner ")?"hardware":"support",
                    {-222.,side*295.,71.},{0.,side*54.,has("lower")?-120.:has("stanchion")?0.:94.},true);
    if(group=="Bulkhead fittings"&&!is("Brake unit")){
        bool blower=is("Blower")||is("Climate fan")||is("Climate scroll");
        return item(blower?"Cabin blower":"Heater case",
            has("filter")||has("hatch")?"insert":has("pipe")?"pipe":blower?"fan":"housing",
            {126.,blower?361.:24.,-112.},
            {has("pipe")?-212.:has("hatch")?338.:has("pass through")?-135.:0.,0.,
             is("Blower wheel")?52.:is("Blower motor")?-122.:is("Climate scroll upper")?169.:
             is("Climate air filter")?152.:is("Climate inlet hood")?245.:0.});
    }
    if(group=="Bulkhead fittings")
        return item("Brake unit","hardware",{-70.,0.,230.},
                    {has("input")?113.:has("reservoir")?-145.:0.,0.,has("tank")?114.:0.});
    if(is("Front door")||is("Rear door")||group=="Mirrors"||group=="Door trim"){
        if(!side)throw std::logic_error("Door part without a side: "+name);
        if(group=="Mirrors")front=true;
        std::string title=(front?"Front door":"Rear door")+end;
        V away{front?-103.:135.,side*890.,25.};
        auto door=[&](std::string role,double out,bool separate=false){
            return item(title,role,away,{0,out*side,0},separate);
        };
        if(skin)return door("skin",186.,true);
        if(group=="Mirrors"){
            // The deployable heads remain children of their doors in
            // motion. Isolating a mirror gives its detachable assembly.
            V spread{};
            std::string role="housing";
            if(has("mounting plate")){spread={0.,-side*113.,-38.};role="support";}
            if(has("retainer")){spread={0.,-side*42.,-48.};role="fastener";}
            if(has("screw")){spread={0.,-side*199.,-68.};role="fastener";}
            if(has("access plug")){spread={0.,-side*201.,-98.};role="plug";}
            if(has("pad")){spread={0.,-side*87.,-100.};role="gasket";}
            if(has("cast carrier")||has("catch")){
                spread={0.,-side*44.,-39.};role="mount";
                if(has("catch"))spread.y-=side*120.;
            }
            if(has("loom")||has("lead")||has("camera ")){
                spread={27.,-side*134.,-195.};role="wiring";
                if(has("camera ")&&!has("lead"))spread.x+=47.;
                if(has("connector"))spread.x+=45.;
                if(has("camera lock"))spread.z+=36.;
                if(has("camera insert"))spread.x+=91.;
                if(has("grommet"))spread.y-=side*41.;
            }
            if(has("cover")||has("Underside"))spread.z-=92.;
            if(has("Underside")){role="camera";spread.y+=side*45.;spread.z-=has("optic")?86.:43.;}
            if(has("swivel"))spread.z+=47.;
            if(has("journal")){spread.z+=78.;role="spindle";}
            if(has("shroud"))spread.z+=169.;
            if(has("rotor"))spread.z+=209.;
            if(has("drive")||has("bearing cap")){spread.z+=260.;role="drive";}
            if(has("bearing cap"))spread.z+=53.;
            if(has("drive cradle"))spread.x+=60.;
            if(has("drive case"))spread.x+=123.;
            if(has("Housing"))spread.z+=384.;
            if(has("Indicator")||has("light guide")){
                spread={0.,side*(has("Indicator")?242.:135.),212.};role="repeater";
            }
            if(has("backing"))spread={225.,-side*75.,223.};
            if(has("Reflector")||has("blind spot")){
                spread={308.,-side*122.,223.};role="glass";
                if(has("blind spot"))spread.x+=65.;
            }
            return item("Front door mirror"+end,role,{-210.,side*1310.,400.},spread,is("Housing"));
        }
        // Lift the unassigned carrier run and its saddles off the cover
        // as a unit. The boot parts at its existing flat cut.
        if(group=="Door hardware"&&(has(" door carrier jacket ")||has(" door carrier saddle ")))
            return item(title,"hardware",away,front?V{9.,-242.*side,148.}:V{-6.,-240.*side,358.});
        // The lock feed boot lifts off the carrier face on a bias.
        // The exposed length and its plug stay on the latch hardware.
        if(group=="Door hardware"&&has("lock loom feed clip"))
            return item(title,"hardware",away,{-22.,-112.*side,0.});
        if(group=="Door hardware"&&has("post clip"))
            return item(title,"hardware",away,{0.,side*92.,147.});
        if(group=="Door hardware")return item(title,"hardware",away,{-136.,-92.*side,0.});
        if(group=="Markings")return door("decal",235.);
        if(group=="Handles")return door("handle",398.);
        if(group=="Door frames"){
            double out=has("sash foot")?-18.:has("closing plate")?-49.:has("inner garnish")?-123.:
                       has("pressing")?0.:has("reveal strip")?216.:166.;
            double lift=has("sash foot")?6.:has("waist")||has("belt moulding")?54.:147.;
            if(has("reveal strip"))lift+=32.;
            if(has("mirror triangle"))lift+=8.;
            return item(title,"frame",away,{0.,side*out,lift},true);
        }
        if(group=="Window lifts"){
            double out=has("retainer")?171.:has("pressure plate")?136.:has("glass bush")?100.:
                     has("shoe")?7.:has("guide channel")?-102.:has("drum")?-203.:-145.;
            return item(title,"hardware",away,{0.,side*out,has("carriage")?58.:0.});
        }
        if(group=="Side glass")return item(title,"glass",away,{0.,side*188.,128.},true);
        if(group=="Door seals"&&has("weatherstrip"))
            return door(has("tape")?"adhesive":"seal",has("tape")?-62.:-104.);
        if(group=="Door seals")return item(title,"seal",away,{0.,side*51.,120.});
        if(group=="Door structure"){
            if(has("pressing"))return door("inner",-72.,true);
            return door("reinforcement",32.);
        }
        if(group=="Door trim")return door(has("service")?"panel":"cabinside",has("service")?-237.:-379.);
        if(group=="Cladding"&&has("blade clip"))return item(title,"hardware",away,{0,198.*side,-102.});
        if(group=="Cladding")return item(title,"cladding",away,{0,241.*side,-102.},true);
        throw std::logic_error("Unassigned door component "+name);
    }
    if(group=="Front wheels"||group=="Rear wheels"){
        const bool f=group=="Front wheels";
        const auto title=(f?"Front wheel":"Rear wheel")+end;
        // Follow hub height. Move the rear wheel farther out on the first
        // slider to pass the swinging door. Both axles finish 1780 mm out. Keep
        // beads, foam and snap-in stem seated. Inspection translations only.
        const V away{0.,side*(f?1250.:1300.),-29.},out{0.,double(side),0.};
        const V wheel=out*(f?530.:480.);
        if(has("acoustic strip"))return item(title,"liner",away,wheel,true);
        if(has("valve")){
            const bool cap=has("valve L")||has("valve R");
            V reach=wheel;
            if(!has("stem")&&!part.solid.IsEmpty()){
                // Port angles in inflation::Port are whole degrees. Recover
                // the clocking of this particular setup from the part itself.
                auto mid=.5*(low(part.solid)+high(part.solid));
                auto angle=deg*std::round(std::atan2(mid.z-Car::centerZ,mid.x-(f?Car::front:Car::rear))/deg);
                const V radial{std::cos(angle),0.,std::sin(angle)};
                const V valve=out*std::cos(62.*deg)-radial*std::sin(62.*deg);
                // The pin is captive in the core.
                reach+=valve*(cap?96.:has("sleeve")?38.:62.);
            }
            return item(title,cap?"cover":"hardware",away,reach,true);
        }
        bool cover=has("cap")||has("hub"),bolt=has("lug bolt")||has("lug collar");
        double lift=cover?240.:has("lug collar")?90.:bolt?160.:0.;
        return item(title,has("tyre")?"tyre":cover?"cover":bolt?"fastener":"rim",
                    away,wheel+lift*out,true);
    }
    if(group=="Brakes"){
        bool disc=has("disc"),inner=has("inboard")||has("slider")||has("actuator");
        bool plate=has("splash"),retainer=has("retainer");
        double travel=plate?-275.:retainer?115.:disc?0.:has("pad")?has("inner")?-74.:74.:inner?-166.:165.;
        return item((front?"Front brake":"Rear brake")+end,retainer?"fastener":plate?"shield":disc?"disc":has("pad")?"pad":"caliper",
             {0.,side*150.,0.},{0.,side*travel,0.},disc);
    }
    if(group=="Headlights"){
        bool casework=is("Lower lamp housing")||is("Lamp service")||is("Lamp access")||
                      is("Lamp harness")||is("Lamp socket");
        double out=has("cover")?210.:has("carrier")?-122.:is("Lower lamp housing")?-247.:
                   is("Lamp service")?-336.:is("Lamp socket")?-526.:casework?-439.:15.;
        return item("Headlamp"+end,has("cover")?"lens":has("carrier")?"carrier":casework?"housing":"optic",
                    {-503.,side*293.,89.},V{-.76,side*.65,0}*out,is("Headlamp carrier")||is("Headlamp cover"));
    }
    if(group=="Jambs"&&is("Lamp stay rivet ")){
        // Display only. The expanded sleeve stays in the trim. Move
        // just the pin along the inclined bore with its original rise.
        V shift{0.,side*147.,0.};
        if(has("core"))shift+=V{.289,-side*.318,.906}*(178./.906);
        return item("Body structure","hardware",V(0.),shift,true);
    }
    if((group=="Wheel wells"&&is("Rear quarter lamp support "))||
       (group=="Tail lamps"&&(is("Lamp stay guide ")||is("Lamp stay button ")))){
        // Lower the pressing and its captured guide past the jamb sleeve.
        // The button separates on the guide axis, clear of the lower mask.
        V shift{0.,-side*10.,-60.};
        if(is("Lamp stay button "))shift+=V{0.,side*160.,.225*160.};
        return item("Rear quarter"+end,group=="Wheel wells"?"skin":"hardware",
                    {169.,side*671.,339.},shift,true);
    }
    if(group=="Tail lamps"&&!is("Liftback")){
        // Display only. Extend the whole lamp on its original axis so the
        // upper mask passes clear of the rising quarter-panel guide.
        const V away=V{477.,side*412.,72.}*1.30;
        const V carrier{25.,side*310.,0.};
        if(is("Lamp stay ")){
            // Keep the flanged vents and outlet in the carrier. Both
            // fastener stacks separate along the transverse socket axes.
            double depth=has("screw")?292.:has("insert")?228.:0.;
            return item("Rear lamp"+end,"hardware",away,carrier-V{0.,side*depth,0.},true);
        }
        // Keep the lens and optical layers on their shared axis with
        // the same spacing between them.
        const V optical=V{.62,side*.78,0.}*(390.+(has("cover")?192.:0.));
        return item("Rear lamp"+end,has("cover")?"lens":has("carrier")?"carrier":"optic",
                    away,has("carrier")?carrier:optical,
                    is("Outer tail lamp carrier")||is("Outer tail lamp cover"));
    }
    if(group=="SmartZone"){
        bool face=name=="SmartZone face",back=name=="Shield cassette",surround=name=="Lower shield surround";
        bool carrier=back||name=="Sensor tray"||name=="Module retainer";
        bool screw=has("screw"),boss=has("carrier boss");
        bool camera=is("Front camera")||is("Pilot optic");
        double station=back?110.:face?-20.:surround?-92.:has("plaque")?-164.:
                       name=="Vent vanes"?32.:name=="Sensor tray"?203.:
                       name=="Sensor cover"?-202.:name=="Sensor seal"?-114.:
                       name=="Front camera bezel"?-283.:name=="Pilot optic ring"?-354.:
                       name=="Front camera lens"?-421.:name=="Pilot optic"?-380.:
                       name=="Module retainer"?446.:screw?531.:boss?338.:
                       has("socket")?393.:name=="Front radar face"?255.:314.;
        return item("SmartZone",face?"skin":carrier?"carrier":boss||screw?"hardware":camera?"optic":"insert",
                    {-861,0,88},{station,0.,surround?-32.:0.},face||back||surround);
    }
    if(has("tow eye cap"))return item(front?"Front bumper":"Rear bumper","cover",
             front?V{-685,0,-83}:V{693,0,-82},{front?-307.:307.,95.,46.},true);
    if(group=="Front bumper"||name=="Front bumper cover"||name=="Lower front lip"){
        bool cover=name=="Front bumper cover",lip=name=="Lower front lip"||is("Chin ");
        bool fog=side&&!is("Outer")&&!is("Inner");
        double pull=name=="Chin inlet"?121.:name=="Chin inset"?16.:-76.;
        return item("Front bumper",cover?"skin":lip?"cladding":"insert",{-685,0,-83},
             {cover?0.:lip?pull:fog?-190.:172.,fog?side*105.:0.,lip?-135.:0.},
             cover||lip||name=="Lower grille duct"||is("Intake louvre")||is("Fog bezel"));
    }
    if(group=="Rear bumper"&&(is("Plate carrier")||name=="Plate insert"||
                               is("Plate lower screw")||is("Plate upper screw"))){
        // Separate on the plate normal relative to the moving valance.
        // Keep the sockets behind it and both screw layers ahead of
        // their seats. These are display offsets, not service travel.
        double pull=is("Plate carrier socket")?-92.:name=="Plate carrier"?328.:
                    is("Plate carrier stud")?368.:name=="Plate insert"?412.:462.;
        return item("Rear bumper","insert",{693,0,-82},
                    V{40.,0.,-119.}+pull*openings::plate().normal);
    }
    if(group=="Rear bumper"&&is("Apron ")){
        const bool fixed=has("ferrule")||has("socket")||has("receiver")||has("liner");
        const bool arch=has("arch")||has("liner")||has("locator");
        if(fixed)return item("Body structure","hardware",V(0.),
            arch?V{0.,side*110.,0.}:V{127.,0.,67.});
        bool carrier=has("carrier"),jamb=has("jamb"),shoe=has("shoe");
        V shift=carrier?V{-104.,-44.*side,22.}:arch?V{0.,side*(has("screw")?244.:109.),0.}:
                jamb?V{has("screw")?211.:86.,-side*54.,73.}:V{97.,0.,shoe?152.:48.};
        return item("Rear bumper",carrier?"carrier":"hardware",{693,0,-82},shift);
    }
    if(group=="Rear bumper"||name=="Rear bumper cover"||name=="Lower rear valance"){
        bool lip=name=="Lower rear valance",inside=is("Kick ")||has("harness")||has("sleeve")||has("body");
        return item("Rear bumper",skin?"skin":lip?"cladding":inside?"hardware":"insert",{693,0,-82},
              {skin?0.:lip?40.:inside?-173.:280.,0.,lip?-119.:inside?-31.:0.},skin||lip);
    }
    if(group=="Cladding"){
        if(has(" arch "))return item((front?"Front arch":"Rear arch")+end,"hardware",
                  {front?-48.:49.,side*559.,162.},{0.,-109.*side,0.});
        if(has("flare"))return item((front?"Front arch":"Rear arch")+end,"cladding",
                  {front?-48.:49.,side*559.,162.},V(0.),true);
        if(has("rocker ")){
            bool rail=has("support");
            return item("Rocker"+end,rail?"reinforcement":"hardware",{0.,side*518.,-110.},
                        {0.,side*(rail?-133.:-263.),rail?19.:31.});
        }
        return item("Rocker"+end,"cladding",{0.,side*518.,-110.},V(0.),true);
    }
    if(name=="Nose header"||is("Nose star"))
        return item("Nose header",skin?"skin":"emblem",{-375,0,397},skin?V(0.):V{-44,0,92},skin);
    if(group=="Hatch linkage")return item("Hatch drive"+end,"hardware",
            {213.,side*102.,260.},{0,side*(has("pin")?122.:has("clevis")?178.:0.),has("plunger")?86.:0.});
    if(group=="Bonnet hardware")return item("Hood linkage"+end,"hardware",
              {-55.,side*196.,281.},{0.,side*74.,has("upper")?88.:0.});
    if(group=="Cowl hardware"){
        bool blade=has("blade"),wash=has("washer"),arm=has("arm")||has("spindle")||is("Wiper upper sleeve")||is("Wiper lower sleeve")||
             has("boot")||is("Wiper pivot L")||is("Wiper pivot R");
        return item("Wiper system",blade?"blade":wash?"washer":arm?"arm":"drive",{-123.,0.,224.},
             {0.,side*21.,blade?173.:wash?42.:has("arm")?84.:arm?0.:has("link")||has("socket")?-99.:-54.});
    }
    if(group=="Front compartment"&&(is("Latch ")||is("Hood latch surround"))){
        bool mount=has("carrier")||has("seat")||has("bridge");
        bool pin=has("spindle")||has("screw");
        double lift=has("surround")?145.:has("pocket")?95.:mount?-110.:has("case")?-60.:0.;
        double across=has("jaw")?-38.:has("pawl")?38.:0.;
        return item("Hood lock"+end,pin?"fastener":mount?"support":"hardware",
                    {-206.,side*223.,111.},{has("spindle")?-97.:0.,across*side,has("screw")?168.:lift});
    }
    if(group=="Front compartment"){
        bool tray=name=="Front storage bin",surround=name=="Front compartment surround"||is("Bin shoulder")||is("Bin front");
        return item("Front compartment",tray?"bin":surround?"surround":"insert",
                {-110,0,176},V{0.,0.,tray?-162.:surround?77.:is("Deck clip")?145.:has("perimeter")?156.:has("latch")||is("Latch ")?191.:is("Cowl")?210.:0.},
                tray||surround);
    }
    if(group=="Hood fittings")return item("Hood","hardware",{-158,0,724},
                            {0,side*117.,has("saddle")?-244.:-319.});
    if(is("Hood"))return item("Hood",skin?"skin":"inner",{-158,0,724},
                         {0.,0.,skin?145.:-145.},true);
    if(is("Liftback")||is("Hatch star")||is("Heated rear")||is("Rear glass ")){
        bool backing=is("Liftback inner")||is("Liftback bottom"),lining=group=="Closure trim",glass=name=="Heated rear glass";
        bool backlight=is("Heated rear")||is("Rear glass ");
        return item("Liftback",skin?"skin":backing?"inner":lining?"trim":glass?"glass":backlight?"seal":"lamp",
                 {437,0,621},skin?V(0.):backing?V{-139,0,-146}:lining?V{-212,0,-336}:backlight?V{72,0,205}:V{194,0,35},
                 skin||backing||glass||name=="Liftback light bar"||is("Liftback upper light R")||is("Liftback upper light L")||is("Liftback light return ")||is("Liftback light edge "));
    }
    if(name=="Roof leading panel")return item(name,"skin",{-114,0,535},V(0.),true);
    if(name=="Roof header"||is("Roof antenna"))
        return item("Roof header",skin?"skin":"aerial",{45,0,588},skin?V(0.):V{0,0,has("gasket")?76.:170.},skin);
    if(is("Front fender")&&skin)return item(name,"skin",{-25,side*723.,360},V(0.),true);
    if(is("Rear quarter"))return item("Rear quarter"+end,"skin",{169.,side*671.,339},V(0.),true);
    if(group=="Flap carrier")return item("Charge flap L","hardware",{257,-940,394},{0,has("arm")?221.:has("pad")?128.:73.,0});
    if(is("Charge flap"))return item("Charge flap L","skin",{257,-940,394},V(0.),true);
    if(group=="Charging"){
        bool cover=is("Lower protective")||is("Cap tether"),plug=is("Flap ")||is("Release ");
        double offset=cover?-247.:has("perimeter")?-159.:is("Inlet bucket")?218.:is("Inlet base")?147.:
            is("Socket shield")?72.:is("Connector rim")?-69.:is("DC recess")||is("Connector face")?-43.:0.;
        return item("Charge port L",cover?"cover":plug?"hardware":"insert",
                    {37,-365,53},{plug?68.:0.,offset,0.});
    }
    if(group=="Wheel wells"&&is("Rear pressure "))return item("Rear pressure vent"+end,
              has("flap")?"cover":"insert",{60.,side*388.,0.},
              {0.,side*(has("flap")?136.:has("seal")?-52.:has("cage")?-124.:0.),0.});
    if(group=="Wheel wells"&&is("Rear quarter "))return item("Rear inner quarter"+end,
              "support",{0.,side*104.,0.},{0.,side*(has("web")?62.:220.),0.},true);
    if(group=="Wheel wells"&&has("liner")&&has("flap")){
        bool panel=has("access");
        double offset=has("backing seat")?-38.:has("face seat")?195.:
                      panel?142.:has("screw")?249.:74.;
        return item("Rear liner"+end,panel?"liner":"hardware",{0.,side*245.,75.},
                 {0.,side*offset,0.},panel);
    }
    if(group=="Wheel wells"&&(has("liner edge ")||has("liner abutment ")))
        return item((front?"Front liner":"Rear liner")+end,"hardware",
                    {0.,side*245.,75.},{0.,side*(has("keeper")||has("post")?83.:has("pin")||has("nut")||has("screw")?-126.:-63.),0.});
    if(group=="Wheel wells"&&has("deflector")){
        bool hardware=has("screw")||has("retainer")||has("deflector shelf");
        return item((front?"Front liner":"Rear liner")+end,hardware?"hardware":"guide",
            {0,side*245.,75.},{has("screw")?140.:has("retainer")?-142.:0.,0.,-151.},!hardware);
    }
    if(group=="Wheel wells"&&!has("liner"))return item((front?"Front wheelhouse":"Rear wheelhouse")+end,
             "support",{0.,side*66.,0.},{0.,side*31.,has("tower")?161.:0.},true);
    if(group=="Wheel wells")return item((front?"Front liner":"Rear liner")+end,"liner",
                                         {0,side*245.,75.},V(0.),true);
    if(group=="Subframes"&&(is("Front Beam receiver ")||is("Front Receiver "))){
        bool hardware=has(" pin ")||has(" nut ");
        return item("Front cradle socket"+end,hardware?"fastener":"support",
            {-102.,292.*side,-248.},{has("flange")?-83.:0.,side*(has(" pin ")?-118.:has(" nut ")?118.:0.),0.},!hardware);
    }
    if(group=="Subframes"&&is("Front Drive shelf centre ")){
        // Keep both pieces selectable in the shelf group. The lower seat
        // follows the drive arm as it clears the eye, the post the tray.
        if(has(" post "))return item("Front subframe","fastener",
                {0.,-63.3*side,-286.},{0.,0.,35.});
        return item("Front subframe","support",{-148.,0.,-293.});
    }
    if(group=="Subframes")return item(front?"Front subframe":"Rear subframe","support",
           {0.,0.,-286.},{0,side*211.,side?35.:-57.},true);
    if(group=="Cooling"&&is("Expansion tank ")&&side==1){
        // Follow the pierced apron. Expose the ears, withdraw each screw
        // on its own axis and lift the cap clear of its unthreaded pilot.
        bool tank=name=="Expansion tank R",cover=name=="Expansion tank cap R";
        bool bracket=name=="Expansion tank cradle R",insert=has(" bushing ");
        double rise=tank?16.:cover?31.:has(" ear screw ")?48.:0.;
        double pull=is("Expansion tank web ")&&!insert?23.:0.;
        return item("Coolant reservoir R",tank?"reservoir":cover?"cap":bracket?"support":
                    insert?"bushing":"fastener",{0.,66.,0.},{0.,31.-pull,rise},tank||bracket);
    }
    if(group=="Cooling"&&is("Battery pump ")){
        // The carrier follows the front drive shelf. Lift the pumps,
        // braces and their screws on the opening side of each cradle.
        auto pump=[&](std::string title,std::string role,double rise,bool body=false){
            return item(title,role,{0.,0.,-286.},{0.,0.,-57.+rise},body);
        };
        if(name=="Battery pump carrier")return pump(name,"support",0.,true);
        if(name=="Battery pump carrier screw 1"||name=="Battery pump carrier screw 2"||
           name=="Battery pump carrier screw 3")return pump("Battery pump carrier","fastener",43.);
        for(std::string watts:{"50 W","110 W"}){
            std::string title="Battery pump "+watts;
            if(name==title)return pump(title,"pump",44.,true);
            if(name=="Battery pump brace "+watts)return pump(title,"brace",57.);
            if(name=="Battery pump brace screw "+watts)return pump(title,"fastener",84.);
        }
    }
    if(group=="Cooling"){
        constexpr double shroud=104.;
        // A 25 mm display stroke leaves the modeled 22 mm stem 3 mm clear.
        V stack=fanScrewHand(part)?V{shroud+25.,0.,0.}:
            V{is("Radiator")?-274.:has("core")?-52.:has("shroud")?shroud:
              is("Cooling fan")?205.:is("Fan drive")?315.:is("Fan ")?422.:0.,side*103.,0.};
        return item("Cooling module",is("Fan ")?"accessory":"cooling",{-289.,0.,-458.},stack,!is("Fan "));
    }
    if(group=="Drivetrain"&&is("Front drive coolant pump ")){
        const bool bolt=has("screw"),support=has("brace")||has("bracket");
        const double out=has("closure screw")?45.:has("mount screw")?6.:has("brace")?18.:
                         has("bracket")?0.:4.;
        return item("Front drive",bolt?"hardware":support?"support":"pump",{-148.,0.,-293.},
                    {has("cover screw")?-16.:0.,-out,0.},!bolt);
    }
    if(group=="Drivetrain")return item(front?"Front drive":"Rear drive",has("shaft")||side?"shaft":"housing",
           {front?-148.:128.,0.,-293.},{0,side*153.,has("inverter")?172.:0.},true);
    if(group=="Suspension")return item((front?"Front suspension":"Rear suspension")+end,
           has("coil")?"spring":has("damper")?"damper":has("hub")?"hub":"link",
           {0.,side*287.,-29.},{0,side*(has("hub")?230.:has("upright")?110.:0.),
                              has("coil")?245.:has("arm")?-142.:0.},true);
    if(group=="Battery disconnect"){
        bool pocket=is("Pocket "),base=is("Cradle ")||is("Centre bridge"),top=has(" shroud")||has(" cap");
        double dz=pocket?(top?482.:457.):base?416.:(top?476.:446.);
        return item(group,pocket?"pocket":base?"carrier":top?"cover":"equipment",
                    {0,0,-252},{0.,0.,dz});
    }
    if(group=="Battery modules"||group=="Battery thermal"){
        // The complete pack drops as a unit. The second slider reveals
        // two separate beds and lifts the individual module closures.
        bool upper=is("Upper "),lid=has(" lid "),endCap=has(" end ");
        bool plate=group=="Battery thermal",module=has(" envelope ");
        double dz=plate?(upper?114.:10.):(lid||endCap||module)?
            (upper?165.:47.)+(lid?33.:0.):has("riser")?10.:has("crossrail")?-26.:0.;
        return item(group,plate?"cooling plate":module?"module":lid||endCap?"cover":"support",
                    {0,0,-252},{0,0,dz});
    }
    if(group=="Battery"){
        bool tray=has("tray")||has("enclosure");
        // Keep the side plates out of the paths of the lifting modules.
        // The upper and lower covers are stamped with returns, so the
        // direction of extraction matters even for a display grouping.
        double dz=342.;
        if(tray||has("extrusion")||has("outer lip")||has("side channel")||
           is("Aft return")||is("Leading return"))dz=-117.;
        else if(is("Perimeter seal"))dz=0.;
        else if(is("Forward rim")||is("Forward bridge")||is("Pocket")||
                is("Spine ridge")||is("Spine top band")||is("Aft reinforcing")||
                is("Aft top plate")||is("Aft top pad")||is("Aft saddle")||is("Aft upper"))dz=416.;
        else if(has("arch")||is("Aft inboard")||is("Aft outboard")||is("Aft top patch"))dz=510.;
        auto role=is("Forward rim head ")?"hardware":tray?"enclosure":"cover";
        return item("Battery housing",role,{0,0,-252},{0,0,dz},true);
    }
    if(group=="Underbody"){
        bool hardware=has("screw")||has("retainer")||has("keeper")||has("guard inset")||has("collar");
        // The centre retainer sits below the service shield. Spread
        // it with the screws so the descending shield clears its head.
        const bool down=has("screw")||name=="Tray centre retainer";
        return item("Underbody",hardware?"hardware":"undertray",{0,0,-342},
           {0,side*134.,down?-262.:has("service")?-176.:has("guard support")?128.:0.},!hardware);
    }
    if(is("A pillar applique"))return item("Rear quarter"+end,"trim",{169.,side*671.,339},{-166.,side*128.,162.},true);
    if(group=="Greenhouse"||group=="Glazing seals"){
        bool roof=is("Plus");
        bool glass=group=="Greenhouse"&&!is("Upper sensor");
        return item(roof?"Panoramic roof":"Windscreen",glass?"glass":"seal",
                     roof?V{0,0,738}:V{-225,0,464},glass?V{0,0,102}:V(0.),glass);
    }
    if(group=="Aperture supports"&&is("Cargo "))return item("Cargo structure","support",V(0.),
                  {0.,side*198.,has("panel")?82.:-109.},true);
    if(group=="End supports"&&is("Rear beam "))return item("Rear reinforcement",
                  has("plate")?"support":"hardware",{368.,0.,0.},
                  {has("stud")?-138.:has("nut")?236.:has("plate")?55.:161.,side*98.,0.});
    if(group=="End supports"&&(name=="Rear reinforcement"||is("Rear extension box")))return
                  item("Rear reinforcement",has("box")?"support":"beam",{368.,0.,0.},{has("box")?162.:349.,0.,0.},true);
    if(group=="End supports"&&(is("Front lower beam ")||name=="Front lower crossmember")){
        bool hardware=has(" bolt ")||has(" nut ");
        double x=has(" bolt ")?-119.:has(" nut ")?180.:has("landing")?47.:
                 has("tongue")?119.:has("shoe")?-171.:has("crossmember")?-238.:-89.;
        return item("Front lower beam",hardware?"fastener":side?"support":"beam",
            {-380.,0.,-376.},{x,30.*side,has("flange")?-79.:0.},!hardware);
    }
    if(group=="End supports"&&(is("Front beam ")||is("Front extension ")||
                              is("Front rail landing ")||is("Front tow eye sleeve "))){
        bool hardware=has(" bolt ")||has(" nut ")||has(" pin ")||extension::keeper(name);
        double x=has(" bolt ")?-146.:has(" nut ")?242.:has("landing")?156.:
                 has("foot")?87.:has("sleeve")?-169.:has("cleat")?-107.:0.;
        double y=has(" pin ")?277.:has("outrigger")?153.:has("side tab")?62.:0.;
        return item("Front crash box"+end,hardware?"fastener":has("box")?"box":"support",
            {-478.,310.*side,36.},{x,side*y,has("upper")?105.:has("lower")?-105.:0.},!hardware);
    }
    if(group=="End supports")return item(front?"Front rails":"Rear rails",has("reinforcement")?"beam":"support",
        {front?-150.:150.,0.,0.},{(front?-1.:1.)*(has("reinforcement")?280.:has("box")?141.:0.),side*115.,0.},true);
    if(group=="Jambs"&&has(" aperture ")){
        bool rubber=has(" lip ")||has(" seal ");
        std::string label=(front?"Front opening":"Rear opening")+end;
        double depth=has(" seal ")?214.:has(" lip ")?110.:has(" flange ")?51.:-54.;
        return item(label,rubber?"seal":"jamb",{front?-76.:76.,side*365.,0.},{0.,side*depth,0.});
    }
    if(group=="Pillar hardware")return item("Body structure","hardware",V(0.),{0.,side*196.,has("spindle")?96.:0.});
    if(group=="Aperture supports"||group=="Jambs"||group=="Returns")
        return item("Body structure",group=="Aperture supports"?"support":"jamb",V(0.),
                      {0.,side*147.,is("Inner roof")?177.:0.},group=="Aperture supports");
    if(group=="Overhead"){
        if(is("A pillar"))return item("Cabin headlining","garnish",{0.,0.,-392.},{-70.,side*232.,0.},true);
        if(is("Rearview")||is("Windscreen sensor shroud"))
            return item("Rearview mirror","mirror",{-140.,0.,-312.},{has("reflector")?123.:0.,0.,0.});
        if(is("Visor"))return item("Sun visor"+end,"visor",{0.,side*106.,-498.},{0.,0.,has("lid")?72.:0.});
        if(is("Headliner"))return item("Cabin headlining","lining",{0.,0.,-392.},{0.,0.,0.},true);
        return item("Overhead fittings","interior",{0.,0.,-672.});
    }
    if(group=="Backrest L"||group=="Backrest R")
        return item(group,"interior",{-126.,group=="Backrest L"?-404.:404.,278.},{has("load face")?211.:0.,0.,has("head restraint")?136.:0.});
    if(group=="Rear armrest"||group=="Ski hatch"||group=="Centre restraint")
        return item(group,"interior",group=="Rear armrest"?V{-421.,0.,150.}:group=="Ski hatch"?V{467.,0.,150.}:V{0.,0.,426.});
    if(group=="Front seats"&&(is("Post belt ")||is("Latch ")||is("Shoulder slot")||is("Gold webbing")||
           is("Belt guide")||is("Belt adjuster")||is("Belt end")))
        return item("Front belt"+end,"interior",{0.,-side*170.,0.},
                    {has("plate")?-92.:has("bolt")?83.:0.,side*(is("Post belt ")?91.:0.),has("guide")?70.:0.});
    if(group=="Front seats")return item("Front seat"+end,"interior",V(0.));
    if(group=="Cockpit"&&(is("Centre display")||name=="Display cradle"||is("Display console shroud"))){
        const bool fastener=has("screw")||has("sleeve")||has("clip");
        constexpr double trayLayer=9.;
        constexpr V step{.974,0.,.225};
        double layer=has("lens")?157.:has("lower mark")?115.:has("surround")||name=="Centre display"?85.:
            has("backing")?59.:has(" case screw")?-10.:has(" case")?30.:
            has(" tray")?trayLayer:has("casting screw")?-53.:has("casting")?-15.:
            has("sleeve")||has("locator")?-27.:has("shield")?-34.:
            has("carrier screw")?-98.:has("carrier")?-73.:name=="Display cradle"?-174.:
            has("clip")||has("key")||has("latch")?-131.:-49.;
        if(has("shroud"))return item("Centre display","trim",{276.,0.,352.},{0.,0.,-210.});
        V stack{layer*step.x,0.,layer*step.z};
        if(is("Centre display casting screw ")){
            // Withdraw along the installed pilot while the tray itself
            // follows the display stack. Keep the same layer separation.
            constexpr double pitch=(display::pitch-instrument::lean)*deg;
            stack=trayLayer*step+(trayLayer-layer)*V{-std::cos(pitch),0.,std::sin(pitch)};
        }
        return item("Centre display",fastener?"hardware":has("lens")?"lens":"interior",
                    {276.,0.,352.},stack);
    }
    if(group=="Cockpit"&&is("Steering ")&&!has("stalk")&&!has("collar")&&!has("column")&&!has("neck")){
        double lateral=has("left ")?-1.:has("right ")?1.:0.;
        double forward=has("legend")?154.:has("insignia")?117.:has("switch base")?-18.:
            has("switch bed")?33.:has("bezel")?68.:lateral?102.:has("carrier")?-102.:
            has("rim")?-55.:has("centre")?72.:0.;
        return item("Steering wheel","interior",{366.,-290.,140.},{forward,80.*lateral,forward*.37});
    }
    if((group=="Cockpit"||group=="Cabin trim")&&(is("Footwell ")||name=="Upper footwell"||has("lower dash return")))
        return item("Footwell trim","interior",{184.,0.,-181.},{has("lamp")?51.:0.,side*137.,has("lens")?-92.:has("frame")?-60.:0.});
    if(group=="Cabin trim"&&(is("Foot mat")||is("Rear mat")||is("Inner mat ")||is("Outer mat "))){
        bool pin=has("floor pin"),socket=has("socket"),back=has("backing ring"),rear=is("Rear ");
        return item((rear?"Rear mat":"Front mat")+end,pin||socket||back?"hardware":"interior",
            {0.,side*355.,224.},{0.,0.,pin?-107.:back?-48.:socket?97.:0.});
    }
    if(group=="Cockpit"&&is("Column ")){
        const bool screw=has("screw")||has("pivot")||has("nut"),socket=has("cup ");
        const bool clamp=has("clamp"),bearing=has("bearing"),joint=has("fork")||has("cross");
        const bool shoe=has("hanger")||has("shelf"),boot=has("grommet")||has("diaphragm")||has("wiper");
        const bool lower=has("lower")||has("rack")||clamp;
        double dir=has("left")||has("cup A")?-1.:has("right")||has("cup B")?1.:0.;
        V offset{lower?-222.:joint?10.:has("wheel shaft")?366.:bearing?258.:shoe?34.:109.,
                 dir*(socket?109.:screw?202.:122.),lower?-145.:0.};
        if(boot)offset+=V{has("diaphragm")?45.:-115.,0.,151.};
        if(has("lever")||has("adjuster"))offset.z-=163.;
        if(has("sliding")||has("intermediate"))offset-=V{103.,has("sliding")?101.:-101.,92.};
        if(has("shelf"))offset.z+=has("nut")?210.:-110.;
        if(has("fork"))offset+=has("input")?V{-63.,0.,-43.}:V{79.,0.,64.};
        return item("Steering column",screw?"hardware":socket||bearing?"bearing":boot?"seal":
            joint?"joint":shoe?"bracket":"column",{24.,-412.,-312.},offset);
    }
    // The four captive parts ride the existing cargo back tie panel.
    if(group=="Cargo"&&(name=="Rear floor loom socket"||name=="Rear floor loom grommet"||
                         name=="Rear floor loom branch"||name=="Rear floor loom edge clip"))
        return item(group,"interior",V(0.),{0.,0.,82.});
    if(group=="Rear seats"||group=="Cockpit"||group=="Centre console"||
       group=="Cabin trim"||group=="Cargo"||group=="Cabin lining")
        return item(group,"interior",V(0.));
    throw std::logic_error("No assembly assigned to "+group+"/"+name);
}
// Extra translation relative to the existing carrier vectors, in vehicle mm.
// Use the shield's outboard loss as progress. Withdraw along the modeled
// guide, pass inboard of the shield and return outside its silhouette.
// The screw and local plug stay with the pickup. Display only, not a removal procedure.
static Json pickupPath(bool front,double hand){
    const auto high=normalize(rolling::registerPoint(0))+normalize(rolling::registerPoint(1));
    const double angle=front?std::atan2(high.x,high.y):-78.*deg;
    const V guide{std::sin(angle),0.,std::cos(angle)},tangent{guide.z,0.,-guide.x};
    Json knots=Json::array();
    auto stop=[&](double advance,double across,double out,double pull){
        const V p=across*tangent+pull*guide;
        knots.push_back({advance,p.x,hand*out,p.z});
    };
    stop(0.,0.,0.,0.);
    if(front){
        stop(2.75,0.,0.,43.);stop(25.,65.,-24.,43.);stop(44.,65.,-44.,55.);
        stop(70.,65.,-70.,162.);stop(137.,65.,0.,183.);stop(412.,65.,0.,185.);
    }else{
        stop(2.75,0.,0.,46.);stop(15.,36.,-15.,46.);stop(35.,36.,-35.,135.);
        stop(75.,36.,-75.,157.);stop(160.,36.,0.,157.);stop(412.,36.,0.,157.);
    }
    return {{"rate",{287.-150.,275.}},{"knots",std::move(knots)}};
}
Json component(const Part& part,const std::string& id){
    auto a=classify(part);
    auto xyz=[](V v){return Json{v.x,v.y,v.z};};
    Json result={{"component_id",id},{"component",part.name},{"class",part.group},{"finish_role",std::string(appearance::role(part))},
            {"assembly",a.title},{"assembly_id",fileId(a.title)},{"role",a.role},
            {"explode_mm",xyz(a.apart)},{"stack_mm",xyz(a.stack)},
            {"motion_track",links::track(part)},{"evidence",part.basis},{"primary",a.bodyPart},{"individual_stl",true},{"fit_verified",false}};
    // Local display sequence, in vehicle mm. The paths add to the
    // ordinary offsets, with advance = 30 * spacing + 100 * within.
    // Nothing below changes an installed mesh or a part reference.
    auto stageShelf=[&](const Json& knots){
        result["spread_path_mm"]={{"rate",{30.,100.}},{"knots",knots}};
    };
    if(part.group=="Subframes"&&part.name.starts_with("Front Drive shelf centre ")){
        const bool right=part.name.ends_with(" R");
        const double hand=right?1.:-1.,y=right?232.:216.;
        if(part.name.starts_with("Front Drive shelf centre post ")){
            // In the sleeve, cancel the lateral spacing term and exactly
            // follow the tray's 211 mm within stroke. Turn forward only
            // above its rails, staying between the bin and pump carrier.
            const double rise=right?119.:130.,dx=right?-70.:-83.;
            auto axial=[&](double t,double z){return Json::array({t,0.,hand*2.11*t,z});};
            stageShelf(Json::array({
                axial(0.,0.),axial(.6,45.),axial(2.5,47.),axial(5.5,rise),
                {6.2,0.,hand*(195.-y),rise},{8.,dx,hand*(177.-y),rise},
                {130.,dx,hand*(177.-y),rise}}));
        }else{
            // Pass under the drive arm before moving outboard of the
            // opening cover, then aft of the stabilizer.
            const double out=hand*(380.-y);
            stageShelf(Json::array({{0.,0.,0.,0.},{.08,0.,0.,-9.},{5.,0.,0.,-43.},
                {11.,0.,out,-43.},{15.,70.,out,-43.},{130.,70.,out,-43.}}));
        }
    }
    if(id=="cooling-expansion-tank-r"||id=="cooling-expansion-tank-cap-r"||
       id=="cooling-expansion-tank-front-ear-screw-r"||id=="cooling-expansion-tank-rear-ear-screw-r"){
        // Shared temporary clearance above the right post. The cap and
        // both ear screws keep their original motion relative to the tank.
        // Stay inboard of the web screws until clear on the return.
        stageShelf(Json::array({{0.,0.,0.,0.},{.6,0.,0.,36.},{2.5,0.,-12.,36.},
            {5.5,0.,-12.,94.},{8.,0.,-12.,94.},{11.,0.,-12.,36.},
            {13.5,0.,0.,36.},{16.,0.,0.,0.},{130.,0.,0.,0.}}));
    }
    if(part.group=="Rear bumper"&&part.name.starts_with("Plate carrier socket ")){
        // Clear the bore before turning up behind the valance. Following
        // the descending valance throughout would cross the rear beam
        // at intermediate settings of the independent spacing slider.
        result["spread_path_mm"]={{"rate",{0.,100.}},{"knots",Json::array({
            {0.,0.,0.,0.},{6.,0.,0.,0.},{100.,51.,0.,190.}
        })}};
    }
    if(part.group=="End supports"&&extension::keeper(part.name))
        result["spread_path_mm"]=extension::path(part.name);
    if(frontParkingJoint(part)){
        // Sum of slider percentages. First unlock both J hooks, then
        // drop out of the crossover trough and below the lower cleat.
        // Keep both leads seated. Display only, not a service procedure.
        result["spread_path_mm"]={{"rate",{100.,100.}},{"knots",Json::array({
            {0.,0.,0.,0.},{.35,2.9,-1.3,0.},{.95,3.25,-1.4,-9.},
            {4.5,12.,2.,-37.},{14.,29.,4.,-60.},{30.,38.,0.,-64.},{200.,38.,0.,-64.}
        })}};
    }
    if(part.group=="Drivetrain"&&part.name.starts_with("Front drive coolant pump ")){
        // The complete carrier first withdraws along both screw axes.
        // Only then turn below the shelf, inboard of the brake hose.
        result["spread_path_mm"]={{"rate",{0.,100.}},{"knots",Json::array({
            {0.,0.,0.,0.},{10.,0.,-25.,0.},{100.,-7.,-99.,-49.}
        })}};
    }
    if(part.group=="Door hardware"&&
       (part.name.starts_with("Rear door carrier jacket ")||part.name.starts_with("Rear door carrier saddle "))){
        // Display only. Leave the aft web low, rise clear of the carrier,
        // then bias forward past the waist return before crossing the seat.
        // Store corrections to the linear stack, in vehicle coordinates.
        auto stop=[&](double w,double x,double y,double z){
            auto offset=V{x,part.name.ends_with(" L")?-y:y,z}-a.stack*(w/100.);
            return Json::array({w,offset.x,offset.y,offset.z});
        };
        result["spread_path_mm"]={{"rate",{0.,100.}},{"knots",Json::array({
            stop(0.,0.,0.,0.),stop(36.,5.,-89.,50.),stop(43.5,19.,-107.,183.),
            stop(48.,-10.,-114.,224.),stop(54.,-6.,-130.,358.),stop(100.,-6.,-240.,358.)
        })}};
    }
    if(int hand=fanScrewHand(part)){
        // Display offsets in vehicle mm, parameterized by spacing percent.
        // Clear the tab on axis, pass outboard above the rail, finish above
        // the shield. Within-assembly travel remains purely axial throughout.
        result["spread_path_mm"]={{"rate",{100.,0.}},{"knots",Json::array({
            {0.,0.,0.,0.},{6.,27.,0.,0.},{38.,-12.,hand*160.,140.},{100.,25.,hand*160.,64.}
        })}};
    }
    if(part.group=="Charging"&&(part.name=="Flap catch socket"||part.name=="Flap latch plunger")){
        // Within assemblies only. Drop below the release base, pass forward
        // of the bucket return, then show the boot below and aft of its holder.
        // These are inspection offsets, with no change to the installed parts.
        auto stop=[&](double percent,V travel){
            const V correction=travel-(percent/100.)*a.stack;
            return Json{percent,correction.x,correction.y,correction.z};
        };
        const bool boot=part.name=="Flap latch plunger";
        result["spread_path_mm"]={{"rate",{0.,100.}},{"knots",Json::array({
            stop(0.,V(0.)),stop(3.,{-5.,-1.,-8.5}),stop(12.,{-15.,2.,-14.}),
            stop(55.,{-25.,25.,-10.}),stop(70.,boot?V{12.,24.,-28.}:V{-22.,28.,-30.}),
            stop(100.,boot?V{50.,29.,-65.}:V{25.,-5.,-15.})
        })}};
    }
    if(part.group=="Rear bumper"&&(part.name=="Rear parking harness tail"||
                                   part.name=="Rear parking harness tail cap")){
        // Inspect the two-ended tail as a single rigid unit. First clear
        // the split guide, then clear the socket key before changing
        // direction. Assembly spacing always adds pure axial withdrawal.
        const auto aft=normalize(a.apart);
        auto stop=[&](double percent,V travel){
            const auto v=travel-a.stack*(percent/100.);
            return Json{percent,v.x,v.y,v.z};
        };
        result["spread_path_mm"]={{"rate",{0.,100.}},{"knots",Json::array({
            stop(0.,V(0.)),stop(7.,.07*(V{0.,0.,82.}+46.*aft)),
            stop(10.,V{0.,0.,8.2}+12.*aft),stop(100.,{30.,0.,-18.})
        })}};
    }
    if(auto tile=appearance::tileKey(part);!tile.empty())result["trim_tile"]=tile;
    if(part.group=="Suspension"&&(part.name.ends_with(" L")||part.name.ends_with(" R"))){
        const std::string_view name(part.name.data(),part.name.size()-2);
        if(name=="Front wheel speed sensor"||name=="Front wheel speed sensor screw"||
           name=="Rear wheel speed sensor"||name=="Rear wheel speed sensor screw"||
           name=="Front wheel speed plug and lead section"||name=="Rear wheel speed plug and lead section")
            result["spread_path_mm"]=pickupPath(name.starts_with("Front"),part.name.back()=='L'?-1.:1.);
    }
    return result;
}
} // namespace p2
