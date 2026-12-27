#include "p2/arch_trim.hpp"
#include "p2/rockers.hpp"
#include "p2/door_blades.hpp"
#include "p2/surface.hpp"
#include <array>

namespace p2::rockers {
double split(double x){return 267.5+15.*clamp((x-1266.)/1917.);}

namespace {
// Fractions read on the ribbed faces of loose 32216387 and 32216385.
// Spans scaled against the donor photo grid. Everything pertaining to
// depth, installed datum, handedness and retention is inferred.
struct Rail {
    double x,length;
    std::array<double,4> station,seat;
    bool rear;
    double at(int i)const{return x+length*station.at(i);}
};
constexpr std::array<Rail,2> rails{{
    {1374.,880.,{.07,.33,.60,.91},{812.7,813.1,813.9,815.2},false},
    {2304.,780.,{.06,.33,.61,.92},{816.2,816.9,815.3,810.8},true}
}};
double mid(double x){return split(x)-37.4;}
double clipZ(double x){return mid(x)-2.2;}
// The matched MY24 cover has a pair of short clips above its forward
// heel. Only the count and their relationship to the cut line are seen.
// Their section, the gusset as a receiver and the two centres are trials.
constexpr std::array<double,2> heel{1320.,1362.};
constexpr double heelZ=274.32;
profile::Recipe shortClip(double x){
    // Both wells use the same estimated 45-degree cap bevel. The second
    // limits clearance. Keep the shoulder, pin and bearing face fixed.
    constexpr double relief=.19;
    profile::Recipe p;
    Poly section{{0.,806.64},{1.66,806.64},{4.87,806.86},{5.30,807.12},
      {5.30,807.37},{3.59,807.37},{3.59,810.56},{6.4,810.56},{7.43,811.26},
      {7.43,811.86},{3.39,811.86},{3.39,816.19},{7.3,816.19},{7.3,817.6-relief},
      {6.6-relief,818.3},{3.72,818.3},{3.72,819.2},{3.,819.66},{0.,819.66}};
    p.add.push_back({profile::Feature::Turning,section,{x,heelZ},0.,0.,48});
    return p;
}

profile::Recipe carrier(const Rail& r){
    profile::Recipe p;
    auto face=[&](double a,double b,double z,double top,double y,double out){
        p.extrude({{a,mid(a)+z},{b,mid(b)+z},{b,mid(b)+top},{a,mid(a)+top}},y,out);
    };
    auto hole=[&](Poly loop,double a,double b){
        p.cut.push_back({profile::Feature::Extrusion,std::move(loop),{},a,b});
    };
    auto web=[&](P a,P b){
        auto n=normalize(P{a.y-b.y,b.x-a.x})*1.25;
        p.extrude({a+n,a-n,b-n,b+n},830.7,847.3);
    };

    // Thin back wall with returned edges and a free tongue. Keep the
    // lighter end walls and cross ribs open on the inboard side.
    double lo=r.x,hi=r.x+r.length;
    face(lo,hi,-25.,25.,846.,848.55);
    face(lo,hi,22.3,25.,824.4,847.);
    face(lo,hi,-25.,-22.3,825.5,847.);
    face(lo,lo+2.65,-24.,24.,824.6,847.);
    face(hi-2.65,hi,-24.,24.,824.6,847.);
    face(lo-(r.rear?18.:31.),lo+1.5,9.,12.1,831.,844.);
    face(lo-16.,lo+1.5,4.2,10.,835.,837.6);

    double last=lo+1.;
    for(int k=0;k<4;++k){
        double x=r.at(k),c=mid(x),seat=r.seat[k]+2.25;
        double a=x-17.5,b=x+17.5;
        // Half-height bridges tie the flanking return posts into the
        // wall. The slot goes through to a pocket behind the clip head.
        face(a,a+2.7,-18.,23.4,seat+.5,847.4);
        face(b-2.7,b,-18.,23.4,seat+.5,847.4);
        face(a,b,-18.,-15.5,seat+1.,847.5);
        face(a,b,10.8,13.3,seat+.8,847.7);
        face(a,b,-17.8,12.6,seat,seat+2.45);
        face(x-1.1,x+1.1,12.,23.1,seat+2.,847.);
        hole(rect(x-7.8,clipZ(x)-3.75,x+7.8,clipZ(x)+3.75,2.,3),seat-2.,seat+3.7);
        hole(rect(x-13.,c-13.,x+13.,c+9.,1.7,3),844.,850.);
        double stop=a+1.,span=stop-last;
        int n=k?6:2;
        P prev{last,mid(last)-.9};
        for(int j=1;j<=n;++j){
            double t=mix(last,stop,j/double(n));
            P next{t,mid(t)+(j==n?-.9:(j%2?20.:-20.))};
            web(prev,next);prev=next;
        }
        if(k){
            for(double t:{last+.25*span,last+.75*span}){
                face(t-11.,t+11.,-7.9,8.1,823.,847.8);
                hole(rect(t-8.45,mid(t)-5.3,t+8.45,mid(t)+5.55),826.,851.);
            }
            // Lip access between the saddles. Short reinforcing teeth
            // straddle the opening without filling the working gap.
            double t=last+.5*span;
            hole(rect(t-13.,mid(t)-11.,t+13.,mid(t)-3.,1.6,3),843.,852.);
            for(double v:{t-16.,t+16.})face(v-1.,v+1.,-23.,-3.,831.,847.3);
        }
        last=b-1.;
    }
    double t=mix(last,hi,.48);
    web({last,mid(last)},{t,mid(t)+20.});
    web({t,mid(t)+20.},{hi-1.,mid(hi)-6.});
    return p;
}
profile::Recipe retainer(double x,double y){
    // A 30622612-style trial envelope for a 10 mm bore, with a 13 mm
    // head, 18 mm skirt and 18 mm total reach. No real part assignment
    // or spring action is implied. Seat clear of both inferred walls.
    profile::Recipe p;
    Poly turn{{0,-10.8},{1.87,-10.8},{4.36,-8.3},{4.36,-6.65},
        {3.18,-6.2},{3.18,-5.35},{4.43,-5.11},{4.43,-3.93},
        {3.25,-3.62},{3.25,.8},{7.65,.8},{8.97,0.},{9.,.64},
        {6.8,1.64},{3.08,1.64},{3.08,5.22},{6.5,5.22},{6.5,6.72},{6.,7.2},{0.,7.2}};
    for(auto& v:turn)v.y+=y;
    p.add.push_back({profile::Feature::Turning,turn,{x,clipZ(x)},0.,0.,44});
    return p;
}
} // namespace
// Independent snap tongues on the inside of the sill cover. The backs
// of the two rails are pierced for them. The same local depth profile
// projects along X on either side. These and the ends are integral.
std::vector<openings::Slot> returns(const std::string& part){
    if(part.find("wheel flare ")!=std::string::npos)return archTrim::returns(part);
    if(!part.starts_with("Lower sill "))return blades::returns(part);
    double side=part.ends_with(" R")?1.:-1.;
    std::vector<openings::Slot> out;
    auto rib=[&](double a,double b,Poly p,double z=0.){
        for(auto& q:p)q.x*=side;
        out.push_back({{{0.,0.,z},{1.,0.,0.}},std::move(p),a,b});
    };
    for(auto& rail:rails)for(int i=1;i<4;i++){
        double x=(rail.at(i-1)+rail.at(i))*.5;
        rib(x-10.,x+10.,{{842.,-8.45},{854.3,-8.45},{857.6,-5.15},{857.6,31.95},
            {854.65,31.95},{854.65,-3.5},{852.25,-5.9},{845.15,-5.9},{845.15,-2.05},
            {844.1,-2.05},{840.5,-5.3},{840.5,-7.35}},mid(x));
    }
    // A transverse web at the end of each moulding. Leave the service
    // opening to the inboard side. The rear return carries the outboard
    // air-guide nut. The inner guide fastener remains on the liner.
    // Turn the edge back on the cover itself. This fillet sits outside
    // the felt lip and remains independently removable from the flare.
    rib(1254.7,1257.6,{{857.2,215.},{870.,206.65},{881.,210.},{886.3,213.1},{889.,221.},
        {891.4,240.},{892.4,259.},{890.6,265.9},{883.,264.1},{872.,262.25},
        {857.2,254.}});
    rib(3198.9,3201.8,{{857.5,217.},{870.,209.5},{876.,210.2},{881.,212.7},{883.7,222.8},
        {886.2,245.},{887.,272.},{885.6,280.7},{875.,278.8},{857.5,267.}});
    // Inboard heel on the front tongue, joined to the rolled top.
    rib(1305.5,1376.,{{812.6,262.7},{821.5,262.7},{824.,263.5},
        {824.,264.6},{816.45,265.4},{815.55,267.2},{815.55,288.6},
        {812.6,288.6}});
    for(double x:{1306.,1372.65})
        rib(x,x+2.48,{{814.78,264.9},{840.,263.8},{840.,266.8},
            {821.,284.6},{814.78,284.6}});
    // Fold the heel back around the two open clip wells seen on 31672591.
    // Project the plan at clip height onto a slightly inward leaning wall.
    // The lip heights and the second well's rake past the door shelf at
    // full travel are estimates.
    auto pocket=[&](double x,double rake,Poly plan){
        openings::Plane wall{{x,820.*side,heelZ},{rake,-.085*side,1.}};
        for(auto& p:plan){
            V d=V{p.x,side*p.y,heelZ}-wall.origin;
            p={dot(d,wall.u),dot(d,wall.v)};
        }
        out.push_back({wall,std::move(plan),-10.3,13.5});
    };
    pocket(heel[0],0.,{{1307.5,820.4},{1328.6,820.4},{1328.6,814.8},
                       {1330.8,814.8},{1330.8,822.45},{1307.5,822.45}});
    pocket(heel[1],.024,{{1352.,814.8},{1354.24,814.8},{1354.24,817.28},
                         {1354.56,817.8},{1355.52,818.76},{1357.4,819.12},
                         {1359.,820.4},{1373.85,820.4},{1373.85,822.45},
                         {1357.3,822.45},{1355.11,819.5},{1353.65,817.14},
                         {1352.,816.98}});
    // Rear top return tucks behind the removable flare without
    // merging the wheel opening and the sill cover.
    // Slot the lap for the curved end of the pressed wheel arch jamb.
    rib(3159.,3189.65,rect(861.,277.2,864.,285.6));
    for(auto [a,b]:Poly{{3159.1,3171.95},{3177.6,3189.55}})
        rib(a,b,{{861.,284.7},{864.,284.7},{864.,292.},
            {862.9,294.},{861.,294.}});
    rib(3194.65,3200.2,{{868.,278.25},{871.,278.25},{871.,293.},
        {868.,293.}});
    rib(1269.,1271.9,{{821.,202.},{848.,202.},{860.,210.},{877.,217.},
        {883.,244.},{882.,259.},{854.,261.},{850.,262.},{823.,262.},
        {823.,251.},{846.,245.},{847.,226.},{821.,214.}});
    rib(3177.8,3180.8,{{816.,201.6},{849.,201.6},{859.,211.},{877.,218.},
        {882.,231.},{882.,264.},{859.,272.},{853.,276.5},{819.,276.5},
        {819.,255.},{842.,247.},{842.,236.},{816.,227.}});
    rib(3179.4,3194.75,rect(832.,209.,834.4,232.));
    rib(3179.4,3194.75,rect(841.,209.,843.4,232.));
    rib(3193.8,3196.5,rect(812.,207.,846.,235.,4.6,4));
    return out;
}
Solid mould(const Solid& host,const std::string& part){
    std::vector<Solid> shapes{host};
    for(auto& p:returns(part))
        shapes.push_back(prism(p.loop,p.start,p.end-p.start).Transform(p.frame.matrix()));
    auto shape=openings::pierce(shapes.size()>1?unite(shapes):host,part);
    if(shape.Decompose().size()!=1)throw std::runtime_error("Detached moulding feature in "+part);
    return shape;
}
void holes(const std::string& part,std::vector<openings::Hole>& list){
    blades::holes(part,list);
    bool gusset=part.starts_with("A post sill gusset ");
    if(gusset||part.starts_with("Lower sill ")){
        double hand=part.ends_with(" R")?1.:-1.;
        for(double x:heel)list.push_back({{x,hand*(gusset?809.:814.),heelZ},
            {0.,hand,0.},gusset?4.35:4.15,4.4,48});
    }
    if(part.starts_with("Lower sill "))
        list.push_back({{3200.,part.ends_with(" R")?822.:-822.,225.},{1.,0.,0.},5.50});
    if(!part.starts_with("Inner sill "))return;
    double side=part.ends_with(" R")?1.:-1.;
    for(auto& r:rails)for(int k=0;k<4;++k){
        double x=r.at(k);
        list.push_back({{x,side*r.seat[k],clipZ(x)},{0.,side,0.},5.});
    }
}
std::vector<Piece> pieces(){
    auto out=blades::retainers();
    int id=1;
    for(double x:heel)out.push_back({"Front rocker heel clip "+std::to_string(id++),Paint,shortClip(x)});
    for(auto& r:rails){
        std::string title=r.rear?"Rear rocker ":"Front rocker ";
        out.push_back({title+"support",Graphite,carrier(r)});
        for(int k=0;k<4;++k)
            out.push_back({title+"clip "+std::to_string(k+1),Paint,retainer(r.at(k),r.seat[k])});
    }
    return out;
}
void add(Model& model){
    for(auto& part:pieces()){
        model.both("Cladding",part.name,part.finish,profile::mesh(part.shape),Print::Skip,
             "Photo-scaled rocker and door trim. Hypothetical clip type, seats and holes. Do not use as a template.");
    }
}
} // namespace p2::rockers
