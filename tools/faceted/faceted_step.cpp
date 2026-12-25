// Portable C++20. One installed binary STL to one AP214 faceted product.
#include "mesh.hpp"
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <locale>

using namespace facet;

static std::string timestamp() {
    auto now=std::time(nullptr);
    if (const char* epoch=std::getenv("SOURCE_DATE_EPOCH")) {
        std::size_t used=0;
        const auto count=std::stoll(epoch,&used);
        require(count>=0 && epoch[used]=='\0',"bad SOURCE_DATE_EPOCH");
        now=static_cast<std::time_t>(count);
    }
    const auto utc=std::gmtime(&now);
    char result[32];
    require(utc && std::strftime(result,sizeof(result),"%Y-%m-%dT%H:%M:%SZ",utc),"bad timestamp");
    return result;
}

static void write_step(std::ostream& out,const Mesh& m,const std::string& id) {
    out.imbue(std::locale::classic());
    out<<std::scientific<<std::uppercase<<std::setprecision(std::numeric_limits<double>::max_digits10-1);
    out<<"ISO-10303-21;\nHEADER;\n"
       <<"FILE_DESCRIPTION(('FACETED_BREP | installed mm | STL triangles | fit unverified'),'2;1');\n"
       <<"FILE_NAME('"<<id<<".step','"<<timestamp()<<"',('P2'),('P2'),'p2_faceted_step','P2','');\n"
       <<"FILE_SCHEMA(('AUTOMOTIVE_DESIGN { 1 0 10303 214 1 1 1 1 }'));\n"
       <<"ENDSEC;\nDATA;\n"
       <<"#1=APPLICATION_PROTOCOL_DEFINITION('international standard','automotive_design',2000,#2);\n"
       <<"#2=APPLICATION_CONTEXT('core data for automotive mechanical design processes');\n"
       <<"#3=SHAPE_DEFINITION_REPRESENTATION(#4,#10);\n"
       <<"#4=PRODUCT_DEFINITION_SHAPE('','',#5);\n"
       <<"#5=PRODUCT_DEFINITION('design','',#6,#9);\n"
       <<"#6=PRODUCT_DEFINITION_FORMATION('','',#7);\n"
       <<"#7=PRODUCT('"<<id<<"','"<<id<<"','FACETED_BREP from installed STL in mm',(#8));\n"
       <<"#8=PRODUCT_CONTEXT('',#2,'mechanical');\n"
       <<"#9=PRODUCT_DEFINITION_CONTEXT('part definition',#2,'design');\n"
       <<"#10=FACETED_BREP_SHAPE_REPRESENTATION('',(#17),#11);\n"
       <<"#11=(GEOMETRIC_REPRESENTATION_CONTEXT(3) GLOBAL_UNCERTAINTY_ASSIGNED_CONTEXT((#15))\n"
       <<"GLOBAL_UNIT_ASSIGNED_CONTEXT((#12,#13,#14)) REPRESENTATION_CONTEXT('','3D'));\n"
       <<"#12=(LENGTH_UNIT() NAMED_UNIT(*) SI_UNIT(.MILLI.,.METRE.));\n"
       <<"#13=(NAMED_UNIT(*) PLANE_ANGLE_UNIT() SI_UNIT($,.RADIAN.));\n"
       <<"#14=(NAMED_UNIT(*) SI_UNIT($,.STERADIAN.) SOLID_ANGLE_UNIT());\n"
       <<"#15=UNCERTAINTY_MEASURE_WITH_UNIT(LENGTH_MEASURE(1.E-07),#12,'distance_accuracy_value','');\n"
       <<"#16=PRODUCT_RELATED_PRODUCT_CATEGORY('part',$,(#7));\n"
       <<"#17=FACETED_BREP('"<<id<<"',#18);\n";
    constexpr std::size_t point=19;
    std::size_t face=point+m.points.size();
    out<<"#18=CLOSED_SHELL('',(";
    for (std::size_t i=0;i<m.triangles.size();++i) {
        if (i) out<<(i%8==0?",\n":",");
        out<<"#"<<face+7*i;
    }
    out<<"));\n";
    auto vector=[&](std::size_t i,const char* kind,Vec v) {
        out<<"#"<<i<<"="<<kind<<"('',("<<v[0]<<","<<v[1]<<","<<v[2]<<"));\n";
    };
    for (std::size_t i=0;i<m.points.size();++i) vector(point+i,"CARTESIAN_POINT",m.points[i]);
    for (auto [a,b,c]:m.triangles) {
        const auto x=sub(m.points[b],m.points[a]);
        const auto z=cross(x,sub(m.points[c],m.points[a]));
        out<<"#"<<face<<"=FACE_SURFACE('',(#"<<face+1<<"),#"<<face+3<<",.T.);\n"
           <<"#"<<face+1<<"=FACE_OUTER_BOUND('',#"<<face+2<<",.T.);\n"
           <<"#"<<face+2<<"=POLY_LOOP('',(#"<<point+a<<",#"<<point+b<<",#"<<point+c<<"));\n"
           <<"#"<<face+3<<"=PLANE('',#"<<face+4<<");\n"
           <<"#"<<face+4<<"=AXIS2_PLACEMENT_3D('',#"<<point+a<<",#"<<face+5<<",#"<<face+6<<");\n";
        vector(face+5,"DIRECTION",unit(z));
        vector(face+6,"DIRECTION",unit(x));
        face+=7;
    }
    out<<"ENDSEC;\nEND-ISO-10303-21;\n";
}

int main(int argc,char** argv) try {
    if (argc!=3 && argc!=4) {
        std::cerr<<"usage: p2_faceted_step INPUT.stl NEW.step [component_id]\n";
        return 2;
    }
    fs::path in(argv[1]),out(argv[2]);
    const std::string id=argc==4 ? argv[3] : in.stem().string();
    require(!id.empty() && id.size()<=128 && id!="." && id!=".." &&
            id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")==std::string::npos,
            "expected ASCII component ID [A-Za-z0-9._-] of 1 to 128 characters");
    require(out.extension()==".step" || out.extension()==".stp","expected .step or .stp output");
    const auto mesh=load(in);
    // Reserve the exact name exclusively, including when called outside the batch.
    std::ostringstream stream;
    stream.exceptions(std::ios::badbit|std::ios::failbit);
    write_step(stream,mesh,id);
    const auto bytes=std::move(stream).str();
    std::FILE* file=std::fopen(argv[2],"wbx");
    require(file!=nullptr,"cannot exclusively create output (exists or inaccessible)");
    const bool ok=std::fwrite(bytes.data(),1,bytes.size(),file)==bytes.size();
    if (std::fclose(file)!=0 || !ok) {
        std::error_code ignored;
        fs::remove(out,ignored);
        throw std::runtime_error("failed to write STEP");
    }
    std::cout<<id<<" "<<mesh.points.size()<<" vertices "<<mesh.triangles.size()
             <<" triangles "<<std::setprecision(17)<<mesh.volume<<" mm3\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr<<"p2_faceted_step: "<<e.what()<<"\n";
    return 1;
}
