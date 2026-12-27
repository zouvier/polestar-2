#include "brake_housing.hpp"
#include <manifold/polygon.h>

namespace p2 {
namespace {
using Solids=std::vector<Solid>;
using Loop=std::vector<V>;

// Re-triangulate the short slivers where bores meet fillet bands
// before rotating and translating out to the wheel station.
Solid dressed(Solid s){
    return s.Simplify(.004).WithPrecision(6.e-6).RemoveDegenerates();
}
struct MeshDetail {
    using Body=Solid;
    using Output=Model;
    static Solid plate(Poly p,double lo,double hi,double r){
        return roundedPlate(std::move(p),-hi,-lo,r).Rotate(90.);
    }
    static Solid cylinder(double h,double r,int n){return Solid::Cylinder(h,r,r,{n});}
    static Solid drill(P p,double r,double lo,double hi,int n){return cylinderY(r,lo,hi,p.x,p.y,n);}
    static Solid revolve(const Poly& p,int n){return revolved(p,n);}
    static Solid reflect(const Solid& s,V n){return s.Mirror(n);}
    static Solid sizeBlank(const Solid& s,V pivot,V scale){
        return s.Translate(-pivot).Scale(scale).Translate(pivot);
    }
    static constexpr auto prism=p2::prism;
    static constexpr auto sectionPrism=p2::sectionPrism;
    static constexpr auto box=p2::box;
    static constexpr auto ellipsoid=p2::ellipsoid;
    static constexpr auto loftRings=p2::loftRings;
    static Solid tube(const Loop& path,double r,int n){return p2::tube(path,r,n);}
    static void emit(Model& m,const std::string& label,Mat mat,const Solid& s,const char* evidence){
        m.both("Brakes",label,mat,brakeMount::located(s),Print::Skip,evidence);
    }
};

struct MeshHousing : MeshDetail {
    // Evaluate before releasing the carrier construction tools. Manifold
    // may otherwise reorder the final CSG and change the exchange mesh.
    static Body dress(const Body& frame){return dressed(frame);}
    static Body bracket(const Body& ear,brakeDetail::Boss,brakeDetail::Boss b,
                        Poly shoulder,double lo,double hi,double r,bool flip){
        auto pad=plate(std::move(shoulder),lo,hi,r);
        if(flip)pad=pad.Mirror({0.,0.,1.});
        return Solid::Hull({ear,pad,drill(b.centre,b.r,b.low,b.high,b.n)});
    }
    static Body tower(const std::vector<brakeDetail::Boss>& axes){
        Solids tools;
        for(auto& b:axes)tools.push_back(drill(b.centre,b.r,b.low,b.high,b.n));
        return Solid::Hull(tools);
    }
    static Body socket(P p,bool front){return brakeMount::socket(p,front);}
    static Body faceUnion(const Body& claw,const Body& lip){return claw+lip;}
    static Body envelope(P a,P b,double ra,double rb,double low,double highA,double highB,int n){
        return Solid::Hull({drill(a,ra,low,highA,n),drill(b,rb,low,highB,n)});
    }
    static Body flatPlate(Poly p,double lo,double hi,double r){
        return roundedPlate(std::move(p),lo,hi,r);
    }
    static Body join(const Solids& pieces){return unite(pieces);}
};
using Housing=brakeDetail::Housing<MeshHousing>;

struct Caliper : brakeDetail::Details<MeshDetail> {
    void front()const{
        auto outer=Housing::outboard();
        auto inside=Housing::inboard();
        for(double sign:{-1.,1.})for(auto q:brakeDetail::crossPins(sign))crossPin(q,sign);
        // Transfer line around the low end with two seats. Opposite
        // tangential ports support the pair of capped bleed screws.
        for(bool inner:{false,true}){
            std::string key=inner?"caliper inboard ":"caliper ";
            for(double k:{-1.,1.}){
                V p=brakeDetail::frontPort(inner,k);
                V n=brakeDetail::frontNormal(k);
                frontFitting(key,p,n,k);
            }
        }
        balanceTube();

        // Inboard inlet and the visible beginning of its flexible line.
        frontFeed(brakeDetail::feedCentre());
        frontLine();

        add("caliper inboard casting",Gold,dressed(inside));
        add("caliper proxy",Gold,outer);
        frontPads();
    }

