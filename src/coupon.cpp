#include "coupon.hpp"
#include "p2/assembly.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2::contact {
namespace {
Json xyz(V v){return {v.x,v.y,v.z};}

struct Block{
    Solid flat,installed;
    double integral;
    Json details;
};

// Preserve each clipped triangle and its linear depth field. Only extend
// the rectangular perimeter to the flat bed. Do not thicken the scan along
// its normal or relax the surface to fit a gridded approximation.
Block build(const Crop& sheet,const Region& r,const Axes& ax,double base,bool negative){
    const double width=r.hi.x-r.lo.x,height=r.hi.y-r.lo.y;
    double sign=negative?-1.:1.;
    double hand=sign*dot(cross(ax.station,ax.travel),ax.out);
    double start=hand==1?r.lo.y:r.hi.y;
    double datum=negative?sheet.top+base:sheet.bottom-base;
    V x=ax.station,y=ax.travel*hand,z=ax.out*sign;
    V origin=ax.station*r.lo.x+ax.travel*start+ax.out*datum;
    auto bed=[&](V p){return V{p.x-r.lo.x,hand*(p.y-start),sign*(p.z-datum)};};
    Net net;
    double integral=0,area=0,rim=0;
    V middle{width*.5,height*.5,0};
    for(auto& poly:sheet.polygons){
        auto a=bed(poly[0]);
        for(size_t i=2;i<poly.size();i++){
            V b=bed(poly[i-1]),c=bed(poly[i]);
            if(hand<0)std::swap(b,c);
            double cell=.5*cross(b-a,c-a).z;
            if(cell<-1e-8)throw std::runtime_error("Inverted clipped triangle");
            area+=cell;
            integral+=cell*(a.z+b.z+c.z)/3.;
            net.quad(a,b,c,a);
        }
        for(size_t i=0;i<poly.size();i++){
            auto u=poly[i],v=poly[(i+1)%poly.size()];
            bool border=(u.x==v.x&&(u.x==r.lo.x||u.x==r.hi.x))||
                        (u.y==v.y&&(u.y==r.lo.y||u.y==r.hi.y));
            if(!border)continue;
            auto p=bed(u),q=bed(v);
            if(hand<0)std::swap(p,q);
            auto p0=p,q0=q;
            p0.z=q0.z=0;
            rim+=length(q0-p0);
            net.quad(q,p,p0,q0);
            net.quad(q0,p0,middle,q0);
        }
    }
    if(std::abs(area-width*height)>area*1e-8||std::abs(rim-2*(width+height))>1e-5)
        throw std::runtime_error("Incomplete coupon perimeter or projected area");
    // Keep the MeshGL64 precision. A coarser coplanarity test can flatten
    // shallow bends in the contact sheet and change its integrated volume.
    auto block=checked(net.solid("Contact region").RemoveDegenerates(),"Contact block");
    if(std::abs(integral-block.Volume())>std::max(.001,integral*1.e-8))
        throw std::runtime_error("Integral and constructed volume disagree");
    // Shallow registration pips are on the flat side only. Each block has
    // a mark at the same vehicle corner. A second identifies the negative.
    auto markY=hand>0?5.:height-5.;
    int marks=negative?2:1;
    for(int i=0;i<marks;i++){
        auto dot=Solid::Cylinder(1.6,1.8,1.8,{32}).Translate({5.+i*6.,markY,-1.});
        block=checked(block-dot,"Underside index");
    }
    auto installed=block.Transform({x,y,z,origin});
    auto evaluate=[](const Solid& exact){
        // Keep the binary32 degeneracy screen separate from construction.
        auto body=exact.WithPrecision(manifold::kDefaultRelativePrecision);
        auto floats=checked(body.Warp([](V& p){for(int j=0;j<3;j++)p[j]=double(float(p[j]));}),
                            "Binary32 coupon");
        if(body.Genus()!=0||body.Decompose().size()!=1||body.NumDegenerateTris()||
           floats.Genus()!=0||floats.Decompose().size()!=1||floats.NumDegenerateTris())
            throw std::invalid_argument("Coupon loses detail in the STL. Move the region edge and retry");
    };
    evaluate(block);evaluate(installed);
    return {block,installed,integral,{
        {"bed_to_vehicle",{{"origin_mm",xyz(origin)},{"x",xyz(x)},{"y",xyz(y)},{"z",xyz(z)}}},
        {"index_pips",marks},{"first_pip_xy_mm",{5.,markY}},{"spans_mm",xyz(high(block)-low(block))},
        {"volume_before_marking_mm3",integral},{"volume_mm3",block.Volume()},
        {"triangles",block.NumTri()}}};
}

void emit(const fs::path& dir,const std::string& name,const Block& b){
    write3mf(dir/(name+".3mf"),b.flat,1.,true);
    writeStlChecked(dir/(name+".stl"),b.flat);
    writeStlChecked(dir/(name+"-in-place-mm.stl"),b.installed);
}
} // namespace
Json coupons(const fs::path& dir,const Selection& target,const fs::path& scan,
             const std::string& view,const Json& spec,double base){
    if(dir.empty()||(fs::exists(dir)&&(!fs::is_directory(dir)||!fs::is_empty(dir))))
        throw std::invalid_argument("Use a new or empty coupon directory");
    Region r(spec);
    V span=r.hi-r.lo;
    if(!(base>=2.&&base<=30.&&span.x>=20.&&span.x<=1000.&&span.y>=20.&&span.y<=1000.))
        throw std::invalid_argument("Choose 20 to 1000 mm per side and a 2 to 30 mm backing");
    auto ax=axes(view);
    auto crop=surface(target,scan,view,r);
    auto pos=build(crop,r,ax,base,false);
    auto neg=build(crop,r,ax,base,true);
    double depth=2*base+crop.top-crop.bottom;
    auto expected=span.x*span.y*depth;
    if(std::abs(pos.integral+neg.integral-expected)>expected*1e-8)
        throw std::runtime_error("Complementary volumes failed");
    Json report={{"units","mm"},{"fit_verified",false},{"scale",1.},{"source",crop.source},
                 {"view",view},{"region",spec},{"min_backing_mm",base},{"mated_height_mm",depth},
                 {"positive",pos.details},{"negative",neg.details},
                 {"scope","One projected triangle sheet and its complementary negative at zero designed gap. Box defines the crop. Grid pitch and fit limit belong to the separate CAD patch command."},
                 {"orientation","Print separately, curved faces up. Flip the negative around local X. Align the first underside dots at the low station and travel corner. Two dots identify the negative."},
                 {"limits","Printed coupons only. No allowance for paint, scanner error, printer bias, warp, assembly motion or materials. Place against a prototype, not the vehicle."}};
    fs::create_directories(dir);
    emit(dir,"positive",pos);emit(dir,"negative",neg);
    writeJson(dir/"coupon.json",report);
    return report;
}
} // namespace p2::contact
