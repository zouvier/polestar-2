#include "aperture.hpp"
#include <cmath>

namespace p2::aperture {
namespace {
// Station datum is close to the reveal. At each step u is positive into
// the opening and v outboard. This is a reconstruction from installed and
// removed mouldings. The section is free of load, with visible study gaps.
struct Station {
    V origin,across;
    V at(double u,double v) const {return origin+across*u+V{0.,v,0.};}
};
using Trace=std::vector<Station>;
Trace opening(bool back){
    const Loop front{
        {1414,699,432},{1410,705,751},{1403,693,899},{1415,669,957},
        {1494,645,1018},{1661,612,1113},{1871,578,1241},{2004,566,1311},
        {2121,566,1330},{2348,566,1347},{2474,566,1344},{2485,575,1298},
        {2449,655,1089},{2416,703,953},{2394,707,756},{2374,712,546},
        {2351,713,407},{2327,715,365},{2282,710,352},{2250,695,354},
        {2185,689,354},{1770,689,353},{1553,689,353},{1514,690,353},
        {1470,705,351},{1437,707,355},{1414,699,380}};
    const Loop rear{
        {2483,716,421},{2497,718,681},{2516,709,900},{2545,680,1032},
        {2591,610,1200},{2620,568,1329},{2681,564,1350},{2902,562,1347},
        {3090,567,1333},{3230,568,1305},{3278,574,1265},{3360,630,1150},
        {3404,672,1031},{3396,695,855},{3328,706,753},{3227,706,655},
        {3127,710,521},{3073,711,391},{3039,714,359},{3004,700,355},
        {2963,689,355},{2675,689,357},{2587,689,358},{2548,693,358},
        {2512,714,360},{2488,716,383}};
    // Sweep the painted return and bulb on the opening side of each
    // pillar. The inboard roll, flange and rubber have distinct sections.
    // Offsets allow for the deeper return at the screen and wheel house.
    auto path=closedSpline(back?rear:front,12);
    Trace result;
    for(size_t i=0;i<path.size();i++){
        auto origin=path[i];
        auto u=path[(i+1)%path.size()]-path[(i+path.size()-1)%path.size()];
        auto normal=normalize(V{u.z,0.,-u.x});
        double correction=back?
            5.2*ease((origin.x-3010.)/110.)*ease((1250.-origin.z)/160.):
            13.0*ease((origin.x-1416.)/100.)*ease((1850.-origin.x)/160.)*
                 ease((origin.z-953.)/57.);
        if(back)origin.y-=5.*ease((2650.-origin.x)/126.)*ease((667.-origin.z)/100.);
        double waist=ease((origin.z-657.)/131.)*ease((1103.-origin.z)/129.);
        correction+=2.6*waist*ease((188.-std::abs(origin.x-2460.))/82.);
        if(back)correction+=1.8*ease((origin.x-3210.)/55.)*ease((93.-std::abs(origin.z-1190.))/55.);
        double tread=back?ease((origin.x-2548.)/46.)*ease((3000.-origin.x)/47.):
                         ease((origin.x-1491.)/53.)*ease((2270.-origin.x)/57.);
        origin.y=mix(origin.y,689.,tread*ease((392.-origin.z)/26.));
        result.push_back({origin+normal*correction,normal});
    }
    return result;
}
Bands wrap(const Trace& trace,const Poly& crossSection){
    Bands rings;
    for(auto& at:trace){
        auto& loop=rings.emplace_back();
        for(auto p:crossSection)loop.push_back(at.at(p.x,p.y));
    }
    return rings;
}
// The rubber strip is continuous around an opening. Its backing instead
// has end cuts at the feet, posts and roof corners. Separate opposed
// returns let the channel sit across both sheets. The values are working
// draws to the local jambs, sampled at 12 stations per spline span.
struct Die {int index; double in,out;};
using Dies=std::vector<Die>;
const Dies frontDies{
    {0,13.8,13.0},{6,15.1,14.5},{13,12.8,12.2},{17,15.0,14.4},{23,26.4,25.6},
    {30,33.0,33.0},{36,27.3,27.8},{40,12.0,12.9},{46,8.6,10.0},{53,10.0,11.9},
    {57,11.5,12.6},{63,16.4,17.3},{66,13.9,14.7},{70,11.2,12.6},{75,14.8,16.0},
    {79,14.8,16.1},{84,11.1,12.8},{87,11.8,13.2},{92,11.7,12.8},{100,12.2,13.3},
    {107,13.6,14.7},{112,14.8,16.0},{116,19.0,20.2},{122,23.7,23.7},{129,24.7,24.7},
    {134,24.8,22.4},{139,20.9,16.9},{144,12.4,12.7},{150,11.9,1.3},{153,11.9,2.3},
    {156,9.5,0.0},{160,9.2,-0.1},{164,10.9,1.7},{171,9.9,0.1},{178,9.1,-0.1},
    {182,9.7,0.0},{187,11.8,2.4},{191,12.5,3.0},{196,9.6,4.7},{202,12.3,12.1},
    {208,14.6,14.4},{212,9.4,9.0},{216,4.4,4.6},{220,5.5,6.1},{225,9.6,6.6},
    {229,8.0,7.2},{236,12.0,7.7},{245,13.5,7.3},{255,13.4,6.7},{265,13.2,6.8},
    {271,13.2,7.0},{277,13.1,7.2},{282,10.5,7.7},{287,11.3,10.5},{292,19.2,18.7},
    {299,21.3,21.4},{306,23.0,23.0},{311,19.0,18.3},{316,14.8,14.0},{320,14.2,13.5}
};
const Dies rearDies{
    {0,19.2,9.5},{4,18.1,8.6},{9,13.3,3.9},{12,10.0,9.8},{16,10.3,10.2},
    {19,10.6,3.5},{20,10.6,1.1},{22,10.6,-0.1},{29,10.4,1.0},{34,10.2,0.7},{38,10.3,0.9},
    {42,13.7,12.7},{48,20.9,17.5},{54,21.0,19.4},{60,22.8,22.8},{65,24.0,24.0},
    {69,15.0,23.3},{73,11.0,18.9},{78,8.9,17.0},{84,9.5,17.2},{89,10.8,18.9},
    {93,12.5,20.4},{99,23.1,24.1},{104,26.8,26.8},{110,25.0,25.0},{115,22.2,22.5},
    {118,21.6,15.9},{121,17.5,7.2},{124,10.8,1.4},{128,9.6,0.3},{132,11.7,11.2},
    {138,13.6,8.4},{140,14.9,5.3},{144,17.7,3.3},{149,24.2,23.4},{155,23.7,13.9},{160,23.8,14.3},
    {166,22.3,22.2},{171,19.5,19.5},{177,17.0,17.5},{183,13.8,14.7},{188,11.3,11.7},
    {193,9.7,9.7},{197,10.1,10.0},{201,13.1,12.6},{205,20.9,20.4},{211,23.2,23.0},
    {216,15.1,15.2},{219,8.35,8.25},{220,8.1,8.0},{224,6.1,6.0},{229,9.6,7.2},{233,13.9,7.5},
    {237,14.8,8.4},{244,15.1,9.5},{250,14.4,10.3},{256,13.3,11.0},{262,11.6,11.6},
    {269,9.0,12.2},{274,4.3,12.8},{278,6.1,11.9},{282,13.5,13.4},{288,17.9,17.9},
    {294,18.4,14.0},{299,16.4,7.0},{304,15.0,5.8},{308,17.9,8.2}
};

struct Run {int index;const char* name;};
using Runs=std::vector<Run>;
const Runs frontRuns{{32,"rake"},{90,"header"},{122,"top lock"},{150,"lock"},
                     {207,"step"},{299,"hinge"}};
const Runs rearRuns{{39,"top hinge"},{63,"header"},{115,"quarter"},{163,"arch"},
                    {213,"step"},{290,"hinge"}};
double depth(const Dies& stations,int i,int count,bool outer){
    const auto* start=&stations.front();
    auto end=Die{count,start->in,start->out};
    const auto* stop=&end;
    for(auto& q:stations){
        if(q.index>i){stop=&q;break;}
        start=&q;
    }
    auto t=double(i-start->index)/(stop->index-start->index);
    return outer?mix(start->out,stop->out,t):mix(start->in,stop->in,t);
}
// Each side of the wall has matching fold stations. The open ends turn
// across the thickness with no closing surface over the channel itself.
Poly fold(double length,bool outer){
    if(outer)return {{-length,12.97},{.57,12.97},{.89,12.63},{1.03,11.94},
        {1.44,10.65},{2.63,9.55},{4.35,9.07},{12.,9.07},
        {12.,10.07},{4.53,10.07},{3.13,10.51},{2.28,11.39},
        {1.97,12.39},{1.61,13.32},{.97,13.97},{-length,13.97}};
    return {{-length,-2.65},{.45,-2.65},{1.48,-2.01},{1.84,-.92},
        {2.29,4.53},{2.61,6.44},{3.51,7.35},{4.42,7.75},{12.,7.75},
        {12.,8.75},{4.22,8.75},{2.86,8.14},{1.69,6.91},{1.31,4.96},
        {.87,-.72},{.65,-1.37},{.24,-1.65},{-length,-1.65}};
}
Bands formed(const Trace& line,int start,int stop,const Dies& dies,bool outer){
    int n=int(line.size());
    auto sample=[&](int i){
        auto& s=line[i%n];
        Loop profile;
        for(auto a:fold(depth(dies,i%n,n,outer),outer))profile.push_back(s.at(a.x,a.y));
        return profile;
    };
    Bands rings;
    for(int i=start;i<=stop;++i){
        auto p=sample(i);
        if(i==start||i==stop){
            // Shear the edges on either side of a shared station, leaving
            // the two parts distinct even after float export.
            int j=i+(i==start?1:-1);
            auto q=sample(j);
            double h=length(line[i%n].origin-line[j%n].origin);
            double t=std::min(.31,.49/h);
            for(size_t k=0;k<p.size();++k)p[k]+=t*(q[k]-p[k]);
        }
        rings.push_back(std::move(p));
    }
    return rings;
}
Solid pressing(const Bands& rings){
    Net net;
    for(size_t i=0;i<rings.size();++i){
        const auto& p=rings[i];
        if(i==0||i+1==rings.size())for(size_t k=1;k<p.size()/2;++k)
            net.quad(p[k-1],p[k],p[p.size()-k-1],p[p.size()-k],i==0);
        if(!i)continue;
        const auto& prev=rings[i-1];
        for(size_t k=0;k<p.size();++k){
            auto j=(k+1)%p.size();
            net.quad(prev[k],prev[j],p[j],p[k]);
        }
    }
    return net.solid("Aperture pressing");
}
const Poly grip{{3.32,5.51},{7.46,5.51},{7.18,1.33},{6.37,-3.71},{5.24,-9.37},
    {3.04,-16.6},{3.89,-17.13},{6.34,-12.4},{8.41,-6.53},{9.55,-1.22},
    {10.18,3.16},{10.83,4.94},{12.97,5.52},{14.21,6.45},{14.8,7.63},
    {14.83,10.42},{14.6,11.79},{13.54,12.85},{11.8,13.24},{3.2,13.24},
    {3.2,11.2},{5.17,11.14},{5.87,10.53},{6.82,10.51},{6.55,11.39},
    {9.07,11.38},{9.97,10.53},{11.,10.47},{10.49,11.61},{12.05,11.58},
    {12.57,11.01},{12.6,6.97},{12.19,6.37},{10.15,6.37},{10.61,7.32},
    {9.71,7.33},{8.61,6.45},{6.85,6.46},{7.02,7.35},{6.41,7.35},
    {5.36,6.63},{3.26,6.53}};
// Coextruded foamed section represented separately to inspect the back of
// the bead. The split vents the cavity and gives a single watertight shell.
const Poly bulb{{3.55,13.59},{4.07,15.34},{5.26,15.51},{5.98,16.49},{5.71,17.86},
    {3.49,20.84},{2.44,23.47},{2.47,26.93},{3.64,29.95},{5.53,32.18},
    {8.13,33.4},{11.05,33.61},{13.76,32.76},{15.79,31.04},{17.27,28.27},
    {17.68,25.1},{16.22,25.15},{15.77,27.88},{14.53,30.12},{13.,31.32},
    {10.94,32.06},{8.66,31.87},{6.56,30.94},{5.03,29.13},{4.,26.61},
    {4.,23.85},{4.91,21.62},{7.16,18.78},{7.89,17.91},{9.13,17.62},
    {11.42,18.03},{13.43,19.04},{15.12,20.95},{16.06,23.7},{17.57,23.54},
    {16.47,20.03},{14.54,17.78},{12.87,16.27},{12.37,15.62},{13.67,15.15},
    {13.85,13.64},{12.,13.59}};
} // namespace
std::vector<Form> rightSide(){
    std::vector<Form> parts;
    for(bool back:{false,true}){
        auto trace=opening(back);
        std::string label=back?"Rear":"Front";
        auto part=[&](std::string suffix,Mat mat,const Poly& profile,const char* desc){
            parts.push_back({label+" aperture "+suffix,mat,wrap(trace,profile),true,desc});
        };
        const auto& runs=back?rearRuns:frontRuns;
        const auto& dies=back?rearDies:frontDies;
        for(size_t i=0;i<runs.size();++i){
            int next=i+1<runs.size()?runs[i+1].index:runs.front().index+int(trace.size());
            for(bool outside:{false,true}){
                auto name=label+" aperture "+runs[i].name+(outside?" flange":" return");
                parts.push_back({name,Paint,formed(trace,runs[i].index,next,dies,outside),
                                 false,"Opposing pinchweld study"});
            }
        }
        part("lip",Seal,grip,"Edge channel with grip ribs and trim fin");
        part("seal",Seal,bulb,"Fixed aperture bulb study");
    }
    return parts;
}
void add(Model& model){
    for(auto& p:rightSide()){
        auto solid=p.closed?loftRings(p.rows,false):pressing(p.rows);
        model.both("Jambs",p.name,p.material,solid,Print::Skip,p.basis);
    }
}
Json witnesses(){
    Json out;
    for(bool back:{false,true})for(auto& q:opening(back))
        out[back?"rear":"front"].push_back({q.origin.x,q.origin.y,q.origin.z,q.across.x,q.across.z});
    return out;
}
}
