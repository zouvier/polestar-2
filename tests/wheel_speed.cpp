// Standalone p2core regression. Supply the original unmodified vehicle
// GLB, wheel setup JSON, and an empty output directory, in that order.
#include "pickup_glb.hpp"
#include "../src/knuckles.hpp"
#include "p2/clearance.hpp"
#include "p2/headlining.hpp"
#include <cmath>
#include <iomanip>
#include <iostream>

namespace {
using namespace wheelSpeedTest;
using Parts=std::map<std::string,Solid>;
constexpr double nearby=12.; // Broad-phase guard only, in vehicle mm.
void near(double x,double ref,std::string what,double eps=.003){
    require(std::abs(x-ref)<eps,what+" "+std::to_string(x)+" expected "+std::to_string(ref));
}
double common(const Solid& a,const Solid& b){
    auto s=a^b;
    require(s.Status()==Solid::Error::NoError,"Boolean failure");
    return s.IsEmpty()?0.:s.Volume();
}
double clear(const Solid& a,const Solid& b,const std::string& label){
    double gap=clearance::surfaceSeparation(a,b);
    require(gap>.01,"Contact "+label);
    if(bounds(a).gap(bounds(b))==0.)require(common(a,b)==0.,"Containment "+label);
    return gap;
}
std::vector<double> hits(const Solid& s,V c,V d,double lo,double hi){
    std::vector<double> result;
    for(auto h:s.RayCast(c+d*lo,c+d*hi)){
        double t=mix(lo,hi,h.distance);
        if(result.empty()||t-result.back()>1.e-4)result.push_back(t);
    }
    return result;
}
void stations(const Solid& s,V c,V d,double lo,double hi,std::vector<double> want,std::string name){
    auto got=hits(s,c,d,lo,hi);
    require(got.size()==want.size(),name+" crossing count "+std::to_string(got.size()));
    for(size_t i=0;i<want.size();++i)near(got[i],want[i],name);
}
void normals(const fs::path& path){
    std::ifstream in(path,std::ios::binary);
    in.seekg(80);
    uint32_t count=0;
    in.read(reinterpret_cast<char*>(&count),4);
    for(uint32_t i=0;i<count;++i){
        float data[12];
        in.read(reinterpret_cast<char*>(data),48);in.ignore(2);
        auto p=[&](int j){return V{data[j],data[j+1],data[j+2]};};
        auto n=normalize(cross(p(6)-p(3),p(9)-p(3)));
        require(in.good()&&length(n-p(0))<1.e-6,"Incorrect STL facet normal");
    }
}
using Cloud=std::set<std::array<double,3>>;
Cloud points(const Solid& s,double hand=1.){
    auto m=s.GetMeshGL64();
    Cloud cloud;
    for(size_t i=0;i<m.vertProperties.size();i+=m.numProp){
        auto p=V(&m.vertProperties[i]);
        cloud.insert({p.x,hand*p.y,p.z});
    }
    return cloud;
}
struct Corner {
    bool front,left;
    std::string axle()const{return front?"front":"rear";}
    std::string side()const{return left?"-l":"-r";}
    std::string key(std::string part)const{return "suspension-"+axle()+"-"+part+side();}
    std::string id(std::string part)const{return key("wheel-speed-"+part);}
    V hub()const{return {front?860.:3595.,0.,345.};}
    V normal()const{
        double a=front?.5*(std::atan2(39.,45.)+std::atan2(-22.5,55.)):-78.*deg;
        return {std::sin(a),0.,std::cos(a)};
    }
    V across()const{return {normal().z,0.,-normal().x};}
    V out()const{return {0.,left?-1.:1.,0.};}
    V datum()const{return hub()+(front?69.5:66.5)*normal()+(front?777.5:780.)*out();}

