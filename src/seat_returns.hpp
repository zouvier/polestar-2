#pragma once
#include "p2/surface.hpp"

namespace p2::seat {
// Optional control sections for a native export of the new trim only.
struct CoverRun { std::string name; bool paired; Bands rows; };
using CoverSet=std::vector<CoverRun>;
CoverSet frontReturns();
CoverSet rearReturns();

// Follow the visible drop of the cushion, including its finger recess.
// Values are inset fractions of the individual gore, not material gauges.
// Keep the crown's seam graph intact. The pad is cut back inside this
// returned band so that a section through the lip still exposes air.
struct ReturnCut {
    double left=0.,nose=0.,right=0.;
    P inset(double u,double v,double amount=2.45)const{
        auto taper=[](double t,double cut){return cut>0.?cut*(1.-ease(t/(2.5*cut))):0.;};
        return {u+taper(u,left*amount)-taper(1.-u,right*amount),v+taper(v,nose*amount)};
    }

    template<class F>
    Solid skirt(int across,int along,const F& section,Bands* out=nullptr)const{
        Poly run;
        auto append=[&](P a,P b,int n){
            if(run.empty())run.push_back(a);
            for(int i=1;i<=n;++i){
                double t=double(i)/n;
                run.push_back(a+(b-a)*(.16*t+.42*(1.-std::cos(pi*t))));
            }
        };
        if(left)append({0.,1.},{0.,0.},along);
        if(nose)append({0.,0.},{1.,0.},across);
        if(right)append({1.,0.},{1.,1.},along);
        Net mesh;
        // Closed sweep. The ends are open towards the backing, with
        // the same rounded tuck at the lower edge on the inner wall.
        Loop previous;
        for(P p:run){
            Loop current;
            auto far=inset(p.x,p.y,1.53);
            auto edge=section(p.x,p.y),inner=section(far.x,far.y);
            double low=std::max(edge.under.z,inner.under.z)+1.35;
            double high=std::min(edge.show.z,inner.show.z)-3.69;
            if(high<=low)throw std::runtime_error("Shallow cushion return");
            for(P uv:Poly{{.08,0.},{0.,.045},{0.,.75},{.10,.90},{.27,.968},
                          {.59,1.},{1.53,1.},{1.24,.95},{1.06,.87},{1.,.74},{1.,.045},{1.,0.}}){
                auto q=inset(p.x,p.y,uv.x);
                auto top=section(q.x,q.y).show;
                current.emplace_back(top.x,top.y,mix(high,low,uv.y));
            }
            if(previous.empty()){
                for(size_t i=0;i<5;i++)
                    mesh.quad(current[i],current[11-i],current[10-i],current[i+1]);
            }else{
                for(size_t i=0;i<current.size();i++){
                    size_t j=(i+1)%current.size();
                    mesh.quad(previous[i],previous[j],current[j],current[i]);
                }
            }
            if(out)out->push_back(current);
            previous.swap(current);
        }
        for(size_t i=0;i<5;i++)mesh.quad(previous[i],previous[i+1],previous[10-i],previous[11-i]);
        return mesh.solid("Upholstery return");
    }
};
} // namespace p2::seat
