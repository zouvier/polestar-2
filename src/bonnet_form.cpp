#include "bonnet_form.hpp"
#include "bonnet_catch.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2::bonnet {
namespace {
// Insert one midpoint in every interval of a clamped cubic. This leaves
// the original hinge and keeper lands intact when the field is refined.
using Rail=std::vector<V>;
void refine(Rail& p){
    const int spans=int(p.size())-3;
    std::vector<double> knots;
    for(int i=-3;i<=spans+3;++i)knots.push_back(std::clamp(i,0,spans));
    for(int j=0;j<spans;++j){
        double t=j+.5;
        int k=2*j+3;
        p.insert(p.begin()+k+1,p[k]);
        for(int i=k;i>k-3;--i){
            double a=(t-knots[i])/(knots[i+3]-knots[i]);
            p[i]=p[i-1]*(1.-a)+p[i]*a;
        }
        knots.insert(knots.begin()+k+1,t);
    }
}
void densify(Patch& f){
    for(auto& row:f.poles)refine(row);
    std::vector<Rail> out(2*f.spansU()+3,Rail(f.poles.front().size()));
    for(size_t j=0;j<out[0].size();++j){
        Rail col;
        for(auto& row:f.poles)col.push_back(row[j]);
        refine(col);
        for(size_t i=0;i<out.size();++i)out[i][j]=col[i];
    }
    f.poles=std::move(out);
}
// Signed distance to a drawn edge. Pairs are transverse station, X aft.
// All corners roll into the panel. A local press feature changes both
// sides of the wall together, never a plate over a continuous backing.
double outline(P p,const Poly& path){
    bool inside=false;
    double best=1.e12;
    P a=path.back();
    for(P b:path){
        P d=b-a;
        if((a.y>p.y)!=(b.y>p.y)&&p.x<a.x+(p.y-a.y)*d.x/d.y)inside=!inside;
        P r=p-a-d*clamp(dot(p-a,d)/dot(d,d));
        best=std::min(best,dot(r,r));a=b;
    }
    return (inside?-1.:1.)*std::sqrt(best);
}
Poly sides(Poly half){
    for(int i=int(half.size())-1;i>=0;--i)half.push_back({-half[i].x,half[i].y});
    return half;
}
double stroke(P p,P a,P b,double radius){
    P u=b-a;
    return length(p-a-clamp(dot(p-a,u)/dot(u,u))*u)-radius;
}
double pad(P p,P c,double w,double h,double corner,double angle=0.){
    p-=c;
    double a=std::cos(angle),b=std::sin(angle);
    double u=std::abs(p.x*a+p.y*b)-w*.5+corner;
    double v=std::abs(p.y*a-p.x*b)-h*.5+corner;
    return std::hypot(std::max(0.,u),std::max(0.,v))+std::min(0.,std::max(u,v))-corner;
}
double fill(double distance,double blend=8.){return ease(.5-distance/(2.*blend));}
double wave(double at,double span,double blend=8.){return fill(std::abs(at)-span*.5,blend);}

// Heights below the reconstructed outer crown. Broad pressing from the
// front lip to the cowl, with separate stops for the washer and the seats.
// The tiny locating dimples visible on the loose metal are not bolt holes.
double depth(double x,double y){
    P p{y,x};
    static const Poly rim=roundCorners(sides({{262,249},{307,271},{418,427},{457,539},
        {454,646},{410,780},{341,842},{186,902}}),49.,6);
    double edge=outline(p,rim);
    double height=22.+5.*fill(edge,24.)+23.*wave(edge,54.,15.);
    if(edge<12.){
        // Two rows of round draw marks across the leading stiffener.
        height+=fill(edge+30.,16.)*(10.*wave(x-424.,58.,9.)+
                  5.*wave(x-369.,123.,10.)+5.*wave(x-309.,20.,8.)+
                  5.*wave(x-351.,128.)*(wave(y-79.,16.)+wave(y-204.,15.)));
        for(double side:{141.,251.}){
            double r=length(p-P{side,371.});
            height+=4.*wave(r-20.,11.,6.)-9.*fill(r-13.);
        }
        for(double side:{62.,188.,307.})height-=7.5*fill(length(p-P{side,451.})-12.,6.);
        // Arched brace with two short forward returns. The centre is
        // crowned as one sheet, the cells below are shallow embossed lands.
        double arc=605.+.00087*y*y;
        double channel=std::abs(x-arc)-22.;
        channel=std::max(channel,y-316.);
        channel=std::min(channel,stroke(p,{261.,661.},{295.,526.},29.));
        channel=std::min(channel,stroke(p,{293.,658.},{322.,678.},26.));
        double shoulder=std::abs(std::max(y-211.,std::max(486.-x,x-(527.+.00052*y*y))));
        height+=fill(edge+33.,13.)*(12.*fill(channel,10.)+5.*fill(channel+15.,7.)+
                  4.5*wave(x-arc-37.,12.,7.)*ease((322.-y)/32.)-5.5*fill(shoulder-6.,6.));
        double cells=std::min({pad(p,{0.,666.},55.,29.,11.),pad(p,{0.,708.},66.,43.,17.),
            pad(p,{107.,680.},127.,52.,17.,.21),pad(p,{231.,714.},75.,59.,19.,.42),
            pad(p,{0.,768.},210.,48.,17.),pad(p,{168.,767.},62.,36.,12.,.3)});
        height+=fill(edge+34.,14.)*(6.*wave(x-708.,198.,15.)-7.5*fill(cells,6.));
        height+=6.*fill(length(p-P{0.,834.})-17.,6.);
        // Short transverse embossments on the inner lip of the perimeter rib.
        for(P c:{P{136,814},P{268,779},P{361,690},P{385,611},P{364,498}}){
            double a=c.x<300?-.22:-1.22;
            height+=5.*fill(pad(p,c,49.,22.,9.,a),6.);
        }
    }
    if(y>290.){
        // Deep side returns. The circular features are blind recesses.
        for(P c:{P{656.,403.},P{455.,948.}}){
            double r=length(p-c),wall=c.x>600?56.:43.;
            height=mix(height,23.+10.*wave(r-wall,16.,7.),fill(r-wall-16.,13.));
        }
        double rib=stroke(p,{710.,554.},{710.,798.},31.);
        height+=14.*fill(rib,10.)+5.*wave(rib+4.,14.,7.);
        for(P c:{P{591,471},P{607,566},P{596,690},P{560,802},P{497,874}}){
            double a=c.y<651?.08:c.y>810?.84:.39;
            height+=6.5*fill(pad(p,c,22.,54.,9.,a),7.);
        }
        height+=6.*fill(pad(p,{630.,752.},76.,21.,8.),7.);
        height+=10.*fill(pad(p,{520.,690.},48.,42.,16.),7.);
        height+=8.*fill(length(p-P{636.,690.})-15.);
        height+=8.*fill(pad(p,{516.,573.},74.,53.,19.),9.);
        height+=9.*fill(pad(p,{702.,921.},79.,102.,17.,.10),10.);
        height+=6.*fill(pad(p,{651.,868.},43.,92.,18.,.5),8.);
    }
    height+=11.*wave(x-(996.-.000011*y*y),37.,12.)*ease((594.-y)/86.);
    return height;
}

// Inboard lip of the inner pressing. Also controls the start of the
// outer shoulder so the two panels keep their original leading ends.
double fromLip(double x,double y){
    const double a=y/763.;
    return x-186.-59.*a*a-82.*std::pow(a,11.);
}
} // namespace

