#include "seat_trim.hpp"
#include "seat_returns.hpp"
#include "p2/surface.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace p2::seat {
namespace {
constexpr auto basis="WeaveTech donor shape study. Trial seating and buckle positions, no surveyed hardware";
constexpr auto zinc="Donor seat study with Zinc Nappa photo returns. Inferred trim and buckle positions";
constexpr double mid=tracks::mid;
constexpr double rakeX=.219;
constexpr double hinge=2274., level=411.;
double rail(double z){ return hinge+(z-level)*rakeX; }
V atBack(double depth,double y,double z){return {rail(z)+depth,y,z};}
Solid rake(Solid part){
    return part.Transform({{1.,0.,0.},{0.,1.,0.},{rakeX,0.,1.},{rail(0.),0.,0.}});
}
std::string flank(int s){return s<0?"Inner ":"Outer ";}

// A seam is one closed representation of the thread. Distribute the
// needle spacing by distance along the surface, tapering the strand at
// each stitch. Keep the centreline and the printed trim independent.
Solid strand(const Loop& line,double radius,Loop& punctures){
    std::vector<double> arc{0.};
    for(size_t j=1;j<line.size();++j)
        arc.push_back(arc.back()+length(line[j]-line[j-1]));
    int count=std::max(1,int(std::round(arc.back()/4.25)));
    auto point=[&](double distance){
        if(distance<=0.)return line.front();
        if(distance>=arc.back())return line.back();
        size_t b=std::upper_bound(arc.begin(),arc.end(),distance)-arc.begin();
        size_t a=b-1;
        double t=(distance-arc[a])/(arc[b]-arc[a]);
        return line[a]*(1.-t)+line[b]*t;
    };
    V along=normalize(line[1]-line[0]);
    V normal=std::abs(along.z)>.92?V{0.,1.,0.}:V{0.,0.,1.};
    Bands rings;
    for(int j=0;j<=count*5;++j){
        constexpr double place[]={0.,.157,.353,.647,.843};
        constexpr double thickness[]={.37,.84,.98,.98,.84};
        double d=(j/5+place[j%5])*arc.back()/count;
        V p=point(d);
        if(j%5==0)punctures.push_back(p);
        along=normalize(point(d+.39)-point(d-.39));
        V side=normalize(cross(along,normal));
        normal=normalize(cross(side,along));
        auto& row=rings.emplace_back();
        for(int k=0;k<6;++k){
            double a=k*pi/3.;
            row.push_back(p+(normal*std::cos(a)+side*std::sin(a))*(radius*thickness[j%5]));
        }
    }
    return loftRings(rings);
}

// Every shape is built on the right seat in local transverse coordinates.
// The control bank always faces the door. The receiver faces the tunnel.
// Seat memory keys belong to the driver door already in the vehicle.
struct Seat {
    Model& model;
    CoverSet* collect=nullptr;
    Bands* record(const std::string& name) const {
        if(!collect)return nullptr;
        return &collect->emplace_back(CoverRun{name,true,{}}).rows;
    }
    void part(const std::string& name,Mat mat,const Solid& s,bool shaped=false) const {
        bool returned=name.ends_with(" apron")||name.ends_with("neck return")||
                      name.ends_with("back side facing")||name.starts_with("Head restraint")||
                      name=="Shoulder yoke pad"||shaped;
        model.both("Front seats",name,mat,s.Translate({0.,mid,0.}),Print::Skip,returned?zinc:basis);
        if(name.find("shoulder band")!=std::string::npos)
            for(size_t i=model.parts.size()-2;i<model.parts.size();++i)
                model.parts[i].tone=[](V,V)->uint8_t{return 188;};
    }
    void seam(const std::string& name,const Loop& path,double radius=.58) const {
        Loop marks;
        part(name,Fabric,strand(path,radius,marks));
        auto tone=[marks=std::move(marks)](V p,V)->uint8_t{
            p.y=std::abs(p.y)-mid;
            for(auto q:marks){
                V delta=q-p;
                if(dot(delta,delta)<.192)return 49;
            }
            return 255;
        };
        for(size_t i=model.parts.size()-2;i<model.parts.size();++i)
            model.parts[i].tone=tone;
    }
};

// Shape preserving cubic between hand-faired section ordinates.
double ordinate(double x,std::initializer_list<P> rows){
    auto a=rows.begin(),b=rows.end();
    if(x<=a->x)return a->y;
    if(x>=(b-1)->x)return (b-1)->y;
    auto slope=[](P u,P v){ return (v.y-u.y)/(v.x-u.x); };
    auto tangent=[](double h,double k){return h*k>0.?2.*h*k/(h+k):0.;};
    auto p=a;
    while((p+1)->x<x)++p;
    double d=slope(*p,*(p+1)),h=(p+1)->x-p->x,t=(x-p->x)/h;
    double m=p==a?d:tangent(slope(*(p-1),*p),d);
    double n=(p+2)==b?d:tangent(d,slope(*(p+1),*(p+2)));
    return mix(p->y,(p+1)->y,ease(t))+h*t*(1.-t)*((1.-t)*m-t*n);
}
double roll(double distance,double radius){
    double w=clamp(1.-distance/radius);
    return radius*(1.-std::sqrt(1.-w*w));
}
double station(int i,int n){
    // Denser sampling on the rolled returns.
    double t=double(i)/n;
    return .16*t+.42*(1.-std::cos(pi*t));
}

struct Section { V show,under; };
template<class Map>
Solid sheet(int nx,int ny,const Map& fn,Bands* out=nullptr){
    Net mesh;
    std::vector<Section> row;
    row.reserve(nx+1);
    for(int j=0;j<=ny;j++){
        std::vector<Section> next;
        next.reserve(nx+1);
        for(int i=0;i<=nx;i++){
            next.push_back(fn(station(i,nx),station(j,ny)));
            if(i==0||j==0)continue;
            auto a=row[i-1],b=row[i],c=next[i],d=next[i-1];
            mesh.quad(a.show,b.show,c.show,d.show);
            mesh.quad(a.under,d.under,c.under,b.under);
            auto close=[&](Section x,Section y){mesh.quad(x.show,x.under,y.under,y.show);};
            if(i==1)close(d,a);
            if(i==nx)close(b,c);
            if(j==1)close(a,b);
            if(j==ny)close(c,d);
        }
        if(out){
            auto& ring=out->emplace_back();
            for(auto& p:next)ring.push_back(p.show);
            for(auto i=next.rbegin();i!=next.rend();++i)ring.push_back(i->under);
        }
        row.swap(next);
    }
    return mesh.solid("Trim section");
}

// A rolled cover, an independent pad, and a narrow separation on the same
// grid. The section direction follows the local wrap into the corner.
enum class Layer { Both, Cover, Pad };
template<class Map>
void padded(const Seat& seat,const std::string& label,const Map& fn,int nu,int nv,
            double width,double length,double radius=5.,ReturnCut cut={},Layer layer=Layer::Both){
    auto strip=[&](double u,double v,bool panel){
        auto p=fn(u,v);
        V in=normalize(p.under-p.show);
        double d=roll(std::min(u,1.-u)*width,radius)+roll(std::min(v,1.-v)*length,radius);
        auto q=p.show+in*d;
        if(panel)return Section{q,q+in*2.35};
        double across=std::min(u,1.-u);
        double hem=1.-ease(std::min(across,std::min(v,1.-v))/.095);
        double depth=dot(p.under-p.show,in);
        double relieve=ease((depth-32.)/6.)*.82*(sqr(2.*u-1.)+sqr(2.*v-1.));
        return Section{q+in*(3.36+1.85*hem),p.under-in*relieve};
    };
    if(layer!=Layer::Pad)
        seat.part(label,Fabric,sheet(nu,nv,[&](double u,double v){return strip(u,v,true);}));
    if(layer==Layer::Cover)return;
    seat.part(label+" core",Fabric,sheet(nu,nv,[&](double u,double v){
        auto q=cut.inset(u,v);
        auto pad=strip(q.x,q.y,false);
        if(!cut.nose&&cut.right)pad.show+=normalize(pad.under-pad.show)*(2.2*ease((u-.66)/.19));
        return pad;
    }),cut.nose||cut.right);
    if(cut.nose)seat.part(label+" apron",Fabric,cut.skirt(nu,nv,[&](double u,double v){
        return Section{strip(u,v,true).show,strip(u,v,false).under};
    },seat.record(label+" apron")));
}

template<class Map>
Loop path(int n,const Map& f){
    Loop p;
    for(int i=0;i<=n;i++)p.push_back(f(double(i)/n));
    return p;
}

void cushion(const Seat& seat){
    // The bolsters embrace the wider sliding pad, then draw in towards the
    // hip. Their rear cut, the carrier centreline and the belt slot stay put.
    auto half=[](double x){
        return ordinate(x,{{1730,178},{1858,178},{1893,169},{1980,149},{2060,127},{2133,104},{2157,104}});
    };
    auto crown=[](double x){
        return ordinate(x,{{1858,553},{1935,539},{1998,522},{2080,507},{2157,509}});
    };
    for(bool aft:{false,true}){
        double start=aft?1999.:1856.,end=aft?2178.:1997.;
        auto pad=[&](double u,double v){
            // Let the rear cut follow the lumbar cushion and its two wings.
            double w=2.*u-1.;
            double setback=aft ? (5.*w*w+11.7*std::pow(std::abs(w),14.)) : 0.;
            double x=mix(start,end-setback,v),y=w*(half(x)-1.1);
            double z=crown(x)+(aft?6.:3.)*w*w;
            double base=(aft?415.78:416.5)+24.*(1.-ease((x-1954.)/44.));
            return Section{{x,y,z},{x,y,base}};
        };
        padded(seat,aft?"Squab":"Cushion centre",pad,20,19,225.,end-start,5.6);
    }

    for(int s:{-1,1}){
        auto side=flank(s);
        // A broad leading arc, narrow insert waist and fuller rear bead.
        auto lobe=[&](double u,double v){
            double end=ordinate(u,{{0.,2156.},{.08,2148.},{.19,2140.},{.38,2135.5},
                                   {.57,2136.},{.73,2141.},{.86,2149.},{1.,2140.}});
            double x=mix(1746.+26.*u*u,end,v);
            // The speaker side is tucked over the switch escutcheon. The
            // tunnel side fills the recess beside the tray and releases
            // the receiver at the back. Keep the return above the skirt.
            double outside=s<0
                ? ordinate(x,{{1746,210},{1772,234},{1826,251},{1930,257},
                              {1995,256},{2050,249},{2095,225},{2125,205}})
                : ordinate(x,{{1746,206},{1772,216},{1826,222},{1930,223},
                              {2050,222},{2095,216},{2125,205}});
            double inside=half(x)+1.1;
            double y=mix(inside,outside,u);
            double edge=ordinate(x,{{1746,532},{1786,561},{1850,570},{1940,579},
                                    {2010,577},{2100,568},{2125,554}});
            double tuck=ordinate(x,{{1746,4},{1830,12},{1930,31},{2010,52},{2125,43}});
            double z=edge-tuck*sqr(clamp((.57-u)/.57))-23.*sqr(clamp((u-.62)/.38));
            z-=roll(x-1746.-26.*u*u,24.)+roll(end-x,16.);
            double base=416.6+8.*ease((y-175.)/12.)+45.*ease((y-187.)/26.);
            base+=roll(x-1746.-26.*u*u,13.);
            // Lift only the rear corner of the pad clear of the rising hinge cap.
            base=mix(base,480.,ease((x-2095.)/36.)*ease((y-176.)/21.));
            return Section{{x,s*y,z},{x,s*y,base}};
        };
        // The downturn on the cushion outboard of the paired needle runs
        // is cut separately. Both pieces keep their rounded sewn edges.
        for(bool welt:{false,true}){
            double a=welt?.659:0.,b=welt?1.:.642;
            padded(seat,side+(welt?"bolster return":"bolster"),[&](double u,double v){
                return lobe(mix(a,b,u),v);
            },welt?10:15,37,welt?30.:53.,350.,3.8,
                welt?ReturnCut{0.,.0046,.058}:ReturnCut{.032,.0046,0.});
        }
        for(int j:{0,1}){
            auto run=path(54,[&](double f){
                auto p=lobe(.46+j*.062,.06+.894*f);
                return p.show+V{0.,0.,1.02};
            });
            seat.seam(side+(j?"cushion fell":"cushion stitch"),run);
        }
    }
}


// All names beginning "Thigh " share the optional -X child travel.
// The hollow guides stay on the pressed tray. The narrow running blades
// remain engaged beneath the fixed insert throughout the trial stroke.
void extension(const Seat& seat){
    auto face=[](double u,double v){
        double y=2.*u-1.;
        double x=mix(1697.+12.*y*y,1854.,v);
        double edge=std::abs(y);
        double width=176.5-7.*(1.-ease(v*6.));
        double grip=(1.-ease((edge-.29)/.105))*(1.-ease((v-.37)/.13));
        double upper=556.+3.*sqr(y)-3.*v-roll(v*149.,34.)-roll((1.-edge)*174.,15.);
        double under=437.+roll(v*149.,12.)+roll((1.-edge)*174.,10.)+36.*grip;
        return Section{{x,y*width,upper},{x,y*width,under}};
    };
    padded(seat,"Thigh cushion",face,40,23,341.,148.,4.,{.005,.0116,.005});
    seat.part("Extension bed",Seal,roundedPlate(rect(1795.,-123.,1949.,123.,12.),435.1,436.5,.55,3));
    seat.part("Insert carrier",Sill,roundedPlate(rect(1859.,-114.,1952.,114.,10.),437.3,439.65,.92,3));
}

// Shoulder and lumbar sections share cut lines. The centre has a single
// low bolster below two distinct vertical cloth gores. The upper yoke
// wraps over the splits, with a narrow oblique insert on each side.
double backWidth(double z){
    return ordinate(z,{{436,190},{499,202},{530,210},{598,229},{699,233},{795,234},{852,232},
                       {920,220},{966,208},{1009,186},{1034,156},{1048,123}});
}
double panelWidth(double z){
    return ordinate(z,{{438,91},{555,99},{675,103},{755,108},{809,131},{856,122},
                       {898,109},{917,99},{945,75},{978,69}});
}
double belly(double z){
    return ordinate(z,{{438,88},{500,110},{556,132},{627,137},{673,134},
                       {736,124},{835,113},{938,106},{1015,106},{1048,79}});
}
double frontAt(double z,double u){
    const double centre=belly(z);
    const double edge=centre+6.;
    double turn=-centre+(centre-53.)*sqr(sqr(u*.5));
    double blend=ease((z-932.)/78.);
    if(u<=1.)return mix(-centre-6.*sqr(u),turn,blend);
    double lead=ordinate(z,{{438,119},{510,149},{574,177},{662,193},{755,187},{822,159},
                            {891,130},{941,123},{995,111},{1048,74}});
    return mix(-ordinate(u,{{1,edge},{1.19,mix(edge,lead,.73)},{1.46,lead},
                         {1.64,lead-5.},{1.8,mix(lead,50.,.24)},{1.92,mix(lead,50.,.69)},{2,53}}),turn,blend);
}
double upper(double u){
    return ordinate(u,{{0,938},{.43,937},{.81,933},{1,923},{1.25,906},{1.78,914},{2,922}});
}
double line(double u,int row){
    double t=clamp(u-1.);
    switch(row){
    case 0:return 438.;
    case 1:return 659.+7.*sqr(std::min(u,1.));
    case 2:return 801.+34.*t;
    case 3:return 841.+36.*t;
    case 4:return upper(u);
    default:return 1047.;
    }
}
double rimY(double z,double u){
    double c=panelWidth(z),w=backWidth(z);
    double t=u-1.;
    double y=u<1. ? c*u : c+(w-c)*(t+.37*sqr(t)*(1.-t));
    return mix(y,.5*w*u,ease((z-932.)/78.));
}
Section faceAt(double u,double z,int s){
    double y=rimY(z,u);
    return {atBack(frontAt(z,u),s*y,z),atBack(-36.,s*y,z)};
}
void back(const Seat& seat){
    auto insert=[&](double u,double v){
        double t=2.*u-1.;
        double z=mix(438.,line(std::abs(t),1)-.95,v);
        return faceAt(std::abs(t)*(1.-1.25/panelWidth(z)),z,t<0.?-1:1);
    };
    padded(seat,"Backrest",insert,26,23,183.,220.);
    for(int s:{-1,1}){
        auto n=flank(s);
        auto gore=[&](double u,double v){
            double z=mix(line(u,1)+.95,upper(u)-1.,v);
            double t=mix(.84/panelWidth(z),1.-1.25/panelWidth(z),u);
            return faceAt(t,z,s);
        };
        padded(seat,n+"backrest insert",gore,13,29,101.,270.);
        auto field=[&](double u,double v,int a,int b){
            double z=mix(line(u,a)+1.,line(u,b)-1.,v);
            return faceAt(u,z,s);
        };
        auto wing=[](double v){
            // The two needle lines climb up over the bolster, then turn
            // toward the outer shoulder before meeting the narrow band.
            return 1.369+.018*ease(v/.76)+.302*ease((v-.783)/.217);
        };
        padded(seat,n+"lumbar insert",[&](double u,double v){
            return field(mix(1.,wing(v)-.006,u),v,0,2);
        },17,46,58.,390.,2.6,{},Layer::Cover);
        auto outside=[&](double u,double v){
            return field(mix(wing(v)+.006,2.,u),v,0,2);
        };
        padded(seat,n+"lumbar wing",outside,25,46,80.,390.,2.65,{},Layer::Cover);
        // One uninterrupted bolster pad. Leave a channel below the two
        // rolled edges where the ventilated insert meets the outer skin.
        padded(seat,n+"lumbar wing",[&](double u,double v){
            auto p=field(1.+u,v,0,2);
            p.show.x+=1.35+3.75*ease((.167-std::abs(1.+u-wing(v)))/.1);
            return p;
        },35,48,115.,390.,4.8,{0.,0.,.033},Layer::Pad);
        auto band=[&](const std::string& label,double start,double end,int steps,double r){
            padded(seat,n+label,[&](double u,double v){
                return field(mix(start,end,u),v,2,3);
            },steps,10,(end-start)*143.,39.,r,{},Layer::Cover);
        };
        band("shoulder band",1.,1.69,20,1.9);
        band("shoulder facing",1.695,1.805,11,1.35);
        band("shoulder band end",1.81,2.,12,1.95);
        padded(seat,n+"shoulder band",[&](double u,double v){
            auto p=field(1.+u,v,2,3);
            p.show.x+=.65+2.8*ease((.217-std::abs(u-.75))/.087);
            return p;
        },30,12,104.,39.,3.3,{0.,0.,.036},Layer::Pad);
        for(int row:{0,1}){
            seat.seam(n+(row?"wing fell":"wing stitch"),path(108,[&](double t){
                double v=.027+.945*t;
                return field(wing(v)+.047+.049*row,v,0,2).show-V{1.27,0,0};
            }));
        }
    }
    // Return one continuous U around the split insert. The two shorter
    // legs share their last row with the upper strip. No buried join
    // above the diagonal bands.
    auto yoke=[&](bool cover){
        Net net;
        constexpr int width=21,rows=18,legs=11;
        auto sample=[&](int i,int j){
            int k=std::abs(i);
            double u=k<=width?station(k,width):1.+station(k-width,width);
            double t=upper(u)+1.2;
            double z=j<0?mix(t,line(u,3)+1.2,station(-j,legs)):
                mix(t,1047.,station(j,rows));
            auto p=faceAt(u,z,i<0?-1:1);
            double bottom=std::max(z-t,(u-1.)*82.);
            double d=roll(bottom,4.)+roll(z-line(u,3)-1.2,4.)+
                     roll(1047.-z,5.)+roll((2.-u)*80.,3.);
            p.show.x+=d;
            if(cover)p.under=p.show+V{2.35,0.,0.};
            else {
                p.show.x+=3.36+1.85*ease((u-1.88)/.12);
                double side=(i<0?-1.:1.)*4.6*ease((u-1.83)/.17);
                p.show.y-=side;p.under.y-=side;
                p.under.x-=.53*(sqr(u*.5)+sqr((z-934.)/118.));
            }
            return p;
        };
        auto inside=[](int i,int j){
            return i>=-2*width&&i<2*width&&j<rows&&
                   (j>=0 || ((i< -width || i>=width)&&j>=-legs));
        };
        for(int j=-legs;j<rows;++j)for(int i=-2*width;i<2*width;++i){
            if(!inside(i,j))continue;
            auto a=sample(i,j),b=sample(i+1,j),c=sample(i+1,j+1),d=sample(i,j+1);
            net.quad(a.show,b.show,c.show,d.show);
            net.quad(a.under,d.under,c.under,b.under);
            auto close=[&](Section x,Section y){net.quad(x.show,x.under,y.under,y.show);};
            if(!inside(i-1,j))close(d,a);
            if(!inside(i+1,j))close(b,c);
            if(!inside(i,j-1))close(a,b);
            if(!inside(i,j+1))close(c,d);
        }
        seat.part(cover?"Shoulder yoke":"Shoulder yoke pad",Fabric,net.solid("Neck"));
    };
    yoke(true);
    yoke(false);
    // A folded band carries both needle runs. It crosses the shoulder
    // insert unbroken, following the changing width over the crown.
    auto binding=[&](double v,double row){
        double t=std::abs(v);
        double u=ordinate(t,{{0.,0.},{.27,.85},{.465,1.35},{.665,1.608},{.85,1.710},{1.,1.71}});
        u+=row*.079*ease(t/.69);
        double z=ordinate(t,{{0.,1035.6},{.27,1035.1},{.465,1026.5},{.665,989.},{.85,912.},{1.,827.8}});
        z+=row*mix(6.2,2.69,ease((t-.7)/.3));
        return faceAt(u,z,v<0.?-1:1).show;
    };
    auto edging=sheet(14,268,[&](double u,double v){
        V top=binding(2.*v-1.,mix(-.282,1.282,u));
        double edge=roll(std::min(u,1.-u)*10.,.65);
        return Section{top-V{1.97-edge,0.,0.},top-V{.72-.22*edge,0.,0.}};
    });
    seat.part("Shoulder binding",Fabric,edging);
    for(int row:{0,1}){
        Loop course;
        for(int j=-132;j<=132;++j){
            double v=.992*j/132.;
            course.push_back(binding(v,row)-V{3.27,0.,0.});
        }
        seat.seam(row?"Yoke fell":"Yoke stitch",course,.48);
    }
}

double shellWidth(double z){
    return ordinate(z,{{434,146},{460,159},{503,163},{774,165},{854,162},{898,144},
                       {923,126},{940,108},{998,87},{1048,62}});
}
double shellD(double z,double v){
    return -.36-5.*sqr(v)-8.*sqr(sqr(v))+roll(std::min(z-433.,936.-z),7.)*-.54;
}
void rear(const Seat& seat){
    // Recessed one-piece rear pan; a thin swept wall under the pocket,
    // with independent bolsters that return around its side edges.
    seat.part("Seatback shell",Sill,sheet(32,49,[](double u,double v){
        double t=2.*u-1.,z=mix(433.5,935.,v),y=t*shellWidth(z);
        double d=shellD(z,t);
        return Section{atBack(d,y,z),atBack(d-3.45,y,z)};
    }));
    for(int s:{-1,1}){
        auto n=flank(s);
        auto rollSide=[&](double u,double v){
            double z=mix(438.,1046.,v),inner=shellWidth(z)+2.65;
            double width=backWidth(z)-inner;
            double y=inner+width*(u+.29*u*(1.-u));
            double d=-12.+7.*std::sin(pi*u)-10.*std::pow(u,3);
            double end=mix(-32.,-34.25,u);
            return Section{atBack(d,s*y,z),atBack(end,s*y,z)};
        };
        padded(seat,n+"seatback wrap",rollSide,15,62,44.,600.,2.4,{0.,0.,.052});
        // Narrow welt around the side of the back. The exposed strip
        // is independent of the core and leaves both end seams free.
        auto facing=[&](double u,double v){
            double z=mix(447.,1046.35,v);
            // Follow the rolled corners at each end of the shoulder
            // band. The front skins share this return but remain separate.
            auto tuck=[&](double h){return 1.-ease(std::abs(z-h)/13.);};
            double crown=ease((z-1041.)/5.25);
            double leading=-47.45+2.95*tuck(834.)+4.6*tuck(878.)
                              +1.05*ease((z-880.)/24.)+5.3*crown;
            double d=mix(leading,-27.8-2.0*crown,u);
            double y=backWidth(z)-.14-.76*sqr(2.*u-1.);
            return Section{atBack(d,s*y,z),atBack(d,s*(y-1.52),z)};
        };
        seat.part(n+"back side facing",Fabric,sheet(7,101,facing,seat.record(n+"back side facing")));
        auto turn=[&](double u,double v){
            double y=mix(64.,119.,u),d=mix(-39.,-8.-6.*u,v);
            auto p=atBack(d,s*y,1048.91+.32*(1.-sqr(2.*v-1.)));
            return Section{p,p-V{0.,0.,1.42}};
        };
        seat.part(n+"neck return",Fabric,sheet(10,8,turn,seat.record(n+"neck return")));
        // Half yokes meet on the centreline seam above the pan.
        auto cap=[&](double u,double v){
            double z=mix(936.9,1046.,v);
            double y=mix(.73,shellWidth(z)-.25,u);
            double d=mix(-1.,-10.,sqr(sqr(u)))-roll(1046.-z,2.5);
            return Section{atBack(d,s*y,z),atBack(-3.3+d,s*y,z)};
        };
        seat.part(n+"rear crown",Fabric,sheet(17,22,cap));
        seat.seam(n+"crown stitch",path(22,[&](double u){
            return cap(1.9/shellWidth(mix(936.9,1046.,u)),.045+.83*u).show+V{1.08,0,0};
        }),.53);
    }
}

void pocket(const Seat& seat){
    // The moulding returns around three sides only. The trellis has open
    // diamond cells all the way through, against the recessed back panel.
    Poly rim=roundCorners({{-138.,717.},{-134.,502.},{-125.,487.},{-110.,481.},
                       {110.,481.},{125.,487.},{134.,502.},{138.,717.},
                       {125.,717.},{120.,508.},{114.,499.},{-114.,499.},
                       {-120.,508.},{-125.,717.}},4.,4);
    auto inFrame=[](const Solid& p){return rake(p.Transform({{0.,1.,0.},{0.,0.,1.},{1.,0.,0.},{0.,0.,0.}}));};
    auto bowed=[](V& p){p.z-=.00009*p.x*p.x;};
    seat.part("Pocket surround",Seal,inFrame(roundedPlate(rim,1.4,12.,2.1).Warp(bowed)));
    auto sag=[](double y){return 690.+8.*sqr(y/124.);};
    Poly field{{-114.,501.5},{114.,501.5},{123.,696.}};
    for(int i=1;i<=22;++i){double t=123.-246.*i/22.;field.push_back({t,sag(t)-3.9});}
    field[2].y=sag(123.)-3.9;
    auto holes=std::vector<Solid>{};
    for(int j=0;j<23;++j){
        double z=494.+j*9.;
        for(int i=-9;i<=9;++i){
            double y=16.*i+8.*(j%2);
            holes.push_back(prism({{y-6.55,z},{y,z-7.5},{y+6.55,z},{y,z+7.5}},3.,12.));
        }
    }
    auto cord=prism(field,7.9,1.36)-unite(holes);
    seat.part("Pocket trellis",Tyre,inFrame(cord.Warp(bowed)));
    auto cordPath=path(34,[&](double t){
        double y=246.*t-123.;
        return atBack(8.6-.00009*y*y,y,sag(y)+1.75);
    });
    seat.part("Pocket binding",Seal,tube(cordPath,3.28,12));
    auto tab=ovalBox({8.6,0.,691.8},{10.,22.,9.3},2.5)-box({8.6,0.,691.8},{7.5,25.,7.5});
    seat.part("Pocket tab",Sill,rake(tab));
}


// Keep a simple, retrievable set of metal profiles in vehicle space. The
// axes mate with the *model* sockets, not surveyed pivots or specifications.
} // namespace
std::vector<tracks::Member> trimFittings(){
    using profile::axis;
    std::vector<tracks::Member> set;
    auto fit=[&](const std::string& name,Mat mat)->tracks::Member&{
        manifold::mat3x4 transform{{1.,0.,0.},{0.,1.,0.},{0.,0.,1.},{0.,mid,0.}};
        return set.emplace_back(tracks::Member{name,mat,transform,{},{},{}});
    };
    fit("Thigh pull",Seal).y.extrude(roundCorners({{1700,453},{1702,448},{1714,448},{1716,453},
                    {1735,455},{1735,465},{1704,465}},3.,5),-38.,38.);
    fit("Thigh catch",Sill).y.extrude(roundCorners({{1736.,451.},{1740.,450.},
                    {1740.,437.},{1757.,437.},{1757.,468.},{1736.,468.}},2.),-23.,23.);
    // Z-profile coordinates are X, -Y. Leave the scoop behind the pull.
    auto& tray=fit("Thigh carrier",Sill).z;
    tray.extrude(rect(1717.,-131.,1790.,131.,12.),432.8,435.9);
    tray.cut.push_back({profile::Feature::Extrusion,rect(1684.,-59.,1737.,59.,6.),{},431.,440.});
    for(int s:{-1,1}){
        auto n=flank(s);
        auto side=[&](double y){return s*y;};
        auto plate=[&](const std::string& label,Poly outline,double a,double b,Mat material=Graphite)->profile::Recipe&{
            auto& p=fit(n+label,material).y;
            p.extrude(outline,std::min(side(a),side(b)),std::max(side(a),side(b)));
            return p;
        };
        auto& cheek=plate("recliner cheek",roundCorners({{2244.,437.},{2246.,418.},
                {2254.,403.},{2264.,397.},{2282.,397.},{2292.,409.},{2288.,420.},
                {2269.,436.5}},5.,5),166.,176.1);
        cheek.bore(axis(7.75,side(182.),side(158.)),{hinge,level},48);
        double l=std::min(side(166.),side(176.)),r=l+10.;
        cheek.bore(axis(4.,l-1.,r+1.),{2256.,424.},36);
        auto& boss=plate("recliner flange",ellipse({hinge,level},{12.,12.},48),161.8,165.3);
        boss.bore(axis(7.8,side(155.),side(174.)),{hinge,level},48);
        auto& peg=fit(n+"recliner peg",Brake).y;
        Poly turning{{0.,side(158.)},{9.2,side(158.)},{10.1,side(158.9)},{10.1,side(161.)},
                     {7.,side(161.)},{7.,side(187.6)},{6.2,side(188.5)},{0.,side(188.5)}};
        peg.add.push_back({profile::Feature::Turning,turning,{hinge,level},0.,0.,48});
        // The pressed guide remains fixed on the tray. The upstand moves
        // with the runner. This shares an exact section with the STEP set.
        auto& way=fit(n+"extension guide",Graphite).x;
        double c=-49.*s;
        way.extrude({{c-14.,414.},{c+14.,414.},{c+14.,434.},{c+10.,434.},
                     {c+10.,416.8},{c-10.,416.8},{c-10.,434.},{c-14.,434.}},1792.5,1967.5);
        auto& blade=fit(s>0?"Thigh outer blade":"Thigh inner blade",Brake).y;
        blade.extrude({{1738.,418.2},{1956.,418.2},{1956.,431.2},{1781.,431.2},
                       {1781.,432.275},{1763.,432.275},{1763.,431.2},{1738.,431.2}},
                       -c-8.5,-c+8.5);
        plate("frame foot",roundCorners({{2243.,433.},{2247.,429.},{2260.,428.},
                         {2256.,437.3},{2244.,437.3}},2.),117.,165.1,Brake);
    }
    return set;
}

