#include "p2/model.hpp"
#include <fstream>
#include <iomanip>

namespace p2 {
namespace {
// UK Polestar 2 manual, MY22 and MY24, article fb621c8c02d1580bc0a801511e34d428.
// The diagrams tie the letters to several separate projections. Neither the
// factory screw diameter nor a common origin for those projections is given.
constexpr int A=1082,B=83,C=6,D=145,E=67,F=8,G=380,H=1048,I=524;
static_assert(H==2*I);
struct LocalSketch {
    std::ofstream f;
    explicit LocalSketch(const fs::path& file):f(file){
        f.exceptions(std::ios::badbit|std::ios::failbit);
        f<<std::fixed<<std::setprecision(5)
          <<"999\nLocal diagram in mm. No vehicle origin or hole diameters. Reference only."
            "\n0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n9\n$INSUNITS\n70\n4\n0\nENDSEC"
            "\n0\nSECTION\n2\nENTITIES\n";
    }
    void xy(P p){f<<"10\n"<<p.x<<"\n20\n"<<p.y<<"\n30\n0\n";}
    void line(P a,P b,const char* layer="PROJECTION"){
        f<<"0\nLINE\n100\nAcDbEntity\n8\n"<<layer<<"\n100\nAcDbLine\n";
        xy(a);f<<"11\n"<<b.x<<"\n21\n"<<b.y<<"\n31\n0\n";
    }
    void mark(P p,const char* name,double w){
        f<<"0\nPOINT\n100\nAcDbEntity\n8\n"<<name<<"\n100\nAcDbPoint\n";
        xy(p);
        line(p-P{w,0},p+P{w,0},name);
        line(p-P{0,w},p+P{0,w},name);
    }
    void text(P p,double size,const std::string& name){
        f<<"0\nTEXT\n100\nAcDbEntity\n8\nANNOTATION\n100\nAcDbText\n";
        xy(p);f<<"40\n"<<size<<"\n1\n"<<name<<"\n100\nAcDbText\n";
    }
    void finish(){f<<"0\nENDSEC\n0\nEOF\n";f.close();}
};
} // namespace

Json interfaceNotes(){
    Json units{{"A",A},{"B",B},{"C",C},{"D",D},{"E",E},{"F_deg",F},{"G",G},{"H",H},{"I",I}};
    return {{"fit_verified",false},{"registered_to_vehicle",false},{"market","UK"},
        {"units","mm unless marked"},{"years",{2022,2024}},{"published",units},
        {"sources",{
          "https://www.polestar.com/uk/manual/polestar-2/2022/article/fb621c8c02d1580bc0a801511e34d428/",
          "https://www.polestar.com/uk/manual/polestar-2/2024/article/fb621c8c02d1580bc0a801511e34d428/"}},
        {"local_side",{{"axes","aft, up. X at forward witness. Z on upper witness line."},
            {"forward_xz",Json{0,-C}},{"aft_xz",Json{D,0}},{"ball_z",-E},{"ball_x",nullptr},
            {"basis","Local reading of C, D and E from MY22 illustration. Compare only."}}},
        {"local_transverse",{{"axes","positive right, zero at ball centre plane"},
            {"reference_lines",Json{-I,0,I}},{"span_check",2*I==H}}},
        {"unresolved",{{"F","Local inclination of side beam. Vehicle rake unknown."},
            {"G","Depth witness is ambiguous. No mapping to either local origin."}}},
        {"longitudinal_check",{{"from_nominal_rear_axle",Car::rear+A},
            {"if_bumper_witness_at_rearmost_extremum",Car::length+B},
            {"mismatch_mm",Car::length+B-Car::rear-A},
            {"conclusion","The two assumed anchors disagree. No US global mount coordinates inferred."}}},
        {"limitation","Separate UK projections. No drilling, machining, fit or load specification."}};
}

void writeInterfaces(const fs::path& folder){
    fs::create_directories(folder);
    writeJson(folder/"towbar.json",interfaceNotes());
    {
        LocalSketch s(folder/"local-side.dxf");
        s.mark({0,-C},"FORWARD_WITNESS",2.5);
        s.mark({D,0},"AFT_WITNESS",2.5);
        s.line({-8,0},{D+8,0});s.line({-8,-C},{14,-C});
        s.line({-8,-E},{D+8,-E},"BALL_HEIGHT_ONLY");
        s.line({0,7},{0,17});s.line({D,7},{D,17});s.line({0,14},{D,14});
        s.text({58,16},4,"D  145 mm");
        s.text({17,-8},3.5,"C  6 mm below upper line");
        s.text({0,-E+3},3.5,"E  67 mm down. Ball X unknown");
        s.text({0,-29},5,"UK MY22 / MY24    LOCAL SIDE VIEW");
        s.text({0,-40},3.4,"+X aft   +Z up    /    Marks indicate reference points.");
        s.text({0,-49},3.4,"Unknown vehicle origin, tolerances and hole sizes.");
        s.text({0,-58},3.4,"For comparison only. Do not use as a drill pattern.");
        s.finish();
    }
    {
        LocalSketch s(folder/"local-width.dxf");
        for(int x:{-I,0,I})s.line({double(x),-46},{double(x),106},x?"REFERENCE_LINE":"CENTRELINE");
        s.line({-I,90},{I,90});s.line({0,28},{I,28});
        s.text({-60,105},21,"H  1048 mm");s.text({190,41},20,"I  524 mm");
        s.text({-I,-100},26,"UK MY22 / MY24    LOCAL WIDTH");
        s.text({-I,-145},19,"+Y right. Reference lines only. Heights and depths unknown.");
        s.text({-I,-180},19,"No installation or load data. Do not use as a drill pattern.");
        s.finish();
    }
}
} // namespace p2
