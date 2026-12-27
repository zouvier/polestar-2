#include "p2/seat.hpp"
#include "p2/floor.hpp"
#include "seat_returns.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2::seat {
namespace {
// Trial trim around the installed axis and pan. The seat cuts, hardware
// and restraint locations are visual hypotheses, not load-bearing data.
constexpr auto basis="MY24 cabin and dismantled seat studies. Inferred layers and pivots. No restraint or fixing data";
void item(Model& m,const std::string& group,const std::string& name,Mat mat,Solid s,int shade=255){
    // Consistent last bits across long, nominally coplanar returns.
    m.add(group,name,mat,s.Warp([](V& p){
        for(int i=0;i<3;++i)p[i]=std::round(p[i]*0x1p30)*0x1p-30;
    }),Print::Skip,basis);
    if(shade!=255)m.parts.back().tone=[shade](V,V)->uint8_t{return shade;};
}
void put(Model& m,const std::string& group,const std::string& name,Mat mat,const Solid& s,int shade=255){
    item(m,group,name,mat,s.Rotate(0.,rake,0.).Translate(axis),shade);
}
std::string endFor(int s){return s<0?" L":" R";}
void pair(Model& m,const std::string& name,Mat mat,const Solid& s,int shade=255){
    for(int i:{1,-1})item(m,"Rear seats",name+endFor(i),mat,i>0?s:mirror(s),shade);
}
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
Solid sheet(int nx,int ny,const Map& fn){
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
        row.swap(next);
    }
    return mesh.solid("Trim section");
}

