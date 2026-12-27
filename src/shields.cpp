#include "p2/closures.hpp"
#include "rear_valance.hpp"
#include "p2/openings.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2 {
namespace {
// Reconstructed air guides based on the two faces of 31694426, 31694427
// and an installed underside photograph. All stations and depths are
// provisional. The patterns are useful for locating a survey on the car.
double upper(double x){
    return 161.+133.*ease((x-3675.)/842.);
}
BodyPanel tail(){
    std::string name="Rear aerodynamic shield";
    Patch p{name,{},false};
    // Control columns along the transverse ribs, with a narrow flat land
    // along each edge and a flat-topped attachment tongue at each side.
    Poly stations;
    for(int i=-5;i<=5;i++){
        double y=101.*i;
        for(auto q:Poly{{-50.5,0},{-28,0},{-19,0},{-16,1},{-12,1},{12,1},
                  {16,1},{19,0},{28,0}})stations.emplace_back(y+q.x,q.y);
    }
    for(double hand:{-1.,1.})for(double y:{556.,573.,592.,604.,615.,627.,641.,654.,669.,681.,692.,701.,706.,710.})
        stations.emplace_back(hand*y,0);
    std::sort(stations.begin(),stations.end(),[](P a,P b){return a.x<b.x;});
    for(auto s:stations){
        double y=std::abs(s.x);
        double leading=4051.-40.*ease((y-335.)/56.)+7.*ease((y-569.)/50.)
                      +24.*ease((y-638.)/69.);
        double tab=ease((y-184.)/47.)*ease((343.-y)/41.);
        double edge=4331.+33.*tab;
        if(y>384.){
            const Poly limit{{384,4315},{440,4307},{500,4299},{550,4278},{580,4256},
                       {604,4230},{620,4210},{641,4170},{654,4145},{669,4119},
                       {681,4107},{692,4101},{701,4092},{710,4086}};
            size_t j=1;
            while(j+1<limit.size()&&y>limit[j].x)j++;
            auto a=limit[j-1],b=limit[j];
            edge=16.+mix(a.y,b.y,(y-a.x)/(b.x-a.x));
        }
        auto& row=p.poles.emplace_back();
        for(double t:{0.,.015,.05,.087,.118,.138,.17,.22,.28,.34,.44,.55,.66,
                        .73,.78,.801,.831,.86,.9,.925,.95,.971,.986,1.}){
            double x=mix(leading,edge,t);
            double lip=ease((4056.-x)/12.)*ease((386.-y)/49.);
            double z=233.+.217*(x-4051.)+4.31*ease((x-4150.)/180.)+lip*4.6;
            z=mix(z,290.4,ease((x-4255.)/64.));
            double relief=1.-ease((x-4272.+23.*ease((y-375.)/166.))/16.);
            if(s.x<-184.&&s.x>-220.)relief*=ease((x-4182.)/21.);
            z-=7.55*s.y*relief*ease((x-(4056.-18.*ease((y-310.)/66.)))/16.);
            z-=9.*ease((y-442.)/148.)+15.*ease((y-592.)/102.);
            z+=3.8*ease((4080.-x)/16.)*ease((339.-y)/42.);
            z=mix(z,239.,ease((4094.-x)/15.)*ease((340.-y)/36.));
            z-=5.4*ease((y-411.)/53.)*ease((x-4137.)/119.);
            z+=22.3*ease((y-620.)/69.)+valance::wing(x,y);
            row.emplace_back(x,s.x,z);
        }
    }
    return {name,closeSheet(p,{0,0,3.75})};
}
BodyPanel bridge(){
    std::string name="Rear axle shield";
    Patch p{name,{},false};
    // Two service panels stand below shallow drawn-in seats. Ribs in
    // the forward portion run to the separate, exposed pack cover.
    Poly columns{{0.,1.},{9.,1.},{16.,.94},{20.,.07},{23.,0.},{31.,0.}};
    for(double v:{83.,153.,296.,419.})
        for(auto q:Poly{{-26,0},{-18,0},{-14,1},{-10,1},{10,1},{14,1},{18,0},{25,0}})
            columns.emplace_back(v+q.x,q.y);
    for(double a:{201.,255.,333.,369.,467.,493.,510.,519.})columns.emplace_back(a,0);
    auto right=columns;
    for(auto q:right)if(q.x>0)columns.emplace_back(-q.x,q.y);
    std::sort(columns.begin(),columns.end(),[](P a,P b){return a.x<b.x;});
    for(double x:{3193.,3202.,3230.,3277.,3372.,3420.,3432.,3434.,3444.,3459.,3461.,
                3472.,3491.,3508.,3532.,3548.,3582.,3596.,3603.,3614.,3631.,3662.,3738.,
                3783.,3796.,3816.,3846.,3870.,3972.,4010.,4030.,4036.,4043.,4046.}){
        double w=519.-90.*ease((x-3370.)/60.)-64.*ease((x-3450.)/80.)
                -91.*ease((x-3590.)/70.)+77.*ease((x-3763.)/115.);
        auto& row=p.poles.emplace_back();
        for(auto s:columns){
            double y=s.x*mix(1.,w/519.,ease((std::abs(s.x)-24.)/275.));
            // Keep the longitudinal recess clear of the lower control arms.
            double service=ease((x-3523.)/38.)*ease((4036.-x)/25.);
            double rib=s.y*(std::abs(s.x)<20.?1.:1.-ease((x-3550.)/53.));
            double height=upper(x)+8.2+3.1*ease((x-3612.)/107.)
                   -8.2*ease((x-3209.)/46.)*rib
                   +8.*service*ease((std::abs(y)-16.)/12.);
            row.emplace_back(x,y,height);
        }
    }
    return {name,closeSheet(p,{0,0,4.2})};
}
BodyPanel service(bool left){
    std::string name=left?"Rear service panel L":"Rear service panel R";
    Patch bottom{name,{},false};
    const Poly profile{{3567.,179.},{3567.42,188.},{3568.,195.},{3574.,202.},
         {3593.,205.},{3600.,218.},{3600.,240.},{3610.,241.},{3632.,241.},
         {3756.,244.},{3778.,244.},{3806.,249.},{3876.,298.},{3899.,317.},
         {3925.,321.},{3994.,321.},{4003.,321.},{4007.,316.}};
    for(size_t i=0;i<profile.size();i++){
        auto q=profile[i];
        auto& row=bottom.poles.emplace_back();
        double start=std::max(33.,351.-q.y);
        if(i>4)start=33.+126.*(1.-ease((i-4.)/3.));
        for(int j=0;j<=26;j++){
            double t=greville(j,27),y=mix(start,q.y,t);
            double d=ease((q.x-3638.)/117.)*ease((3960.-q.x)/133.);
            double z=upper(q.x)+6.4-d*6.1*ease((31.-std::abs(y-185.))/24.);
            row.emplace_back(q.x,left?-y:y,z);
        }
    }
    return {name,closeSheet(bottom,{0,0,4.})};
}
BodyPanel support(){
    // 31694685 has two offset feet and an asymmetric hanger. Model the
    // folded steel and the large asymmetric opening as separate operations.
    std::string name="Rear guard support";
    Patch p{name,{},false},q{name+" reverse",{},false};
    Loop half{{304,0,0},{326,0,0},{347,3,4},{394,24,26},{430,36,38},
              {452,38,40},{475,38,40},{493,38,40},{509,38,40}};
    Loop profile;
    for(auto a=half.rbegin();a!=half.rend();++a)profile.emplace_back(-a->x,a->y,a->z);
    profile.insert(profile.end(),half.begin(),half.end());
    for(V v:profile){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        for(V w:Loop{{-22,28,2.7},{-22,11,2.7},{-21.5,5,2.4},{-19,1,1.2},
                         {-15,0,0},{15,0,0},{19,1,-1.2},{21.5,5,-2.4},{22,11,-2.7},{22,28,-2.7}}){
            V h{4067.+v.y+w.x,v.x,246.8+v.z+w.y};
            a.push_back(h);
            b.push_back(h+V{w.z,0.,std::sqrt(2.75*2.75-w.z*w.z)});
        }
    }
    return {name,closeSheet(p,q)};
}
Solid flangeScrew(double x,double y,double z,double reach){
    auto body=revolved({{0,-4.5},{4.,-4.5},{6.6,-3.5},{7.46,-2.8},{7.46,-.5},{7.,0.},
              {2.8,0.},{2.8,reach-1.5},{1.7,reach},{0,reach}},44).Rotate(90.);
    Poly lobes;
    for(int i=0;i<48;i++)lobes.push_back(polar(2.29+.39*std::cos(pi/4.*i),i*pi/24.));
    return (body-prism(lobes,-5.,2.9)).Translate({x,y,z});
}
void fittings(Model& m){
    auto pair=[&](std::string name,Mat mat,const Solid& s){
        m.both("Underbody",std::move(name),mat,s,Print::Skip,
            "Schematic mounting hardware. Position, lengths, drive, clamping and thread unspecified");
    };
    auto ferrule=[](double x,double y,double z,double h,double r=6.8){
        return revolved({{3.25,0},{r,0},{r,1.8},{r-1.25,2.1},
                    {r-1.25,h-1.},{r-2.,h},{3.25,h}},32).Rotate(90.).Translate({x,y,z});
    };
    for(double y:{243.,297.}){
        std::string id=y<270.?"Inboard":"Outboard";
        pair(id+" valance screw",Brake,flangeScrew(4342.,y,289.9,15.8));
        pair(id+" valance retainer",Graphite,ferrule(4342.,y,299.55,7.));
    }
    for(double y:{92.,274.}){
        std::string id=y<180.?"Inner":"Outer";
        pair(id+" guard screw",Brake,flangeScrew(4067.,y,238.46,18.));
        pair(id+" guard inset",Sill,ferrule(4067.,y,243.25,2.94));
        pair(id+" guard collar",Graphite,ferrule(4067.,y,250.1,7.));
    }
    // Grid photos show a small cast-up bracket on one side of the
    // guard support. Preserve the aperture over the vent. The elevation,
    // three smaller openings and orientation require physical checking.
    auto flange=prism(roundCorners({{4091,-257},{4127,-257},{4127,-285},
                            {4148,-285},{4148,-257},{4179,-257},{4179,-224},
                            {4196,-224},{4196,-174},{4179,-174},{4179,-148},
                            {4149,-148},{4149,-118},{4127,-118},{4127,-148},{4091,-148}},5.),288.,3.);
    for(auto q:Loop{{4132,-202,27.},{4116,-239,3.5},{4116,-165,3.5},
               {4184,-202,3.5},{4137,-275,5.1},{4137,-128,5.1}})
        flange=flange-Solid::Cylinder(9.,q.z,q.z,{40}).Translate({q.x,q.y,286.});
    flange=flange+sectionPrism({{4089.8,265.},{4092.8,265.},{4092.8,288.5},
                 {4101.,288.5},{4101.,291.},{4089.8,291.}},-253.,-152.);
    m.add("Underbody","Rear vent flange L",Graphite,flange,Print::Skip,
          "Asymmetric opening and tabs above guard grille. Position approximate");
    // Keep the two existing return datums and the outside of the
    // ferrules. A lead on either side leaves the pilot cylindrical.
    // This is an estimated clearance model with no thread form.
    auto guardPair=[&](const std::string& screw,const std::string& keeper,V base,
                       double face,double height){
        constexpr double bore=3.16,lead=.30;
        auto sleeve=revolved({{bore+lead,0.},{6.8,0.},{6.8,1.8},{5.55,2.1},
                        {5.55,height-1.},{4.8,height},{bore+.2,height},
                        {bore,height-.2},{bore,lead}},32).Rotate(90.);
        // Keep 0.30 of straight shank past the far rim before the
        // existing 1.5 mm end taper. Both ends have free space in Q.
        double reach=(face-base.z)+height+.30+1.5;
        pair(screw,Brake,flangeScrew(base.x,base.y,base.z,reach));
        pair(keeper,Graphite,sleeve.Translate({base.x,base.y,face}));
    };
    guardPair("Rear corner screw","Rear corner nut",{4070.,694.,233.2+valance::tip},
              251.4+valance::tip,6.8);
    guardPair("Service flap screw","Service flap keeper",{3583.,187.,166.83},182.4,7.);
    // A thin backing bridge over the overlap, with a return to the
    // shorter forward protection tray. It remains removable.
    auto lip=sectionPrism({{4027,233.1},{4040,234.2},{4048,244.2},{4069,244.2},
                         {4069,246.2},{4047,246.2},{4039,236.2},{4027,235.1}},-327.,327.);
    for(double y:{-274.,-92.,92.,274.})lip=lip-box({4067.,y,245.},{22.,18.,9.});
    m.add("Underbody","Rear shield seam rail",Graphite,lip,Print::Skip,"Provisional overlap return");
}
} // namespace
std::vector<BodyPanel> rearShields(){
    return {tail(),bridge(),service(false),service(true),support()};
}
void addRearShields(Model& m){
    for(auto& p:rearShields()){
        auto body=sampleBand(p.faces,3,3);
        m.add("Underbody",p.name,p.name.starts_with("Rear service")?Sill:p.name=="Rear guard support"?Graphite:Seal,
              openings::pierce(body,p.name),Print::Skip,
              "Underbody guide reconstructed from donor images. Check interfaces, heat and airflow");
    }
    fittings(m);
}
} // namespace p2
