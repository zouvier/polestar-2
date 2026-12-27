// Standalone output regression. Supply an empty directory for exchange checks.
#include "pickup_glb.hpp"
#include "p2/clearance.hpp"
#include "p2/closures.hpp"
#include <cmath>
#include <iostream>

namespace {
using namespace wheelSpeedTest;
using std::string;
using Parts=std::map<string,Solid>;

void near(double a,double b,const string& what){
    require(std::abs(a-b)<.002,what+" measured "+std::to_string(a));
}
double volume(const Solid& s){
    require(s.Status()==Solid::Error::NoError,"Boolean failure");
    return s.IsEmpty()?0.:s.Volume();
}
void gap(const Solid& a,const Solid& b,double expected,const string& label){
    require(volume(a^b)==0.,"Interference "+label);
    near(clearance::surfaceSeparation(a,b),expected,label);
}
void travel(const Solid& moving,const Solid& fixed,V delta,const string& label){
    require(!clearance::linearContact(moving,fixed,delta).found,"Travel blocked "+label);
}
void stop(const Solid& moving,const Solid& fixed,V delta,double expect,const string& label){
    auto hit=clearance::linearContact(moving,fixed,delta);
    require(hit.found,"Missing stop "+label);
    near(hit.fraction*length(delta),expect,label);
    require(volume(moving.Translate(delta)^fixed)>.01,"Weak stop "+label);
}
struct Site {
    bool front,left;
    string prefix()const{return front?"drivetrain-front-":"drivetrain-rear-";}
    string id(string item)const{return prefix()+item+(left?"-l":"-r");}
    string lip()const{return prefix()+(left?"output-lip-left-insert":"output-lip-right-insert");}
    V out()const{return {0.,left?-1.:1.,0.};}
    V origin()const{return V{front?860.:3595.,0.,345.}+(front?185.:204.)*out();}
    Solid gauge(double from,double to,double radius)const{
        V a=origin()+from*out(),b=origin()+to*out();
        return cylinderY(radius,std::min(a.y,b.y),std::max(a.y,b.y),a.x,a.z,96);
    }
    // Test continuous rings and cores in the finished solids. A few
    // diameters from a section could miss slots, webs or a closed end.
    void land(const Solid& part,double a,double b,double inner,double outer,const string& label)const{
        auto required=gauge(a,b,outer);
        if(inner)required=required-gauge(a-1.,b+1.,inner);
        auto loss=required-part;
        require(loss.Status()==Solid::Error::NoError&&loss.IsEmpty(),"Missing material "+label);
    }
    void verify(const Parts& p)const{
        const auto& cover=p.at(id("reduction-cover"));
        const auto& collar=p.at(id("output-collar"));
        const auto& seal=p.at(lip());
        const auto& bell=p.at(id("inboard-boot"));
        const auto& shaft=p.at(id("halfshaft"));
        const auto& outer=p.at(id("outboard-boot"));
        for(auto name:{id("reduction-cover"),id("output-collar"),lip(),id("inboard-boot"),id("halfshaft")}){
            const auto& s=p.at(name);
            require(s.Decompose().size()==1&&s.Genus()==(name==id("halfshaft")?0:1),"Passage topology "+name);
        }
        land(cover,-26.9,-.1,34.1,54.,"boss");
        land(cover,-25.4,-6.1,30.6,34.2,"counterbore shoulder");
        land(collar,-4.35,8.9,30.1,33.2,"register root");
        land(collar,.76,15.9,30.1,46.8,"seal carrier");
        land(seal,-1.9,16.9,23.1,26.8,"lip");
        land(bell,21.6,35.4,23.5,32.6,"large end");
        land(bell,35.6,38.9,20.9,37.,"shoulder");
        land(bell,98.1,104.9,20.9,22.9,"neck");
        land(shaft,-35.9,(front?403.:384.)-.1,0.,15.9,"continuous shaft");
        land(shaft,-11.4,16.9,0.,20.9,"journal");
        land(shaft,22.1,33.4,0.,22.4,"joint");
        land(shaft,95.1,102.9,0.,19.7,"neck support");
        for(auto part:{&cover,&collar,&seal,&bell})
            require(volume(gauge(-40.,106.,20.7)^*part)==0.,"Axial obstruction "+lip());
        gap(collar,cover,.699,"counterbore");
        gap(cover,seal,4.338,"back of insert");
        gap(cover,shaft,9.478,"through boss");
        gap(cover,bell,20.,"face to boot");
        gap(collar,seal,.479,"lip exterior");
        gap(collar,shaft,8.979,"shaft to collar");
        gap(collar,bell,2.,"bell face");
        gap(bell,seal,3.,"boot opening");
        gap(seal,shaft,.970,"journal");
        gap(bell,shaft,.863,"joint envelope");
        gap(outer,shaft,2.,"outboard datum");

        // Independent subassembly paths. The inboard set has cleared
        // the lip by 55 mm. The installed wheel end precludes this move.
        for(auto part:{&shaft,&bell})for(auto host:{&seal,&collar,&cover})
            travel(*part,*host,55.*out(),"stub withdrawal");
        stop(shaft,outer,3.*out(),2.,"outboard boot");
        travel(bell,shaft,400.*out(),"separate boot");
        travel(collar,cover,24.*out(),"register");
        stop(collar,cover,-1.*out(),.7,"cover face");
        stop(bell,collar,-3.*out(),2.,"collar face");
        stop(shaft,bell,2.*out(),1.5,"boot shoulder");
        // Separate axial clearance challenge relative to the fixed lip.
        for(auto part:{&cover,&collar,&shaft,&bell})
            travel(*part,seal,153.*out(),"display opening");
        for(auto host:{&cover,&collar,&seal,&bell})
            travel(shaft,*host,.35*V{1.,0.,0.}-.45*out(),"offset test");
        // A shaft-sized hole can pass the journal at rest and catch
        // the stationary seal as soon as the cover moves outward.
        auto narrow=cover+(gauge(-23.,-6.,32.)-gauge(-25.,-5.,22.8));
        require(volume(narrow^shaft)==0.,"Bad narrow-bore control");
        stop(narrow,seal,8.*out(),4.,"narrow bore");
        require(volume(shaft.Translate({1.3,0.,0.})^seal)>1.,"Missed eccentric journal");
        require(volume(collar.Translate({1.,0.,0.})^cover)>1.,"Missed eccentric collar");
    }
    void verifyPassage(const Parts& p)const{
        const auto& cover=p.at(id("reduction-cover"));
        const auto& collar=p.at(id("output-collar"));
        const auto& seal=p.at(lip());
        const auto& bell=p.at(id("inboard-boot"));
        const auto& shaft=p.at(id("halfshaft"));
        const auto& outer=p.at(id("outboard-boot"));
        for(auto part:{&cover,&collar,&seal,&bell}){
            require(part->Decompose().size()==1&&part->Genus()==1,"Front passage "+lip());
            require(volume(gauge(-40.,105.7,20.7)^*part)==0.,"Capped bore "+lip());
        }
        land(cover,-26.9,-.1,34.1,54.,"boss");
        land(cover,-25.4,-6.1,30.6,34.2,"counterbore shoulder");
        land(collar,.76,15.9,30.1,46.8,"seal carrier");
        land(seal,-1.9,16.9,23.1,26.8,"lip");
        land(bell,21.6,35.4,23.5,32.6,"large end");
        land(bell,35.6,38.9,20.9,37.,"shoulder");
        land(bell,98.1,104.9,20.9,22.9,"neck");
        // Retain the short front shaft. This checks a passage and separate
        // withdrawal, not engagement with the lip or a connected drive.
        land(shaft,106.1,402.9,0.,15.9,"original shaft");
        gap(collar,cover,.7,"front faces");
        gap(cover,seal,4.338,"back of insert");
        gap(cover,bell,20.,"face to boot");
        gap(collar,seal,.479,"lip exterior");
        gap(collar,bell,2.,"bell face");
        gap(bell,seal,3.,"boot opening");
        gap(bell,shaft,4.871,"short shaft to neck");
        gap(outer,shaft,2.,"outboard datum");
        travel(bell,shaft,400.*out(),"separate front boot");
        travel(collar,cover,24.*out(),"front carrier");
        stop(collar,cover,-1.*out(),.7,"front cover face");
        stop(bell,collar,-3.*out(),2.,"front collar face");
        stop(shaft,outer,3.*out(),2.,"front outboard boot");
        for(auto part:{&cover,&collar,&shaft,&bell})
            travel(*part,seal,153.*out(),"front display opening");
        auto narrow=cover+(gauge(-23.,-6.,32.)-gauge(-25.,-5.,22.8));
        stop(narrow,seal,8.*out(),4.,"narrow front bore");
        auto capped=bell+gauge(104.,105.,22.);
        stop(capped,shaft,2.*out(),1.,"closed front neck");
    }
};
constexpr Site sites[]{{false,true},{false,false},{true,true},{true,false}};

Model build(){
    std::map<string,Site> wanted;
    for(auto site:sites){
        for(auto part:{"reduction-cover","output-collar","halfshaft","inboard-boot","outboard-boot"})
            wanted.emplace(site.id(part),site);
        wanted.emplace(site.lip(),site);
    }
    Model all,model;
    addChassis(all);
    Catalogue catalog;
    for(auto& part:all.parts){
        string id=catalog.next(part);
        if(!wanted.contains(id))continue;
        auto site=wanted.at(id);
        wanted.erase(id);
        auto a=classify(part);
        double stroke=id==site.lip()?0.:153.;
        require(length(a.apart-V{site.front?-148.:128.,0.,-293.})<1.e-8&&
                length(a.stack-stroke*site.out())<1.e-8&&
                links::track(part).empty()&&part.op==Print::Skip,"Assignment "+id);
        model.parts.push_back(part);
    }
    require(wanted.empty()&&model.parts.size()==24,"Missing output members");
    checkLabels(model);
    return model;
}
void test(const Parts& parts,const string& format){
    for(auto s:sites){
        if(s.front)s.verifyPassage(parts);
        else s.verify(parts);
    }
    std::cout<<format<<" passed both rear sets and both front passages\n";
}
} // namespace
int main(int argc,char** argv)try{
    require(argc<=2,"drive_outputs [empty-output-directory]");
    Model model=build();
    Parts raw;
    Catalogue ids;
    for(auto& part:model.parts)raw.emplace(ids.next(part),part.solid);
    test(raw,"Native");
    if(argc>=2){
        fs::path dir=argv[1];
        fs::create_directories(dir);
        require(fs::is_empty(dir),"Expected an empty directory");
        writeGlb(dir/"outputs.glb",model);
        Glb packed(dir/"outputs.glb");
        Parts glb,stl;
        Catalogue names;
        for(auto& part:model.parts){
            string id=names.next(part);
            require(packed.info(id)==component(part,id)&&packed.info(id).at("fit_verified")==false,
                    "Metadata "+id);
            auto mesh=exchangeMesh(part);
            auto file=dir/(id+".stl");
            writeStlChecked(file,mesh);
            glb[id]=packed.solid(id,true);
            stl[id]=clearance::candidate(file);
            for(auto s:{&glb[id],&stl[id]})
                require(s->NumTri()==mesh.NumTri()&&drift(bounds(*s),bounds(mesh))<.0005&&
                        std::abs(s->Volume()/mesh.Volume()-1.)<.0001,"Round trip "+id);
        }
        test(glb,"Packed GLB");
        test(stl,"Millimetre STL");
    }
    std::cout<<"PASS estimated digital seats only, physical fit unverified\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<"FAIL "<<e.what()<<'\n';
    return 1;
}
