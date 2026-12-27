#pragma once
#include "p2/rim.hpp"

namespace p2::optic {
// The installed strips use three different rear datums. Carry the actual
// face with each operation, including the local height law. The borrowed
// plate stays alive through the synchronous call to the sink.
struct Layer {
    rim::Face face;
    Poly edge;
    Loop rails;
    double level,depth,pitch;
    std::function<double(P)> relief{};
    V at(P p)const{return face.point(p,relief?relief(p):level);}
    Solid mesh()const{
        if(!rails.empty())return face.ribbon(rails,level,depth,pitch);
        return drape(edge,pitch,[&](P p){return at(p);},face.n*depth);
    }
};
struct Lens : rim::Face {
    Lens(const Patch& plate,V normal,double span,double (*height)(double)=nullptr):
        rim::Face{plate,normal,span,height}{}
    Layer piece(Poly edge,double level,double depth,double pitch,
                std::function<double(P)> relief={})const{
        return {*this,std::move(edge),{},level,depth,pitch,std::move(relief)};
    }
    Layer ribbon(Loop rails,double level,double depth,double pitch=6.)const{
        return {*this,{},std::move(rails),level,depth,pitch};
    }
};
using Layers=std::vector<Layer>;
inline constexpr int maskSteps=3;
struct Sink {
    std::function<void(std::string,std::string,Mat,const Layers&,bool)> strips;
    std::function<void(std::string,Mat,const std::vector<Patch>&)> sheet;
    void both(std::string group,std::string name,Mat mat,const Layers& parts)const{
        strips(group,name,mat,parts,true);
    }
    void both(std::string group,std::string name,Mat mat,const Layer& part)const{
        strips(group,name,mat,{part},true);
    }
};
void details(const Skin&,const Sink&);

// Back of the headlamp in the original lateral / elevation chart.
// The recess is blind. There is no connector pin or thread model.
struct Slab {
    Poly path;
    double base,depth;
    Solid mesh()const{return prism(path,base,depth);}
};
struct Rib {V center,size;};
struct Housing {
    Slab rim,pocket,web;
    std::vector<Rib> ribs;
};
inline constexpr double pitchY=5.723,pitchZ=3.351;
inline double casingX(double y,double z){
    double w=y-520.;
    return 106.+.451*w+.00128*w*w+19.*ease((z-588.)/58.)
               +19.5*ease((y-570.)/115.)*ease((z-596.)/47.);
}
// Affine draw on either side of the mould's station diagonal.
inline double cellX(double a,double b,double c,double d,double t,double w,bool lower){
    return lower?(b-a)*t+(c-b)*w:(c-d)*t+(d-a)*w;
}
inline double casingDraw(P p){
    double y=std::floor(p.x/pitchY)*pitchY,z=std::floor(p.y/pitchZ)*pitchZ;
    double t=(p.x-y)/pitchY,w=(p.y-z)/pitchZ;
    double a=casingX(y,z),b=casingX(y+pitchY,z),c=casingX(y+pitchY,z+pitchZ),d=casingX(y,z+pitchZ);
    return a+cellX(a,b,c,d,t,w,t>w);
}
template<class Parts> void casing(Parts& parts){
    Poly wall=roundCorners({{522,702},{522,663},{566,655},{593,634},
            {608,593},{698,583},{722,568},{752,536},{769,527},{804,527},
            {832,546},{842,616},{844,701},{800,718},{714,724},{660,711},
            {608,683},{577,680},{554,692}},8.);
    Poly pocket=roundCorners({{526,694},{526,667},{568,659},{597,637},
            {612,598},{701,588},{726,571},{755,540},{770,532},{802,532},
            {827,549},{838,616},{840,698},{800,713},{715,719},{662,706},
            {609,678},{577,675},{552,687}},6.);
    Housing shell{{wall,5.,49.},{pocket,9.,52.},{wall,-15.,25.},{}};
    for(int j=0;j<15;j++)shell.ribs.push_back({{528.+j*21.5,604.,-1.},{2.1,236.,15.}});
    for(int j=0;j<13;j++)shell.ribs.push_back({{682.,534.+j*14.,-.2},{336.,2.1,13.4}});
    parts.housing("Lower lamp housing",Sensor,shell);
    parts.plate("Lamp service plate",Black,{wall,55.4,3.2});
    parts.plate("Lamp access lid",Graphite,{rect(702.,594.,805.,680.,12.),60.11,12.});
    parts.socket("Lamp harness socket",Seal,{rect(627.,616.,686.,665.,5.2),60.08,29.},
                 {rect(631.,620.,682.,661.,4.),69.,25.});
    parts.plate("Lamp socket insert",Graphite,{rect(633.,622.,680.,659.,3.4),70.5,9.});
}

// A detached 31698088 assembly shows a clear bar, a black edge and
// a broad hood under the glass. The dimensions here are inferred.
inline V hoodTop(P p){return {p.x,p.y,1326.-.141*(p.x-3619.)-1.8*sqr(p.y/218.)};}
template<class Parts> void highStop(Parts& parts){
    auto across=[](const Poly& section,double width){
        Bands rings;
        for(int k=-26;k<=26;k++){
            auto& r=rings.emplace_back();
            double t=k/26.;
            for(auto p:section)r.emplace_back(p.x-3.*t*t,t*width,p.y-1.7*t*t);
        }
        return rings;
    };
    auto shade=roundCorners({{3619,-218},{3646,-216},{3716,-191},{3726,-166},
            {3728,0},{3726,166},{3716,191},{3646,216},{3619,218}},12.,6);
    auto base=across(roundCorners({{3620,1349},{3630,1349},{3632,1329},
                      {3644,1329},{3644,1323},{3620,1324}},2.),211.);
    parts.hood("hood",Seal,shade,V{0,0,4.8},base);
    parts.bar("lens",Lamp,across(roundCorners({{3633,1349},{3643,1346},{3646,1331},
                 {3635,1331}},1.8),185.));
    parts.bar("light guide",DarkRed,across(roundCorners({{3631,1348},{3632,1348},
                     {3633.7,1332},{3632.7,1332}},.35),181.));
}
} // namespace p2::optic