    // This check applies only between the two GLBs. The STL uses a
    // different rounding grid. Count every changed welded position.
    void locality(const Solid& original,const Solid& replacement)const{
        auto a=points(original),b=points(replacement);
        auto changes=[&](const Cloud& x,const Cloud& y){
            size_t count=0;
            for(auto q:x)if(!y.contains(q)){
                ++count;
                V d=V(q.data())-datum();
                double z=dot(d,normal()),y0=dot(d,out());
                require(std::abs(dot(d,across()))<8.9&&y0>-20.6&&y0<8.9&&z>-23.1&&z<.001,
                        "Vertex change beyond local casting "+key("upright"));
            }
            return count;
        };
        auto removed=changes(a,b),added=changes(b,a);
        require(removed>0&&added>1000,"Missing local change");
        std::cout<<axle()<<side()<<" changed GLB positions, removed "<<removed<<", added "<<added<<"\n";
    }

    // Material gauges below inspect closed volumes, including material
    // between the two bores. Use the decoded mesh, independent of its CAD.
    void section(const Solid& host,const Solid& old,std::ostream& log)const{
        V p=datum(),u=across(),w=normal(),v=out(),eye=p-v*12.;
        auto witness=[&](V base,double lo,double hi,double r,double R,V direction){
            auto bore=[](double a,double b,double radius){
                return Solid::Cylinder(b-a,radius,radius,{96}).Translate({0.,0.,a});
            };
            auto gauge=bore(lo,hi,R);
            if(r>0.)gauge=gauge-bore(lo-1.,hi+1.,r);
            auto missing=gauge.Transform({u,cross(direction,u),direction,base})-host;
            require(missing.Status()==Solid::Error::NoError&&missing.IsEmpty(),
                    "Incomplete seat wall "+std::to_string(R)+" lost "+std::to_string(missing.Volume()));
        };
        witness(p,-3.45,-.15,5.65,6.60,w);
        witness(p,front?-17.:-14.,-3.47,5.,6.6,w);
        witness(eye,-9.65,-.15,3.22,5.85,w);
        witness(eye,-12.9,-10.95,0.,3.,w);
        // Include a complete ring on the inboard side of the bearing,
        // plus the full length of its register and the exit chamfer.
        double face=front?782.:784.5,mount=front?796.08:797.69;
        witness(hub(),face-1.05,mount-1.25,48.9,51.35,v);
        witness(hub(),mount-1.27,mount-.05,49.9,51.35,v);
        double minimum[2]{1.e6,1.e6};
        for(int j=0;j<2;++j)for(int i=0;i<96;++i){
            double a=2.*pi*(i+.17)/96.;
            auto d=u*std::cos(a)+v*std::sin(a);
            for(double h:{.1,.5,1.5,3.,3.55,4.8,6.,7.,8.8,9.5}){
                auto wall=hits(host,(j?eye:p)-h*w,d,0.,24.);
                require(!wall.empty(),"Missing bore wall");
                double width=(wall.size()==1?24.:wall[1])-wall[0];
                minimum[j]=std::min(minimum[j],width);
            }
            // Annular footprints. Confirm an entire land under the tab
            // and the flanged head, without assuming preload or threads.
            stations(host,eye+d*4.05,w,-.8,.55,{0.},"fastener land");
            stations(host,p+d*5.85,w,-.8,.55,{0.},"sensor land");
        }
        require(minimum[0]>1.2&&minimum[1]>3.,"Outside wall");
        // Preserve the original bore and shoulder behind the complete
        // bearing projection. Check every sector through its full depth.
        double worst=0.;
        for(int j=0;j<18;++j)for(int k=0;k<128;++k){
            V c=hub()+v*((front?782.:784.5)+(front?14.05:13.15)*j/17.);
            double a=2.*pi*(k+.211)/128.;
            auto d=V{std::cos(a),0.,std::sin(a)};
            auto before=hits(old,c,d,38.,51.),after=hits(host,c,d,38.,51.);
            require(!before.empty()&&before.size()==after.size(),"Bearing support");
            for(size_t i=0;i<before.size();++i)
                worst=std::max(worst,std::abs(before[i]-after[i]));
        }
        require(worst<.001,"Changed bearing land");
        log<<"  sampled collar and pilot minimum walls "<<minimum[0]<<" / "<<minimum[1]
           <<" mm, max bore shift "<<worst<<" mm\n";
    }