template<class F> Loop course(int count,F f){
    Loop a;
    for(int i=0;i<=count;i++)a.push_back(f(double(i)/count));
    return a;
}
// Separate textile and foam. Keep the same nodes at the turn-under so
// that the seams follow the local dip, including around the rolled nose.
template<class Out,class F>
void trim(const Out& add,const std::string& label,const F& point,int nu,int nv,
          double width,double length,int shade=255,double edge=4.2,ReturnCut cut={},CoverSet* collect=nullptr){
    auto layer=[&](double u,double v,bool liner){
        auto [p,q]=point(u,v);
        V travel=normalize(q-p);
        double rim=roll(width*std::min(u,1.-u),edge)+roll(length*std::min(v,1.-v),edge);
        V top=p+travel*rim;
        q-=travel*(.34*sqr(2.*u-1.)+.24*sqr(2.*v-1.));
        double inset=2.93+(cut.nose?.95:0.)+std::min(2.05*ease(rim/2.6),.44*std::max(0.,dot(q-top,travel)-4.1));
        return liner?Section{top+travel*inset,q}:Section{top,top+travel*2.35};
    };
    for(bool liner:{false,true}){
        auto shape=sheet(nu,nv,[&](double u,double v){
            auto q=liner?cut.inset(u,v):P{u,v};
            return layer(q.x,q.y,liner);
        });
        add(label+(liner?" underpad":""),Fabric,shape,liner?145:shade);
    }
    if(cut.nose){
        Bands* rows=nullptr;
        if(collect)rows=&collect->emplace_back(CoverRun{label+" apron",label!="Middle cushion",{}}).rows;
        add(label+" apron",Fabric,cut.skirt(nu,nv,[&](double u,double v){
            return Section{layer(u,v,false).show,layer(u,v,true).under};
        },rows),shade);
    }
}
Solid vertical(double d,double y,double z0,double z1,double r){
    return Solid::Cylinder(z1-z0,r,r,{40}).Translate({d,y,z0});
}
// The physical nose turns under ahead of the high carpet. Two seams in
// each outboard seat divide the full-width crown from the tapered flanks.
// u spans the four panels on the right half, v increases towards the roll.
double traverse(double u,double v){
    const double mid=154.-21.*ease((v-.30)/.56);
    const double inner=210.-10.*ease((v-.24)/.63);
    const double outer=512.-33.*ease(v);
    const double end=ordinate(v,{{0.,552},{.08,563},{.17,578},{.36,592},{.58,595},{.81,587},{1.,566}});
    if(u<=1.)return mid*u;
    if(u<=2.)return mix(mid,inner,u-1.);
    if(u<=3.)return mix(inner,outer,u-2.);
    return mix(outer,end,u-3.);
}
Section cushion(double u,double v){
    const double k=std::abs(u);
    const double w=traverse(k,v);
    const double x0=ordinate(k,{{0.,2590},{1.,2590},{1.57,2580},{2.,2571},{2.51,2566},
                                {3.,2579},{3.33,2585},{3.79,2599},{4.,2607}});
    // Round the thigh roll into its existing pan landing. Keep the
    // flanking seams, the foundation and the rear insert fixed.
    const double thigh=ease((k-2.04)/.33)*(1.-ease((k-2.51)/.29));
    const double tuck=thigh*(1.-ease((v-.015)/.055));
    const double x=mix(x0,2945.,v)+3.5*tuck;
    const double amplitude=ordinate(k,{{0,2},{1,1.1},{1.38,6},{1.63,9},{2.,4},
              {2.48,-1},{3.,5},{3.41,15},{3.75,18},{3.91,13},{4.,1}});
    const double swell=ease(v/.22)*(.99-.71*ease((v-.63)/.37));
    const double z=ordinate(v,{{0,567},{.023,581},{.075,601},{.21,612},{.345,613},
                   {.48,609},{.58,603},{.73,593},{.88,575},{1.,566}})+amplitude*swell
                   -roll((4.-k)*67.,13.-8.2*ease((v-.76)/.24))-roll(v*310.,7.);
    const double floor=ordinate(x,{{2520.,506},{2605.,500},{2620.,512},{2633.,531},
                                 {2648.,545},{2663.,545.6},{2945.,545.6}});
    // Retain the base over the pack shoulders. Fair the pad crown
    // down to clear the stowed head restraints and centre webbing.
    double rollOff=ordinate(v,{{0.,18.},{.19,18.},{.37,14.},{.55,11.},{.76,5.},{1.,0.}});
    double relief=rollOff*(1.-.39*ease((k-1.7)/.6)*ease(v/.23));
    double base=floor+roll(v*330.,15.)+roll((4.-k)*67.,3.);
    V p{x,u<0?-w:w,z-relief*ease((z-base-9.)/27.)};
    // Ease the high shoulder over the rolled edge, leaving the
    // turn-under deep enough for the separate foam and return.
    const double rollWidth=ease((k-2.04)/.23)*(1.-ease((k-2.68)/.28));
    p.z-=8.*rollWidth*ease((v-.01)/.048)*(1.-ease((v-.058)/.18));
    return {p,{p.x,p.y,base+.65*tuck}};
}
void cushionPads(Model& m,CoverSet* collect=nullptr){
    auto add=[&](const std::string& label,Mat mat,const Solid& shape,int shade){
        pair(m,label,mat,shape,shade);
    };
    auto centre=[&](const std::string& label,Mat mat,const Solid& shape,int shade){
        item(m,"Rear seats",label,mat,shape,shade);
    };
    trim(centre,"Middle cushion",[](double u,double v){return cushion(.995*(2.*u-1.),v);},
         24,40,288.,355.,235,4.2,{0.,.005,0.},collect);
    auto track=[](double u,int seam){
        switch(seam){
        case 0:return 0.;
        case 1:return .32+.019*(u-.5);
        case 2:return .60+.014*(u-.5);
        default:return 1.;
        }
    };
    for(int seam=0;seam<3;++seam){
        auto panel=[&](double u,double v){
            return cushion(2.002+u*.996,mix(track(u,seam)+(seam?.0018:0.),
                                          track(u,seam+1)-(seam<2?.0018:0.),v));
        };
        trim(add,seam==0?"Bench nose":seam==1?"Bench pad":"Bench seat insert",panel,26,19,290.,113.,255,4.2,{0.,seam?0.:.015,0.},collect);
    }
    for(int outer:{0,1}){
        double base=outer?3.:1.;
        std::string label=outer?"Bench outer":"Bench inner";
        auto boundary=[&](double v){
            double reach=outer?.455:.525;
            double tuck=1.-ease((v-.105)/.32);
            return outer?3.+reach-.266*tuck:2.-reach+.29*tuck;
        };
        auto bolster=[&](double u,double v){
            double split=boundary(v);
            return cushion(outer?mix(3.011,split-.009,u):mix(split+.012,1.987,u),v);
        };
        trim(add,label+" bolster",bolster,15,47,22.,340.,225,3.1,{0.,.0049,0.},collect);
        trim(add,label+" wrap",[&](double u,double v){
            double split=boundary(v);
            return cushion(outer?mix(split+.009,4.,u):mix(base+.013,split-.012,u),v);
        },19,47,41.,340.,225,3.4,{0.,.0049,outer?.034:0.},collect);
        for(int j:{0,1}){
            auto line=course(81,[&](double t){
                double v=.049+.926*t;
                double u=boundary(v)+(outer?1.:-1.)*(.115+.064*j);
                return cushion(u,v).show+V{0.,0.,1.24};
            });
            add(label+(j?" stitch":" seam"),Fabric,tube(line,.53,8),240);
        }
    }
}
// Turn the padding down before the swept lower edge of the carrier.
// The centre pad has a shorter reach under the moving armrest section.
// Stations in model mm, with each tail blended into its own riser only.
Solid riserTail(double y0,double y1,double setback,double top,double radius,double drop=0.){
    constexpr double join=3002.;
    const double end=axis.x-setback;
    Poly side{{join,549.5},{end-13.,551.},{end,560.},{end,top-drop-5.},
              {end-7.,top-drop-.8}};
    // Lower the centre tail under the back pad. The low section also
    // preserves the original clearance as the pack cover moves past it.
    if(drop>0.){
        side.emplace_back(join+25.,top-drop);
        side.emplace_back(join+15.,top-.4);
    }
    side.emplace_back(join,top);
    return roundedPlate(roundCorners(side,radius,6),-y1,-y0,2.5).Rotate(90.);
}
// Four covered openings in the raised strip at the seat bight. The
// trim windows are the landmarks. No inferred anchorage behind them.
void bight(Model& m){
    auto right=ovalBox({2982.5,356.,570.},{73.,348.,48.},18.,32);
    auto edge=ovalBox({2968.,559.,574.},{32.,59.,78.},6.);
    right=right-edge;
    for(int i:{0,1}){
        const double y=i?496.:216.;
        std::string name=i?"Outer guide":"Inner guide";
        auto rim=[&](double u,double v,double a,double b,double rad){
            return roundedPlate(rect(y-a,-b,y+a,b,rad),u,v,1.6)
                   .Rotate(90.,0.,90.).Translate({0.,0.,571.});
        };
        right=right-rim(2934.,2968.,24.23,19.93,9.1);
        auto bezel=rim(2946.6,2967.,23.,18.6,8.5)-rim(2941.,2963.,19.8,15.7,6.);
        pair(m,name+" surround",Seal,bezel);
        auto lid=rim(2945.8,2955.,18.9,14.8,5.3);
        auto pocket=rim(2941.,2958.,6.1,3.65,1.9).Translate({0.,0.,-8.2});
        pair(m,name+" cover",Graphite,lid-pocket);
    }
    // Leave both side feet, the covered guides and the belt paths free.
    // The shorter outer run also clears the moving door pocket liner.
    right+=riserTail(195.,423.,21.,592.,4.);
    pair(m,"Bench riser",Fabric,right,223);
    auto buckle=[&](const std::string& stem,double y,const std::string& end){
        auto socket=ovalBox({2971.,y,561.},{46.,26.,31.},6.);
        auto port=prism(rect(2969.,y-9.,2976.,y+9.,2.),559.,24.);
        item(m,"Rear seats",stem+" buckle"+end,Black,socket-port);
        item(m,"Rear seats",stem+" release"+end,DarkRed,ovalBox({2959.,y,578.9},{15.,19.,4.},1.8));
    };
    // Pair the centre receiver with the left passenger station.
    for(int s:{1,-1})buckle("Rear",150.*s,endFor(s));
    buckle("Centre rear",-116.,"");
    auto bridge=ovalBox({2984.,0.,564.8},{74.,359.,39.0},14.);
    for(double y:{150.,-150.,-116.})
        bridge=bridge-ovalBox({2964.,y,574.},{62.,27.65,69.},5.);
    // Stop inboard of the divider foot and the asymmetric receivers.
    bridge+=riserTail(-109.,127.,35.,583.2,3.,6.6);
    item(m,"Rear seats","Bench central riser",Fabric,bridge,208);
}
// Backrest axes. d is normal to the luggage face. h is the height
// measured along the raked back. Both axes share the existing model pivot.
Solid socket(Solid s,Poly aperture,double half=160.){
    return s-prism(aperture,-half,2.*half).Rotate(90.,0.,90.);
}
Solid hatchway(double width,double low,double high,double r){
    return prism(rect(-width,low,width,high,r),-189.,378.).Rotate(90.,0.,90.);
}
Solid lateral(const Poly& outline,double d0,double d1,double radius){
    return roundedPlate(outline,d0,d1,radius).Rotate(90.,0.,90.);
}
// Thin the parcel-side shoulder towards the hinge. The last stations
// turn underneath the cushion so its edge clears the fixed floor nosing
// throughout the fold, including the intermediate sweep.
Solid carrier(double y0,double y1,bool fabric){
    Bands rows;
    double foot=fabric?-82.:-83.,top=fabric?474.:476.,r=fabric?5.:14.;
    auto station=[&](double h,double inset){
        double off=27.*(1.-ease((h+21.)/87.))+10.*(1.-ease((h+82.)/20.));
        double d0=fabric?77.5-off:8.,d1=(fabric?89.5:76.)-off;
        auto& edge=rows.emplace_back();
        for(P p:rect(d0+inset,y0+inset,d1-inset,y1-inset,r+.9-inset,6))
            edge.emplace_back(p.x,p.y,h);
    };
    for(int j=0;j<=6;j++){
        double t=j*pi/12.;
        station(foot+r*(1.-std::cos(t)),r*(1.-std::sin(t)));
    }
    for(int j=-9;j<=9;++j)station(7.*j,0.);
    station(66.,0.);
    for(int j=6;j>=0;j--){
        double t=j*pi/12.;
        station(top-r*(1.-std::cos(t)),r*(1.-std::sin(t)));
    }
    return loftRings(rows);
}
// Relative widths from both the complete load face and individually
// photographed donors. A shallow off-centre hatch leaves the split
// independent of the centre-line restraint. All axes still provisional.
constexpr double splitAt=-118., hatchY=19., armY=10.;
constexpr double armHalf=110., earCentre=armHalf+4.65;
constexpr double pivotBore=6.4;
Solid joint(double a,double b,double r){return cylinderY(r,a,b,0.,0.,48);}
// The web locates sideways in the mortise. The flared shoulder seats
// above the lip, leaving a small display gap in the unloaded model.
Solid footShoulder(double a,double b,double x0,double x1){
    return roundedPlate(rect(x0,a-6.,x1,b+6.,3.),540.18,543.6,.8);
}
Solid foot(double a,double b){
    auto web=sectionPrism(roundCorners({{-25.,-122.},{26.,-122.},{26.,-112.},
        {19.,-93.},{14.,7.},{8.,13.},{-7.,14.},{-14.,7.},{-19.,-92.},{-25.,-109.}},4.),a,b);
    auto slot=sectionPrism(rect(-7.5,-83.,7.5,-26.,6.),a-1.,b+1.);
    return ((web-slot)-joint(a-2.,b+2.,pivotBore)).Translate(axis)
        +footShoulder(a,b,axis.x-19.,axis.x+19.);
}
// The inferred seats follow the exterior of the well pressings.
// Keep a display gap. No retention, weld, fixing or load data.
Solid railSeats(const Solid& rail){
    // Match the chord choice of the deck producer. These small contact
    // patches are all behind the rearmost aperture in the pan.
    constexpr double chord=.087,verticalGap=.22;
    const auto pan=adaptiveBand(cabin::benchPan().faces,chord);
    const auto panels=cabin::seatTransition();
    const auto side=std::find_if(panels.begin(),panels.end(),[](const auto& p){
        return p.name=="Seat well side R";
    });
    if(side==panels.end())throw std::runtime_error("Missing seat well return");
    const auto wing=adaptiveBand(side->faces,chord);
    // End pads follow the stamped slope. The other lands meet a
    // horizontal face of the rail or its end web.
    auto level=[](double top){return [top](double){return top;};};
    auto raised=[](double dz){return [dz](double z){return z+dz;};};
    auto land=[](const Solid& face,P xs,P ys,double gap,const auto& upper){
        return sheet(10,16,[&](double u,double v){
            double inset=roll((ys.y-ys.x)*std::min(v,1.-v),std::min(2.,(xs.y-xs.x)*.18));
            double x=mix(xs.x+inset,xs.y-inset,u),y=mix(ys.x,ys.y,v);
            double z=surfacePoint(face,{x,y,458.},{x,y,276.}).z+gap;
            return Section{{x,y,upper(z)},{x,y,z}};
        });
    };
    std::vector<Solid> parts{rail};
    for(double y:{splitAt,134.,188.,-453.,453.}){
        parts.push_back(land(pan,{3058.,3069.},{y-12.,y+12.},verticalGap,level(448.5)));
        parts.push_back(land(pan,{3117.,3129.},{y-12.,y+12.},verticalGap,level(448.5)));
    }
    // Each end bridges the dropped corner. The forward toe nests
    // against the steep outer wall of the pan. The aft toe turns onto
    // the separate side pressing. Keep the seam between them free.
    auto cheek=sectionPrism(roundCorners({{3058.,448.5},{3131.,448.5},{3131.,375.},
        {3120.,375.},{3112.,391.},{3099.,397.},{3080.,397.},
        {3068.,389.},{3058.,369.}},5.),514.6,517.4);
    cheek-=sectionPrism(rect(3073.,409.,3115.,435.,11.),513.,519.);
    auto end=unite({cheek,
        land(pan,{3056.,3075.},{507.,522.},verticalGap,raised(8.6)),
        land(pan,{3060.,3069.},{514.8,517.2},3.,level(391.)),
        land(wing,{3121.5,3137.},{514.,531.},verticalGap,raised(5.8)),
        land(wing,{3123.,3129.},{515.,517.2},2.,level(394.))});
    parts.push_back(end);
    parts.push_back(mirror(end));
    return unite(parts);
}
void brackets(Model& m){
    auto add=[&](std::string name,Mat mat,Solid s){item(m,"Rear seats",name,mat,s);};
    // Formed open section, with three mortises through its upper return.
    // Leave the existing floor untouched. No hidden bolts or welds implied.
    Poly lip{{3042.,447.},{3060.,447.},{3060.,452.},{3047.,452.},
          {3036.,523.},{3042.,536.},{3111.,536.},{3120.,524.},
          {3116.,452.},{3101.,452.},{3101.,447.},{3120.,447.},
          {3124.,525.},{3113.,540.},{3040.,540.},{3032.,524.}};
    auto rail=sectionPrism(roundCorners(lip,3.1),-536.,536.);
    for(auto span:Poly{{511.,520.},{-520.,-511.},{splitAt-1.35,splitAt+1.35}}){
        rail=rail-box({3074.5,(span.x+span.y)*.5,536.},{52.,span.y-span.x+.68,28.});
    }
    for(double y:{134.,188.})rail=rail-box({3039.,y,537.},{18.,4.5,19.});
    add("Bench cross rail",Graphite,railSeats(rail.Translate({axis.x-3074.,0.,0.})));
    // Estimated two-piece display joint. The separate side foot is
    // the receiver. Its seat on the rail and the moving liner stay put.
    // Feed the key at +Z from outboard, then turn it toward +X.
    // The path is reversible. No detent or load capacity is inferred.
    auto pocket=cylinderY(8.35,513.1,516.4,0.,0.,64)
        ^box({4.,515.,4.},{11.6,6.,11.6});
    auto entry=sectionPrism(rect(-1.8,4.8,1.8,8.35,.35),514.,521.);
    auto receiver=foot(511.,520.)-(pocket+entry).Translate(axis);
    pair(m,"Backrest side foot",Black,receiver);
    add("Backrest divider foot",Black,foot(splitAt-1.35,splitAt+1.35));
    auto spindle=revolved({{0.,482.},{5.5,482.},{5.9,483.},{5.9,520.65},
        {9.6,520.65},{10.,521.},{10.,523.45},{9.,524.},{0.,524.}},48);
    auto key=sectionPrism(rect(5.2,-1.25,7.8,1.25,.3),513.75,515.75);
    pair(m,"Backrest outboard pin",Alloy,(spindle+key).Translate(axis));
    add("Backrest common pin",Alloy,revolved({{0.,-24.},{7.1,-24.},{7.5,-23.7},
        {7.5,-21.},{5.9,-21.},{5.9,21.},{7.5,21.},{7.5,23.5},
        {7.1,24.},{0.,24.}},48).Translate(axis+V{0.,splitAt,0.}));
}
// The lumbar section spans the whole insert. Above its seam, two
// narrower gores taper into a continuous yoke with angled side bands.
constexpr double seatY=332.;
double crownLine(double u){
    return ordinate(u,{{0.,363.},{.47,362.},{.78,359.},{1.,343.},{1.34,346.},{2.,385.}});
}
double lumbar(double u){return 137.+3.4*u*u;}
double wingTip(double u){return 238.+46.*(u-1.)+11.*sqr(u-1.);}
double outerLine(double u){return 470.-4.*sqr(u*.5)-23.*ease((u-1.48)/.52);}
double welting(double h){
    return ordinate(h,{{-50.,112.},{10.,117.},{141.,117.},{249.,109.},
                       {291.,102.},{335.,86.},{363.,69.},{470.,74.}});
}
Section seatProfile(double u,double h,bool narrow){
    const double w=std::abs(u);
    const double y0=welting(h),side=(narrow&&u<0.?204.:168.)-8.*ease((h-375.)/85.);
    double y=w<=1.?w*y0:mix(y0,side,w-1.);
    double trough=ordinate(h,{{-56.,20.},{-28.,36.},{53.,42.},{123.,40.},{236.,30.},
                               {317.,28.},{374.,32.},{422.,34.},{470.,23.}});
    double upper=ease((h-323.)/107.);
    double yoke=trough+5.-16.*sqr(sqr(.5*w));
    double reach=ordinate(h,{{-56.,23.},{21.,51.},{114.,53.},{216.,51.},
                              {299.,47.},{342.,44.},{445.,33.},{470.,25.}});
    double shoulder=w<=1.?trough+4.*w*w:
        ordinate(w,{{1.,trough+4.},{1.22,reach-4.},{1.38,reach},{1.57,reach-1.5},
                     {1.75,reach-7.},{1.89,reach-13.},{2.,18.}});
    double lead=mix(shoulder,yoke,upper);
    // Shoulder web follows the inner face of the wide portion. Draw
    // both ends back into the edge roll at the parked tongue station.
    if(u<0.)lead-=10.*ease((y-131.)/20.)*ease((h+24.)/72.)*(1.-ease((h-377.)/75.));
    V point{-lead,seatY+(u<0.?-y:y),h};
    return {point,{7.45,point.y,h}};
}
template<class Add>void backTrim(bool narrow,const Add& add){
    auto backPoint=[&](double u,double h){return seatProfile(u,h,narrow);};
    trim(add,"Backrest pad",[&](double a,double b){
        double u=1.982*a-.991;
        return backPoint(u,mix(-56.,lumbar(u)-.78,b));
    },29,24,223.,179.);
    for(int s:{-1,1}){
        std::string n=s>0?"Outside ":"Inside ";
        trim(add,n+"backrest insert",[&](double a,double b){
            double u=mix(.007,.989,a);
            double h=mix(lumbar(u)+.78,crownLine(u)-.95,b);
            return backPoint(s*u,h);
        },17,28,107.,203.);
        auto wing=[&](double a,double b){
            double u=1.013+.987*a;
            // Turn down the trim in front of the hinge barrel. Keep the
            // belt clevis clear through the wide backrest rotation.
            bool besideBelt=s<0&&!narrow;
            double low=besideBelt?-56.+80.*ease((u-1.24)/.215):-56.+3.*ease((u-1.19)/.34);
            double h=mix(low,wingTip(u)-.83,b);
            auto p=backPoint(s*u,h);
            if(!besideBelt){
                double turn=ease((u-1.21)/.23)*(1.-ease((h-20.)/27.));
                p.show.x=std::min(p.show.x,mix(0.,-35.5,turn));
                p.under.x=mix(p.under.x,-18.,turn);
            }
            return p;
        };
        trim(add,n+"backrest welt",wing,21,36,58.,277.,216,3.5);
        trim(add,n+"rear shoulder band",[&](double a,double b){
            double u=1.013+.987*a;
            return backPoint(s*u,wingTip(u)+.84+33.*b);
        },22,9,67.,35.,188,2.8);
        for(int j:{0,1}){
            auto stitch=course(57,[&](double t){
                return wing(.288+.078*j,.080+.869*t).show-V{1.09+(narrow&&s<0?.38:0.)+.38*(1.-ease(t/.14)),0.,0.};
            });
            add(n+(j?"backrest fell":"backrest stitch"),Fabric,tube(stitch,.48,7),247);
        }
    }
    // The crown and both legs share vertices over every common span.
    // This leaves a genuine U, with no hidden web over the two inserts.
    for(bool core:{false,true}){
        constexpr int N=17,H=18,F=11;
        Net mesh;
        auto point=[&](int i,int j){
            int k=std::abs(i);
            double u=k<=N?station(k,N):1.+station(k-N,N);
            double start=crownLine(u)+1.,lo=wingTip(u)+35.55;
            double h=j<0?mix(start,lo,station(-j,F)):mix(start,outerLine(u),station(j,H));
            auto p=backPoint(i<0?-u:u,h);
            auto chamfer=roll(std::max(h-start,(u-1.)*71.),3.8)+roll(h-lo,3.8)
                        +roll(outerLine(u)-h,4.)+roll((2.-u)*74.,3.4);
            p.show.x+=chamfer;
            if(core){p.show.x+=2.93+1.2*ease(chamfer/3.);p.under.x-=.81*sqr(u*.5)+.70*sqr((h-370.)/105.);}
            else p.under=p.show+V{2.35,0.,0.};
            return p;
        };
        auto exists=[](int i,int j){
            return i>=-2*N&&i<2*N&&j<H&&(j>=0||((i< -N||i>=N)&&j>=-F));
        };
        for(int j=-F;j<H;++j)for(int i=-2*N;i<2*N;++i){
            if(!exists(i,j))continue;
            auto a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);
            mesh.quad(a.show,b.show,c.show,d.show);
            mesh.quad(a.under,d.under,c.under,b.under);
            auto wall=[&](Section x,Section y){mesh.quad(x.show,x.under,y.under,y.show);};
            if(!exists(i-1,j))wall(d,a);
            if(!exists(i+1,j))wall(b,c);
            if(!exists(i,j-1))wall(a,b);
            if(!exists(i,j+1))wall(c,d);
        }
        add(core?"Rear shoulder underpad":"Rear shoulder yoke",Fabric,mesh.solid("Rear shoulders"),core?145:240);
    }
    for(int row:{0,1}){
        auto neck=course(122,[&](double t){
            double k=2.*t-1.,a=std::abs(k);
            double u=ordinate(a,{{0.,0.},{.36,1.04},{.64,1.63},{.81,1.828},{1.,1.89}});
            double h=ordinate(a,{{0.,453.},{.35,452.},{.61,446.},{.82,421.},{1.,365.}});
            auto p=backPoint((k<0.?-1:1)*(u+.043*row*ease(a/.74)),h+4.9*row);
            return p.show-V{1.18,0.,0.};
        });
        add(row?"Rear crown fell":"Rear crown stitch",Fabric,tube(neck,.49,7),254);
    }
}