double crownDraw(V p,double t,double h){
    // Turn the loft's raised rib into a falling shoulder. Tight pole
    // spacing through the turn carries the rounded edge of the facet.
    const double x=p.x,y=std::abs(p.y);
    const double turn=.5+.5*std::tanh((h-.645)/.078);
    const double depth=12.+3.*ease((x-350.)/120.)-4.*ease((x-700.)/250.);
    const double fold=2.5*ease((h-.12)/.41)+depth*turn;
    // A second, broader slope opens gradually towards the screen.
    // Distances and draw depths are estimates for the reconstructed net.
    const double line=493.+.055*(x-350.)+34.*ease((x-800.)/300.);
    const double fall=2.5*ease((y-100.)/365.)+10.5*ease((y-line)/96.);
    // The pole spacing grows outboard. Carry the flat just far enough
    // to roll into the unchanged lamp patch without turning uphill.
    const double q=clamp((.99-h)/.245);
    const double shoulder=mix(ease(q),1.-sqr(1.-q),.625);
    const double nose=ease((t-.022)/.089)*ease((fromLip(x,y)-12.)/22.);
    // Spread the turn above the lamps. Ease the crest up and the
    // adjacent ledge down before the fixed outer strip. Estimated mm.
    auto band=[y](double mid,double half){
        const double q=std::max(0.,1.-sqr((y-mid)/half));
        return q*q*q;
    };
    const double lamp=ease((x-360.)/110.)*ease((720.-x)/150.);
    const double roll=.35*band(630.,55.)-.30*band(585.,50.);
    return (fold+fall*ease((t-.067)/.14))*nose*shoulder*ease((.90-t)/.18)
           +lamp*roll;
}

