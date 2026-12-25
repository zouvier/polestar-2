#include "p2/arch_trim.hpp"
#include <cmath>
#include <vector>

namespace p2::archTrim {
namespace {
enum Sheet {FrontBumper, Wing, RearBumper, Side, Jamb};
enum Fix {Shoe, Stud};
struct Site {
    Sheet sheet;
    Fix type;
    double degrees;   // in the side elevation, from +X toward +Z
    double y,gx,gz;    // body seating plane at the model station
    double depth;      // to trim wall, includes a small fusion overlap
    bool front()const{return sheet==FrontBumper||sheet==Wing;}
    openings::Plane frame()const;
};
openings::Plane Site::frame()const{
    double a=degrees*pi/180.;
    P at=P{front()?Car::front:Car::rear,Car::centerZ}+polar(front()?421.:426.,a);
    if(front()&&degrees<0.)at={1331.,331.};
    openings::Plane f{{at.x,y,at.y},{-gx,1.,-gz}};
    f.u=normalize(V{-std::sin(a),-gx*std::sin(a)+gz*std::cos(a),std::cos(a)});
    f.v=cross(f.normal,f.u);
    return f;
}
// Loose 31672602 and 31672603 trim photos and the 2021 rear cover
// drawing. The seven push points and five spring shoes at the rear
// agree by count. Front release counts describe an operation, not a
// complete parts list. Centres, returns, clips and hole sizes below
// are a photo-based installation in the model, never a hole template.
const std::vector<Site> sites{
    {FrontBumper,Shoe,179.,881.53,.152,.031,7.5},
    {FrontBumper,Shoe,163.,890.05,.129,.126,7.5},
    {FrontBumper,Shoe,148.,902.46,.093,.055,7.5},
    {FrontBumper,Shoe,132.,912.30,.047,.048,7.5},
    {FrontBumper,Shoe,117.,917.33,.009,.039,7.5},
    {Wing,Stud,98.,919.15,.002,.031,7.6},
    {Wing,Stud,81.5,919.32,.000,.032,7.6},
    {Wing,Stud,64.5,917.78,-.005,.039,7.6},
    {Wing,Stud,48.75,914.47,-.010,.045,7.6},
    {Wing,Stud,31.8,908.56,-.034,.050,7.6},
    {Wing,Stud,14.3,898.45,-.054,.038,7.6},
    {Wing,Stud,5.5,895.71,-.049,.031,7.6},
    {Wing,Stud,-2.,889.02,-.041,-.022,10.4},
    {RearBumper,Shoe,12.,875.15,-.359,.034,7.1},
    {RearBumper,Shoe,26.,891.57,-.304,.039,7.2},
    {RearBumper,Shoe,40.,907.56,-.149,.034,7.4},
    {RearBumper,Stud,50.,914.45,-.056,.031,7.5},
    {Side,Stud,71.,919.07,-.003,.027,7.6},
    {Side,Stud,94.,917.72,.026,.025,7.6},
    {Side,Stud,109.,911.66,.083,.029,7.6},
    {Jamb,Stud,126.,888.71,.004,-.026,19.7},
    {Jamb,Stud,140.,888.27,.012,.034,12.9},
    {Jamb,Stud,158.,882.23,.046,.027,19.0},
    {Jamb,Shoe,170.,881.31,.156,-.035,23.4},
    {Jamb,Shoe,179.,884.83,.095,-.048,22.2}
};
bool matches(const std::string& part,Sheet s){
    switch(s){
        case FrontBumper:return part=="Front bumper cover";
        case Wing:return part=="Front fender R"||part=="Front fender L";
        case RearBumper:return part=="Rear bumper cover";
        case Side:return part.starts_with("Rear quarter and roof rail ");
        case Jamb:return part.starts_with("Wheel arch jamb ");
    }
    return false;
}
openings::Plane handed(openings::Plane plane,bool left){
    if(left)for(auto v:{&plane.origin,&plane.u,&plane.v,&plane.normal})*v=mirrorY(*v);
    return plane;
}
template<class F> void each(const std::string& part,F apply){
    for(auto& s:sites)if(matches(part,s.sheet)){
        auto f=s.frame();
        if(!part.ends_with(" L"))apply(s,f);
        if(!part.ends_with(" R"))apply(s,handed(f,true));
    }
}
} // namespace
void holes(const std::string& part,std::vector<openings::Hole>& list){
    each(part,[&](const Site& s,const openings::Plane& f){
        if(s.type==Stud)list.push_back({f.origin,f.normal,4.64});
    });
    if(matches(part,Wing)){
        double hand=part.ends_with(" R")?1.:-1.;
        list.push_back({{1307.,hand*890.,332.},{0.,hand,0.},7.});
        list.push_back({{1290.,hand*890.,303.},{0.,hand,0.},4.3});
        list.push_back({{1335.,hand*890.,307.},{0.,hand,0.},4.1});
    }
}
void slots(const std::string& part,std::vector<openings::Slot>& list){
    each(part,[&](const Site& s,const openings::Plane& f){
        if(s.type==Shoe)list.push_back({f,rect(-6.7,-3.5,6.7,3.5,1.15,3),-7.,7.});
    });
    if(matches(part,Wing)){
        double hand=part.ends_with(" R")?1.:-1.;
        list.push_back({{{1313.,hand*890.,305.},{0.,hand,0.}},rect(-8.,-3.8,8.,3.8,.85,2),-22.,22.});
    }
}
std::vector<openings::Slot> returns(const std::string& part){
    std::vector<openings::Slot> out;
    if(!part.starts_with("Front wheel flare ")&&!part.starts_with("Rear wheel flare "))return out;
    for(auto& s:sites)if(part.starts_with("Front")==s.front()){
        auto f=handed(s.frame(),part.ends_with(" L"));
        if(s.type==Shoe){
            // The flat blade goes through the spring. Its two gussets
            // stop short of the spring flange and the receiving wall.
            out.push_back({f,rect(-8.1,-.93,8.1,.93),3.15,s.depth});
            out.push_back({f,rect(-5.1,-.89,5.1,.89),-9.46,4.1});
            for(double k:{-6.9,6.9})
                out.push_back({f,rect(k-.83,-4.8,k+.83,4.8),3.49,s.depth});
        }else{
            out.push_back({f,{{-6.8,-4.5},{-5.,-6.3},{5.,-6.3},{6.8,-4.5},
                {6.8,5.6},{3.65,5.6},{2.52,4.05},{2.52,-.32},{2.15,-1.68},
                {.93,-2.55},{-.93,-2.55},{-2.15,-1.68},{-2.52,-.32},
                {-2.52,4.05},{-3.65,5.6},{-6.8,5.6}},1.77,3.02});
            for(double k:{-5.84,5.84})
                out.push_back({f,rect(k-.76,-4.8,k+.76,5.),2.49,s.depth});
        }
    }
    return out;
}
std::vector<Piece> pieces(){
    std::vector<Piece> out;
    int count[2]={0,0};
    for(auto& s:sites){
        auto f=s.frame();
        profile::Recipe r;
        std::string prefix=s.front()?"Front arch ":"Rear arch ";
        auto k=std::to_string(++count[s.front()]);
        if(s.type==Shoe){
            // Open-backed folded spring, shown in the installed state.
            Poly spring{{2.5,3.6},{1.26,3.6},{.85,2.28},{-2.,2.05},{-5.84,2.89},
                {-8.96,2.57},{-11.1,1.37},{-11.1,-1.37},{-8.96,-2.57},
                {-5.84,-2.89},{-2.,-2.05},{.85,-2.28},{1.26,-3.6},{2.5,-3.6},
                {2.5,-3.07},{1.63,-3.07},{1.3,-1.74},{-2.04,-1.41},
                {-5.88,-2.25},{-8.77,-1.96},{-10.52,-1.03},{-10.52,1.03},
                {-8.77,1.96},{-5.88,2.25},{-2.04,1.41},{1.3,1.74},
                {1.63,3.07},{2.5,3.07}};
            r.extrude(std::move(spring),-5.54,5.54);
            out.push_back({prefix+"spring "+k,Brake,std::move(r),f.normal,f.u,f.v,f.origin});
        }else{
            r.turn({{0.,-11.7},{1.86,-11.7},{3.97,-8.9},{3.97,-7.25},
                {2.91,-6.8},{2.91,-4.84},{4.03,-4.13},{4.03,-3.55},
                {3.14,-3.21},{3.14,.55},{5.74,.72},{5.74,1.28},{2.12,1.4},
                {2.12,3.31},{4.55,3.31},{4.55,4.44},{3.99,4.81},{0.,4.81}},36);
            out.push_back({prefix+"pin "+k,Graphite,std::move(r),f.u,f.normal,-f.v,f.origin});
        }
    }
    return out;
}
void add(Model& model){
    for(auto& p:pieces()){
        auto shape=profile::mesh(p.shape).Transform({p.u,p.v,p.w,p.origin});
        model.both("Cladding",p.name,p.finish,shape,Print::Skip,
            "Photo-based arch retainer model. Position and fit unmeasured");
    }
}
} // namespace p2::archTrim