// The centre pad has a short return over the top rail and a much longer
// front face. Each curved stay and the receiving parts use sections normal
// to the same circular centreline. Clearance to the cut is radial.
Solid postArc(double y,double low,double high,double r){
    const double a=std::asin((low-postHeight)/postRadius);
    const double b=std::asin((high-postHeight)/postRadius);
    int n=std::max(2,int(std::ceil((high-low)/5.)));
    Bands rows;
    for(int i=0;i<=n;++i){
        auto& ring=rows.emplace_back();
        const double t=mix(a,b,double(i)/n);
        for(int j=0;j<48;++j){
            const double v=2.*pi*j/48.;
            const double ray=postRadius+r*std::cos(v);
            ring.emplace_back(postDepth-postRadius+ray*std::cos(t),y+r*std::sin(v),
                              postHeight+ray*std::sin(t));
        }
    }
    return loftRings(rows);
}
Solid centreGuide(double y){
    // Clip the top flange parallel to the top of the backrest. The
    // through bore follows the stays all the way through the flange.
    auto wall=postArc(y,407.,479.2,8.45);
    auto rim=postArc(y,471.,487.,12.)^box({30.,y,478.86},{45.,29.,4.88});
    return ((wall+rim)^box({38.,y,438.15},{53.,30.,86.3}))-postArc(y,390.,487.,6.46);
}