    void verify(const Parts& parts,const Solid& old,const Solid& bearing,std::ostream& log)const{
        const auto& sensor=parts.at(id("sensor"));
        const auto& screw=parts.at(id("sensor-screw"));
        const auto& host=parts.at(key("upright"));
        V o=datum(),u=across(),w=normal(),v=out(),eye=o-v*12.;
        require(sensor.Genus()==2&&screw.Genus()==0&&host.Genus()==old.Genus()+1,"Topology");
        require(drift(bounds(host),bounds(old))<.001,"Outer extent");
        double reach=front?35.:32.;
        stations(sensor,o,w,-42.,28.,{-reach,15.},"probe and shroud");
        stations(host,o,w,-reach-1.,1.,{},"open receiver");
        stations(host,eye,w,-14.,1.,{-10.8},"blind socket");
        stations(sensor,eye,w,-1.,5.,{},"eye");
        stations(sensor,eye+3.8*u,w,-1.,5.,{.24,4.2},"tab");
        stations(sensor,eye+1.8*w,u,-3.7,3.7,{-2.81,2.81},"eye bore");
        stations(screw,eye,w,-9.,8.,{-7.6,5.29},"shank and recess");
        stations(screw,eye+3.3*u,w,2.,5.,{4.4},"head");
        stations(host,eye-5.*w,u,-3.1,3.1,{-2.68,2.68},"pilot");
        stations(host,o-9.*w,u,-6.,6.,{-4.42,4.42},"guide");
        stations(host,o-9.*w,v,-5.,5.,{-3.36,3.36},"guide depth");
        stations(host,o-1.5*w,u,-6.,6.,{-5.22,5.22},"collar");
        stations(sensor,o-1.5*w,u,-6.,6.,{-4.85,4.85},"spigot");
        for(double z:{-6.96,-5.,-1.,.9,3.8}){
            stations(screw,eye+z*w,u,-3.,3.,{-2.43,2.43},"smooth portion");
        }
        // No encoder model. The flat section beside the inboard annulus
        // has a measurable separation, not a specified sensing gap.
        for(double z:{36.,38.5,40.5}){
            V sample=o+(z-34.5-reach)*w;
            stations(sensor,sample,v,-5.,5.,{-2.94,2.94},"reading face");
            stations(bearing,sample,v,0.,7.,{4.5},"inboard annulus");
        }
        near(clear(sensor,screw,"head"),.2,"head gap");
        near(clear(sensor,host,"seat"),.24,"tab gap");
        near(clear(screw,host,"shank"),.244,"shank gap");
        near(clear(sensor,bearing,"bearing"),1.56,"bearing gap");
        log<<axle()<<side()<<" host gain "<<host.Volume()-old.Volume()<<" mm3\n";
        section(host,old,log);
        auto gauge=[](V base,V d,V a,double r,double length){
            return Solid::Cylinder(length,r,r,{96}).Transform({a,cross(d,a),d,base});
        };
        auto nominal=gauge(eye-7.6*w,w,u,2.50,12.);
        double gap=clear(nominal,host,"M5 envelope");
        near(gap,.175,"nominal gauge",.004);
        require(clear(nominal,sensor,"eye")>.29,"Tab clearance");
        // Apply the combined 0.44 mm closure to the gauge. Even the full
        // nominal shaft with a radial challenge stays within the pilot.
        auto seated=nominal.Translate(.10*u-.44*w);
        double test=clear(seated,host,"shifted nominal");
        require(test>.065&&clear(seated,sensor.Translate(-.24*w),"shifted eye")>.19,"Shift limit");
        auto head=clearance::linearContact(screw,sensor,-.6*w);
        auto tab=clearance::linearContact(sensor,host,-.6*w);
        require(head.found&&tab.found&&!clearance::linearContact(sensor,host,-.14*w).found,
                "Failed motion control");
        near(head.fraction*.6,.2,"Screw first contact");
        near(tab.fraction*.6,.24,"Tab first contact");
        log<<"  M5 nominal gap "<<gap<<", shifted "<<test<<", head / tab first contacts "
           <<head.fraction*.6<<" / "<<tab.fraction*.6<<" mm\n";
        auto reject=[&](std::string name,const Solid& a,const Solid& b){
            double volume=common(a,b);
            require(volume>.01&&clearance::surfaceSeparation(a,b)<.001,"Missed control "+name);
            log<<"  rejected "<<name<<" common mm3 "<<volume<<'\n';
        };
        reject("screw eccentric",screw.Translate(.85*u),sensor);
        reject("screw too deep",screw.Translate(-.8*w),sensor);
        reject("probe lateral",sensor.Translate(1.65*u),host);
        reject("probe behind intact surface",sensor,old);
        auto earlier=sensor.Translate(19.5*w-4.7*v);
        require(clear(earlier,old,"old position")>2.,"Prior standoff");
        reject("prior position buried 4 mm",earlier.Translate(-4.*w),old);
        reject("closed tab overtravel",sensor.Translate(-.5*w),host);
        reject("M5 offset",nominal.Translate(.25*u),host);
        reject("long shaft",gauge(eye-11.6*w,w,u,2.5,16.),host);
        reject("annulus intrusion",sensor.Translate(2.*v),bearing);

        // Preserve known disagreements between the existing smooth
        // stems and the nominal major diameters at adjacent stations.
        for(auto* part:{&old,&host}){
            std::string run=part==&old?"original ":"paired ";
            if(front){
                V p=V{839.,0.,257.}+723.5*v;
                require(common(gauge(p,{1.,0.,0.},v,4.85,40.),*part)==0.,"Pinch stem");
                reject(run+"pinch nominal",gauge(p,{1.,0.,0.},v,6.,40.),*part);
            }else for(bool high:{true,false}){
                V p=V{high?3440.:3447.,0.,high?353.:254.}+662.*v;
                require(common(gauge(p,v,u,5.55,13.),*part)==0.,"Blade stem");
                reject(run+(high?"upper blade nominal":"lower blade nominal"),gauge(p,v,u,7.,13.),*part);
            }
        }
    }
};
constexpr Corner corners[]{{true,false},{true,true},{false,false},{false,true}};

// Regenerate only the knuckle contributions. Compare unchanged pieces against the
// original file in its encoded frame, including the normal splits.
Model alternatives(Glb& base){
    Model delta;
    size_t same=0;
    Model stock;
    for(bool front:{true,false})addKnuckles(stock,front);
    Catalogue ids;
    require(stock.parts.size()==44,"Stock knuckle count");
    for(auto& p:stock.parts){
        std::string id=ids.next(p);
        if(id.find("-wheel-speed-")!=std::string::npos||id.ends_with("-upright-r")||id.ends_with("-upright-l")){
            delta.parts.push_back(p);
            continue;
        }
        ++same;
        auto& primitive=base.primitive(id);
        auto indices=base.block<uint32_t>(primitive.at("indices"));
        auto pos=base.block<float>(primitive.at("attributes").at("POSITION"));
        auto ns=base.block<float>(primitive.at("attributes").at("NORMAL"));
        auto m=exchangeMesh(p).CalculateNormals(42.).GetMeshGL64();
        require(std::equal(indices.begin(),indices.end(),m.triVerts.begin(),m.triVerts.end())
                &&pos.size()==ns.size()&&pos.size()==3*m.vertProperties.size()/m.numProp,
                "Changed topology "+id);
        for(size_t k=0;k<pos.size();k+=3){
            auto ptr=&m.vertProperties[(k/3)*m.numProp];
            auto matches=[k](const std::vector<float>& v,V t){
                return v[k]==float(t.x)&&v[k+1]==float(t.z)&&v[k+2]==float(-t.y);
            };
            if(!matches(pos,.001*V(ptr))||!matches(ns,normalize(V(ptr+3))))
                throw std::runtime_error("Changed position or normal "+id);
        }
    }
    require(same==32&&delta.parts.size()==12,"Knuckle selection");
    std::cout<<same<<" original knuckle parts with matching indices, positions and normals\n";
    return delta;
}

Parts roundTrip(const Model& model,Glb& glb,Glb& base,const fs::path& dir,bool stl){
    Parts parts;
    Catalogue c;
    for(auto& p:model.parts){
        auto id=c.next(p);
        auto name=dir/(id+".stl");
        auto original=exchangeMesh(p);
        if(stl){writeStlChecked(name,original);normals(name);}
        auto a=stl?clearance::candidate(name):glb.solid(id,true);
        bool upright=id.ends_with("-upright-r")||id.ends_with("-upright-l");
        require(base.rows.contains(id)==upright&&a.Decompose().size()==1&&a.NumTri()==original.NumTri()
                &&drift(bounds(a),bounds(original))<.0004&&
                std::abs(a.Volume()/original.Volume()-1.)<.00012,"Bad export "+id);
        require(parts.emplace(id,a).second,"Duplicated "+id);
        auto& extras=glb.info(id);
        auto& carrier=base.info(std::string("suspension-")+
                    (p.name.starts_with("Front")?"front":"rear")+"-upright-"+id.back());
        for(auto k:{"assembly_id","explode_mm","stack_mm","motion_track"})
            require(extras.at(k)==carrier.at(k),"Different transform "+id);
        require(extras.at("motion_track")==""&&extras.at("fit_verified")==false&&
                extras.at("individual_stl")==true&&p.op==Print::Skip,"Misleading export "+id);
    }
    require(parts.size()==12&&glb.rows.size()==12,"Expected four independent sets");
    for(auto& [id,a]:parts)if(id.ends_with("-r")){
        auto& other=parts.at(id.substr(0,id.size()-1)+"l");
        // The three front shield holes have intentionally opposite helical
        // phases before reflection. Compare the local lug where it changed.
        if(id=="suspension-front-upright-r"){
            auto site=[&](const Solid& s,double hand){
                auto cloud=points(s,hand);
                auto o=corners[0].datum()-6.*corners[0].out();
                std::erase_if(cloud,[&](auto v){return length(V(v.data())-o)>24.;});
                require(cloud.size()>800,"Missing front lug");
                return cloud;
            };
            require(site(a,1.)==site(other,-1.),"Asymmetric lug");
        }else require(points(a,-1.)==points(other),"Mirror mismatch "+id);
    }
    return parts;
}

void poseChecks(const Model& model,Glb& car,const Parts& parts,std::ostream& log){
    std::set<std::string> tracks;
    std::map<std::string,std::vector<std::string>> members;
    for(auto& [id,_]:car.boxes){
        std::string track=car.info(id).at("motion_track");
        if(!track.empty()){
            tracks.insert(track);
            members[track].push_back(id);
        }
    }
    std::set<std::string> moved;
    size_t n=0,posed=0,entering=0;
    for(auto& [name,channel]:links::channels()){
        for(double t:{.25,.5,.75,1.}){
            links::Settings pose{{name,t*channel.maximum}};
            if(name=="cup-insert")pose["armrest"]=links::channels().at("armrest").maximum;
            if(name.starts_with("vanity"))pose["visor"+name.substr(6)]=overhead::visor::front;
            Model copy=model;
            require(links::pose(copy,pose).at("moving_components")==0,"Moving wheel speed component");
            for(auto& id:tracks){
                auto r=links::resolve(id,pose);
                if(length(r.shift)<1.e-8&&length(r.q)<1.e-8)continue;
                if(links::channel(id)==name)moved.insert(name);
                for(auto& member:members.at(id)){
                    ++posed;
                    auto box=car.boxes.at(member),now=box.pose(r);
                    Solid shape;
                    for(auto& [key,a]:parts){
                        if(box.gap(bounds(a))<=nearby||now.gap(bounds(a))>nearby)continue;
                        if(shape.IsEmpty())shape=car.solid(member).Transform(r.matrix());
                        auto gap=clear(a,shape,member+" vs "+key);
                        log<<name<<" at "<<t<<" of travel, "<<member<<" vs "<<key<<" gap "<<gap<<" mm\n";
                        ++entering;
                    }
                }
            }
            ++n;
        }
    }
    require(moved.size()==links::channels().size(),"Missing motion positive control");
    log<<n<<" channel settings with "<<moved.size()<<" active controls and "<<tracks.size()
       <<" tracks. Wheel speed components fixed.\n"
       <<posed<<" moved placements, "<<entering<<" newly near pairs tested\n";
    // Sample the only moving neighbours within the rest guard, with a
    // real door mesh and each study member. Poses are inspection samples.
    for(auto& [id,b]:car.boxes){
        std::string track=car.info(id).at("motion_track");
        if(track.empty()||std::none_of(parts.begin(),parts.end(),[&](auto& p){
            return b.gap(bounds(p.second))<=nearby;}))continue;
        auto name=links::channel(track);
        require(name.starts_with("rear-door-"),"New moving neighbour "+id);
        auto s=car.solid(id);
        double best=1.e6;
        for(double t:{.25,.5,.75,1.}){
            auto r=links::resolve(track,{{name,t*links::channels().at(name).maximum}});
            auto shifted=s.Transform(r.matrix());
            for(auto& [key,part]:parts){
                if(!key.starts_with("suspension-rear-")||key.back()!=id.back())continue;
                best=std::min(best,clear(part,shifted,id));
            }
        }
        require(best>12.&&best<1.e6,"Door guard");
        log<<id<<" four opening samples, minimum "<<best<<" mm\n";
    }
}

void againstCar(Glb& car,const Parts& glb,const Parts& stl,const fs::path& dir){
    std::ofstream pairs(dir/"pairs.csv");
    pairs<<"member,neighbour,glb_mm,stl_mm\n"<<std::fixed<<std::setprecision(7);
    size_t exact=0,all=0,loaded=0;
    double internal=1.e6,external=1.e6;
    auto measure=[&](const std::string& key,const std::string& id,const Solid& g,const Solid& s){
        double a=clear(glb.at(key),g,key+" vs "+id),b=clear(stl.at(key),s,key+" vs "+id);
        near(a,b,"Exchange gap",.001);
        pairs<<key<<','<<id<<','<<a<<','<<b<<'\n';
        return std::min(a,b);
    };
    for(auto& [id,a]:glb)for(auto& [key,b]:glb){
        if(id>=key)continue;
        ++all;
        if(bounds(a).gap(bounds(b))>nearby&&bounds(stl.at(key)).gap(bounds(stl.at(id)))>nearby)continue;
        internal=std::min(internal,measure(key,id,a,stl.at(id)));
        ++exact;
    }
    std::cout<<"Within study "<<all<<" pairs, "<<exact<<" exact, minimum "<<internal<<" mm\n";
    for(auto c:corners){
        auto host=car.solid(c.key("upright")),bearing=car.solid(c.key("bearing-envelope"));
        c.locality(host,glb.at(c.key("upright")));
        for(auto* parts:{&glb,&stl}){
            std::cout<<(parts==&glb?"GLB ":"STL ");
            c.verify(*parts,host,bearing,std::cout);
        }
    }
    all=exact=0;
    for(auto& [id,b]:car.boxes){
        if(glb.contains(id))continue; // replacement has already been tested above
        Solid shape;
        for(auto& [key,a]:glb){
            ++all;
            if(bounds(a).gap(b)>nearby&&bounds(stl.at(key)).gap(b)>nearby)continue;
            if(shape.IsEmpty()){shape=car.solid(id);++loaded;}
            double d=measure(key,id,shape,shape);
            if(key.find("-wheel-speed-")!=std::string::npos)
                require(d>1.5,"Sensor guard "+id);
            external=std::min(external,d);
            ++exact;
        }
    }
    require(pairs.good()&&exact>0&&all==12*(car.rows.size()-4)&&external>.19,"Missing neighbours or material guard");
    std::cout<<"Vehicle "<<car.boxes.size()<<" IDs, "<<all<<" pairs, "<<exact
             <<" exact in each format against "<<loaded<<" solids, minimum "<<external<<" mm\n";
}

// For a complete revolution every vertex retains its Y and projected
// radius. On each wheel triangle, projection on a common radial unit
// vector bounds radius below, even when the nearest point is interior.
// Combine this with its axial interval, never just vertex distances.
double rollGuard(const Solid& moving,const Solid& fixed,V hub){
    auto vertex=[](const Mesh& m,size_t i){return V(&m.vertProperties[i*m.numProp]);};
    auto a=fixed.GetMeshGL64(),b=moving.GetMeshGL64();
    double outer=0.;
    for(size_t i=0;i<a.vertProperties.size()/a.numProp;++i){
        auto v=vertex(a,i)-hub;
        outer=std::max(outer,std::hypot(v.x,v.z));
    }
    double best=1.e6,y0=low(fixed).y,y1=high(fixed).y;
    for(size_t k=0;k<b.triVerts.size();k+=3){
        V p=vertex(b,b.triVerts[k])-hub,q=vertex(b,b.triVerts[k+1])-hub,
          r=vertex(b,b.triVerts[k+2])-hub;
        V direction=p+q+r;direction.y=0.;
        if(length(direction)>0.)direction=normalize(direction);
        double radial=std::min({dot(p,direction),dot(q,direction),dot(r,direction)});
        double axial=std::max({0.,y0-std::max({p.y,q.y,r.y}),std::min({p.y,q.y,r.y})-y1});
        best=std::min(best,std::hypot(std::max(0.,radial-outer),axial));
    }
    return best;
}

// A second, finer rotational bound includes the COMPLETE upright and
// inner shaft. For each source triangle all possible radius values lie
// between a supporting projection and the maximum vertex radius. Bin
// those limits outward over its full axial extent in half-mm slabs.
// Distances between slab intervals bound every angle by the reverse
// triangle inequality. These are certificates, not sampled poses.
struct Interval {double lo=1.e6,hi=0.;};
using Profile=std::map<int,Interval>;
Profile profileOf(const Solid& solid,V hub){
    Profile ranges;
    auto m=solid.GetMeshGL64();
    auto point=[&](size_t j){return V(&m.vertProperties[m.numProp*m.triVerts[j]])-hub;};
    for(size_t j=0;j<m.triVerts.size();j+=3){
        V a=point(j),b=point(j+1),c=point(j+2);
        // A single direction based on the centroid can approach zero
        // at a broad face far from the axis. Also consider the support
        // normal to each edge, including its clamped endpoint cases.
        auto support=[&](V p,V edge){
            p.y=edge.y=0.;
            double len2=dot(edge,edge);
            if(len2>0.)p+=edge*std::clamp(-dot(p,edge)/len2,0.,1.);
            if(length(p)<1.e-9)return 0.;
            V d=normalize(p);
            return std::min({dot(a,d),dot(b,d),dot(c,d)});
        };
        double lo=std::max({0.,support(a,b-a),support(b,c-b),support(c,a-c)});
        double hi=std::max({std::hypot(a.x,a.z),std::hypot(b.x,b.z),std::hypot(c.x,c.z)});
        int first=int(std::floor(2.*std::min({a.y,b.y,c.y})));
        int last=int(std::floor(2.*std::max({a.y,b.y,c.y})));
        for(int k=first;k<=last;++k){
            auto& row=ranges[k];
            row.lo=std::min(row.lo,lo);
            row.hi=std::max(row.hi,hi);
        }
    }
    require(!ranges.empty(),"No rotational profile");
    return ranges;
}
double profileGap(const Profile& one,const Profile& two){
    double best=1.e6;
    for(auto [i,a]:one)for(auto [j,b]:two){
        double axis=.5*std::max(0,std::abs(i-j)-1);
        if(axis>=best)continue;
        double radial=std::max({0.,a.lo-b.hi,b.lo-a.hi});
        best=std::min(best,std::hypot(axis,radial));
    }
    return best;
}

void wheels(Glb& car,const Parts& parts,const fs::path& config,const fs::path& dir){
    std::ofstream out(dir/"roll.csv");
    out<<"setup,corner,part,pickup_rest_mm,pickup_at_37_deg_mm,pickup_full_turn_bound_mm,"
          "upright_rest_mm,upright_at_37_deg_mm,upright_full_turn_bound_mm\n"
       <<std::fixed<<std::setprecision(6);
    std::set<std::string> seen;
    for(const Setup& s:readSetups(config)){
        seen.insert(s.id);
        Model wheels;
        if(!s.isStock())wheels=buildWheels(s);
        double floor=1.e6;
        for(auto c:corners){
            std::vector<Solid> group;
            for(auto& [key,a]:parts)
                if(key.starts_with("suspension-"+c.axle()+"-wheel-speed-")&&key.ends_with(c.side()))group.push_back(a);
            auto cluster=unite(group);
            require(group.size()==2&&cluster.Decompose().size()==2,"Wheel sample");
            const auto& upright=parts.at(c.key("upright"));
            auto hub=c.hub();
            auto fixed=profileOf(upright,hub);
            require(profileGap(fixed,fixed)==0.,"Rotation negative control");
            auto compare=[&](const std::string& item,const std::string& key,const Solid& wheel,bool outer){
                auto turned=wheel.Translate(-hub).Rotate(0.,37.).Translate(hub);
                auto mobile=profileOf(wheel,hub);
                double guard=outer?rollGuard(wheel,cluster,hub):profileGap(profileOf(cluster,hub),mobile);
                double rest=clear(wheel,cluster,key),trial=clear(turned,cluster,key);
                double support=profileGap(fixed,mobile);
                double atRest=clear(wheel,upright,key),atAngle=clear(turned,upright,key);
                require(guard>.5&&guard<=std::min(rest,trial)+.001,"Failed pickup roll guard "+key);
                require(support>.5&&support<=std::min(atRest,atAngle)+.001,
                        "Failed upright roll guard "+key+" "+std::to_string(support));
                if(outer)floor=std::min(floor,guard);
                out<<s.id<<','<<c.axle()<<c.side()<<','<<item<<','<<rest<<','<<trial<<','<<guard
                   <<','<<atRest<<','<<atAngle<<','<<support<<'\n';
            };
            if(s.isStock()){
                auto shank="drivetrain-"+c.axle()+"-joint-shank"+c.side();
                compare("shank",shank,car.solid(shank),false);
                compare("hub",c.key("wheel-hub-proxy"),car.solid(c.key("wheel-hub-proxy")),false);
            }
            for(std::string item:{"tyre","rim"}){
                auto key=c.axle()+"-wheels-"+c.axle()+"-";
                if(item=="rim")key+=s.isStock()?"performance-":"study-";
                key+=item+c.side();
                Solid wheel;
                if(s.isStock())wheel=car.solid(key);
                else{
                    Catalogue ids;
                    for(auto& p:wheels.parts)if(ids.next(p)==key)wheel=exchangeMesh(p);
                    require(!wheel.IsEmpty(),"Wheel configuration "+key);
                }
                compare(item,key,wheel,true);
            }
        }
        std::cout<<s.id<<" tyre and rim full-turn lower bound "<<floor<<" mm\n";
    }
    require(seen==std::set<std::string>{"factory20","square20","study19","study21"}&&out.good(),
            "Wheel coverage");
}
} // namespace

int main(int argc,char** argv){
    try{
        require(argc==4,"wheel_speed vehicle.glb wheels.json output-directory");
        std::cout<<std::fixed<<std::setprecision(6)<<std::unitbuf;
        fs::path dir=argv[3];
        fs::create_directories(dir);
        require(fs::is_empty(dir),"Expected empty directory");
        Glb base(argv[1]);
        auto m=alternatives(base);
        checkLabels(m);
        writeGlb(dir/"study.glb",m);
        writeAssembly3mf(dir/"seats.3mf",m,1.);
        Glb study(dir/"study.glb");
        auto glb=roundTrip(m,study,base,dir,false),stl=roundTrip(m,study,base,dir,true);
        std::cout<<"12 individual GLB and mm STL components, mirrored pickup regions in both formats\n";
        againstCar(base,glb,stl,dir);
        poseChecks(m,base,glb,std::cout);
        wheels(base,glb,argv[2],dir);
        std::cout<<"PASS paired receiver study only, no demonstrated physical fit\n";
    }catch(const std::exception& e){
        std::cerr<<"FAIL "<<e.what()<<'\n';
        return 1;
    }
}
