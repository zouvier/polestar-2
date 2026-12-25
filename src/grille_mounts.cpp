#include "p2/smartzone.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2::smart {
namespace {
// Section coordinates for the *model* of the MY24 front insert. The
// removal drawing p.18 indicates 18 hooks and 4 screws. The split between
// edges, receiving brackets, local shear, engagement and gauges below
// are inferred from the current skins. Never use as transfer dimensions.
struct Joint{
    V foot,in,width;
    double x,h;
    std::string screw;
};
const std::vector<Joint>& joints(){
    static const auto set=[]{
        std::vector<Joint> result;
        for(double hand:{1.,-1.}){
            auto end=hand>0?" R":" L";
            auto mount=[&](double y,double x,double z,double centre,double root,
                           double dx,double dz,std::string bolt=""){
                result.push_back({{x,y*hand,z},{0.,0.,centre>z?1.:-1.},{dx*hand,1.,dz*hand},
                                  root-x,std::abs(centre-z),std::move(bolt)});
            };
            mount(59.,40.76,752.13,741.82,38.70,.013,0.);
            mount(182.,43.75,752.30,742.05,41.40,.036,.002);
            mount(281.,48.80,752.63,742.53,46.1,.066,.006);
            mount(382.,57.49,753.25,743.48,54.57,.112,.011);
            mount(72.,20.84,539.30,553.30,21.69,.018,0.);
            mount(195.,24.94,539.32,553.31,25.39,.049,.003);
            mount(275.,30.40,539.91,553.87,30.40,.082,.009);
            mount(399.,51.94,559.87,573.55,50.69,.354,.571);
            mount(449.,69.76,592.35,605.63,67.48,.310,.733);
            mount(335.,36.51,540.91,554.88,36.11,.124,.053,
                  std::string("Shield lower screw")+end);
            result.push_back({{82.95,496.25*hand,664.},{0.,-hand,0.},{0.,.078*hand,1.},
                              -6.99,16.77,std::string("Shield side screw")+end});
        }
        return result;
    }();
    return set;
}
openings::Plane crossFrame(const Joint& j){
    openings::Plane p(j.foot,{1.,0.,0.});
    p.u={1.,0.,0.};p.v=j.in;p.normal=j.width;return p;
}
openings::Plane screwFrame(const Joint& j){
    // The screw seats on the web. Its axis follows the normal to the
    // local bearing face, including the sweep of the lower bumper.
    constexpr V axis{1.,0.,0.};
    V normal=normalize(cross(j.in,j.width));
    if(normal.x<0.)normal=-normal;
    return {j.foot+j.in*j.h+(axis-normal)*15.74,normal};
}
bool base(const Joint& j,const std::string& name){
    return name==(j.in.z<0.?"Nose header":"Front bumper cover");
}
} // namespace
void returns(const std::string& name,std::vector<openings::Slot>& add){
    if(name!="Shield cassette"&&name!="Nose header"&&name!="Front bumper cover")return;
    for(auto& j:joints()){
        auto f=crossFrame(j);
        double h=j.h;
        bool screw=!j.screw.empty();
        if(base(j,name)){
            // Offset landing behind the edge. The slot goes through the
            // raised web, never through the visible painted face.
            double w=screw?9.6:12.5;
            double high=h+(screw?7.7:5.27);
            Poly section{{-1.23,-.67},{2.3,-1.53},{15.95,-1.53},
                         {17.36,-.58},{17.36,high},{14.12,high},{14.12,3.25},
                         {12.24,1.34},{2.21,1.34},{-1.23,.45}};
            add.push_back({f,std::move(section),-w,w});
        }else if(name=="Shield cassette"){
            if(screw){
                add.push_back({screwFrame(j),ellipse({0.,0.},{6.72,6.72},32),j.x,13.47});
            }else{
                Poly tongue{{j.x,h-1.27},{4.9,h-.94},{24.1,h-.94},
                    {24.1,h+.11},{20.1,h+3.34},{18.38,h+3.34},
                    {18.16,h+.94},{4.9,h+.94},{j.x,h+1.27}};
                add.push_back({f,std::move(tongue),-8.28,8.28});
            }
        }
    }
}
void windows(const std::string& name,std::vector<openings::Slot>& cut){
    if(name!="Shield cassette"&&name!="Nose header"&&name!="Front bumper cover")return;
    for(auto& j:joints()){
        auto f=crossFrame(j);
        if(base(j,name)){
            auto q=screwFrame(j);
            if(!j.screw.empty())cut.push_back({q,ellipse({0.,0.},{2.94,2.94},32),12.,21.});
            else{
                q.u=j.width;q.v=j.in;
                cut.push_back({q,rect(-9.32,-1.90,9.32,1.90,.59,3),12.,21.});
            }
        }else if(name=="Shield cassette"){
            if(!j.screw.empty()){
                cut.push_back({screwFrame(j),ellipse({0.,0.},{2.39,2.39},32),3.8,14.5});
            }else{
                f.v=j.width;f.normal=j.in;
                cut.push_back({f,rect(5.3,-4.21,17.15,4.21,1.03,4),j.h-2.,j.h+2.});
            }
        }
    }
}
void screws(std::vector<Turning>& parts){
    for(auto& j:joints())if(!j.screw.empty()){
        parts.push_back({j.screw,Graphite,screwFrame(j),{{0.,4.38},{1.6,4.38},
            {2.03,6.1},{2.03,17.84},{6.22,17.84},{6.22,19.04},
            {5.11,19.2},{4.42,21.56},{0.,21.56}},19.33});
    }
}
} // namespace p2::smart