namespace {
// Each post, guide and stepped blind socket shares one raked axis.
// The radii describe horizontal sections of the model.
constexpr double postX=-24.5,postOffset=51.;
Solid post(int side,double radius,double bottom,double top){
    return prism(ellipse({postX,side*postOffset},{radius,radius},44),bottom,top-bottom);
}
void frame(const Seat& seat){
    // Open pressed channels, a low stretcher and a pierced upper receiver.
    // Omit unseen adjustment hardware and internal restraint mechanisms.
    for(int s:{-1,1}){
        auto strip=roundCorners({{-34.5,-15.},{-19.,-15.},{-19.,15.},{-34.5,15.},
                           {-34.5,12.5},{-21.4,12.5},{-21.4,-12.5},{-34.5,-12.5}},.8,3);
        Bands railSections;
        for(auto p:openSpline(Poly{{133.,438.},{141.,493.},{146.,552.},{146.,764.},
                       {141.,851.},{110.,890.},{80.,927.},{80.,963.}},5)){
            auto& section=railSections.emplace_back();
            for(P yz:strip)section.push_back(atBack(yz.x,s*(p.x+yz.y),p.y));
        }
        seat.part(flank(s)+"frame spine",Graphite,loftRings(railSections));
    }
    for(bool high:{true,false}){
        double z=high?774.:473., y=high?128.:121.;
        auto tube=cylinderY(7.8,-y,y,-26.,z,32)-cylinderY(5.9,-y-2,y+2,-26.,z,32);
        seat.part(high?"Back crossbar":"Back stretcher",Graphite,rake(tube));
    }
    // Neck plate, pressed apertures above and below the gap. Stays
    // continue through individual collars instead of ending in mid-air.
    auto neck=[](double z){
        auto plate=box({postX,0.,z},{18.5,128.,3.});
        for(int s:{-1,1})plate-=post(s,8.3,z-4.,z+4.);
        return rake(plate);
    };
    seat.part("Restraint lower bridge",Graphite,neck(935.));
    seat.part("Restraint upper bridge",Graphite,neck(960.));
    auto neckRoll=roundedPlate(rect(-34.8,-62.,-15.2,62.,4.),1040.,1046.5,2.,4);
    for(int s:{-1,1}){
        auto ferrule=(post(s,7.75,929.,1048.9)+post(s,11.9,1048.45,1054.))-post(s,5.88,928.,1055.);
        seat.part(flank(s)+"restraint collar",Seal,rake(ferrule));
        seat.part(flank(s)+"head restraint stay",Chrome,rake(post(s,5.27,931.,1086.)));
        neckRoll-=post(s,8.4,1037.,1049.);
    }
    seat.part("Crown bridge",Fabric,rake(neckRoll));
}

constexpr double weltBase=1059.,weltRise=headTop-weltBase-16.,weltShape=.56,weltHalf=.403;
double headWidth(double z){
    return ordinate(z,{{1050,72},{1053,88},{1063,105},{1087,108},
                       {1160,105},{1240,94},{headTop-22.,84},
                       {headTop-6.,73},{headTop-2.,63},{headTop,48}});
}

void restraint(const Seat& seat){
    // Keep the hooked foot over the original collars. Carry more of
    // the pad width up the face and ease the upper brow rearward to
    // clear the swinging visor at the forward limit of the runners.
    // Ease the whole upper section aft, including the narrow
    // side returns of the former crown. Keep its wall depth.
    auto setback=[](double z){return 10.*ease(std::clamp((z-1190.)/40.,0.,1.));};
    auto block=[&](double x,double z){
        double w=headWidth(z);
        double parting=setback(z)+ordinate(z,{{1050,2374},{1062,2375},{1084,2366},
                                {1111,2357},{1144,2352},{1205,2358},
                                {1230,2362},{headTop-22.,2363},{headTop,2368}});
        double brow=setback(z)+ordinate(z,{{1050,2365},{1060,2354},{1087,2341},{1124,2332},
                               {1161,2331},{1202,2336},{1228,2344},
                               {headTop-18.,2346},{headTop,2352}});
        double t=2.*x-1.,y=w*t;
        double inset=std::sqrt(std::max(0.,1.-std::pow(std::abs(t),5.)));
        return Section{{parting-(parting-brow)*inset-1.,y,z},{parting-.4,y,z}};
    };
    auto half=[&](double u,double v,bool aft){
        double z=mix(1050.5,headTop,v);
        auto p=block(u,z);
        if(!aft)return p;
        auto mid=p.under;
        mid.x+=.72;
        double tail=setback(z)+ordinate(z,{{1050,2426},{1058,2438},{1073,2440},
                              {1091,2435},{1137,2406},{1180,2399},
                              {1240,2398},{headTop-18.,2394},{headTop,2381}});
        double full=std::sqrt(std::max(0.,1.-std::pow(std::abs(2.*u-1.),4.)));
        return Section{{mid.x+.73+(tail-mid.x)*full,mid.y,z},mid};
    };
    // Match the section spacing through the longer top return.
    constexpr int rows=58;
    seat.part("Head restraint",Fabric,sheet(42,rows,[&](double u,double v){return half(u,v,false);}));
    auto rear=sheet(42,rows,[&](double u,double v){return half(u,v,true);});
    // Separate shallow collar reliefs and smaller blind post seats.
    for(int s:{-1,1}){
        rear-=rake(post(s,12.76,1047.,1055.1));
        rear-=rake(post(s,6.25,1047.,1087.3));
    }
    seat.part("Head restraint back",Fabric,rear);
    for(int row:{0,1}){
        // Continuous welt courses turn over the upper corners.
        auto run=path(120,[&](double f){
            double angle=pi*ease(f);
            auto power=[](double v){return std::copysign(std::pow(std::abs(v),weltShape),v);};
            double t=power(std::cos(angle))*(weltHalf+.030*row);
            double z=weltBase+(weltRise+4.*row)*power(std::sin(angle));
            auto p=block(.5+t,z).show;
            return p-V{1.52,0.,0.};
        });
        seat.seam(row?"Head restraint fell":"Head restraint stitch",run,.65);
    }
}

void shields(const Seat& seat){
    // Hollow switch carrier and a shorter tunnel shield. The returns are
    // left open toward the rails. Keep the rear cover inboard of the fixed
    // belt end through the whole travel.
    auto plate=[](Poly p,double y,double h,double r){
        return roundedPlate(p,y,h,r,4).Transform({{1.,0.,0.},{0.,0.,1.},{0.,1.,0.},{0.,0.,0.}});
    };
    const auto contour=roundCorners({{1804.,416.},{1813.,408.},{1850.,402.},
        {2067.,400.},{2129.,402.},{2121.,434.},{2095.,474.},{2054.,477.},
        {1872.,482.},{1840.,477.},{1817.,456.}},12.,6);
    // Two distinct openings, with the L-shaped recess following both
    // rockers and the lumbar mushroom projecting from its own circular land.
    auto recess=roundCorners({{1938.,430.},{1944.,414.},{2015.,413.},
        {2035.,421.},{2061.,458.},{2056.,466.},{2031.,466.},{2009.,440.},{1946.,440.}},6.,5);
    auto shield=plate(contour,224.7,231.,2.65);
    shield=shield.Warp([](V& p){p.y-=5.6*clamp((418.-p.z)/14.);});
    auto edge=stroke(recess,1.36,true);
    Poly opening(edge.rbegin(),edge.rbegin()+recess.size());
    shield-=sectionPrism(opening,216.,233.);
    shield-=cylinderY(19.45,221.,233.,1900.,430.,52);
    seat.part("Seat adjustment panel",Sill,shield);
    auto bezel=sectionPrism(recess,220.5,221.99);
    bezel-=sectionPrism(rect(1944.,417.,2008.,437.,5.),218.,225.);
    bezel-=sectionPrism(roundCorners({{2011.,431.},{2026.,426.},
             {2053.,459.},{2034.,462.}},2.1),218.,225.);
    seat.part("Power switch bezel",Seal,bezel);
    seat.part("Switch backing",Tyre,sectionPrism(roundCorners({{1874.,423.},{1880.,410.},
        {2016.,410.},{2067.,454.},{2062.,462.},{1884.,455.}},4.,4),216.4,219.55));
    auto knob=revolved({{0.,220.25},{17.65,220.25},{17.9,229.},{17.6,234.},
          {16.7,235.},{14.,235.4},{13.,235.25},{12.6,234.2},
          {11.8,234.},{0.,234.}},60);
    // Four small finger lands, part of a single circular button.
    for(double a:{0.,90.,180.,270.})
        knob+=plate(roundCorners({{-4.4,9.9},{0.,9.25},{4.4,9.9},{4.2,11.},
                     {0.,10.5},{-4.2,11.}},.41,3),233.,234.85,.24).Rotate(0.,a,0.);
    seat.part("Lumbar control",Graphite,knob.Translate({1900.,0.,430.}));
    seat.part("Cushion switch",Graphite,plate(roundCorners({{1946.,434.},{1949.,419.},
               {2000.,418.7},{2006.,435.5}},4.3,5),220.3,234.7,1.1));
    seat.part("Backrest switch",Graphite,plate(roundCorners({{2014.,432.},{2025.,428.},
               {2050.,457.},{2035.,460.}},3.0,4),220.3,234.7,.9));
    // This recess is open at its aft end. The web is parked on the
    // pillar in the existing fixed assembly, not threaded into a moving
    // restraint, and clears the top lip at the aft trial position.
    auto cap=[](double u,double v){
        double x=mix(2132.-8.*clamp(v/.445)-26.*clamp((v-.445)/.555),2297.+4.*v,u);
        double y=ordinate(x,{{2096,231},{2144,230},{2184,221},{2223,209.3},{2301,208.}});
        double z=mix(403.+29.*ease((x-2155.)/99.),475.+32.*ease((x-2184.)/104.),v);
        auto inset=roll(v*66.,4.)+roll((1.-v)*66.,3.2);
        y-=4.*(1.-ease((z-403.)/22.));
        return Section{{x,y-inset*.6,z},{x,y-4.1,z}};
    };
    seat.part("Belt side cover",Sill,sheet(35,18,cap));
    seat.part("Belt trough",Seal,sheet(23,6,[&](double u,double v){
        auto p=cap(.01+.51*u,1.).under;
        p.y-=.65+v*10.4;
        p.z-=2.9+2.1*v+1.8*std::sin(pi*u)+1.1*std::sin(pi*v);
        return Section{p,p-V{0.,0.,2.6}};
    }));
    auto opposite=roundCorners({{1771.,421.},{1774.,405.},{1796.,391.},
              {1850.,385.},{2074.,385.},{2121.,403.},{2120.,455.},{2108.,469.},
              {1950.,465.},{1830.,466.},{1790.,447.}},8.,5);
    seat.part("Tunnel skirt",Seal,sectionPrism(opposite,-228.,-224.5));

    for(int s:{-1,1}){
        auto n=flank(s);
        // Rising sill lip follows the foam recess. A U return leaves
        // the underside exposed around the carriage.
        auto close=box({1940.,s*(s>0?217.1:221.8),402.},{177.,3.,2.55});
        seat.part(n+"skirt hem",Seal,close);
        auto flange=sectionPrism(roundCorners({{1818.,444.},{1827.,448.},
                        {1840.,467.},{2094.,467.},{2094.,469.},{1840.,469.}},1.),217.6,223.6);
        seat.part(n+"skirt return",Seal,s>0?flange:mirror(flange));
        auto recessSide=sectionPrism(roundCorners({{2127.,424.},{2146.,413.},{2176.,410.},
            {2194.,415.},{2210.,423.},{2250.,425.},{2298.,432.},{2303.,440.},
            {2297.,454.},{2195.,456.},{2144.,475.}},4.,4),s<0?204.:200.,s<0?208.:203.);
        if(s<0)recessSide-=sectionPrism(rect(2179.,416.,2209.,433.,2.),198.,210.);
        recessSide+=box({2249.,s<0?201.95:201.15,431.},{28.,s<0?6.3:4.6,6.});
        seat.part(n+"recliner shroud",Seal,s>0?recessSide:mirror(recessSide));
        auto foot=sectionPrism(roundCorners({{2214.,400.},{2238.,393.},{2273.,392.},
            {2309.,398.},{2323.,416.},{2320.,436.},{2292.,445.},
            {2246.,438.},{2227.,432.}},5.,5),194.,198.25);
        foot-=sectionPrism(roundCorners({{2227.,405.},{2284.,402.},{2312.,414.},
                                    {2310.,423.},{2271.,429.},{2233.,420.}},4.),195.65,202.);
        seat.part(n+"recliner cap",Sill,s>0?foot:mirror(foot));
        // Use the existing lift-rail opening in the study, without
        // implying a photographed fastener or an actual rail dimension.
        auto anch=cylinderY(6.9,193.6,214.25,2120.,404.,36);
        anch+=sectionPrism(roundCorners({{2110.,397.},{2137.,397.},{2140.,407.},
                       {2130.,414.},{2108.,414.}},2.4),212.,215.);
        anch-=cylinderY(3.5,191.,220.,2120.,404.,36);
        seat.part(n+"skirt carrier",Seal,s>0?anch:mirror(anch));
        auto stud=revolved({{0.,186.5},{2.65,186.5},{2.65,215.58},
                   {4.85,215.58},{4.85,217.7},{4.1,218.45},{0.,218.45}},36)
                   .Translate({2120.,0.,404.});
        seat.part(n+"skirt peg",Brake,s>0?stud:mirror(stud));
    }
}

void receiver(const Seat& seat){
    // Receiver on the inner side of each seat. The parked plate and gold
    // web on the B post stay in the static trim. No restraint internals.
    auto mast=sectionPrism(roundCorners({{2189.,405.},{2211.,403.},{2213.,420.},
                                  {2204.,433.},{2186.,430.}},3.),-201.,-194.);
    auto shoulder=box({2195.,-216.,425.},{20.,39.,9.});
    mast+=shoulder;
    mast+=sectionPrism(roundCorners({{2168.,473.},{2184.,418.},{2207.,420.},
                       {2192.,475.}},3.),-241.,-231.);
    seat.part("Receiver arm",Graphite,mast);
    auto present=[&](Solid p){
        return p.Rotate(0.,-11.,0.).Translate({2179.,-237.,476.});
    };
    auto outer=ovalBox({0.,0.,48.},{53.,30.,96.},8.);
    auto well=ovalBox({0.,0.,47.},{45.,23.,87.},6.)+box({0.,0.,93.},{41.,20.,17.});
    seat.part("Buckle",Seal,present(outer-well));
    auto inner=roundedPlate(rect(-19.6,-9.2,19.6,9.2,3.3),77.,96.8,1.2);
    inner-=prism(rect(-19.,-8.4,18.9,1.6,1.),74.,26.);
    inner-=prism(rect(-15.,3.1,15.,7.6,1.5),81.,25.);
    seat.part("Buckle throat",Sill,present(inner));
    seat.part("Release",DarkRed,present(roundedPlate(rect(-18.2,-7.9,18.,1.,1.8),
                                                   86.,100.2,1.,3)));
}
} // namespace
double perforationLimit(bool headrest,double z){
    // Invert the inner welt curve in the same transverse plane used by
    // the front trim. Leave a strip of smooth hide inside the piping.
    if(headrest){
        if(z<weltBase||z>weltBase+weltRise-3.)return 0.;
        double v=std::pow((z-weltBase)/weltRise,2./weltShape);
        return 2.*weltHalf*headWidth(z)*std::pow(1.-v,weltShape/2.)-2.6;
    }
    if(z<846.||z>1033.)return 0.;
    double u=ordinate(z,{{846.,1.68},{910.,1.68},{989.,1.598},{1027.,1.35},{1035.5,.85},{1036.,0.}});
    return rimY(z,u)-3.4;
}

CoverSet frontReturns(){
    Model scratch;
    CoverSet set;
    Seat seat{scratch,&set};
    cushion(seat);
    extension(seat);
    rear(seat);
    for(auto& piece:set)for(auto& ring:piece.rows)for(auto& p:ring)p.y+=mid;
    return set;
}
void trim(Model& m){
    Seat seat{m};
    cushion(seat);
    extension(seat);
    back(seat);
    rear(seat);
    pocket(seat);
    frame(seat);
    restraint(seat);
    shields(seat);
    receiver(seat);
    for(const auto& f:trimFittings())
        m.both("Front seats",f.label,f.finish,profile::fromAxes(f.x,f.y,f.z,f.label)
                                           .Transform(f.frame),Print::Skip,basis);
}
} // namespace p2::seat