    void parking(Solid& body)const{
        auto motor=Housing::actuator();
        auto cover=Housing::lid();
        parkingLead();
        for(double sign:{-1.,1.}){
            P ear=brakeDetail::motorEar(sign);
            body=Housing::earLand(body,ear);
            parkingScrew(ear,sign);
        }
        add("parking brake actuator",Seal,dressed(motor));
        add("parking brake actuator lid",Black,dressed(cover));
    }
    void rear()const{
        auto bracket=Housing::rearCarrier([&](P p,double sign){rearGuide(p,sign);});
        add("slider bracket",Gold,bracket);
        rearPads();
        rearSpring();
        auto body=Housing::rearShell();
        rearCup();
        parking(body);
        body=Housing::ports(body);
        rearBleeder(brakeDetail::rearPort(),brakeDetail::rearNormal());
        rearHose(brakeDetail::rearTakeoff(),brakeDetail::rearLine());
        add("caliper proxy",Gold,dressed(body));
    }
};
// Map both faces of the pressing. Each bead has an opposite hollow.
// The rolled outer edge turns outboard around the face of the disc.
// Only the rear plate continues behind the bearing as a closed annulus.
struct Guard {
    const bool front;
    const double radius;
    struct Pair { V back,face; };
    using Course=std::vector<Pair>;

