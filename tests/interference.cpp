// These fixtures call the same solid and boundary decisions as the
// installed STEP audit. A result is a statement about common material.
#include "../tools/step-check.hpp"
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_NurbsConvert.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakeCone.hxx>
#include <BRepPrimAPI_MakeSphere.hxx>
#include <BRepPrimAPI_MakeTorus.hxx>

using namespace verification;
namespace {
void require(bool b,std::string message){
    if(!b)throw std::runtime_error(message);
}
Item fixture(std::string name,TopoDS_Shape shape){
    Item q;
    q.id=q.name=name;q.shape=shape;
    require(BRepCheck_Analyzer(q.shape).IsValid(),"Bad fixture "+name);
    BRepBndLib::AddOptimal(q.shape,q.bounds,false,false);
    return q;
}
Item box(double x,double y,double z,double size){
    return fixture("box",BRepPrimAPI_MakeBox(gp_Pnt(x,y,z),size,size,size).Shape());
}
void compare(const Item& a,const Item& b,bool expectSeparation,double volume=-1.){
    Surface x(a),y(b);
    require(!x.tree.nodes.empty()&&!y.tree.nodes.empty(),"Missing boundary cells "+a.id+"/"+b.id);
    int count=0;bool apart=false;
    double gap=clearance+x.tolerance+y.tolerance;
    bool result=separate(a,b,x,y,gap,count,apart);
    require(result==expectSeparation,"Unexpected screen on "+a.id+"/"+b.id);
    bool flip=separate(b,a,y,x,gap,count,apart);
    require(result==flip,"Asymmetric screen on "+a.id+"/"+b.id);
    Json r;
    commonTest(a,b,r);
    double observed=r.at("common_volume_mm3");
    require(!result||r.at("common_solids")==0,"Screen overlooked common material");
    if(volume>=0.)require(std::abs(observed-volume)<1.e-5,"Unexpected common volume");
    else require(observed>0.,"Expected nonempty intersection");
}
void sample(const Item& a){
    Surface x(a);
    for(TopExp_Explorer it(a.shape,TopAbs_FACE);it.More();it.Next()){
        auto f=TopoDS::Face(it.Current());
        auto s=BRep_Tool::Surface(f);
        double a0,a1,b0,b1;
        BRepTools::UVBounds(f,a0,a1,b0,b1);
        for(int i=0;i<=19;++i)for(int j=0;j<=23;++j){
            bounds::Box q;
            q.add(bounds::position(s->Value(std::lerp(a0,a1,i/19.),std::lerp(b0,b1,j/23.))));
            bool found=false;
            for(auto& c:x.tree.cells){
                if(c.box.clear(q,1.e-6))continue;
                auto k=c.split();
                if(k[0].box.clear(q,1.e-6)&&k[1].box.clear(q,1.e-6))continue;
                found=true;break;
            }
            require(found,"Bounding envelope excludes point on "+a.id);
        }
    }
}
} // namespace

int main()try{
    auto unit=box(0.,0.,0.,10.);
    compare(unit,box(10.06,0.,0.,10.),true,0.);
    compare(unit,box(10.005,0.,0.,10.),false,0.); // inside numerical allowance
    compare(unit,box(10.,0.,0.,10.),false,0.);
    compare(unit,box(9.75,0.,0.,10.),false,25.);
    compare(unit,box(1.,1.,1.,1.),false,1.);       // swallowed, no surface crossing
    auto pocket=fixture("closed cavity",BRepAlgoAPI_Cut(unit.shape,box(1.,1.,1.,8.).shape).Shape());
    compare(pocket,box(3.,3.,3.,3.),true,0.);
    compare(pocket,box(1.,1.,.9,2.),false,.4);
    auto ring=fixture("torus",BRepPrimAPI_MakeTorus(10.,2.).Shape());
    compare(ring,box(-1.,-1.,-1.,2.),true,0.);
    compare(ring,box(9.,-.25,-.25,.5),false,.125);
    compare(ring,box(11.7,-.25,-.25,.5),false);
    auto tube=fixture("cylinder",BRepPrimAPI_MakeCylinder(4.,8.).Shape());
    compare(tube,box(3.1,3.1,1.,2.),true,0.);
    compare(tube,box(3.1,1.,1.,2.),false);
    auto bs=fixture("rational cylinder",BRepBuilderAPI_NurbsConvert(tube.shape).Shape());
    compare(bs,box(3.1,3.1,1.,2.),true,0.);
    compare(bs,box(3.1,1.,1.,2.),false);
    gp_Ax2 axis({451.2,-710.5,115.1},{.4,-.3,-.55});
    auto cone=fixture("cone",BRepPrimAPI_MakeCone(axis,5.2,1.7,14.,5.82).Shape());
    auto ball=fixture("sphere",BRepPrimAPI_MakeSphere(axis,2.).Shape());
    auto tor=fixture("trimmed torus",BRepPrimAPI_MakeTorus(axis,11.,1.1,6.26).Shape());
    for(auto& f:{unit,ring,tube,bs,cone,ball,tor})sample(f);
    std::cout<<"14 comparisons with OCCT solids and 7 boundary fixtures passed\n";return 0;
}catch(const Standard_Failure& e){std::cerr<<e.GetMessageString()<<'\n';return 1;}
 catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