// Estimated draw in mm. Lead the raised facet at its existing rake,
// then swing outboard of the axle gauge as the windscreen approaches.
double shoulderDraw(double x,double y){
    const double lead=455.+.08*(x-235.);
    const double camber=4.8*ease((y-115.)/325.)+2.5*ease((y-lead)/64.);
    const double aft=7.35*ease((y-613.)/87.);
    const double fold=mix(aft,camber,ease((715.-x)/285.))*ease((1110.-x)/230.);
    // The lamp end has a narrower ledge. Tuck in the run-out and
    // soften the last part of its fall before the fixed fender cut.
    const double stop=806.-5.*ease((590.-x)/245.);
    const double roll=std::pow(ease((stop-y)/79.),1.+ease((640.-x)/220.));
    const double ledge=6.*roll*ease((999.-x)/151.);
    const double blend=600.+38.*ease((x-830.)/180.);
    const double draw=ease((x-315.)/170.)*mix(fold,ledge,ease((y-blend)/146.));
    // Taper towards the lamp before the outboard return. Leave room
    // at the striker and carry the shallow waist outside the axle gauge.
    const double leadIn=ease((x-325.)/100.)*ease((600.-x)/220.);
    const double front=leadIn*(.89+1.08*ease((494.-x)/81.))*ease((y-280.)/295.);
    const double waist=.65*ease((x-510.)/190.)*ease((940.-x)/170.)*ease((y-608.)/54.);
    const double aftTurn=ease((x-900.)/111.)*ease((1135.-x)/117.);
    const double tail=aftTurn*ease((y-633.)/75.);
    return draw+front*ease((760.-y)/135.)
               +waist*ease((750.-y)/90.)+tail*ease((744.-y)/62.);
}

