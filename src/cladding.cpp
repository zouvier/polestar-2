#include "p2/arch_trim.hpp"
#include "chin_corner.hpp"
#include "p2/rockers.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>

namespace p2 {
namespace {
// 31672601 and 31672603 donor photos show one removable arch moulding
// at each corner. The front moulding includes a short sill extension.
struct ArchPoint {
    double angle, lift, foot;
};
BodyPanel arch(const Skin& s,double axle){
    bool front=axle==Car::front;
    auto name=front?"Front wheel flare R":"Rear wheel flare R";
    auto r=Car::opening(axle);
    Project side{s.raw,View::Side};
    std::vector<ArchPoint> path;
    if(front){
        // Keep knot indexing and the complete arc above the tangent.
        // The foot must clear its first fixed shoe and the black return.
        for(double z:{nose::flareFoot,342.55,343.4,344.2})path.push_back({pi,z-Car::centerZ,0});
    }else{
        for(double z:{287.,291.,300.,312.,328.})path.push_back({pi,z-Car::centerZ,0});
    }
    for(int i=0;i<=89;i++)path.push_back({mix(pi,front?.038:.158,i/89.),0,0});
    if(front){
        // Stop the fixed foot 4 mm short of the lower front door cut.
        // Keep the liner side and the arch retainer rows in place.
        for(auto p:Poly{{358,0},{357.28,1},{356.74,4},{356.22,22},{355.7,47},{354.63,52.85},{353,54.},
                         {334,54.},{302,54.},{278,54.},{272,54.}})
            path.push_back({0,p.x-Car::centerZ,p.y});
    }
    Patch shell{name,{},false};
    auto lip=Car::flare(axle);
    const Poly profile{{-1.,3.9},{-.5,7.7},{1.4,9.8},{4.5,10.3},{.40*lip,10.6},{.78*lip,9.2},
                       {lip-3,8.6},{lip-.4,7.8},{lip,5.5}};
    for(auto p:path){
        auto& row=shell.poles.emplace_back();
        // Allow one extra millimetre at the front crown. Loose moulding
        // views bound the whole band near 8-9% of its radius. Keep the
        // deep return, inboard roll, clip seats and width datum fixed.
        double deg=p.angle*180./pi;
        double crown=front?ease((deg-9.)/35.)*ease((154.-deg)/30.):0.;
        for(auto q:profile){
            P sketch=P{axle,Car::centerZ+p.lift}+polar(r+q.x,p.angle);
            sketch.x+=p.foot*ease((q.x+1.)/(lip+1.));
            // Carry the forward tip of the rear arch clear of the
            // removable lower door edge where both mouldings turn in.
            double toe=front?0.:.7*ease((3220.-sketch.x)/62.)*ease((430.-sketch.y)/80.);
            auto point=side.point(sketch,q.y+toe);
            if(crown>0.&&q.x>.40*lip){
                auto rise=polar(crown*ease((q.x-.40*lip)/(.60*lip)),p.angle);
                point.x+=rise.x;
                point.z+=rise.y;
            }
            row.push_back(point);
        }
    }
    // Roll the painted-side edge around the wheel opening, following
    // the outermost rib of the wheelhouse liner. The finished section
    // leaves a radial allowance over the liner and ends on its reverse.
    // The trim thickness turns with the sweep instead of collapsing on
    // a constant offset parallel to the turned flange.
    Patch inside=shell;
    for(size_t i=0;i<path.size();++i){
        auto& strip=shell.poles[i];
        auto& back=inside.poles[i];
        auto p=path[i];
        V v{0.,1.,0.},d{std::cos(p.angle),0.,std::sin(p.angle)};
        V centre{axle,0.,Car::centerZ+p.lift};
        double end=849.+33.*std::sin(p.angle)+.046*p.lift;
        double out=strip.front().y;
        std::vector<V> frontLip,rearLip;
        auto add=[&](double dr,double y,double thickness,double dy){
            frontLip.push_back(centre+(r+dr)*d+y*v);
            rearLip.push_back(centre+(r+dr+thickness)*d+(y+dy)*v);
        };
        add(-3.85,end,2.9,0.);
        add(-3.85,end+4.1,2.9,0.);
        add(-3.85,mix(end,out,.62),2.9,0.);
        add(-3.85,out-5.,2.9,0.);
        add(-3.58,out-2.7,2.82,-.86);
        add(-2.34,out-1.19,2.63,-1.95);
        for(auto& q:back)q.y-=3.5;
        if(front){
            // Roll the fixed end toward the door bevel. The back stops
            // inboard of the edge to clear the pressed fender hem.
            double toe=ease((p.foot-42.)/11.);
            for(size_t j=0;j<3;j++){
                size_t k=strip.size()-1-j;
                strip[k].y-=(2.45-.65*j)*toe;
                back[k].x-=(2.2-.9*j)*toe;
                back[k].y+=(.6-.65*j)*toe;
            }
        }else{
            // A constant wall brings the hidden rolled edge within 0.03 mm
            // of the triangulated quarter over the leading shoulder. Taper
            // only the back of the moulding, keeping its outer profile,
            // painted quarter, through clips and width datum unchanged.
            double clearance=.62*ease((107.-std::abs(strip.back().x-3455.))/62.);
            back.back().y+=clearance;
            back[back.size()-2].y+=.74*clearance;
            back[back.size()-3].y+=.31*clearance;
        }
        back.front()+=2.02*d+v*.81;
        back[1]+=1.54*d+v*.21;
        strip.insert(strip.begin(),frontLip.begin(),frontLip.end());
        back.insert(back.begin(),rearLip.begin(),rearLip.end());
    }
    // Put a stationary point of the cubic exactly on a mesh vertex.
    // A small local tilt through the Greville abscissae cancels the two
    // partial derivatives at the nearest quarter-span sample. The STEP
    // surface and rendered mesh then share the published maximum width.
    double highY=0,u=0,v=0;
    for(int i=0;i<=shell.spansU()*4;i++)for(int j=0;j<=shell.spansV()*4;j++){
        double y=shell.at(.25*i,.25*j).y;
        if(y>highY){highY=y;u=.25*i;v=.25*j;}
    }
    constexpr double h=.0002;
    double du=(shell.at(u+h,v).y-shell.at(u-h,v).y)/(2*h);
    double dv=(shell.at(u,v+h).y-shell.at(u,v-h).y)/(2*h);
    for(size_t i=0;i<shell.poles.size();i++){
        double a=greville(int(i),int(shell.poles.size()))*shell.spansU()-u;
        auto& row=shell.poles[i];
        for(size_t j=0;j<row.size();j++){
            double b=greville(int(j),int(row.size()))*shell.spansV()-v;
            double taper=ease((6.-std::abs(a))*.25)*ease((5.-std::abs(b))/3.);
            double shift=Car::width*.5-highY-(du*a+dv*b)*taper;
            row[j].y+=shift;
            inside.poles[i][j].y+=shift;
        }
    }
    return {name,closeSheet(shell,inside)};
}

double sillTop(double x){
    static const auto profile=panelRocker();
    double k=clamp((x-1267.)/(3187.-1267.))*(profile.size()-1);
    size_t i=std::min(profile.size()-2,size_t(k));
    return mix(profile[i].y,profile[i+1].y,k-i);
}
// Different levels for the steel hem, movable door blade and stationary
// sill cover. Along X the split rises about 15 mm in the fleet drawing.
BodyPanel rocker(const Skin& skin){
    Project side{skin.raw,View::Side};
    Patch outside{"Lower sill R",{},false},inside{"Lower sill R back",{},false};
    constexpr int n=86;
    for(int i=0;i<n;i++){
        double t=greville(i,n),x=mix(1266.,3183.,t);
        double z=rockers::split(x);
        double front=ease((1479.-x)/101.);
        double lo=198.+.001*(x-1266.)+2.*front;
        double y=side.point({x,z+6.},0.).y;
        double start=819.-6.1*ease((x-2825.)/260.);
        // The long blade rolls in at its bottom and has a horizontal
        // return along the hidden upper edge. Inside is toward the ribbed
        // support. The overall depth is not a material thickness.
        Poly yz{{start,z-4.7},{start+9.,z-4.7},{y-46.,z-4.4},{y-30.,z-4.3},
                {y-14.,z-3.1},{y-5.,z-1.},{y-2.3,z},{y+1.2,z},
                {y+2.5,z-1.7},{y+3.4,z-6.7},{y+3.4,z-11.},
                {y+2.,mix(z,lo,.55)},{y-.8,lo+16.},{y-2.8,lo+12.},
                {y-5.6,lo+9.},{y-26.,lo+1.4},{y-30.,lo},{y-37.,lo},
                {start+13.,lo},{start,lo}};
        auto& outer=outside.poles.emplace_back();
        auto& inner=inside.poles.emplace_back();
        for(size_t j=0;j<yz.size();++j){
            P q=yz[j];
            P a=j?normalize(q-yz[j-1]):P{1.,0.};
            P b=j+1<yz.size()?normalize(yz[j+1]-q):P{-1.,0.};
            P u=normalize(a+b);
            P r=q+P{u.y,-u.x}*(3.3/std::max(.5,dot(a,u)));
            // 31672591 wraps beside the lower liner at each end. Extend
            // the outside skin past the liner face, but relieve the inner
            // shelves for the felt and the air blade's captive retainer.
            double reach=ease((q.x-861.)/8.);
            double at=x-ease((1320.-x)/54.)*(3.5+9.65*reach)
                       +ease((x-3127.)/56.)*(9.8+10.6*reach);
            outer.emplace_back(at,q.x,q.y);
            inner.emplace_back(at,r.x,r.y);
        }
    }
    return {outside.name,closeSheet(outside,inside)};
}
// Cut only the two end stations of each moulding. Keep the crown and
// the shoe lands between them. These estimated right-hand sections are
// in vehicle mm. The ramp at B follows the steel around the lower hem.
// A straight extrusion here strikes the adjacent steel on opening.
void bladeEnd(std::vector<V>& face,std::vector<V>& back,bool front,bool aft,bool edge){
    if(!front&&aft){
        // Below the wheel centre the rear door finishes on the tangent
        // to the arch, 3.2 mm ahead of the fixed flare (doorEdge in panels.cpp).
        double x=Car::rear-Car::opening(Car::rear)-Car::flare(Car::rear)-3.2;
        for(size_t j=0;j<face.size();++j){
            V offset{x-(edge?0.:10.)-face[j].x,edge?-1.4:0.,0.};
            face[j]+=offset;
            back[j]+=offset;
        }
        return;
    }
    // Face height, face and return Y, then the blend into the next row.
    // The return also runs 3 mm along X to bevel the opening edge.
    struct Section {double z,outer,inner,blend;};
    constexpr std::array<Section,9> hinge{{
        {272.28,885.94,885.19,0.},  {273.11,889.01,887.51,0.}, {276.47,889.79,888.34,.05},
        {285.69,889.35,889.06,.13}, {308.34,892.26,892.06,.11},{343.56,893.74,893.54,.06},
        {351.11,892.92,892.72,.03}, {355.30,894.06,893.76,-.21},{356.14,893.71,893.41,-1.06}}};
    constexpr std::array<Section,9> centre{{
        {280.51,894.96,894.01,0.}, {281.48,898.10,896.60,0.}, {291.,899.24,898.34,.07},
        {310.,900.68,900.48,.60},  {321.,909.87,909.27,1.5},  {331.,913.51,912.54,1.5},
        {357.,909.99,909.79,.59},  {376.01,907.44,907.14,.32},{376.98,906.93,906.12,-.57}}};
    static const auto cuts=panelDoorCuts();
    bool atFender=front&&!aft;
    const auto& line=cuts[atFender?0:1];
    const auto& profile=atFender?hinge:centre;
    auto axis=[&](double z){
        P a=line[0],b=line[1];
        return a.x+(b.x-a.x)*(z-a.y)/(b.y-a.y);
    };
    // Allow a little more room for the leading edge of the rear door.
    double offset=atFender?3.85:(aft?-3.65:4.4);
    if(!edge)offset+=aft?-11.:11.;
    for(size_t j=0;j<face.size();++j){
        auto [z,outer,inner,blend]=profile.at(j);
        auto& a=face[j];
        auto& b=back[j];
        if(edge){
            b.z+=z-a.z;
            a.z=z;
            a.y=outer+(aft?.8:0.);
            b.y=inner+(aft?.35:0.);
        }else if(!aft){
            a.y+=blend;
            b.y+=blend;
        }
        a.x=axis(a.z)+offset;
        b.x=axis(b.z)+offset+(edge?(aft?-3.:3.):0.);
    }
}
BodyPanel skirt(const Skin& skin,std::string name,double start,double end){
    Project side{skin.raw,View::Side};
    Patch blade{name,{},false};
    int stations=int((end-start)/28.)+5;
    // The door caps move, the inboard sill and lower blade stay put.
    Poly section{{0,1.5},{.01,5.5},{.05,7},{.16,7.5},{.43,8},{.85,8.3},{.94,8},{.99,7},{1.,4.7}};
    for(int i=0;i<stations;i++){
        double u=greville(i,stations);
        auto& row=blade.poles.emplace_back();
        for(auto q:section){
            double slip=(q.x-1)*1.6+(start<1800.?5.08:8.15)*ease((.13-u)/.13)*ease(q.x/.7);
            if(start<1800.)slip+=5.8*ease((u-.87)/.13)*ease((q.x-.32)/.65);
            // The leading corner rolls behind the shut front door as
            // the rear door opens. Keep the crown of the blade here and
            // turn the exposed ends onto the panel cuts below.
            slip+=start<1800.?(7.65-1.98*ease((q.x-.61)/.30)-2.95*ease((q.x-.34)/.29))*ease((u-.91)/.09):4.95*ease((.12-u)/.12);
            double x=mix(start,end,u)+slip;
            double z=mix(rockers::split(x)+4.,sillTop(x)+1.8,q.x);
            // Tuck the forward end under the face where it swings past the
            // adjacent return. The front corner keeps the same cut at the foot.
            double tuck=1.0*ease((start+40.-x)/38.)*ease((z-254.)/38.);
            tuck+=2.65*ease((z-304.)/24.)*ease((x-1384.)/31.)*ease((1489.-x)/45.)
                                  *(1.-ease((q.x-.948)/.052));
            // Crown the blade between the hem and upper hook. The door
            // pressing bulges furthest about 300 mm behind the hinge.
            double swell=2.05+1.60*ease((x-1430.)/140.)*ease((1940.-x)/307.);
            double bulge=swell*ease((x-1405.)/64.)*ease((3100.-x)/230.)
                              *ease((q.x-.02)/.31)*ease((1.-q.x)/.115);
            double nose=start<1800.?1.68*ease((1421.-x)/48.)*ease((q.x-.68)/.29):0.;
            auto p=side.point({x,z},q.y-tuck+bulge+nose);
            p.z=z;
            row.push_back(p);
        }
    }
    // The lip folds under the steel hem. Turn the thickness direction
    // continuously with the profile, leaving a full-width bottom shelf.
    Patch back=blade;
    for(size_t i=0;i<blade.poles.size();++i){
        auto& row=blade.poles[i];
        auto& inner=back.poles[i];
        V p=row.front(),dy{0,1,0},dz{0,0,1};
        double run=25.+6.*ease((p.x-1560.)/320.);
        double taper=ease((p.x-start)/48.)*ease((end-p.x)/55.);
        run=mix(13.5,run,taper);
        for(auto& q:inner)q.y-=3.3;
        inner[0]=row[0]+2.74*dz-.9*dy;
        inner[0].x+=start<1800.?-3.1*ease((p.x-end+55.)/54.):
                                   1.6*ease((start+45.-p.x)/39.);
        inner[1]=row[1]+2.29*dz-2.19*dy;
        inner[2]=row[2]+.88*dz-3.05*dy;
        inner[7]=row[7]-1.25*dz-2.72*dy;
        inner[8]=row[8]-2.38*dz-1.75*dy;

        // Keep the B-pillar mitres on their original stations. Bevel
        // the front shelf too, past the fixed sill at full opening.
        bool front=start<1800.;
        double cut=front?-20.5*ease((p.x-end+61.)/62.):
                          10.5*ease((start+50.-p.x)/48.);
        if(front&&i==0)cut=4.8;
        size_t last=blade.poles.size()-1;
        if(i<2||i>=last-1)bladeEnd(row,inner,front,i>=last-1,i==0||i==last);
        p=row.front();
        for(double d:{4.,run*.69,run}){
            V q=p-d*dy;
            q.x+=cut*ease(d/7.15);
            row.insert(row.begin(),q);
            inner.insert(inner.begin(),q+2.8*dz);
        }
    }
    return {name,closeSheet(blade,back)};
}
} // namespace

std::vector<BodyPanel> claddingPatches(const Skin& s){
    std::vector<BodyPanel> items;
    auto both=[&](BodyPanel piece){
        items.push_back(piece);piece.name.back()='L';
        for(auto& f:piece.faces){
            for(auto& r:f.poles)for(auto& v:r)v=mirrorY(v);
            f.flip=!f.flip;
        }
        items.push_back(std::move(piece));
    };
    both(arch(s,Car::front));both(arch(s,Car::rear));
    const auto cuts=panelDoorCuts();
    double a=cuts[0].front().x,b=cuts[1].front().x;
    both(skirt(s,"Front door cladding R",a+10.65,b+.4));
    both(skirt(s,"Rear door cladding R",b+7.53,3141.));
    both(rocker(s));
    return items;
}
void addCladding(Model& model,const Skin& s){
    rockers::add(model);
    archTrim::add(model);
    for(auto& item:claddingPatches(s)){
        auto part=sampleBand(item.faces,4,4);
        model.add("Cladding",item.name,Sill,rockers::mould(part,item.name),Print::Skip,
            "Individually reconstructed arch and rocker mouldings. Overall span constrained");
    }
}
} // namespace p2
