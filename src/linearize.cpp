#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2 {
namespace {
using Key=std::array<long long,3>;
Key position(V q){return {llround(q.x*1e6),llround(q.y*1e6),llround(q.z*1e6)};}
using Counts=std::vector<int>;
struct Grid {
    Counts u,v;
    explicit Grid(const Patch& p):u(p.spansU(),1),v(p.spansV(),1){}
};
// Number of steps needed to follow each knot interval. Ignore purely
// tangential acceleration so the long, nearly flat door faces remain light.
void divide(const Patch& p,bool along,Counts& steps,double target){
    int n=int(steps.size()),m=along?p.spansV():p.spansU();
    auto point=[&](double t,double h){return along?p.at(t,h):p.at(h,t);};
    for(int i=0;i<n;++i){
        double worst=0.,span=0.;
        for(int k=0;k<=m*2;++k){
            double h=k*.5;
            auto a=point(i,h),d=point(i+1,h)-a;
            double denom=dot(d,d);
            if(denom<=0.)throw std::logic_error("Zero span on "+p.name);
            span=std::max(span,denom);
            for(double t:{.25,.5,.75}){
                auto v=point(i+t,h)-a;
                auto miss=v-d*clamp(dot(d,v)/denom);
                worst=std::max(worst,dot(miss,miss));
            }
        }
        steps[i]=std::max({1,int(std::ceil(std::sqrt(std::sqrt(worst)/target))),
                             int(std::ceil(std::sqrt(span)/28.))});
        // A strongly nonuniform knot interval can bend near just one end.
        // Check the actual subchords, then increase only the offending row.
        if(steps[i]>1){
            for(int pass=0;pass<3;++pass){
                double miss=0.;
                for(int k=0;k<=m;++k){
                    V a=point(i,k);
                    for(int j=1;j<=steps[i];++j){
                        auto b=point(i+j/double(steps[i]),k),v=b-a;
                        auto d=point(i+(j-.5)/steps[i],k)-a;
                        d-=v*clamp(dot(d,v)/dot(v,v));
                        miss=std::max(miss,dot(d,d));
                        a=b;
                    }
                }
                if(miss<=sqr(target)*1.05)break;
                steps[i]=int(std::ceil(steps[i]*std::sqrt(std::sqrt(miss)/target)));
            }
        }
    }
}
void twists(const Patch& p,Grid& g,double target){
    for(int i=0;i<p.spansU();i++)for(int j=0;j<p.spansV();j++){
        auto a=p.at(i,j),b=p.at(i+1,j),c=p.at(i+1,j+1),d=p.at(i,j+1);
        auto q=cross(c-a,d-b);
        if(length(q)<1.e-9)continue;
        double twist=std::abs(dot((b+d)-(a+c),normalize(q)))*.25;
        auto& nx=g.u[i];auto& ny=g.v[j];
        while(nx*ny*target<twist){
            if((length(b-a)+length(c-d))*ny>(length(d-a)+length(c-b))*nx)++nx;
            else ++ny;
        }
    }
}
std::vector<double> parameters(const Counts& ns){
    std::vector<double> t;
    for(size_t i=0;i<ns.size();++i)
        for(int j=0;j<ns[i];j++)t.push_back(double(i)+j/double(ns[i]));
    t.push_back(double(ns.size()));
    return t;
}
struct Side{Counts* steps;bool reverse;};
struct Joint{Side here,other;};
std::vector<Grid> plan(const std::vector<Patch>& faces,double target){
    std::vector<Grid> grids;grids.reserve(faces.size());
    std::map<std::pair<Key,Key>,Side> sides;
    std::vector<Joint> joints;
    for(auto& p:faces){
        auto& g=grids.emplace_back(p);
        divide(p,true,g.u,target);
        divide(p,false,g.v,target);
        twists(p,g,target);
        auto bind=[&](V v0,V v1,Counts& steps){
            auto a=position(v0),b=position(v1);
            Side side{&steps,a>b};
            auto [it,fresh]=sides.emplace(std::minmax(a,b),side);
            if(!fresh){
                if(it->second.steps->size()!=steps.size())throw std::logic_error("Nonmatching spline intervals on "+p.name);
                joints.push_back({it->second,side});
                sides.erase(it);
            }
        };
        auto& a=p.poles.front();auto& b=p.poles.back();
        bind(a.front(),b.front(),g.u);bind(a.back(),b.back(),g.u);
        bind(a.front(),a.back(),g.v);bind(b.front(),b.back(),g.v);
    }
    if(!sides.empty())throw std::logic_error("Open adaptive patch group "+faces.front().name);
    // A change at one end of a patch constrains its opposite boundary,
    // possibly all the way around a closed window profile.
    bool change=true;
    while(change){
        change=false;
        for(auto [a,b]:joints){
            auto n=a.steps->size();
            for(size_t i=0;i<n;++i){
                auto& x=a.steps->at(i);
                auto& y=b.steps->at(a.reverse==b.reverse?i:n-i-1);
                if(x!=y){x=y=std::max(x,y);change=true;}
            }
        }
    }
    return grids;
}
} // namespace
Solid adaptiveBand(const std::vector<Patch>& faces,double target,Loop* hems){
    if(faces.empty()||!(target>0.))throw std::invalid_argument("Invalid adaptive sheet");
    auto grids=plan(faces,target);
    Net output;
    for(size_t h=0;h<faces.size();++h){
        auto& p=faces[h];
        const auto us=parameters(grids[h].u),vs=parameters(grids[h].v);
        Loop prev;
        for(size_t i=0;i<us.size();i++){
            Loop row;row.reserve(vs.size());
            for(size_t j=0;j<vs.size();j++){
                auto v=p.at(us[i],vs[j]);
                row.push_back(v);
                if(hems&&p.name=="Return")hems->push_back(v);
                if(i&&j){
                    auto a=prev[j-1],b=row[j-1],c=v,d=prev[j];
                    if(dot(c-a,c-a)<=dot(d-b,d-b))output.quad(a,b,c,d,p.flip);
                    else output.quad(b,c,d,a,p.flip);
                }
            }
            prev=std::move(row);
        }
    }
    return output.solid(faces.front().name);
}
} // namespace p2
