// Standalone regression against a generated GLB containing the four speed
// sensors and screws. Inspects the existing packed geometry and metadata.
#include "pickup_glb.hpp"
#include "p2/rolling.hpp"
#include <cmath>
#include <iostream>

namespace {
using namespace wheelSpeedTest;
using std::string;
V vector(const Json& v){
    require(v.size()==3,"Expected vehicle xyz");
    return {v.at(0),v.at(1),v.at(2)};
}
void corner(Glb& glb,bool front,bool left){
    const string prefix=front?"suspension-front-wheel-speed-sensor":"suspension-rear-wheel-speed-sensor";
    const string side=left?"-l":"-r";
    const double hand=left?-1.:1.;
    const string key=prefix+side,screw=prefix+"-screw"+side;
    auto& sensor=glb.info(key);
    auto& fastener=glb.info(screw);
    for(auto k:{"assembly_id","explode_mm","stack_mm","motion_track","spread_path_mm"})
        require(sensor.at(k)==fastener.at(k),"Relative screw travel "+key);
    for(auto* row:{&sensor,&fastener}){
        require(row->at("motion_track")==""&&row->at("fit_verified")==false&&
                length(vector(row->at("explode_mm"))-V{0.,287.*hand,-29.})==0.&&
                length(vector(row->at("stack_mm")))==0.,"Changed carrier "+key);
    }
    auto& path=sensor.at("spread_path_mm");
    auto& stops=path.at("knots");
    require(path.at("rate")==Json{137.,275.}&&stops.size()==7&&stops.front()==Json{0.,0.,0.,0.}&&
            stops.back().at(0)==412.,"Incomplete spread "+key);
    auto bisector=normalize(rolling::registerPoint(0))+normalize(rolling::registerPoint(1));
    auto u=front?normalize(bisector):P{std::sin(-78.*deg),std::cos(-78.*deg)};
    const V guide{u.x,0.,u.y},tangent{u.y,0.,-u.x};
    const double pull=front?43.:46.,bend=front?65.:36.;
    auto knot=[&](size_t j){
        auto& k=stops.at(j);
        require(k.size()==4&&k[0].get<double>()>stops.at(j-1)[0].get<double>(),"Knot order");
        V offset{k[1],k[2],k[3]};
        require(std::isfinite(length(offset)),"Non-finite travel");
        return V{dot(offset,tangent),hand*offset.y,dot(offset,guide)};
    };
    require(stops[1][0]==2.75&&length(knot(1)-V{0.,0.,pull})<1.e-9,"Early turn "+key);
    for(size_t j=2;j<stops.size();++j){
        auto local=knot(j);
        require(std::abs(local.x-bend)<1.e-9&&local.y<=0.&&local.z>=pull-1.e-9,"Wrong side of shield");
    }
    require(length(knot(6)-V{bend,0.,front?185.:157.})<1.e-9,"Terminal position "+key);
    // Negative control. An independent 7 mm lift intersects the guide.
    auto a=glb.solid(key,true),b=glb.solid(screw,true);
    auto installed=a^b,loose=a^b.Translate(7.*guide);
    require(installed.Status()==Solid::Error::NoError&&installed.IsEmpty()&&
            loose.Status()==Solid::Error::NoError&&loose.Volume()>.1,"Screw control "+key);
}
}
int main(int argc,char** argv)try{
    require(argc==2,"pickup_motion vehicle.glb");
    Glb glb(argv[1]);size_t count=0;
    for(auto& [id,_]:glb.rows)if(glb.info(id).contains("spread_path_mm"))++count;
    require(count==12,"Expected four pickup pairs and four staged fan screws");
    for(auto end:{"lower-l","lower-r","upper-l","upper-r"}){
        auto& row=glb.info(string("cooling-fan-tab-screw-")+end);
        require(row.at("spread_path_mm").at("rate")==Json{100.,0.},"Missing fan path");
    }
    for(bool front:{true,false})for(bool left:{true,false})corner(glb,front,left);
    std::cout<<"PASS 12 staged records, 4 paired transforms and 4 independent screw controls\n";
    return 0;
}catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