// Face, piping and return share a perimeter. The inset below the centre
// head cushion leaves a short exposed land between the two steel stays.
Solid restraintEdge(bool centre,double d,double radius,int kind){
    Poly outline=centre?Poly{{-82.,0.},{-42.,0.},{-35.,2.},{-31.,13.},{-24.,16.},{24.,16.},{31.,13.},{35.,2.},{42.,0.},{82.,0.},
                             {105.,3.},{111.,19.},{111.,70.},{102.,94.},{79.,99.},
                             {-79.,99.},{-102.,94.},{-111.,70.},{-111.,19.},{-105.,3.}}
                       :Poly{{-81.,0.},{-35.,0.},{43.,0.},{82.,.8},{95.,13.},{98.,41.},
                             {96.,77.},{90.,115.},{77.,143.},{55.,155.},{-41.,155.},
                             {-67.,148.},{-87.,122.},{-95.,79.},{-98.,35.},{-94.,12.}};
    const auto perimeter=closedSpline(outline,6);
    double height=centre?99.:155.,base=centre?401.:484.;
    double rear=centre?72.:81.;
    Bands loops;
    auto ring=[&](double x,double fillet){
        auto& loop=loops.emplace_back();
        for(P v:perimeter){
            double w=v.x*(1.-fillet/115.);
            double h=height*.5+(v.y-height*.5)*(1.-fillet*2./height);
            // Bring the back edge of the short return around a rolled
            // section. Leave material for the two blind post sockets.
            if(centre&&kind==1&&x>0.){
                const double inset=8.3*ease((x-59.)/13.);
                h=mix(77.+inset,99.3-inset*.69,v.y/height);
            }
            double depth=x;
            if(!centre&&kind==1){
                // Keep a flat land at both stays. Leave the last four
                // rings free to round under the folded load face.
                if(h<24.&&x>0.&&x<rear-14.){
                    double flat=ease((92.-std::abs(w))/13.);
                    h=mix(h,0.,flat);
                }
                // Taper the back toward the crown without moving the
                // parting plane. The front seat limits the folded reach.
                const double start=d+1.;
                const double weight=(x-start)/(rear-start);
                depth-=.78*(h-17.)*weight;
            }
            loop.emplace_back(depth,w,base+h);
        }
    };
    double face=centre?-56.:-71.;
    if(kind==0){
        ring(face,centre?12.:17.);
        ring(face+1.6,centre?8.:11.);
        ring(face+4.,centre?5.:6.);
        ring(face+8.,centre?3.8:4.);
        ring(face+13.,2.2);
        ring(d-3.8,.7);
        ring(d-1.,.8);
    }else if(kind==1){
        ring(d+1.,.8);
        ring(d+4.,.3);
        if(centre){
            ring(-23.,0.);
            ring(-16.,2.);
            ring(-12.,.45);
            ring(9.,2.);
            ring(rear-19.,2.7);
            ring(rear-12.,4.);
            ring(rear-7.,6.);
            ring(rear-5.,8.);
            ring(rear-2.,11.);
            ring(rear,15.);
        }else{
            ring(6.,0.);
            ring(rear-22.27,2.);
            ring(rear-10.,6.);
            ring(rear-4.,13.);
            ring(rear-1.,21.);
            ring(rear,29.);
        }
    }else{
        Loop seam;
        for(P v:perimeter)seam.emplace_back(d,v.x,base+v.y);
        return tube(seam,radius,7,true);
    }
    return loftRings(loops);
}
Solid guide(double bore,double y,double foot){
    return (vertical(bore,y,foot,480.5,8.45)+vertical(bore,y,476.42,481.3,12.))
                -vertical(bore,y,foot-2.,484.,6.46);
}
void headrest(Model& m,int side){
    bool centre=side==0;
    const std::string name=centre?"Centre":"Rear";
    const std::string group=centre?"Centre restraint":"Backrest"+endFor(side);
    const std::string suffix=centre?"":endFor(side);
    const double seam=centre?-36.:-44.,depth=29.65, pitch=centre?53.:61.;
    auto head=[&](int kind){
        auto s=restraintEdge(centre,seam,.55,kind);
        return centre?s.Translate({0.,5.,0.}):(side==1?s:mirror(s)).Translate({0.,side*seatY,0.});
    };
    Solid rear=head(1);
    if(centre){
        auto saddle=roundCorners({{-19.,376.},{97.,376.},{97.,483.5},{-19.,483.5}},12.,12);
        rear-=sectionPrism(saddle,-130.,130.);
    }
    for(int k:{-1,1}){
        double y=centre?k*pitch:side*(seatY+k*pitch);
        std::string label=centre?"Centre stay"+endFor(k):(k<0?"Rear stay inboard":"Rear stay outboard")+suffix;
        rear-=centre?postArc(y,462.,494.,6.5):vertical(depth,y,462.,527.,6.5);
        // Use hollow stays with a closed end in the cushion. The trial
        // stroke clears the passage. Thickness and lengths are inferred.
        auto rod=centre?postArc(y,301.,493.4,6.)-postArc(y,299.,491.,4.45):
                        vertical(depth,y,412.,526.4,6.);
        put(m,group,label,Chrome,rod);
        std::string key=centre?"Centre post guide"+endFor(k):(k<0?"Inner head guide":"Outer head guide")+suffix;
        put(m,centre?"Backrest R":group,key,Seal,centre?centreGuide(y):guide(depth,y,411.));
    }
    put(m,group,name+" head restraint"+suffix,Fabric,rear,201);
    put(m,group,name+" restraint face"+suffix,Fabric,head(0),238);
    put(m,group,name+" restraint piping"+suffix,Fabric,head(2),253);
}
// Trimmed wells with the metal member returning behind the rim. Narrow
// legs remain visible in the recess. There is no anchorage specification.
Solid tetherSlot(double y,double h,double start){
    return prism(rect(y-22.,h-34.,y+22.,h+34.,8.),start,96.).Rotate(90.,0.,90.);
}
void tether(Model& m,int side,double h){
    std::string group=side<0?"Backrest L":"Backrest R";
    std::string title=side?"Top tether ":"Centre tether ";
    std::string suffix=side?endFor(side):"";
    double y=seatY*side;
    auto boxIn=[&](double a,double b,double c,double d,double r){
        return lateral(rect(y-a,h-b,y+a,h+b,r),c,d,1.8);
    };
    auto frame=boxIn(21.24,33.2,59.7,88.1,7.)-boxIn(17.,28.3,62.3,102.,4.);
    auto bore=cylinderY(3.92,y-24.,y+24.,76.,h-.8,40);
    put(m,group,title+"trim"+suffix,Seal,frame-bore);
    put(m,group,title+"bar"+suffix,Graphite,cylinderY(3.48,y-20.9,y+20.9,76.,h-.8,40));
}
void split(Model& m,int side){
    const bool wide=side>0;
    const std::string suffix=endFor(side),group=wide?"Backrest R":"Backrest L";
    auto add=[&](std::string label,Mat mat,const Solid& shape){put(m,group,label+suffix,mat,shape);};
    auto hand=[&](Solid s){return wide?s:mirror(s);};
    double y0=wide?splitAt+2.:-508.,y1=wide?508.:splitAt-2.;
    auto back=carrier(y0,y1,false);
    auto rear=carrier(y0+1.,y1-1.,true);
    // Recessed rear bays leave a continuous web, side rails, belt land,
    // upper rail for the restraint posts and an uncut centre transom.
    for(double s:{-1.,1.}){
        double y=seatY+s*89.;
        back=back-hand(lateral(rect(y-62.,73.,y+62.,395.,18.),19.,95.,8.));
    }
    back=back-hand(lateral(rect(291.,82.,373.,157.,16.),19.,98.,4.));
    auto pocket=tetherSlot(seatY*side,207.,58.9);
    back=back-pocket;
    rear=rear-pocket;
    tether(m,side,207.);
    auto ear=[&](double a,double b,double l,double u){
        auto sleeve=joint(a,b,16.)+box({13.,(a+b)/2.,0.},{24.,b-a,29.});
        back=(back+sleeve)-joint(l,u,9.15);
        auto liner=joint(a+.13,b-.13,8.83)-joint(a-1.,b+1.,pivotBore);
        add(std::abs(a)>350.?"Outboard pivot sleeve":"Divider pivot sleeve",Alloy,liner);
    };
    if(wide){
        back=back-prism(rect(12.,130.,55.,190.,6.),452.,51.)
                 -prism(rect(20.,136.,48.,184.,4.),432.,51.);
        ear(splitAt+3.,splitAt+20.,splitAt,splitAt+24.);
        ear(485.,507.,480.,510.);
        auto cut=hatchway(112.,9.,352.5,12.);
        back=back-cut;
        rear=rear-cut;
        for(int s:{-1,1})back=back-box({8.,armY+earCentre*s,62.},{17.4,5.4,31.});
        for(double y:{-53.,53.})back=back-postArc(y,276.,518.,9.);
    }else{
        ear(-507.,-485.,-510.,-480.);
        ear(splitAt-20.,splitAt-3.,splitAt-25.,splitAt);
    }
    for(double y:{seatY-61.,seatY+61.})back=back-vertical(29.65,side*y,409.,508.,9.);
    // Visible side mouth beside the carpeted back. The transverse
    // pin withdraws through the open jaw as that half moves forward.
    auto recess=hand(sectionPrism(rect(11.,269.,107.,433.,5.7),458.,520.));
    back=back-recess;
    rear=rear-hand(sectionPrism(rect(11.,269.,107.,433.,5.7),457.9,520.));
    auto jaw=sectionPrism(roundCorners({{35.,312.},{39.,304.},{48.,302.},{95.,284.},
        {98.,326.},{46.,322.},{39.,320.}},3.),455.,516.);
    auto sleeve=sectionPrism(rect(14.,271.,88.4,429.,7.),459.,505.);
    auto shoe=sectionPrism(rect(24.,284.,97.,340.,4.2),490.,509.);
    add("Backrest latch case",Seal,hand((sleeve-jaw)-shoe));
    auto lower=sectionPrism(rect(25.,285.,87.,339.,4.),491.,506.8);
    add("Backrest latch lip",Alloy,hand(lower-jaw));
    // The handle lies inside a real open recess, at the outer corner
    // of each folding panel. Keep the release in the parked position.
    auto pocketAt=[&](double a,double b,double z0,double z1,double r){
        return hand(roundedPlate(rect(42.-a,465.-b,42.+a,465.+b,r),z0,z1,1.8));
    };
    back=back-pocketAt(22.,30.,441.,498.,7.5);
    auto well=pocketAt(21.2,29.3,442.,478.4,6.7)-pocketAt(18.2,26.1,445.,484.,4.);
    add("Backrest release bezel",Seal,well);
    add("Backrest release",Graphite,pocketAt(8.,25.3,452.,477.8,4.).Translate({-9.,0.,0.}));
    add("Backrest carrier",Sill,back);
    put(m,group,"Backrest load face"+suffix,Fabric,rear,138);
    backTrim(!wide,[&](const std::string& label,Mat mat,const Solid& shape,int shade){
        put(m,group,label+suffix,mat,hand(shape),shade);
    });
    headrest(m,side);
}
// Aperture in the tongue carrier passes over the web. The tab has
// an open catch behind the webbing loop, separate from the buckle.
Solid tongueGuide(){
    return ovalBox({0.,0.,0.},{17.,54.,16.},4.)-ovalBox({0.,0.,0.},{8.5,46.,23.},2.);
}
Solid tongue(){
    return roundedPlate(roundCorners({{-11.,-35.},{11.,-35.},{11.,-17.},{15.,-14.},
               {15.,-.8},{-15.,-.8},{-15.,-14.},{-11.,-17.}},2.),-8.,-5.,.8)
          .Rotate(90.,0.,90.)-lateral(rect(-6.,-29.,6.,-17.,2.),-11.,-3.,.8);
}
// The centre loop is on the fixed portion of the bezel, below the
// short door. Two cranked hinge ears preserve the existing motion axis.
// The open slots continue through the upper return, not the lower sill.
void hatch(Model& m){
    auto add=[&](std::string group,std::string label,Mat mat,Solid s){put(m,group,label,mat,s);};
    auto body=socket(lateral(rect(-110.95,10.3,110.95,350.5,10.),9.,89.6,3.4),
                     rect(hatchY-83.5,100.,hatchY+83.5,333.,10.));
    // Both the wide carrier and this separate moulding pass over
    // the narrow armrest ear. Continue the same recess through its lip.
    body=body-box({8.,armY-earCentre,62.},{17.4,5.4,31.});
    body=body-tetherSlot(0.,49.8,58.9);
    for(double y:{-53.,53.})body=body-postArc(y,324.,395.,7.45);
    tether(m,0,49.8);
    auto cover=lateral(rect(hatchY-81.4,102.,hatchY+81.4,330.,9.),71.,87.6,3.8);
    for(int side:{-1,1}){
        auto hand=[&](Solid s){return (side>0?s:mirror(s)).Translate({0.,hatchY,0.});};
        auto bush=[&](double r,double a,double b){return hand(cylinderY(r,a,b,89.,80.,44));};
        auto ear=hand(sectionPrism(roundCorners({{83.,76.},{93.,76.},{93.,87.},{85.,126.},
                  {85.,154.},{76.,154.},{76.,122.},{83.,86.}},3.3),58.5,73.5));
        auto window=hand(box({87.,66.,118.},{42.,18.,92.}));
        auto end=bush(7.,52.5,79.5);
        body=((body+end)-window)-bush(2.76,50.5,81.5);
        cover=((cover+ear)+bush(6.8,58.5,73.5))-bush(2.76,56.5,75.5);
        add("Backrest R","Through load pin"+endFor(side),Alloy,bush(2.3,52.9,79.1));
    }
    auto pull=[](double a,double b,double c,double d){
        return lateral(rect(hatchY-a,275.-b,hatchY+a,275.+b,6.8),c,d,1.5);
    };
    cover=cover-pull(31.,19.,73.,97.);
    auto rim=pull(30.22,18.2,74.,88.6)-pull(26.6,14.9,76.7,103.);
    add("Backrest R","Through load bezel",Seal,body);
    add("Ski hatch","Through load door",Fabric,cover);
    add("Ski hatch","Through load pull",Seal,rim);
    add("Ski hatch","Through load catch",Graphite,ovalBox({85.6,hatchY,283.5},{4.7,50.,8.8},2.));
}
// One connected twin well with a neck and scalloped grips. The shell
// and the small rim are independent, leaving real daylight at the mouth.
void drinks(Model& m){
    auto add=[&](std::string label,Mat mat,Solid s){
        put(m,"Rear armrest",label,mat,s.Translate({0.,armY,0.}));
    };
    auto side=[&](Poly p,double a,double b){return prism(p,a,b-a).Rotate(90.,0.,90.);};
    Poly aperture=roundCorners({{-92.,304.},{-81.,296.},{-24.,296.},{-8.,307.},
        {8.,307.},{24.,296.},{81.,296.},{92.,304.},{92.,366.},{81.,374.},
        {24.,374.},{8.,363.},{-8.,363.},{-24.,374.},{-81.,374.},{-92.,366.}},9.7,6);
    auto hole=side(aperture,-30.5,16.);
    auto basket=lateral(rect(-99.,290.,99.,380.,12.),-33.,3.8,2.8)-hole;
    auto surround=lateral(rect(-102.7,287.,102.7,383.,15.),4.24,7.35,1.41)-hole;
    add("Rear cup recess",Black,basket);
    add("Rear cup surround",Graphite,surround);
    for(int i:{-1,1}){
        auto flank=[&](Solid s){return i>0?s:mirror(s);};
        for(int j:{-1,1}){
            auto finger=lateral(roundCorners({{42.,296.6},{62.,296.6},{56.,302.8},
                {47.,302.8}},2.4),-16.,3.,.62);
            if(j>0)finger=finger.Mirror({0,0,1}).Translate({0.,0.,670.});
            std::string key=j>0?"Rear cup tip grip":"Rear cup heel grip";
            add(key+endFor(i),Seal,flank(finger));
        }
        auto tab=ovalBox({-6.8,88.2,335.},{19.,6.7,23.},2.4);
        add("Rear cup side grip"+endFor(i),Seal,flank(tab));
    }
}
void armrest(Model& m){
    auto add=[&](std::string group,std::string label,Mat mat,Solid s){put(m,group,label,mat,s.Translate({0.,armY,0.}));};
    auto arm=lateral(rect(-armHalf,55.,armHalf,398.,19.),-42.4,3.9,11.);
    for(int side:{-1,1}){
        auto hand=[&](Solid s){return side>0?s:mirror(s);};
        auto bush=[&](double r,double a,double b){return hand(cylinderY(r,a,b,-30.,64.,40));};
        auto lug=hand(sectionPrism(roundCorners({{-40.,61.},{-33.,54.},{-22.,54.},
            {16.,48.},{16.,76.},{-27.,74.},{-36.,72.}},4.),earCentre-2.15,earCentre+2.15));
        add("Backrest R","Armrest bearing"+endFor(side),Black,lug-bush(3.69,111.,118.));
        arm=(arm+bush(9.,90.,110.7))-bush(5.87,88.,112.);
        add("Rear armrest","Armrest knuckle"+endFor(side),Graphite,bush(5.51,90.,110.42)-bush(3.69,88.,113.));
        add("Backrest R","Armrest pin"+endFor(side),Alloy,bush(3.21,89.,117.4)+bush(5.,117.1,118.7));
    }
    auto tray=lateral(rect(-104.2,285.,104.2,385.,15.),-34.1,18.,3.6);
    auto slot=roundedPlate(rect(-38.,-28.,-15.,28.,5.),384.,403.,2.);
    add("Rear armrest","Centre armrest",Fabric,(arm-tray)-slot);
    auto show=sheet(26,32,[](double u,double v){
        double h=63.+v*331.;
        double y=(2.*u-1.)*(107.-15.*(1.-ease(std::min(v,1.-v)*12.)));
        double d=-51.3+3.45*sqr(2.*u-1.)+1.64*sqr(2.*v-1.)
                   +roll(213.*std::min(u,1.-u),1.45)+roll(331.*std::min(v,1.-v),1.1);
        return Section{{d,y,h},{-43.1+.23*(sqr(2.*u-1.)+sqr(2.*v-1.)),y,h}};
    });
    add("Rear armrest","Armrest cushion",Fabric,show);
    auto strap=sectionPrism(roundCorners({{-37.,386.},{-36.5,402.},{-33.,405.},
        {-20.,405.},{-16.2,402.},{-16.,386.},{-18.6,386.},{-19.,400.5},
        {-21.,402.2},{-32.,402.2},{-34.,400.5},{-34.5,386.}},1.67),-23.,23.);
    add("Rear armrest","Armrest pull",Seal,strap);
    drinks(m);
}
void passage(Model& m){
    auto add=[&](std::string group,std::string label,Mat mat,Solid s){put(m,group,label,mat,s);};
    hatch(m);armrest(m);
    add("Backrest R","Centre back pad",Fabric,ovalBox({-18.5,armY,-15.},{50.,232.,108.},11.)
        -joint(splitAt+12.,splitAt+21.,16.6)-joint(splitAt+12.,splitAt+27.,9.25));
    add("Backrest R","Centre upper pad",Fabric,ovalBox({-5.,armY,438.},{23.,208.,59.},9.));
    for(int side:{-1,1}){
        std::string name=side<0?"Passage edge L":"Passage edge R";
        const double y=armHalf+10.8;
        auto roll=pad({{-4.,y,88.,9.,5.},{-12.,y,116.,19.,5.9},
              {-10.,y,258.,17.,5.9},{-8.,y,394.,15.,5.9},{-3.,y,443.,9.,5.}},false,.51);
        add("Backrest R",name,Fabric,(side>0?roll:mirror(roll)).Translate({0.,armY,0.}));
    }
    headrest(m,0);
    // The illustrated centre web runs through the shoulder and down to
    // the pan. Stow it around the model hinge axis so its termination
    // stays engaged on both folds; do not model a flexible reel or latch.
    const auto mouth=prism(rect(21.,136.7,47.,183.3,3.),450.,39.);
    auto trim=roundedPlate(rect(13.,131.,54.,189.,5.),453.,478.,2.2)-mouth;
    add("Backrest R","Centre belt escutcheon",Seal,trim);
    add("Backrest R","Centre webbing",Belt,web({{35.,160.,442.},{35.,160.,462.},
        {35.,160.,477.},{27.,160.,483.},{12.,160.,484.},{-9.,160.,481.},
        {-26.,160.,472.},{-40.,160.,448.},{-47.,160.,352.},
        {-56.,161.,161.},{-58.,161.,115.},{-57.,161.,80.},{-44.,161.,5.},
        {-35.,161.,-4.},{-24.,161.,-4.},{-17.,161.,-4.}},{0,1,0},41.));
    auto stay=[&](Solid s){return s.Translate({-57.5,161.,115.});};
    add("Backrest R","Centre tongue guide",Graphite,stay(tongueGuide()));
    add("Backrest R","Centre belt tongue",Alloy,stay(tongue().Translate({0.,0.,-8.})));
    auto end=sectionPrism(roundCorners({{-27.,-9.},{1.,-9.},{4.,-3.},{2.,6.},
        {-5.,6.},{-27.,2.}},2.4),137.,185.);
    end=(end+joint(137.,185.,6.8))-joint(134.,187.,3.82);
    add("Backrest R","Centre belt shoe",Black,end-box({-24.,161.,-4.},{21.,43.8,7.}));
    for(int k:{-1,1}){
        double y=161.+k*27.;
        auto support=sectionPrism(roundCorners({{-39.,-121.},{-31.,-121.},{-31.,-111.},
            {5.,-3.},{5.,4.},{-4.,5.},{-38.,-81.},{-39.,-111.}},3.),y-1.8,y+1.8);
        support=(support+joint(y-1.8,y+1.8,6.7))-joint(y-3.,y+3.,3.82);
        item(m,"Rear seats","Centre belt clevis"+endFor(k),Graphite,
             support.Translate(axis)+footShoulder(y-1.8,y+1.8,axis.x-39.,axis.x-20.));
    }
    item(m,"Rear seats","Centre belt link",Alloy,joint(132.45,189.55,3.4).Translate(axis));
}
} // namespace
CoverSet rearReturns(){
    Model scratch;
    CoverSet set;
    cushionPads(scratch,&set);
    return set;
}
void benchTrim(Model& m){
    cushionPads(m);bight(m);
    // A fixed, narrow bolster outboard of each folding panel takes
    // the shoulder bezel. Leave the hinge slot open below the belt.
    auto wing=pad({{3074.,551.,568.,38.,24.},{3080.,552.,600.,62.,33.},
        {3083.,552.,658.,66.,35.},{3110.,553.,739.,62.,42.},
        {3158.,553.,876.,64.,42.},{3207.,551.,980.,65.,39.},
        {3240.,550.,1045.,54.,38.},{3251.,550.,1077.,48.,37.}},false,.44);
    auto pocketCut=box({3102.,512.,621.},{242.,27.,130.});
    auto land=sectionPrism(rect(26.4,284.2,60.38,340.21),505.,542.);
    auto lug=sectionPrism(rect(28.,286.,59.,338.,5.),510.,541.)
            -cylinderY(5.8,504.,550.,43.,312.,48);
    auto striker=cylinderY(5.3,468.,540.,43.,312.,48);
    auto space=land.Rotate(0.,rake,0.).Translate(axis);
    pair(m,"Rear catch pocket",Graphite,lug.Rotate(0.,rake,0.).Translate(axis));
    pair(m,"Rear catch pin",Alloy,striker.Rotate(0.,rake,0.).Translate(axis));
    pair(m,"Side squab",Fabric,(wing-pocketCut-space).Simplify(.019),176);
    // The outer belts stay with the body when the backrests fold.
    pair(m,"Rear shoulder guide",Seal,ovalBox({3207,555,1084},{65,64,12},5.)-
         ovalBox({3199,549,1084},{15,49,20},4.));
    pair(m,"Rear gold webbing",Belt,web({{3199,549,1090},{3199,549,1082},{3189,549,1067},
        {3157,558,1030},{3073,561,862},{3010,559,688},{2978,555,620},
        {2968,559,578},{2968,559,554}},{0,1,0},41.));
    auto ferrule=ovalBox({2968.,559.,564.},{27.,55.,29.},6.);
    auto heel=ovalBox({2968.,545.,550.3},{26.,30.,15.},4.2);
    pair(m,"Rear belt ferrule",Seal,(ferrule+heel)-ovalBox({2968.,559.,569.},{11.,46.,34.},3.));
    auto hold=[](Solid s){return s.Rotate(0.,19.,0.).Translate({3030.,560.,743.});};
    pair(m,"Rear latch plate",Graphite,hold(tongueGuide()));
    pair(m,"Rear belt tongue",Alloy,hold(tongue().Translate({0.,0.,-8.})));
}
void backrests(Model& m){
    brackets(m);split(m,-1);split(m,1);passage(m);
}
} // namespace p2::seat
