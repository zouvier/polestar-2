#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

// The loose 31662571 is one long bonded loop. The door carries this
// moulding while the aperture strip remains on the body. Provisional
// section and set, no compression analysis or water exclusion claim.
namespace p2 {
namespace {
struct Seat {
    V p,n;            // mounting face and local outward normal
    double height=13.,half=5.2,lift=.93;
};
using Rail=std::vector<Seat>;
Seat blend(Seat a,Seat b,double t){
    return {a.p+(b.p-a.p)*t,normalize(a.n+(b.n-a.n)*t),
            mix(a.height,b.height,t),mix(a.half,b.half,t),mix(a.lift,b.lift,t)};
}
double table(const Poly& knots,double u){
    for(size_t i=1;i<knots.size();++i){
        P a=knots[i-1],b=knots[i];
        if(u<=b.x)return mix(a.y,b.y,ease((u-a.x)/(b.x-a.x)));
    }
    return knots.back().y;
}
// Project a tape line onto the actual clamped splines. A station is
// measured in the original hem intervals, before knot refinement.
Seat on(const BodyPanel& part,bool high,double u,double v){
    auto f=&part.faces[high?1:0];
    u*=high?8.:4.;
    if(!high)for(int i=1;i<4&&u>f->spansU();++i){
        u-=f->spansU();
        f=&part.faces[i];
    }
    constexpr double e=.0004;
    V du=f->at(std::min(u+e,double(f->spansU())),v)-f->at(std::max(0.,u-e),v);
    V dv=f->at(u,v+e)-f->at(u,v-e);
    return {f->at(u,v),normalize(cross(dv,du))};
}
Rail path(bool front,const BodyPanel& inner,const BodyPanel& sash){
    Rail rail;
    // The hinge-side run passes inside the two leaves and stay. On
    // the opposite edge it runs outboard of the catch and striker.
    const Poly low=front?Poly{{0,3.89},{.7,4.08},{6.6,4.08},{8.2,3.84},
        {20.75,3.37},{22.,3.65},{23.8,3.32},{25.2,3.32},{27.,3.8},{38.,3.89}}:
        Poly{{0.,3.88},{.65,4.16},{6.35,4.16},{7.4,3.76},{22.4,2.17},
        {24.,3.58},{26.3,3.35},{27.6,3.11},{28.3,3.28},{30.,3.75},{41.,3.88}};
    const Poly upper=front?Poly{{2.96,2.52},{3.88,2.19},{5.,2.38},{10.,2.36},
        {12.,2.69},{14.,2.72},{16.65,3.18}}:
        Poly{{.33,2.75},{3.5,2.67},{5.8,2.30},{10.,2.28},{12.,1.93},
             {14.,2.03},{15.,2.32},{16.65,3.04}};
    auto sweep=[&](bool high,double first,double last){
        int count=int(std::ceil((last-first)*20));
        for(int i=0;i<=count;++i){
            double u=mix(first,last,double(i)/count);
            auto q=on(high?sash:inner,high,u,table(high?upper:low,u));
            if(!front&&high){
                q.height=table({{0,13.},{10.38,13.},{11.88,6.7},{13.24,4.4},
                                {14.45,2.9},{15.05,3.52},{15.79,11.},{16.7,10.}},u);
                q.half-=1.40*ease((u-10.58)/1.43)*ease((15.86-u)/.96);
                q.lift-=.50*ease((u-11.)/1.57)*ease((15.9-u)/1.);
            }
            rail.push_back(q);
        }
    };
    sweep(false,0.,front?8.06:7.17);
    // Form the four short crossovers on the sash feet at the belt.
    if(front)rail.insert(rail.end(),{
        {{1453.27,778.1,875.},{-.803,-.60,.04}},
        {{1457.63,781.85,892.},{-.75,-.67,.2}},
        {{1460.98,790.22,918.},{-.74,-.68,.08}},
        {{1459.64,790.68,938.},{-.76,-.65,0.}},
        {{1457.51,789.86,954.},{-.72,-.72,0.}},
        {{1457.76,790.53,964.},{-.59,-.82,-.32}},
        {{1457.42,788.08,973.},{-.34,-.92,-.33}},
        {{1455.37,772.,989.},{-.11,-.83,-.6}},
        {{1458.,764.14,1000.},{0.,-.72,-.69}}
    });
    else rail.insert(rail.end(),{
        {{2541.,777.,917.},{-.84,-.55,.19}},
        {{2541.3,783.09,932.},{-.75,-.66,.21}},
        {{2539.,792.,954.},{-.48,-.87,.17}},
        {{2538.,795.15,975.},{-.31,-.95,.01}},
        {{2538.,791.73,988.},{-.24,-.98,-.1}},
        {{2539.,790.56,1008.},{-.11,-.99,0.}},
        {{2539.,795.41,1017.},{-.01,-.975,-.18}},
        {{2539.,791.03,1029.},{-.01,-.96,-.26}}
    });
    sweep(true,front?2.96:.33,16.65);
    if(front)rail.insert(rail.end(),{
        {{2435.,790.25,1024.},{.05,-.98,-.18}},
        {{2433.,798.65,1013.},{.12,-.96,-.26}},
        {{2428.,795.6,1001.},{.22,-.98,-.02}},
        {{2420.,792.22,988.},{.34,-.94,-.11}},
        {{2412.8,791.6,973.},{.45,-.89,-.02}},
        {{2400.4,790.72,954.},{.57,-.83,-.22}},
        {{2389.92,788.07,931.},{.69,-.72,-.22}},
        {{2384.77,789.95,908.},{.78,-.62,-.15}}
    });
    else rail.insert(rail.end(),{
        {{3399.,740.2,1135.},{.01,-.92,-.39},12.},
        {{3393.,745.3,1122.},{.01,-.96,-.28},12.},
        {{3392.,745.79,1113.},{.01,-.96,-.28},12.},
        {{3392.,742.35,1104.},{.01,-.99,.10},9.},
        {{3392.,738.59,1088.},{.06,-.987,.04},6.8},
        {{3393.,741.2,1078.},{.21,-.95,-.23},6.8},
        {{3395.29,749.51,1056.},{.44,-.83,-.34},10.2},
        {{3396.60,763.52,1029.},{.55,-.78,-.27},13.},
        {{3399.79,780.48,998.},{.61,-.76,-.28},13.}
    });
    sweep(false,front?20.75:22.4,front?38.:41.);
    // Keep the underside of the bonding tape clear around the tight
    // lower return and where the thin joining pieces overlap at the belt.
    for(auto& q:rail){
        auto seat=[&](double x,double z,double span,double lift){
            q.lift+=lift*ease((span-length(P{q.p.x-x,q.p.z-z}))/(.71*span));
        };
        if(front){
            seat(1439.,373.,32.,.58);
            seat(1459.,940.,15.,.56);
            seat(2414.,979.,13.,.61);
            seat(2436.,1030.,18.,.97);
        }else{
            seat(2498.,368.,32.,1.36);
            seat(2538.,997.,45.,.72);
            seat(2542.,1064.,21.,.38);
            seat(3393.,1077.,15.,.47);
            seat(3396.,1042.,38.,.66);
        }
    }
    return rail;
}
Rail uniform(const Rail& rail){
    std::vector<double> lengthAt{0.};
    for(size_t i=1;i<rail.size();++i)lengthAt.push_back(
        lengthAt.back()+length(rail[i].p-rail[i-1].p));
    double run=lengthAt.back();
    int n=4*int(std::ceil(run/28.));
    size_t i=1;
    Rail samples;
    for(int j=0;j<n;++j){
        double d=run*j/n;
        while(i+1<rail.size()&&lengthAt[i]<d)++i;
        samples.push_back(blend(rail[i-1],rail[i],(d-lengthAt[i-1])/(lengthAt[i]-lengthAt[i-1])));
    }
    return samples;
}
BodyPanel rubber(const std::string& label,const Rail& data,bool bond){
    // A separate strip represents the adhesive bed visible on the loose
    // service part. The development liner is removed in the assembled car.
    const Poly tape{{-.95,0.},{-.996,.17},{-1.,.84},{-.95,1.},{-.64,1.},{.64,1.},
                     {.95,1.},{1.,.84},{.996,.17},{.95,0.},{.64,0.},{-.64,0.}};
    // Open slit on the trailing wall. The cavity and the retaining
    // foot are swept as a single return. The two lips do not intersect.
    const Poly bulb{{-.88,.00},{-.93,.00},{-.93,.06},{-.88,.13},{-.65,.14},
        {-.63,.21},{-.89,.32},{-1.,.48},{-.98,.69},{-.82,.88},{-.43,.988},
        {.02,1.02},{.55,.97},{.85,.86},{1.,.68},{1.,.54},
        {.94,.52},{.79,.52},{.76,.64},{.65,.78},{.39,.86},{0.,.91},
        {-.41,.87},{-.66,.77},{-.77,.59},{-.73,.41},{-.57,.30},
        {-.33,.24},{.2,.24},{.52,.26},{.70,.32},{.76,.42},{.90,.43},
        {.99,.40},{.91,.26},{.67,.18},{.72,.13},{.93,.13},{.94,.04},{.88,0.}};
    const auto& section=bond?tape:bulb;
    int n=int(data.size());
    Bands bands(section.size());
    for(int i=0;i<n;++i){
        auto q=data[i];
        auto t=normalize(data[(i+1)%n].p-data[(i+n-1)%n].p);
        auto w=normalize(cross(t,q.n)),h=cross(w,t);
        for(size_t j=0;j<section.size();++j){
            auto a=section[j];
            double level=bond?q.lift-std::min(q.lift,.93)*(.54-.336*a.y):q.lift+q.height*a.y;
            bands[j].push_back(q.p+h*level+w*(a.x*q.half*(bond?.58:1.)));
        }
    }
    std::vector<Bands> quadrants;
    for(int k=0;k<4;++k){
        auto& quad=quadrants.emplace_back();
        for(int i=0;i<n;++i){
            Loop ring;
            for(auto& row:bands)ring.push_back(row[i]);
            auto points=clampedInterval(ring,int(k*section.size()/4),int((k+1)*section.size()/4));
            if(!i)quad.resize(points.size());
            for(size_t j=0;j<points.size();++j)quad[j].push_back(points[j]);
        }
    }
    return {label,rolledBand(label,quadrants)};
}
// Opposing folded seats. Locations are normalized perimeter stations,
// moving up the hinge side and back along the sill. The offset table is
// a nominal draw away from the bulb, not a stamping or weld schedule.
struct Zone {const char* label;int start,end;double angle,lip;Poly draw;};
using Cuts=std::vector<Zone>;
const Cuts lead{
    {"hinge",0,174,.51,.1,{{0,5},{11,16},{18,23.5},{26,24},{40,33},{79,51.6},{120,49.4},{137,37},{153,12},{168,5}}},
    {"rake",174,410,-.78,-.8,{{174,4},{192,18},{205,23.2},{228,20.6},{259,17.4},{280,15.4},{320,14.8},{352,13.96},{380,8.8},{410,7.2}}},
    {"header",410,535,-.68,-.8,{{410,7.4},{434,8.75},{460,10.4},{493,13.12},{510,8.1},{520,4.2},{535,3.2}}},
    {"upper lock",535,638,-.52,-.05,{{535,3.1},{544,6.5},{554,20.6},{572,24.1},{594,26.3},{614,22.2},{628,9},{638,4}}},
    {"lower lock",638,844,.62,.13,{{638,3.5},{652,4.5},{680,24.},{697,24.},{709,1.75},{731,1.75},{741,5.2},{769,4.5},{784,18},{801,22},{820,27},{837,10},{844,3.4}}},
    {"sill",844,1088,1.10,-.78,{{844,4.},{858,12},{888,13},{917,11.3},{954,11.28},{985,10.52},{1008,9.15},{1021,9.01},{1035,8.2},{1064,7.7},{1076,5.2},{1088,3.8}}}
};
const Cuts trail{
    {"hinge",0,176,.66,.15,{{0,2.7},{10,10.},{39,30.2},{79,32.5},{98,29},{120,19.},{144,18.},{160,10},{176,4}}},
    {"upper hinge",176,302,-.46,-.06,{{176,3.7},{194,3.6},{210,19.6},{221,26},{238,26.45},{266,21.8},{279,11.3},{286,3.1},{302,2.7}}},
    {"header",302,509,-.76,-.8,{{302,2.55},{314,2.7},{326,7.4},{369,6.75},{413,5.72},{461,4.97},{482,3.23},{501,2.1},{509,1.60}}},
    {"quarter",564,620,-.31,-.11,{{564,1.53},{568,1.72},{575,5.9},{581,8.95},{597,10.4},{606,6.7},{612,2.4},{620,2.0}}},
    {"haunch",629,668,-.41,-.11,{{629,1.86},{635,3.86},{643,8.94},{651,17.3},{660,26.},{668,14.}}},
    {"lock",668,737,.51,-.44,{{668,12.},{681,16.4},{699,10.8},{714,12.6},{729,21.2},{737,12.}}},
    {"arch",737,878,.53,.16,{{737,8.3},{748,4.8},{758,5.1},{782,5.1},{792,9.1},{810,21.8},{822,30.1},{848,32.8},{862,22.},{878,4.}}},
    {"sill",878,1024,1.23,-.9,{{878,4.1},{892,9.6},{914,10.9},{955,10.3},{980,10.45},{997,10.3},{1010,8.},{1024,3.5}}}
};
Rail seats(bool front,const std::vector<BodyPanel>& inners,const std::vector<BodyPanel>& frames){
    std::string name=front?"Front door":"Rear door";
    auto find=[](const auto& group,const std::string& title)->const BodyPanel&{
        for(auto& p:group)if(p.name==title)return p;
        throw std::logic_error("Missing seal bed on "+title);
    };
    return uniform(path(front,find(inners,name+" inner pressing R"),find(frames,name+" sash inner garnish R")));
}
void pair(std::vector<BodyPanel>& out,BodyPanel body){
    out.push_back(body);
    body.name.back()='L';
    for(auto& f:body.faces){
        f.flip=!f.flip;
        for(auto& row:f.poles)for(auto& p:row)p=mirrorY(p);
    }
    out.push_back(std::move(body));
}
BodyPanel shut(bool front,Zone z,const Rail& path){
    auto name=(front?"Front ":"Rear ")+std::string(z.label)+" shut face R";
    Patch face{name,{},false},inside{name+" back",{},true};
    int n=int(path.size());
    double scale=n/(front?1088.:1024.);
    auto at=[&](double j){
        double u=j*scale+n;
        return blend(path[int(u)%n],path[(int(u)+1)%n],u-std::floor(u));
    };
    int count=(z.end-z.start+1)/2;
    for(int i=0;i<=count;++i){
        double j=mix(z.start+.23,z.end-.23,double(i)/count);
        auto q=at(j);
        double fillet=front?ease((12.-std::abs(j-644.))/7.):0.;
        double smooth=front?0.:std::max({ease((21.-std::abs(j-190.))/12.),ease((18.-std::abs(j-618.))/12.),
                                        ease((18.-std::abs(j-639.))/12.)});
        double radius=2.+5.*fillet+4.1*smooth;
        V t=normalize(at(j+radius).p-at(j-radius).p);
        V w=normalize(cross(t,q.n+(at(j+5.).n+at(j-5.).n)*(.55*smooth))),h=cross(w,t);
        double pocket=front?0.:1.33*ease((13.-std::abs(j-191.))/8.);
        V p=q.p+h*(q.lift+q.height*1.013+.51+1.25*fillet+pocket+.13*smooth);
        double f=front?0.:std::max(ease((j-486.)/17.)*ease((518.-j)/8.)+.40*ease((j-546.)/12.)*ease((580.-j)/15.),ease((j-606.)/14.)*ease((646.-j)/11.));
        auto& a=face.poles.emplace_back();
        auto& b=inside.poles.emplace_back();
        // Form a shallow gutter, descending web and short return flange.
        double r=table(z.draw,j);
        double width=1.-.56*f-.25*fillet;
        // Taper the folded lip behind the front striker. The seal path
        // and its rubber cross section remain fixed.
        if(front)width-=.47*ease((j-701.)/9.)*ease((738.-j)/8.);
        if(!front&&j>265.&&j<324.)width-=.45*ease((26.-std::abs(j-298.))/13.);
        int sign=z.angle>0?1:-1;
        P root{6.8*width,0.};
        P dir{std::abs(z.angle),1.};
        P end=root+dir*r,lip=normalize(P{1.,z.lip});
        double k=std::min(1.,.13*r)*width;
        auto put=[&](P xy,P normal){
            V v=w*double(sign);
            a.push_back(p+v*xy.x+h*xy.y);
            double small=ease((6.-r)/3.4);
            auto bias=normalize(P{-.54,1.});
            auto out=normal+(bias-normal)*(.82*small);
            b.push_back(a.back()+(v*out.x+h*out.y)*1.04);
        };
        put({-8.*width,.85*width},{.36,.93});
        put({-7.*width,.17*width},{.21,.98});
        put({-4.*width,0.},{0.,1.});
        put({3.7*width,0.},{0.,1.});
        P n=normalize(P{-1.,dir.x}),flange{-lip.y,lip.x};
        put(root-P{1.26*width,0.},{0.,1.});
        put(root,normalize(n+P{0.,1.}));
        put(root+dir*std::min(1.45*width,r*.21),n);
        put(root+dir*(r*.52),n);
        put(end-dir*std::min(1.9*width,r*.22),n);
        put(end,normalize(n+flange));
        put(end+lip*(1.98*k),flange);
        put(end+lip*(4.8*k),flange);
        put(end+lip*(7.21*k),flange);
        if(sign<0){
            std::reverse(a.begin(),a.end());
            std::reverse(b.begin(),b.end());
        }
    }
    return {name,closeSheet(face,inside)};
}
} // namespace
std::vector<BodyPanel> shutFaces(const std::vector<BodyPanel>& inners,
                                 const std::vector<BodyPanel>& frames){
    std::vector<BodyPanel> result;
    for(bool front:{true,false}){
        auto rail=seats(front,inners,frames);
        for(auto z:front?lead:trail) pair(result,shut(front,z,rail));
    }
    return result;
}
std::vector<BodyPanel> doorWeatherstrips(const std::vector<BodyPanel>& inners,
                                         const std::vector<BodyPanel>& frames){
    std::vector<BodyPanel> result;
    for(bool front:{true,false}){
        std::string name=front?"Front door":"Rear door";
        auto rail=seats(front,inners,frames);
        for(bool bond:{false,true})pair(result,rubber(name+(bond?" weatherstrip tape R":" weatherstrip R"),rail,bond));
    }
    return result;
}
// Datum rays follow the cross-section from the centre of the mounting
// foot towards the crown. QA re-intersects the exported mesh, including
// the tapered part at the C pillar and all the shut-face joints.
Json sealSections(const Skin& skin){
    Json report={{"units","mm"},{"fit_verified",false},{"scope",
        "Model section rays from the right door seal foot towards the body. Reflect Y for left."},
        {"columns",{"x","y","z","dx","dy","dz"}}};
    auto frames=upperFramePatches(skin),inners=innerDoorPatches(skin);
    for(bool front:{true,false}){
        auto rubberSheet=rubber("Bulb",seats(front,inners,frames),false);
        const auto& faces=rubberSheet.faces;
        auto& sections=report["rays"][front?"front":"rear"];
        for(int quadrant=0;quadrant<4;++quadrant){
            for(int i=0;i<faces[quadrant].spansU()*2;++i){
                auto u=.5*i;
                V a=faces[quadrant].at(u,0.);
                V b=faces[12+quadrant].at(u,9.);
                V centre=(a+b)*.5;
                V n=normalize(faces[4+quadrant].at(u,1.)-centre);
                sections.push_back({centre.x,centre.y,centre.z,n.x,n.y,n.z});
            }
        }
    }
    return report;
}
} // namespace p2
