// Independent OCCT STEP readback. No sewing, healing requests or remeshing.
#include "verify.hpp"
#include <OSD_ThreadPool.hxx>
#include <STEPControl_Reader.hxx>
#include <Standard_Failure.hxx>
#include <iomanip>
#include <iostream>

using namespace facet;

static void check(const char* stl,const char* step) {
    const Mesh m=load(stl);
    STEPControl_Reader reader;
    require(reader.ReadFile(step)==IFSelect_RetDone,"STEP read error");
    require(reader.NbRootsForTransfer()==1 && reader.TransferRoots()==1 && reader.NbShapes()==1,
            "expected exactly one transferred STEP product");
    const auto r=compare(m,reader.OneShape());
    std::cerr<<"solids=1 shells=1 faces="<<r.faces<<" edges="<<r.edges<<" vertices="<<r.vertices<<"\n";
    std::cout<<std::setprecision(17)<<"RESULT "<<r.faces<<" "<<r.edges<<" "<<r.vertices<<" "
             <<r.inputVolume<<" "<<r.volume<<" "<<r.maxDelta<<" "<<r.boxDelta;
    for (auto v:{r.lo,r.hi}) for (double x:v) std::cout<<" "<<x;
    std::cout<<"\n";
}

int main(int argc,char** argv) try {
    if (argc!=3) {
        std::cerr<<"usage: p2_check_step INPUT.stl OUTPUT.step\n";
        return 2;
    }
    OSD_ThreadPool::DefaultPool(1)->SetNbDefaultThreadsToLaunch(1);
    check(argv[1],argv[2]);
    return 0;
} catch (const Standard_Failure& e) {
    std::cerr<<"OCCT: "<<e.GetMessageString()<<"\n";
    return 1;
} catch (const std::exception& e) {
    std::cerr<<"p2_check_step: "<<e.what()<<"\n";
    return 1;
}
