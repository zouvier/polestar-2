#include "p2/inflation.hpp"
#include <manifold/polygon.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2::inflation {
namespace {
// Lateral position is measured from the wheel centre. crown rows
// carry the shift, depth and duty fraction of their transverse sipes.
struct Row {
    double r,y,phase=0.,depth=0.,width=.09;
    bool shoulder=false;
};
constexpr int blocks=68,samples=8,count=blocks*samples;
double printed(double b,double t){return b-.42-1.26*sqr((t-.436)/.195);}
double flatten(double z,double radius){
    double drop=352.-Car::centerZ;
    return z+drop*ease((-z-(radius-55.))/55.);
}
// The shoulder turns on winding mould grooves. Axial stations on the
// lettering strip and liner stay circular, with no twisting at the bead.
V point(int i,const Row& row){
    int cycle=i/samples,k=i%samples;
    double phase=double(i)/count;
    double dent=0.;
    if(row.shoulder){
        // A repeat divides the circumference into four equal sectors.
        // Within each sector vary the pitch of the visible tread blocks.
        auto tick=[](int j){return j+.079*std::sin(2.*pi*(j%17)*6./17.);};
        double l=tick(cycle),h=tick(cycle+1),w=row.width;
        std::array<double,samples> at{0.,.245-w*.5,.245-w*.35,.245+w*.35,.245+w*.5,.477,.666,.833};
        phase=(mix(l,h,at[k])+row.phase)/blocks;
        if(k==2||k==3)dent=row.depth;
    }
    P q=polar(row.r-dent,phase*2.*pi);
    return {q.x,row.y,q.y};
}
std::vector<Row> shoulder(const Wheel& w,bool stock){
    double a=w.half(),b=w.casingWidth(stock)*.5,r=w.rimRadius(),R=w.radius(),h=R-r;
    return {{r+14.,a+3.9},{r+15.,a+4.98},{r+16.35,a+5.83},
            {r+.221*h,mix(a+5.83,b-2.8,.61)},
            {r+.251*h,b-2.49},{r+.256*h,b-2.03},{r+.262*h,b-1.67},
            {r+.266*h,b-1.79},{r+.272*h,b-1.44},
            {r+.278*h,printed(b,.278)},{r+.623*h,printed(b,.623)},
            {r+.629*h,b-.44},{r+.635*h,b},{r+.641*h,b-.27},{r+.648*h,b-1.72},
            {r+.661*h,b-2.07},{r+.672*h,b-1.98},{r+.68*h,b-2.65}};
}
void paintSide(Net& net,const Wheel& w,bool stock,const Row& inner,const Row& outer){
    double r=w.rimRadius(),h=w.radius()-r,b=w.casingWidth(stock)*.5;
    auto raised=[&](P p,double dy){
        double t=(length(p)-r)/h;
        return V{p.x,printed(b,t)+dy,p.y};
    };
    auto loop=[](const Row& row){
        Poly result;
        for(int i=0;i<count;i++){
            V v=point(i,row);
            result.push_back({v.x,v.z});
        }
        return result;
    };
    auto rim=loop(inner);
    std::reverse(rim.begin(),rim.end());
    manifold::Polygons casing{loop(outer),rim},ink=legend(w,stock);
    // The sampled perimeter is shared across the section seam. Split
    // long edges of each planar triangle before bending onto the wall.
    auto face=[&](const manifold::Polygons& path,double d){
        Poly all;
        for(auto& q:path)all.insert(all.end(),q.begin(),q.end());
        auto split=[&](auto&& self,P a,P b,P c)->void{
            double u=length(a-b),v=length(b-c),z=length(c-a);
            if(std::max({u,v,z})>6.4){
                if(v>u&&v>=z){P m=(b+c)*.5;self(self,b,m,a);self(self,m,c,a);}
                else if(z>u){P m=(a+c)*.5;self(self,c,m,b);self(self,m,a,b);}
                else {P m=(a+b)*.5;self(self,a,m,c);self(self,m,b,c);}
                return;
            }
            auto at=[&](P p){
                double t=length(p);
                if(std::abs(t-inner.r)<1.e-7)return V{p.x,inner.y,p.y};
                if(std::abs(t-outer.r)<1.e-7)return V{p.x,outer.y,p.y};
                return raised(p,d);
            };
            net.quad(at(a),at(c),at(b),at(a));
        };
        for(auto t:manifold::Triangulate(path,-1.,false))
            split(split,all[t.x],all[t.y],all[t.z]);
    };
    for(auto& island:ink){
        Poly line;
        for(size_t i=0;i<island.size();i++){
            auto a=island[i],b=island[(i+1)%island.size()];
            if(length(a)<inner.r+.33||length(a)>outer.r-.33)
                throw std::runtime_error("Sidewall mark exceeds its annular band");
            int k=int(std::ceil(length(b-a)/5.2));
            for(int j=0;j<k;j++)line.push_back(a+(b-a)*(double(j)/k));
        }
        island=std::move(line);
        for(size_t i=0;i<island.size();i++){
            P a=island[i],b=island[(i+1)%island.size()];
            net.quad(raised(a,0.),raised(a,.39),raised(b,.39),raised(b,0.));
        }
        casing.emplace_back(island.rbegin(),island.rend());
    }
    face(casing,0.);face(ink,.39);
}
} // namespace
Solid casing(const Wheel& w,bool stock){
    double b=w.section*.5,r=w.rimRadius(),R=w.radius();
    std::vector<Row> rows;
    for(P p:innerLiner(w,stock))rows.push_back({p.x,p.y});
    auto side=shoulder(w,stock);
    size_t panel=rows.size()+9;
    rows.insert(rows.end(),side.begin(),side.end());
    // Preserve a distinct outer shoulder, longitudinal channels, sipes
    // and inner staggered blocks. Marketed new depth on the POL summer
    // fitment is 9/32 inch. Other dimensions are styling estimates.
    const double depth=stock?9.*inch/32.:6.7;
    auto tread=[&](double y,double drop,double slide,double notch,double width=.086){
        rows.push_back({R-drop,y,slide,notch,width,true});
    };
    auto flute=[&](double y,double width,double d,double phase,double cut){
        double q=.86*sqr(y/99.);
        tread(y+width*.5,q,phase,cut);
        tread(y+width*.5-1.17,q+d,phase,0.);
        tread(y-width*.5+1.17,q+d,phase,0.);
        tread(y-width*.5,q,phase,cut);
    };
    tread(b-3.34,22.9,.235,.32);
    tread(b-4.64,17.,.203,1.86);
    tread(b-7.37,11.,.163,3.72);
    tread(b-12.4,5.87,.136,4.46);
    tread(b-17.6,3.07,.107,5.15);
    tread(b-23.3,1.5,.086,5.82);
    tread(b-29.,.91,.067,6.17);
    tread(79.,.66,.025,6.38);
    flute(61.,stock?5.34:7.7,depth,0.,5.81);
    tread(50.,.24,.019,5.1,.073);
    tread(40.,.15,.065,4.52,.066);
    tread(37.,.13,.074,.0,.064);
    flute(21.,9.35,depth,.14,0.);
    tread(0.,0.,0.,0.);
    flute(-18.5,9.7,depth,.02,0.);
    tread(-25.,.1,.06,4.16,.068);
    tread(-34.6,.22,.176,4.45,.069);
    tread(-35.82,.244,.191,4.77);
    if(stock){
        tread(-36.66,.25+5.55,.21,0.);
        tread(-38.15,.25+5.55,.52,0.);
    }
    tread(-39.12,.265,.65,4.25,.073);
    tread(-47.42,.291,.713,4.36,.072);
    tread(-48.9,.3,.725,0.,.073);
    flute(-57.,8.41,depth,.76,0.);
    tread(-66.,.37,.78,0.);
    tread(-67.28,.41,.8,4.2,.071);
    tread(-79.,.6,.793,5.43,.065);
    tread(-b+29.,.92,.734,6.21,.077);
    tread(-b+22.,1.76,.696,5.47,.08);
    tread(-b+16.,3.72,.645,4.75);
    tread(-b+11.,6.81,.61,3.89);
    tread(-b+7.,11.39,.54,2.25);
    tread(-b+4.2,18.,.48,.43);
    tread(-b+3.5,23.05,.33,0.);
    for(auto it=side.rbegin();it!=side.rend();++it){
        rows.push_back({it->r,-it->y});
        if(it->r==side[10].r)rows.push_back({r+.436*(R-r),-.5*w.casingWidth(stock)});
    }
    Net rubber;
    paintSide(rubber,w,stock,rows[panel],rows[panel+1]);
    for(size_t j=0;j<rows.size();++j){
        if(j==panel)continue;
        auto& here=rows[j];
        auto& next=rows[(j+1)%rows.size()];
        for(int i=0;i<count;i++){
            int k=(i+1)%count;
            rubber.quad(point(i,here),point(k,here),point(k,next),point(i,next));
        }
    }
    auto tyre=rubber.solid("Tyre casing").Warp([=](V& q){q.z=flatten(q.z,R);});
    if(tyre.Genus()!=1){
        throw std::runtime_error("Casing topology "+std::to_string(tyre.Genus())+" shells "+std::to_string(tyre.Decompose().size()));
    }
    return tyre;
}
Poly acousticStrip(const Wheel& w){
    // Polyurethane band beneath the tread in the chosen POL option.
    // Width, thickness, corner relief and uninterrupted circumference
    // are assumed. The nominal bond line is a .42 mm modelling relief.
    double r=w.radius(),b=w.section*.5;
    return {{r-17.32,-b+83.},{r-17.32,b-83.},{r-17.90,b-46.},{r-18.25,b-45.25},
            {r-34.6,b-46.8},{r-36.55,b-48.9},{r-36.9,b-51.},
            {r-36.9,-b+51.},{r-36.55,-b+48.9},{r-34.6,-b+46.8},
            {r-18.25,-b+45.25},{r-17.90,-b+46.}};
}
Solid foam(const Wheel& w){
    return revolved(acousticStrip(w),count).Warp([=](V& p){p.z=flatten(p.z,w.radius());});
}
} // namespace p2::inflation
