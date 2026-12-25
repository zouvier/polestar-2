#include "p2/scuttle.hpp"
// Differential checks on the untrimmed, paired design surfaces. Use the
// analytic derivatives of clamped cubic B-splines. The mesh and STEP checks
// separately inspect the trim topology and actual exchange solids.
#include "p2/closures.hpp"
#include "p2/entry.hpp"
#include "p2/floor.hpp"
#include "p2/rear_wall.hpp"
#include "p2/wheelhouses.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
struct Basis {
    int first;
    std::array<double,4> w{},d{};
    Basis(int n,double t):first(std::min(int(t),n-1)){
        // Carry the four unit coefficients and their derivatives through
        // de Boor. At the ends take the interior one-sided value.
        double p[4][4]{},q[4][4]{};
        for(int i=0;i<4;++i)p[i][i]=1.;
        for(int r=1;r<=3;++r)for(int i=3;i>=r;--i){
            double a=std::max(0,first+i-3),b=std::min(n,first+i+1-r);
            double u=(t-a)/(b-a);
            for(int j=0;j<4;++j){
                q[i][j]=mix(q[i-1][j],q[i][j],u)+(p[i][j]-p[i-1][j])/(b-a);
                p[i][j]=mix(p[i-1][j],p[i][j],u);
            }
        }
        std::copy_n(p[3],4,w.begin());
        std::copy_n(q[3],4,d.begin());
    }
};
struct Jet {V x{},u{},v{};};
Jet sample(const Patch& f,const Basis& a,const Basis& b){
    Jet j;
    for(int i=0;i<4;++i)for(int k=0;k<4;++k){
        V p=f.poles[a.first+i][b.first+k];
        j.x+=p*(a.w[i]*b.w[k]);j.u+=p*(a.d[i]*b.w[k]);j.v+=p*(a.w[i]*b.d[k]);
    }
    return j;
}
std::vector<Basis> stations(int n,int div){
    std::vector<Basis> items;
    for(int k=0;k<=n*div;++k)items.emplace_back(n,double(k)/div);
    return items;
}
double checkedCosine(V normal,V axis){
    double scale=length(normal)*length(axis);
    if(!(scale>1.e-15))return -2.;
    return dot(normal,axis)/scale;
}
// A ruled interpolation between corresponding points on two patches
// has a Jacobian quadratic in depth. Find the actual minimum along each
// tested ray, including the interior stationary point when it exists.
double local(const Jet& a,const Jet& b,double sign){
    auto mid=(b.x-a.x)*sign,du=b.u-a.u,dv=b.v-a.v;
    V base=cross(a.u,a.v),end=cross(b.u,b.v);
    double low=std::min(checkedCosine(base,mid),checkedCosine(end,mid));
    double m=dot(cross(du,dv),mid);
    double n=dot(end-base,mid)-m;
    if(m>0.&&n<0.&&-n<2.*m){
        double t=-n/(2.*m);
        low=std::min(low,checkedCosine(cross(a.u+t*du,a.v+t*dv),mid));
    }
    return low;
}
void selfTest(){
    Jet a{{0.,0.,0.},{1.,0.,0.},{0.,1.,0.}};
    Jet b{{0.,0.,1.},{-3.,0.,0.},{0.,-1.,0.}};
    if(local(a,b,1.)>=0.)throw std::logic_error("Missed internal fold between positive endpoints");
    b.u=a.u;b.v=a.v;
    if(local(a,b,1.)!=1.||local(a,b,-1.)>=0.)throw std::logic_error("Orientation test failed");
}
struct Stats{
    double worst=2.,u{},v{};
    V point{};
    size_t probes{},bad{},surface{},pairs{},caps{};
    void take(double q,V p,size_t k,double x,double y){
        ++probes;
        if(!(q>0.))++bad;
        if(q<worst){worst=q;point=p;surface=k;u=x;v=y;}
    }
};
void inspect(const Patch& front,const Patch* back,size_t index,int div,Stats& result){
    double sign=1.;
    int n=front.spansU(),m=front.spansV();
    if(back){
        if(back->spansU()!=n||back->spansV()!=m)throw std::runtime_error("Incompatible skins");
        Basis u(n,n*.5),v(m,m*.5);
        auto a=sample(front,u,v),b=sample(*back,u,v);
        sign=dot(cross(a.u+b.u,a.v+b.v),b.x-a.x)>0.?1.:-1.;
        ++result.pairs;
    }else ++result.caps;
    auto us=stations(n,div),vs=stations(m,div);
    for(size_t i=0;i<us.size();++i)for(size_t j=0;j<vs.size();++j){
        auto a=sample(front,us[i],vs[j]);
        double u=double(i)/div,v=double(j)/div;
        if(i%61==0&&j%17==0&&length(a.x-front.at(u,v))>1.e-8)
            throw std::logic_error("Spline evaluation disagreement");
        double q;
        if(back)q=local(a,sample(*back,us[i],vs[j]),sign);
        else{
            double scale=length(a.u)*length(a.v);
            q=scale>1.e-14?length(cross(a.u,a.v))/scale:-2.;
        }
        result.take(q,a.x,index,u,v);
    }
}
struct Audit{
    int div;
    Json reports=Json::array();
    size_t probes{},bad{},pairs{},caps{};
    void test(const std::string& section,const BodyPanel& panel){
        const auto& fs=panel.faces;
        size_t n=0;
        while(n<fs.size()&&fs[n].name.starts_with("Skin "))++n;
        if(!n&&fs.size()==6&&fs[2].name.ends_with(" edge 0"))n=1;
        if(n*2>fs.size())throw std::runtime_error("Missing inner for "+panel.name);
        Stats measure;
        for(size_t j=0;j<n;++j)inspect(fs[j],&fs[j+n],j,div,measure);
        for(size_t j=2*n;j<fs.size();++j)inspect(fs[j],nullptr,j,div,measure);
        auto p=measure.point;
        reports.push_back({{"name",panel.name},{"group",section},{"paired",measure.pairs},
            {"other_surfaces",measure.caps},{"stations",measure.probes},{"failed",measure.bad},
            {"min_normalized",measure.worst},{"face_index",measure.surface},{"uv",{measure.u,measure.v}},
            {"point_mm",{p.x,p.y,p.z}}});
        probes+=measure.probes;bad+=measure.bad;pairs+=measure.pairs;caps+=measure.caps;
        if(measure.bad)std::cerr<<reports.back().dump()<<'\n';
    }
    void group(const std::string& section,const std::vector<BodyPanel>& panels){
        for(const auto& panel:panels)test(section,panel);
    }
};
}
int main(int argc,char** argv) try{
    selfTest();
    Audit a{argc>1?std::stoi(argv[1]):3};
    if(a.div<1||a.div>64||argc>3)throw std::invalid_argument("Usage: p2_sheets [divisions 1..64] [report.json]");
    auto skin=buildSkin();
    a.group("outside",bodyPanelPatches(skin));a.group("closures",closureBackingPatches(skin));
    auto frames=upperFramePatches(skin),inners=innerDoorPatches(skin);
    a.group("frames",frames);a.group("inners",inners);
    a.group("moving seal",doorWeatherstrips(inners,frames));
    a.group("aperture returns",shutFaces(inners,frames));
    a.group("structure",structurePatches(skin));a.group("optics",opticalPatches(skin));
    a.group("glass",glazingPatches(skin));a.group("cladding",claddingPatches(skin));
    a.group("hatch",hatchAperture());a.group("hatch-trim",hatchTrimPatches());
    a.group("fascias",fasciaPatches(skin));a.group("inserts",insertPatches(skin));
    a.group("compartments",compartmentPatches(skin));a.group("pillars",pillarAppliques(skin));
    a.group("shields",rearShields());a.group("liners",wheelLiners());
    a.group("cowl",scuttle::pressings());
    a.group("carriers",cradlePatches());a.group("ends",endRails());
    for(auto& e:entry::pressings())a.test("trim",e.sheet);
    for(bool front:{false,true})a.group("wheelhouses",housing::stampings(front));
    a.group("rear closing panel",rear::wall());a.group("rear floor",cabin::rearDeck());a.test("cargo",cabin::lowerTub());
    a.test("floor",cabin::floor());a.test("floor",cabin::floor(true));
    std::cout<<a.reports.size()<<" sheets, "<<a.pairs<<" paired faces, "<<a.caps<<" other surfaces, "
             <<a.probes<<" stations, "<<a.bad<<" failures\n";
    if(argc>2)writeJson(argv[2],{{"intervals_per_span",a.div},{"stations",a.probes},{"bad",a.bad},
        {"paired",a.pairs},{"other_surfaces",a.caps},{"checks",a.reports},
        {"scope","Pre-trim digital surfaces only. Signed Jacobian tests on paired grids and tangent regularity on other patches. Sampling cannot prove global regularity or verify physical fit."}});
    if(a.reports.empty()||!a.pairs||!a.caps||a.bad)return 1;
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