    static double crest(double x,double flat,double limit){
        return ease((limit-std::abs(x))/(limit-flat));
    }
    double frontHeight(P q,double r,double t)const{
        double y=-62.4+4.2*ease((r-93.)/22.)-.52*ease((r-169.)/11.);
        // Two dished courses, a raised lower corner and a pressed triangle.
        y-=2.48*crest(r-157.,6.,11.)*crest(t-61.,26.,32.);
        y-=2.76*crest(r-142.,11.,19.)*crest(t+28.,40.,48.);
        const double ridge=std::abs(r*std::sin((t+79.)*deg));
        y+=2.04*crest(ridge,1.3,5.8)*ease((r-107.)/14.)*ease((185.-r)/7.);
        double wing=(t+105.)/10.;
        y-=2.6*crest(wing,0.,1.-.006*(r-151.))*crest(r-148.,12.,21.);
        // Recessed screw pads keep the three heads below the field.
        for(auto& s:brakeMount::sites)
            y=mix(y,brakeMount::frontPocket,crest(length(q-s.hole),11.,18.));
        return y;
    }
    double rearHeight(double r,double t)const{
        double y=brakeMount::rearPlateIn-5.4*ease((r-74.)/13.)
                 +2.75*ease((r-95.)/22.)-.93*ease((r-148.)/13.);
        // Seven radial swages, with short radiused ends at the land.
        double dist=r*std::abs(std::remainder(t-215.,36.))*deg;
        y-=2.25*crest(dist,1.35,5.55)*ease((r-83.)/7.)*ease((164.-r)/6.);
        y+=1.26*crest(r-139.,1.2,5.5)*crest(t-211.,101.,114.)*ease((dist-4.)/5.);
        return y;
    }
    Course section(double t)const{
        Course row;
        P dir=polar(1.,t*deg);
        auto pair=[&](double r,double y,double s,double z){
            row.push_back({{r*dir.x,y,r*dir.y},{s*dir.x,z,s*dir.y}});
        };
        auto land=[&](double r){
            double y=front?frontHeight(dir*r,r,t):rearHeight(r,t);
            pair(r,y,r,y+(front?1.38:brakeMount::rearPlateOut-brakeMount::rearPlateIn));
        };
        if(front){
            land(76.-3.1*crest(t,12.,35.)+4.6*crest(t+110.,5.,18.));
            for(double r=83.;r<180.;r+=3.25)land(r);
        }else{
            land(49.05);land(74.);
            for(double r=77.;r<164.;r+=3.)land(r);
        }
        const double y=front?-58.72:-59.13;
        pair(radius-5.,y,radius-5.,y+1.32);
        pair(radius+.45,y-.54,radius+.56,y+.89);
        pair(radius+2.45,y-.46,radius+1.91,y+.95);
        pair(radius+3.82,y+.6,radius+2.64,y+1.56);
        pair(radius+4.48,y+2.48,radius+3.16,y+2.81);
        pair(radius+4.92,y+5.06,radius+3.61,y+5.27);
        pair(radius+5.37,y+5.62,radius+4.32,y+6.37);
        return row;
    }
    Solid form()const{
        Net n;
        const double a=front?-125.:87.,b=front?115.:342.;
        const int count=front?216:252;
        auto cell=[&](Pair p,Pair q,Pair r,Pair s){
            n.quad(p.back,q.back,r.back,s.back);
            n.quad(p.face,s.face,r.face,q.face);
        };
        // Replace the coarse polar grid locally by courses concentric
        // with each stamp. Carry both faces continuously into the bore.
        struct Window {int i0,i1,j0,j1;};
        std::vector<Window> punched;
        if(front)for(const auto& site:brakeMount::sites){
            P c=site.hole;
            double r=length(c),t=std::atan2(c.y,c.x)/deg,w=std::asin(18.15/r)/deg;
            double step=(b-a)/count;
            int i0=int(std::floor((t-w-a)/step)),i1=int(std::ceil((t+w-a)/step));
            int j0=1+int(std::floor((r-18.15-83.)/3.25)),j1=1+int(std::ceil((r+18.15-83.)/3.25));
            if(i0<0||i1>count||j0<1||j1>30)
                throw std::runtime_error("Splash seat outside pressing");
            punched.push_back({i0,i1,j0,j1});
            std::vector<Course> spokes;
            auto spoke=[&](int i,int j){
                auto end=section(mix(a,b,double(i)/count))[j];
                P dir=normalize(P{end.back.x,end.back.z}-c);
                auto& q=spokes.emplace_back();
                auto point=[&](double d){
                    P u=c+dir*d;
                    double y=frontHeight(u,length(u),std::atan2(u.y,u.x)/deg);
                    q.push_back({{u.x,y,u.y},{u.x,y+1.38,u.y}});
                };
                point(3.81);
                for(int k=0;k<=16;++k)point(11.+7.*k/16.);
                q.push_back(end);
            };
            for(int j=j0;j<j1;++j)spoke(i0,j);
            for(int i=i0;i<i1;++i)spoke(i,j1);
            for(int j=j1;j>j0;--j)spoke(i1,j);
            for(int i=i1;i>i0;--i)spoke(i,j0);
            for(size_t i=0;i<spokes.size();++i){
                auto& p=spokes[i];
                auto& q=spokes[(i+1)%spokes.size()];
                for(size_t j=1;j<p.size();++j)cell(p[j-1],p[j],q[j],q[j-1]);
                n.quad(p[0].back,q[0].back,q[0].face,p[0].face);
            }
        }
        auto join=[&](const Course& a,const Course& b,size_t count,int i){
            for(size_t j=0;j<count-1;++j){
                bool cut=false;
                for(auto w:punched)
                    if(i>=w.i0 && i<w.i1 && int(j)>=w.j0 && int(j)<w.j1)cut=true;
                if(!cut)cell(a[j],a[j+1],b[j+1],b[j]);
            }
            n.quad(a[0].back,b[0].back,b[0].face,a[0].face);
            auto& l=a[count-1];auto& r=b[count-1];
            n.quad(l.back,l.face,r.face,r.back);
        };
        auto trim=[&](const Course& q,bool flip){
            for(size_t j=front?0:1;j+1<q.size();++j)
                n.quad(q[j].back,q[j].face,q[j+1].face,q[j+1].back,flip);
        };
        auto from=section(a),prior=from;
        trim(from,false);
        for(int i=1;i<=count;i++){
            auto next=section(mix(a,b,double(i)/count));
            join(prior,next,prior.size(),i-1);
            prior=std::move(next);
        }
        trim(prior,true);
        if(!front){
            for(int i=1;i<=72;++i){
                auto next=i==72?from:section(mix(b,a+360.,i/72.));
                join(prior,next,2,-1);
                prior=std::move(next);
            }
        }
        auto s=n.solid("Brake splash panel");
        if(front)return dressed(s);
        Solids holes;
        for(int i=0;i<4;++i)holes.push_back(Caliper::drill(rolling::registerPoint(i),6.84,-64.,-50.,56));
        return dressed(s-unite(holes));
    }
};
void shieldScrews(Model& m,const Axle& a){
    auto head=Caliper::shieldHead();
    for(bool left:{false,true}){
        auto screw=head+brakeMount::shieldStem(false,left);
        for(auto& site:brakeMount::sites){
            auto q=screw.Translate(rolling::origin(a)+V{site.hole.x,0.,site.hole.y});
            auto name=std::string("Front splash ")+site.name+" screw";
            m.add("Brakes",name+(left?" L":" R"),Brake,left?mirror(q):q,Print::Skip,
                  "Three seats visible on 31681838 donor. Screw shape and locations inferred");
        }
    }
}
} // namespace
Solid dustGuard(const Axle& a){
    return Guard{a.isFront,a.disc()*.5}.form();
}

void addCaliper(Model& model,const Axle& a){
    std::string label=a.isFront?"Front ":"Rear ";
    model.both("Brakes",label+"splash panel",Graphite,dustGuard(a).Translate(rolling::origin(a)),Print::Skip,
       a.isFront?"Front three-seat pressing from 31681838 photos. Pattern unmeasured":
                 "31681852 donor and four-hole shield study. Reconstructed bearing sandwich");
    if(a.isFront)shieldScrews(model,a);
    model.both("Brakes",label+"disc retainer",Chrome,rolling::mesh(rolling::retainer()).Translate(rolling::origin(a)),
               Print::Skip,"Retainer angle from reference drawing. Other dimensions assumed");
    for(bool high:{false,true})brakeMount::fastening(model,a,high,true);
    Caliper c{{model,a}};
    if(a.isFront)c.front();else c.rear();
}
} // namespace p2