void press(std::vector<Patch>& webs,const std::function<double(double,double)>& crown){
    // Leave a wider perimeter flange outboard of the two hinge pads.
    const auto extension=[](double x){return 19.*ease((x-662.)/298.);};
    const auto clampFrame=bonnetCatch::strikerFrame();
    const auto axis=clampFrame[2],origin=clampFrame[3];
    for(auto& web:webs){
        auto datum=web;
        for(size_t i=0;i<web.poles.size();++i)for(size_t j=0;j<web.poles[i].size();++j){
            auto& p=web.poles[i][j];
            double y=std::abs(p.y),z=crown(p.x,y);
            double step=extension(p.x)*ease((y-724.)/46.);
            // Carry the existing draw to the wider rim.
            if(step>0.){
                p.y=std::copysign(y+step,p.y);
                double raised=crown(p.x,y+step);
                p.z+=raised-z;z=raised;
            }
            datum.poles[i][j]={p.x,p.y,z};
        }
        densify(web);densify(datum);
        for(size_t i=0;i<web.poles.size();++i)for(size_t j=0;j<web.poles[i].size();++j){
            auto& p=web.poles[i][j];
            double y=std::abs(p.y),x=p.x;
            double mask=ease((x-206.)/67.)*ease((1009.-x)/64.)*ease((760.-y)/45.);
            mask*=1.-ease((396.-x)/88.)*ease((y-543.)/89.);
            auto skin=datum.poles[i][j].z;
            if(mask>0.)p.z=mix(p.z,skin-depth(x,y),mask);
            // The two inclined stamping pads on the loose panels face
            // the saddle. Keep the material under both ears in that plane.
            double dx=(x-origin.x)/clampFrame[0].x;
            double transition=pad({y-origin.y,dx},{0.,-9.},168.,214.,43.);
            if(transition<30.){
                double face=origin.z+(1.57-axis.x*(x-origin.x))/axis.z;
                p.z=mix(p.z,face,fill(transition,28.));
            }
            // Return the rim to the underside of the outer skin without
            // bridging the open cavity. Allow space for the hinge seats.
            double b=y/790.;
            double nose=fromLip(x,y);
            double tail=1062.+210.*b*b-x;
            double side=763.+27.*(x-327.)/945.+extension(x)-y;
            double perimeter=std::min({nose,tail,side*30./27.});
            p.z=mix(skin-2.88,p.z,ease((perimeter-4.)/26.));
            // Lower the inner wall beneath the deeper shoulder, clear
            // of the striker seats, the slotted rib and both hinge pads.
            const double inboard=495.+45.*ease((x-470.)/220.);
            const double outboard=695.+30.*ease((x-780.)/190.);
            p.z-=13.*ease((y-inboard)/55.)*ease((outboard-y)/70.)*ease((perimeter-30.)/65.);
            // Follow the skin across the side rib and flange. Keep the
            // lock saddle and the raked hinge seats on their datums.
            const double hinge=ease((x-900.)/84.)*ease((y-665.)/60.);
            const double start=365.-45.*ease((y-645.)/70.);
            const double follow=ease((y-510.)/42.)*ease((x-start)/44.);
            // Start the turn a little earlier at the slotted rib, then
            // return to the common ordinate at the perimeter flange.
            const double rib=5.*ease((y-665.)/50.)*ease((768.-y)/46.);
            p.z-=1.04*shoulderDraw(x,y+rib)*follow*(1.-hinge);
            for(const auto& seat:lidSeats){
                // Raked stamping between the upper hinge bracket and nut.
                double r=pad({x,y},{seat.x,seat.y},53.,44.,14.);
                double z=seat.face+.75+(x-seat.x)*seat.slope;
                p.z=mix(p.z,z,fill(r,11.));
            }
        }
    }
}

void apertures(std::vector<openings::Hole>& holes){
    for(double s:{-1.,1.}){
        for(auto [u,v]:bonnetCatch::strikerFixings){
            auto f=bonnetCatch::strikerFrame(u,v);
            auto p=f[3];p.y*=s;
            holes.push_back({p,f[2],3.68,16.,56});
        }
        holes.push_back({{690.,520.*s,939.},{0.,0.,1.},8.,105.,48});
        holes.push_back({{690.,636.*s,939.},{0.,0.,1.},4.1,105.,48});
    }
}
void windows(std::vector<openings::Slot>& slots){
    // Centre access and paired longitudinal slots in the two outboard ribs.
    auto slot=[&](double x,double y,double length,double width,double exponent){
        // Slightly crowned sides avoid long co-linear trim edges at the ribs.
        auto power=[&](double t){return std::abs(t)<1.e-10?0.:std::copysign(std::pow(std::abs(t),exponent),t);};
        Poly loop;
        for(int i=0;i<76;++i){
            double t=2*pi*i/76.;
            loop.emplace_back(.5*length*power(std::cos(t)),.5*width*power(std::sin(t)));
        }
        slots.push_back({{{x,y,895.},{0.,0.,1.}},loop,-136.,136.});
    };
    slot(355.,0.,57.,46.,.86);
    for(double s:{-1.,1.}){
        slot(650.,710.*s,59.,9.,.48);
        slot(753.,710.*s,56.,9.,.48);
    }
}
} // namespace p2::bonnet
