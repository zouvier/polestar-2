#include "p2/assembly.hpp"
#include <manifold/cross_section.h>
#include "p2/contact.hpp"
#include "p2/openings.hpp"
#include "optic_products.hpp"
#include "../src/fascia_retention.hpp"
#include "../src/roof_return.hpp"
#ifdef P2_HAS_STEP
#include "belt_products.hpp"
#include "brake_cad_test.hpp"
#include "mount_cad.hpp"
#endif
#include <algorithm>
#include <cmath>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <sstream>

using namespace p2;
namespace {
int checkedCount=0;
void require(bool condition,const std::string& what){
    ++checkedCount;
    if(!condition) throw std::runtime_error(what);
}
void near(double a,double b,double eps=1e-6) {
    require(std::isfinite(a)&&std::abs(a-b)<=eps,"Expected "+std::to_string(b)+", got "+std::to_string(a));
}
template<class F> void reject(F test){
    bool failed=false;
    try{test();}catch(const std::exception&){failed=true;}
    require(failed,"Expected invalid data to be rejected");
}
std::string slurp(fs::path p){
    std::ifstream file(p,std::ios::binary);
    return {std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
}
void wheels(const fs::path& cfg,const fs::path& temp,const std::vector<Setup>& sets) {
    require(sets.size()==4&&sets[0].isStock()&&!sets[1].isStock(),"Stock setup contract");
    auto& s=sets.front();
    near(s.front.wheel.half(),101.6);near(s.rear.wheel.half(),114.3);
    near(s.front.face(),851);near(s.rear.face(),853.5);
    near(s.front.wheel.radius(),352);near(s.rear.wheel.radius(),352);
    near(s.front.wheel.rimRadius(),254);
    near(s.front.wheel.casingWidth(true),243.84);
    near(s.rear.wheel.casingWidth(true),254.);
    near(s.report()["rear"]["casing_outer_abs_y_estimate_mm"],927.5);
    near(s.report()["front"]["section_mm"],245.);
    near(sets.at(1).report()["rear"]["casing_width_estimate_mm"],245.);
    near(s.front.report()["disc_center_abs_y_mm_inferred"],820.5);
    near(s.rear.report()["disc_center_abs_y_mm_inferred"],820.5);
    for(auto& v:sets){
        near(v.front.face(),s.front.face());near(v.rear.face(),s.rear.face());
        require(!v.report()["fit_verified"].get<bool>(),"Never approve fit automatically");
    }
    near(sets[1].front.center(),803);near(sets[1].rear.center(),805.5);
    near(sets[1].front.report()["outer_bead_out_delta_mm"],8.35);
    near(sets[1].front.report()["inner_bead_in_delta_mm"],4.35);
    near(sets[1].rear.report()["outer_bead_out_delta_mm"],-1.35);
    near(sets[1].rear.report()["inner_bead_in_delta_mm"],-11.35);
    near(sets[2].front.report()["track_mm"],1618);near(sets[2].rear.report()["track_mm"],1623);
    near(sets[2].front.nominalDelta(),-.45);near(sets[3].rear.nominalDelta(),.45);
    auto json=readJson(cfg);
    for(std::string id:{"","../bad","cabin","exterior"," A","__proto__"}){
        auto bad=json[0];bad["id"]=id;reject([&]{parseSetup(bad);});
    }
    for(auto key:{"rim_in","width_in","et_mm","tyre_mm","aspect_pct"}){
        auto bad=json[1];bad["front"][key]=-1;reject([&]{parseSetup(bad);});
        bad["front"][key]="8";reject([&]{parseSetup(bad);});
    }
    auto bad=json[0];bad["front"]["et_mm"]=49;
    reject([&]{parseSetup(bad);});
    bad["id"]="personal";auto trial=parseSetup(bad);
    near(trial.front.center(),802);near(trial.rear.center(),800.5);
    bad["rear"]["extra"]=123;reject([&]{parseSetup(bad);});
    json.push_back(json[0]);writeJson(temp/"dupes.json",json);
    reject([&]{readSetups(temp/"dupes.json");});
}
void crossSections(const fs::path& dir){
    auto b=box({121,-78,69},{62,44,28});
    for(auto [a,pos,bounds]:std::vector<std::tuple<char,double,std::array<double,4>>>{
            {'x',121,{-100,55,-56,83}},{'y',-78,{90,55,152,83}},{'z',69,{90,-100,152,-56}}}){
        auto rings=sections(b,a,pos);require(rings.size()==1,"Expected one slice");
        for(double boundary:{low(b)[a-'x'],high(b)[a-'x']}){
            auto edge=sections(b,a,boundary);
            require(edge.size()==1,"Expected both end faces in section");
            auto perimeter=dxfRing(edge.front(),a);
            double area=0.;
            for(size_t j=0;j<perimeter.size();++j)
                area+=cross(perimeter[j],perimeter[(j+1)%perimeter.size()]);
            near(std::abs(area*.5),(bounds[2]-bounds[0])*(bounds[3]-bounds[1]));
        }
        require(sections(b,a,high(b)[a-'x']+.0001).empty(),"No phantom face beyond upper bound");
        auto file=dir/(std::string(1,a)+".dxf");
        writeDXF(file,rings,a,pos);
        auto txt=slurp(file);
        require(txt.find("$INSUNITS\n70\n4\n")!=std::string::npos,"DXF must be mm");
        require(txt.find("AcDbLayerTableRecord\n2\nREFERENCE_ONLY\n")<txt.find("ENTITIES\n"),
                "Declare the body reference layer before any DXF entities");
        auto p=txt.find("70\n1\n10\n");
        require(p!=std::string::npos,"DXF closed");
        std::istringstream stream(txt.substr(p+5));
        int code;double v;std::array<double,4> bnd{1e9,1e9,-1e9,-1e9};
        while(stream>>code>>v&&code!=0){
            int j=code==10?0:1;
            bnd[j]=std::min(bnd[j],v);bnd[j+2]=std::max(bnd[j+2],v);
        }
        for(int i=0;i<4;i++)near(bnd[i],bounds[i]);
    }
    reject([&]{sections(b,'q',0);});
    Poly tangent{{-497,232},{-497,232},{-533,232},{-533,232},{-497,232}};
    auto trace=dxfRing(tangent,'x');
    require(trace.size()==2,"Tangent edge has no cut area");
    near(trace[0].x,232);near(trace[0].y,497);near(trace[1].y,533);
    require(dxfRing({{2,4},{2,4},{2,4}},'z').size()==1,"Point tangency");
    require(dxfRing({{2,4},{2,4},{8,2},{3,1},{2,4}},'z').size()==3,"Repeated vertex at a corner");
    reject([&]{dxfRing({{0.,0.},{1.,0.},{1.,1.e-10}},'x');});
    reject([&]{dxfRing({{0.,0.},{1.,0.},{2.,1.e-10}},'y');});
    auto file=dir/"tangent.dxf";
    writeDXF(file,{tangent,{{1,0},{3,4},{5,0}}},'x',875);
    auto mixed=slurp(file);
    require(mixed.find("999\nP2 zero-area contact REFERENCE_ONLY 232.00000000,497.00000000 232.00000000,533.00000000")!=std::string::npos,
            "Tangent location must survive export");
    auto pos=mixed.find("LWPOLYLINE");
    require(pos!=std::string::npos&&pos==mixed.rfind("LWPOLYLINE"),"Only one true section loop");
    double x=61.94999999999936,y=-441.55;
    Poly cell{{x-1.,y},{x,y},{std::nextafter(x,100.),y},{x,std::nextafter(y,0.)},
              {x,y},{x,y+1.},{x-1.,y+1.}};
    writeDXF(file,{cell},'y',0.);
    require(slurp(file).find("90\n4\n70\n1\n")!=std::string::npos,"One ULP repeat at beam corner");
    cell[2].x=x+1.e-10;cell[3].y=y+1.e-10;
    reject([&]{writeDXF(file,{cell},'y',0.);});
    Poly shoulder{{-327.2,174},{-345.92,174},{-345.92,166},{-353.87,166},
                  {-353.87,182},{-345.92,182},{-345.92,174}};
    for(size_t i=0;i<shoulder.size();++i){
        std::rotate(shoulder.begin(),shoulder.begin()+1,shoulder.end());
        writeDXF(file,{shoulder},'x',1810);
        auto text=slurp(file);
        auto head=text.find("LWPOLYLINE");
        require(head!=std::string::npos&&head==text.rfind("LWPOLYLINE")&&
                text.find("90\n5\n70\n1\n")!=std::string::npos,"Screw head path");
        require(text.find("999\nP2 zero-area contact REFERENCE_ONLY 174.00000000,327.20000000 174.00000000,345.92000000")
                !=std::string::npos,"Tangent screw shaft length");
    }
}

void groundSurvey(const fs::path& samples,const fs::path& temp){
    const auto fixture=samples/"synthetic-pitched-frame.json";
    auto data=readJson(fixture);
    auto hub=inspectFrame(fixture);
    require(hub["reference"]=="hubs"&&hub["ground_observed"]==true,"Independent floor observation");
    near(hub["floor"]["hub_frame_floor_at_centreline_mm"]["nose"],8.14215148,1.e-5);
    near(hub["floor"]["hub_frame_floor_at_centreline_mm"]["tail"],-8.69879916,1.e-5);
    near(hub["check_max_mm"],8.26176,.00002);
    auto path=temp/"test-floor.json";
    auto apply=[&](const Json& frame){writeJson(path,frame);return inspectFrame(path);};
    data["alignment"]="floor";
    auto floor=apply(data);
    near(floor["check_max_mm"],0.);
    near(floor["target_origin"][2],340.);
    near(floor["residuals_vs_inferred_hub_centres_mm"]["rear_right"][2],5.);
    near(floor["floor"]["pitch_of_hub_axis_deg"],std::atan2(10.,2735.)/deg);
    auto comp=compareMounts(samples/"synthetic-circles.csv",samples/"synthetic-variant.csv",fixture,path);
    require(comp["frame_comparison"]["common_check_count"]==3,"Corresponding body checks");
    // Apply a proper rotation and translation to every source point.
    // The vehicle-space answers must be unchanged, including roll and pitch.
    auto rotate=[](Json& point){
        double x=point.at(0),y=point.at(1),z=point.at(2);
        point={170.-y,266.+.8*x-.6*z,90.+.6*x+.8*z};
    };
    auto moved=data;
    for(auto k:{"front_left","front_right","rear_left","rear_right","above"})rotate(moved[k]);
    for(auto& p:moved["floor_mm"])rotate(p);
    for(auto& p:moved["check_targets"])rotate(p["source"]);
    auto recovered=apply(moved);
    near(recovered["check_max_mm"],0.);
    near(recovered["floor"]["orthogonal_max_mm"],0.);
    near(recovered["floor"]["pitch_of_hub_axis_deg"],floor["floor"]["pitch_of_hub_axis_deg"]);
    auto rough=data;
    for(int i=0;i<4;i++)rough["floor_mm"][i][2]=i==0||i==3?.7:-.7;
    auto noise=apply(rough);
    near(noise["floor"]["orthogonal_rms_mm"],.7,.00001);
    auto flipped=data;
    flipped["check_targets"][0]["target"][0]=321.;
    apply(flipped);
    auto result=compareMounts(samples/"synthetic-circles.csv",samples/"synthetic-variant.csv",fixture,path);
    require(result["frame_comparison"]["common_check_count"]==2&&
        result["frame_comparison"]["conflicting_reference_ids"][0]=="witness-A","Conflicting witnesses");
    auto bad=data;
    bad["floor_mm"]={{1,1,1},{2,2,2},{3,3,3}};
    reject([&]{apply(bad);});
    bad.erase("floor_mm");reject([&]{apply(bad);});
    bad=data;bad["check_targets"][1]["id"]="witness-A";
    reject([&]{apply(bad);});
    bad=data;bad["alignment"]="best_guess";
    reject([&]{apply(bad);});
}
void survey(const fs::path& samples,const fs::path& temp,const Skin& skin){
    groundSurvey(samples,temp);
    auto frame=samples/"synthetic-hub-frame.json";
    auto triad=samples/"synthetic-datums.json";
    auto report=temp/"report.json";
    auto summary=compareScan(samples/"synthetic-probes.csv",report,skin.cut,frame);
    require(summary["hits"]==1&&summary["misses"]==1,"Missing probe must be counted");
    near(summary["statistics_mm"]["mean_signed"],3);
    near(summary["frame"]["observed_midpoint_distance_mm"],2735);
    auto rows=readJson(report)["samples"];
    require(rows[1]["delta_mm"].is_null(),"Miss should not become zero");
    auto circular=surveyMounts(samples/"synthetic-circles.csv",temp,frame);
    auto feature=circular["mounts"][1];
    near(feature["axial_mm_from_first"],3);
    near(feature["in_plane_mm_from_first"],50);
    near(feature["distance_mm_from_first"],std::sqrt(2509.));
    near(feature["normal"][0],1/std::sqrt(2.));
    auto diff=compareMounts(samples/"synthetic-circles.csv",samples/"synthetic-variant.csv",frame);
    require(diff["matched_count"]==2&&diff["baseline_only"].empty(),"IDs matched regardless of order");
    require(diff["candidate_only"]==Json::array({"extra"}),"Candidate-only hole preserved");
    near(diff["matched"][0]["axial_delta_mm"],-3);
    near(diff["matched"][1]["diameter_delta_mm"],-.5);
    near(diff["matched"][1]["directed_normal_angle_deg"],180);
    near(diff["matched"][1]["undirected_axis_angle_deg"],0);
    near(diff["pair_distances"][0]["delta_mm"],0);
    near(diff["matched"][0]["delta_xyz_mm"][1],349);
    require(!diff.at("fit_verified").get<bool>(),"Spacing match does not establish fit");
    std::ofstream(temp/"variant.csv")<<"id,x_mm,y_mm,z_mm,nx,ny,nz,diameter_mm\nsolo,40,40,30,0,0,1,2\n";
    auto missing=compareMounts(samples/"synthetic-circles.csv",temp/"variant.csv",frame);
    require(missing["matched_count"]==0&&missing["spacing_deltas_mm"].is_null()&&missing["baseline_only"].size()==2,
        "Missing features cannot be interpreted as a match");
    auto patch=surveyPatch(samples/"synthetic-surface.csv",temp,triad);
    auto points=readJson(temp/"survey-patch.json")["points"];
    require(points.size()==9,"Grid size");
    near(points[4]["point_mm"][0],1885);near(points[4]["point_mm"][1],-775);
    near(points[4]["point_mm"][2],753);
#ifdef P2_HAS_STEP
    require(circular["cad"]["edge_uses"]==4,"Two input circles with direction wires");
    require(patch["cad"]["sample_points_checked"]==9,"All STEP grid knots tested");
    near(patch["cad"]["sample_max_error_mm_after_reopen"],0);
    near(inspectStep(temp/"survey-patch.step")["spans_mm"][2],3.);
    // A nonempty file is not evidence that the STEP reader accepted it.
    reject([&]{inspectStep(temp/"survey-patch.json");});
#endif
    writeStl(temp/"test.stl",box({25,10,0},{50,20,7}));
    auto transformed=registerStl(temp/"test.stl",temp,triad);
    require(transformed["triangles"]==12&&transformed["degenerate_triangles"]==0,"STL registration");
    near(transformed["min_mm"][0],1880);near(transformed["min_mm"][1],-800);
    near(transformed["max_mm"][2],753.5);
    reject([&]{registerStl(temp/"registered-mm.stl",temp,triad);});
    reject([&]{registerStl(triad,temp,triad);});
    auto collision=temp/"overwrite-check";
    fs::create_directories(collision);
    for(auto name:{"measured-mounts.json","survey-patch.json","registered-mm.json"}){
        auto reserved=collision/name;
        writeJson(reserved,readJson(triad));
        if(reserved.filename()=="registered-mm.json")reject([&]{registerStl(temp/"test.stl",collision,reserved);});
        else if(reserved.filename()=="survey-patch.json")reject([&]{surveyPatch(samples/"synthetic-surface.csv",collision,reserved);});
        else reject([&]{surveyMounts(samples/"synthetic-circles.csv",collision,reserved);});
        require(readJson(reserved)==readJson(triad),"Frame data must survive an output collision");
    }
    auto wrong=readJson(frame);
    wrong["above"]={1000,200,-700};writeJson(temp/"bad-frame.json",wrong);
    reject([&]{compareScan(samples/"synthetic-probes.csv",report,skin.cut,temp/"bad-frame.json");});
    wrong=readJson(triad);wrong["source"][2]={2,0,0};writeJson(temp/"bad-frame.json",wrong);
    reject([&]{registerStl(temp/"test.stl",temp,temp/"bad-frame.json");});
    auto invalid=temp/"bad.csv";
    for(auto line:{"x,right,2000,900,nan","x,middle,0,0,0","x,front,0,0","x,top,0,1,2\nx,left,1,2,3"}){
        std::ofstream(invalid)<<"id,view,x_mm,y_mm,z_mm\n"<<line<<"\n";
        reject([&]{compareScan(invalid,report,skin.cut);});
    }
    std::ofstream(invalid)<<"id,u,v,x_mm,y_mm,z_mm\na,0,0,0,0,0\nb,1,0,1,0,0\nc,1,1,2,0,0\n";
    reject([&]{surveyPatch(invalid,temp);});
    std::ofstream(invalid,std::ios::app)<<"d,0,1,3,0,0\n";
    reject([&]{surveyPatch(invalid,temp);});
    // A caller-supplied target offset must be observed, never removed by scaling.
    wrong=readJson(triad);wrong["target"][1][1]=-749;writeJson(temp/"slip.json",wrong);
    auto badFit=registerStl(temp/"test.stl",temp,temp/"slip.json");
    near(badFit["frame"]["target_residuals_mm"][1][1],-1);
    near(badFit["frame"]["scale"],1);
    std::ofstream(invalid)<<"id,view,x_mm,y_mm,z_mm\na,top,0,1150,2500\n";
    auto noHit=compareScan(invalid,report,skin.cut);
    require(noHit["hits"]==0&&noHit["statistics_mm"].is_null(),"Missing data must stay missing");
}
void scanPatchTests(const fs::path& temp){
    const fs::path work=temp/("scan-patch-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directory(work);
    auto file=work/"sheet.stl",ok=work/"accepted",fail=work/"reject";
    // Deliberately open sheets. Every corner of the 10 x 10 cell agrees
    // with the bilinear interpolant, yet the diagonal misses by 1 mm.
    using Tri=std::array<V,3>;
    auto triangles=[&](std::vector<Tri> faces){
        std::ofstream stream(file,std::ios::binary);
        stream.exceptions(std::ios::badbit|std::ios::failbit);
        char header[80]="Synthetic open triangle test sheet";
        uint32_t count=uint32_t(faces.size());uint16_t tag=0;
        stream.write(header,80);stream.write(reinterpret_cast<char*>(&count),4);
        for(auto& tri:faces){
            float data[12]{};
            for(int i=0;i<3;i++)for(int j=0;j<3;j++)data[3+3*i+j]=float(tri[i][j]);
            stream.write(reinterpret_cast<char*>(data),48);stream.write(reinterpret_cast<char*>(&tag),2);
        }
    };
    V a{0,0,0},b{10,0,0},c{10,10,4},d{0,10,0};
    Json spec={{"units","mm"},{"plane","xy"},{"minimum_mm",{0,0,-1}},{"maximum_mm",{10,10,5}},
               {"spacing_mm",10},{"max_error_mm",.99}};
    triangles({{a,b,c},{a,d,c}});
    reject([&]{scanPatch(file,spec,fail);});
    require(!fs::exists(fail),"A coarse scan fit should fail before export");
    spec["max_error_mm"]=1.01;
    auto result=scanPatch(file,spec,ok),e=result.at("deviation");
    require(e["grid_points"]==4&&e["selected_triangles"]==2,"Two triangles fill one cell");
    near(e["signed_depth_error_there_mm"],-1);
    near(e["max_absolute_depth_error_mm"],1);
    near(e["worst_input_point_mm"][0],5);near(e["worst_input_point_mm"][2],2);
    near(e["max_cell_fraction_error"],0);
    require(!e.at("fit_verified").get<bool>(),"Grid-to-scan error cannot approve fit");
    require(fs::exists(ok/"sampled-grid.csv")&&fs::exists(ok/"survey-grid.dxf"),"Patch exchange files");
#ifdef P2_HAS_STEP
    require(result["cad"]["sample_points_checked"]==4,"Four knots after scan conversion");
    near(result["cad"]["sample_max_error_mm_after_reopen"],0);
#endif
    reject([&]{scanPatch(file,spec,ok);});
    spec["spacing_mm"]=5;
    near(scanPatch(file,spec,work/"finer")["deviation"]["max_absolute_depth_error_mm"],.5);
    auto invalid=spec;invalid["maximum_mm"][2]=3;
    reject([&]{scanPatch(file,invalid,fail);});
    for(auto key:{"units","spacing_mm","max_error_mm","plane","unexpected"}){
        auto bad=spec;bad[key]="oops";
        reject([&]{scanPatch(file,bad,fail);});
    }
    for(double pitch:{-1.,0.,.01}){
        auto bad=spec;bad["spacing_mm"]=pitch;
        reject([&]{scanPatch(file,bad,fail);});
    }
    triangles({{a,b,c}});
    reject([&]{scanPatch(file,spec,fail);});
    triangles({{a,b,c},{a,c,d},{a,b,c}});
    reject([&]{scanPatch(file,spec,fail);});
    triangles({{a,b,c},{a,c,d},{{V{1,1,1},V{4,4,4},V{4,4,1}}}});
    reject([&]{scanPatch(file,spec,fail);});
    // Omit both triangles of a cell between samples. There is no missing
    // grid vertex, and the hole must still reject the conversion.
    std::vector<Tri> grid;
    for(int x=0;x<10;x++)for(int y=0;y<10;y++){
        if(x==3&&y==3)continue;
        V q{double(x),double(y),0},u{1,0,0},v{0,1,0};
        grid.push_back({q,q+u,q+v});grid.push_back({q+u,q+u+v,q+v});
    }
    triangles(grid);
    reject([&]{scanPatch(file,spec,fail);});
    // Crop each positive face of a closed solid without picking its far side.
    writeStl(file,box({5,5,5},{10,10,10}));
    for(std::string plane:{"xy","xz","yz"}){
        auto which=plane=="xy"?2:plane=="xz"?1:0;
        Json crop=spec;crop["plane"]=plane;crop["minimum_mm"]={1.,1.,1.};crop["maximum_mm"]={9.,9.,9.};
        crop["minimum_mm"][which]=8.;crop["maximum_mm"][which]=12.;
        crop["spacing_mm"]=3;
        auto part=scanPatch(file,crop,work/plane);
        near(part["deviation"]["max_absolute_depth_error_mm"],0);
        require(part["deviation"]["grid_points"]==16,"Exact grid reaches both crop boundaries");
        near(readJson(work/plane/"survey-patch.json")["points"][0]["point_mm"][which],10);
        crop["minimum_mm"][which]=-1.;
        reject([&]{scanPatch(file,crop,fail);});
    }
    require(!fs::exists(fail),"Rejected geometries have no export to confuse with an accepted patch");
}
void gaugeTests(const fs::path& temp){
    auto target=box({50,0,50},{100,80,100});
    writeStl(temp/"input.stl",target);
    for(std::string side:{"left","right","front","rear","top","bottom"}){
        bool alongY=side=="top"||side=="bottom";
        double station=side=="rear"||side=="front"?0:50;
        Gauge g{side,station,alongY?-25.:25.,alongY?25.:75.,4.,2.};
        auto a=writeGauge(temp/"virtual",g,target);
        auto b=writeGauge(temp/"from_scan",g,{},temp/"input.stl");
        auto dims=a["mesh"]["spans_mm"];
        near(dims[0],50);near(dims[1],14);near(dims[2],4);
        near(b["mesh"]["volume_mm3"],(50*14-12.5)*4);
        auto pos=a["local_to_vehicle"]["origin_mm"];
        auto lift=b["edge"]["outward_shift_in_transform_mm"].get<double>();
        require(lift>0&&lift<=.004,"Guard excludes the scan and covers rounding error");
        for(int i=0;i<3;i++)near(pos[i].get<double>()+contact::axes(side).out[i]*lift,b["local_to_vehicle"]["origin_mm"][i]);
        std::map<std::string,std::pair<int,double>> expected{
            {"left",{1,-40}},{"right",{1,40}},{"top",{2,100}},{"bottom",{2,0}},
            {"front",{0,0}},{"rear",{0,100}}};
        auto [index,value]=expected.at(side);
        near(pos[index],value);
        require(!b["fit_verified"].get<bool>(),"Gauge sources never imply verified physical fit");
#ifdef P2_HAS_STEP
        near(a["cad"]["sum_solid_volumes_mm3"],a["mesh"]["volume_mm3"],1e-4);
#endif
    }
    for(auto g:std::vector<Gauge>{{"up",50,25,75},{"right",50,75,25},{"top",50,-42,25},{"left",110,0,100},
                                  {"bottom",50,-15,5,4,0}}){
        reject([&]{writeGauge(temp/"fail",g,target);});
        reject([&]{writeGauge(temp/"fail",g,{},temp/"input.stl");});
    }
    reject([&]{writeGauge(temp/"from_scan",{"right",50,25,75},{},temp/"from_scan"/"gauge.stl");});
}
// These guard the reconstruction geometry only. Section depth is measured
// along Y on the door glass and along Z on the panorama.
void greenhouse(const Model& m){
    auto part=[&](const std::string& name)->const Solid&{
        for(auto& p:m.parts)if(p.name==name)return p.solid;
        throw std::runtime_error("Missing greenhouse part "+name);
    };
    auto section=[&](const Solid& pane,V start,V end,double depth){
        auto hits=pane.RayCast(start,end);
        require(hits.size()==2,"Expected both pane faces");
        near(length(hits[0].position-hits[1].position),depth,.06);
        return hits[0].distance<hits[1].distance?hits[0].position:hits[1].position;
    };
    const auto& roof=part("Plus panoramic glass");
    const auto& seal=part("Plus panoramic glass seal");
    near(high(roof).z,1467.,.6);
    const auto& bridge=part("Roof header");
    require(seal.MinGap(bridge,2.)>.8,"Panorama seal at rear header");
    require(seal.MinGap(roof,2.)>.55,"Panorama seal through glass");
    // Test the rear aperture as an area. A few stations across the
    // glass alone can miss both long slits beside the seal and a short
    // diagonal gap where the return hands off to the quarter panel.
    using Section=manifold::CrossSection;
    auto opening=Section::Square({880.,1150.}).Translate({2500.,-575.});
    for(auto s:{&roof,&seal,&bridge})opening-=Section::NonZero(s->Project());
    for(int hand:{-1,1}){
        const auto& rail=part(hand<0?"Rear quarter and roof rail L":"Rear quarter and roof rail R");
        require(bridge.MinGap(rail,2.)>.9,"Header lap through roof rail");
        // Exclude lower quarter surfaces from the projection.
        opening-=Section::NonZero(rail.TrimByPlane({0.,0.,1.},1350.).Project());
    }
    require(opening.IsEmpty(),"Unbacked gap around rear panorama");
    // Follow the actual forward outline including both turns. A plan
    // view alone can miss the channel under the end of a short lip.
    // Count only the glass, seal and upper painted returns as cover.
    require(seal.Genus()==1&&seal.Decompose().size()==1,"Continuous panorama seal");
    const auto& leading=part("Roof leading panel");
    require(seal.MinGap(leading,2.)>.9,"Panorama seal at leading panel");
    const auto forward=Section::Square({620.,1300.}).Translate({1980.,-650.});
    for(P slope:Poly{{0.,0.},{-.4,-.4},{-.4,.4}}){
        auto plan=[&](const Solid& solid){
            auto tilt=solid.Transform({{1.,0.,0.},{0.,1.,0.},{slope.x,slope.y,1.},
                                       {-1430.*slope.x,-1430.*slope.y,0.}});
            return Section::NonZero(tilt.Project());
        };
        auto glass=plan(roof);
        auto gap=((glass.Offset(12.)-glass)^forward)-plan(seal)-plan(leading);
        for(auto side:{" L"," R"}){
            const auto& rail=part(std::string("Rear quarter and roof rail")+side);
            gap-=plan(rail.TrimByPlane({0.,0.,1.},1350.));
        }
        require(gap.IsEmpty(),"Unbacked gap around forward panorama");
    }
    for(int hand:{-1,1}){
        std::string suffix=hand<0?" L":" R";
        require(seal.MinGap(part("Inner roof rail"+suffix),2.)>1.1,"Panorama seal at inner rail");
        require(seal.MinGap(part("Roof side channel"+suffix),2.)>.9,"Panorama seal at side channel");
        for(double x:{2490.,2780.,3070.}){
            double y=hand*485.;
            section(roof,{x,y,1500.},{x,y,1350.},6.4);
            y=hand*540.;
            require(roof.RayCast({x,y,1500.},{x,y,1350.}).empty(),"Panorama side taper");
        }
        require(seal.MinGap(part("Rear quarter and roof rail"+suffix),2.)>1.25,"Panorama seal at rail");
        for(bool front:{true,false}){
            std::string door=front?"Front door ":"Rear door ";
            const auto& glass=part(door+"glass"+suffix);
            require(glass.Genus()==(front?2:1),"Window carriage bores");
            // A centre ray can still pass through a displaced carrier.
            // Check the annulus of each tilted guide fixing on both hands.
            auto label=door+"service cover"+suffix;
            const auto& cover=part(label);
            int fixings=0;
            for(auto& h:openings::holes(label)){
                if(std::abs(h.radius-4.42)>1.e-6)continue;
                ++fixings;
                openings::Plane plane(h.origin,h.axis);
                for(int i=0;i<16;++i){
                    auto hits=[&](double r){
                        auto p=polar(r,i*pi/8.);
                        return cover.RayCast(plane.at(p,-6.),plane.at(p,6.)).size();
                    };
                    require(hits(4.22)==0&&hits(4.67)==2,"Obstructed guide bore or broken land on "+label);
                }
            }
            require(fixings==(front?4:2),"Missing guide fixings on "+label);
            for(double x:{front?2150.:2760.,front?2310.:2950.}){
                auto y=[&](double z){
                    return hand*section(glass,{x,hand*900.,z},{x,hand*500.,z},4.8).y;
                };
                near(y(1050.)-y(1300.),front?94.3:96.0,1.);
            }
            for(auto trim:{"glass run","glass wiper"}){
                double gap=glass.MinGap(part(door+trim+suffix),2.);
                require(gap>.65&&gap<1.,"Window seal separated from its pane");
            }
        }
    }
}
void printAntenna(const Model& outer,const Solid& print){
    auto fin=std::find_if(outer.parts.begin(),outer.parts.end(),[](const Part& p){
        return p.name=="Roof antenna";
    });
    require(fin!=outer.parts.end(),"Missing roof antenna");
    // The forward right ray crossed an extra shell inside the print.
    // The ridge must follow the cover and stay solid through the roof.
    for(double x:{3295.,3365.25,3445.25})for(double y:{-.2,.2}){
        V a{x,y,1500.},b{x,y,1350.};
        auto cover=fin->solid.RayCast(a,b),body=print.RayCast(a,b);
        require(cover.size()==2&&body.size()==1,"Unexpected antenna or internal print boundary");
        near(body.front().position.z,std::max(cover[0].position.z,cover[1].position.z),.002);
    }
}
void batteryReferences(const Model& outer,const fs::path& config,const fs::path& out,const std::string& wheel){
    // Exercise the native exporter with the two landmarks shown by the cable drawing.
    Model nearby;
    for(const auto& part:outer.parts)
        if(part.name=="Front side service shroud L"||part.name=="Front storage bin")
            nearby.parts.push_back(part);
    require(nearby.parts.size()==2,"Battery drawing landmarks");
    writeComponents(out,nearby,false,Json::array(),wheel);
    const auto catalogue=readJson(config/"part-numbers.json");
    const auto report=readJson(out/"reports"/"parts.json");
    require(report.at("reference_only")==catalogue.at("standalone")&&
            report.at("reference_sources")==catalogue.at("sources"),"Embedded catalogue differs from source");
    std::set<std::string> ids;
    for(const auto& row:report.at("components")){
        ids.insert(row.at("component_id").get<std::string>());
        for(const auto& ref:row.at("references"))
            require(ref.at("number")!="32359834","Ground cable number assigned to a nearby part");
    }
    require(ids==std::set<std::string>{"front-compartment-front-side-service-shroud-l","front-compartment-front-storage-bin"},
            "Battery drawing landmark IDs");
    require(slurp(out/"parts"/"parts.csv").find("32359834")==std::string::npos,"Ground cable in component CSV");
}
void vehicle(const Skin& skin,const std::vector<Setup>& sets,const fs::path& config,const fs::path& temp){
    require(skin.patches.size()==10&&skin.cut.Genus()==0,"Closed symmetric B-spline body");
    for(auto& p:skin.patches){
        near(length(p.at(0,0)-p.poles[0][0]),0);
        near(length(p.at(p.spansU(),p.spansV())-p.poles.back().back()),0);
    }
    require(low(skin.cut).y<0&&high(skin.cut).y>0,"Body spans car centre");
    for(std::string side:{" L"," R"}){
        std::vector<openings::Slot> tabs;
        std::vector<openings::Hole> cuts;
        fascia::returns("Front fender stay"+side,tabs);
        fascia::holes("Front fender stay"+side,cuts);
        require(tabs.empty()&&cuts.empty(),"Bumper fittings on an adjacent stay");
        fascia::returns("Front fender"+side,tabs);
        fascia::holes("Front fender"+side,cuts);
        require(!tabs.empty()&&cuts.size()==2,"Missing front fender fittings");
        cuts.clear();
        roofside::holes("Roof rail facing"+side,cuts);
        require(cuts.size()==4,"Missing paired roof apertures");
        for(const auto& cut:cuts)require((side==" L")== (cut.origin.y<0.),"Receiver hand");
    }
    auto trial=roofside::evidence();
    require(trial.at("measured_mounts").empty()&&trial.at("study_only").size()==4&&
            !trial.at("fit_verified").get<bool>(),"Roof survey status");
    auto outer=buildExterior(skin);
    require(outer.parts.size()>150,"Exterior missing features");
    batteryReferences(outer,config,temp/"battery-references",sets.front().id);
    greenhouse(outer);
    auto cabin=buildCockpit();
    require(cabin.parts.size()>100,"Cabin missing features");
    Model ambiguous;
    auto piece=outer.parts.front();
    ambiguous.parts.push_back(piece);
    piece.group="Other class";
    ambiguous.parts.push_back(piece);
    reject([&]{checkLabels(ambiguous);});
    Model disconnected;
    disconnected.add("Hardware","Test rail",Graphite,
        box({0.,0.,0.},{5.,6.,7.})+box({16.,0.,0.},{5.,6.,7.}));
    reject([&]{checkLabels(disconnected);});
    for(auto& s:sets){
        auto assembled=outer;assembled.append(buildWheels(s));
        assembled.append(cabin);
        checkLabels(assembled);
        auto report=measure(skin,assembled,s);
        require(report["geometry_checks"].size()==11,"Expected eleven reference dimensions");
        for(auto& t:report["geometry_checks"])near(t["delta_mm"],0,.001);
        const auto& road=report.at("road_reference");
        require(road.at("setup")==s.id&&!road.at("fit_verified").get<bool>(),"Ground reference identity");
        const auto& lowPart=road.at("nonwheel_minima").at(0);
        require(lowPart.at("z_mm")<Car::clearanceF,"Report lower air deflectors independently");
        if(s.isStock()){
            for(auto k:{"front","rear"}){
                const auto& end=road.at(k);
                require(end.at("tangent_contact_deg").get<double>()>=end.at("drawing_deg").get<double>()-.05,
                        "Stock rigid ramp comparison");
                near(end.at("vertical_difference_mm"),end.at("body").at("intercept_at_axle_mm").get<double>()-
                        end.at("tyre").at("intercept_at_axle_mm").get<double>(),1e-6);
            }
        }
        auto collars=std::count_if(assembled.parts.begin(),assembled.parts.end(),
            [](const auto& p){return p.name.find(" lug collar ")!=std::string::npos;});
        require(collars==20,"Every wheel has five independent collars");
        auto [lo,hi]=assembled.bounds();
        near(lo.x,0);near(hi.x,4606);near(lo.y,-992.5);near(hi.y,992.5);
        near(hi.z,1473);
        near(lo.z,-s.front.nominalDelta(),.001);
        auto print=buildPrint(skin,outer,s);
        printAntenna(outer,print);
        auto result=inspectMesh(print);
        require(result["genus"]==0&&result["shells"]==1&&result["degenerate_triangles"]==0,"Printable topology");
        near(high(print).x-low(print).x,4606,.002);
        near(high(print).y-low(print).y,1985,.002);
        near(high(print).z,1473,.002);
        near(low(print).z,-s.front.nominalDelta(),.002);
        require(print.Volume()>7.0e9&&print.Volume()<8.2e9,"Display volume regression");
    }
}
#ifdef P2_HAS_STEP
Json reopen(const fs::path& file,const Json& report){
    // Compare a fresh public read with the writer's product-aware read,
    // including the exact bounds, topology and ordered sum of volumes.
    auto fresh=inspectStep(file);
    for(auto key:{"file","valid","solids","faces","edge_uses","min_mm","max_mm","spans_mm","sum_solid_volumes_mm3"})
        require(fresh.at(key)==report.at(key),"STEP readbacks differ for "+file.filename().string()+" | "+key);
    return fresh;
}
void vehicleCad(const Skin& skin,const Setup& setup,const fs::path& dir){
    const auto cad=writeCad(dir,skin,setup);
    auto checked=[&](const std::string& file)->const Json&{
        const Json* match=nullptr;
        for(const auto& j:cad)if(j.at("file")==file){
            require(!match,"Duplicate STEP readback: "+file);
            match=&j;
        }
        require(match&&match->at("valid").get<bool>()&&fs::is_regular_file(dir/file)&&fs::file_size(dir/file)>0,
                "Missing or invalid STEP readback: "+file);
        return *match;
    };
    const auto& item=checked("vehicle.step");
    require(item.at("solids")>=100,"STEP readback");
    const auto& sizes=item.at("spans_mm");
    near(sizes[0],4606,.001);near(sizes[1],1985,.001);near(sizes[2],1473,.001);
    const auto layout=reopen(dir/"layout.step",checked("layout.step"));
    require(layout.at("solids")==0&&layout.at("faces")==0&&layout.at("edge_uses")==25,"STEP layout edges");
    const auto& frame=layout.at("spans_mm");
    near(frame[0],4606);near(frame[1],1985);
    // The free-radius circles in the layout reach 7 mm below ground.
    near(layout.at("min_mm")[2],-7);near(layout.at("max_mm")[2],1473);
    const auto& module=checked("body-and-discs.step");
    opticTest::check(cad,module.at("products"),item.at("products"));
    const auto outside=reopen(dir/"body-and-discs.step",module);
    const auto stock=writeWheelCad(dir/"factory20-wheels.step",setup);
    reopen(dir/"factory20-wheels.step",stock);
    require(stock.at("tyres")==item.at("tyres")&&stock.at("tyres").at("pose")=="installed"&&
            checked("free-radius-tyres.step").at("tyres").at("pose")=="free","STEP tyre datums");
    require(outside["solids"].get<int>()+stock["solids"].get<int>()==item.at("solids").get<int>(),"Modular CAD composition");
    const auto& bodyNames=module.at("products");
    const auto& wheelNames=stock.at("products");
    const auto& names=item.at("products");
    require(bodyNames.size()+wheelNames.size()==names.size()&&
            std::equal(bodyNames.begin(),bodyNames.end(),names.begin())&&
            std::equal(wheelNames.begin(),wheelNames.end(),names.begin()+bodyNames.size()),
            "Modular CAD product list");
    mountTest::check(cad,bodyNames,names);
    const auto& lamps=checked("rear-release-lights.step");
    const auto pair=Json::array({"Rear door release light R","Rear door release light L"});
    require(lamps.at("products")==pair&&lamps.at("solids")==2,"Rear opener lamp pair");
    for(const auto& label:pair){
        int owners=0;
        for(const auto& file:cad){
            if(file.at("file")=="vehicle.step"||file.at("file")=="body-and-discs.step")continue;
            if(file.contains("products"))owners+=std::count(file.at("products").begin(),file.at("products").end(),label);
        }
        require(owners==1&&std::count(bodyNames.begin(),bodyNames.end(),label)==1&&
                std::count(names.begin(),names.end(),label)==1,"Duplicate or missing opener lamp");
    }
    beltTest::check(cad,bodyNames,names);
    for(std::string file:{"post-belt.step","belt-bridges.step"})reopen(dir/file,checked(file));
    brakeCadTest::check(cad,bodyNames,names);
    const auto body=reopen(dir/"base-envelope.step",checked("base-envelope.step"));
    require(body["solids"]==1,"Separate bare STEP body");
    const auto rear=reopen(dir/"rear_disc_reference.step",checked("rear_disc_reference.step"));
    near(rear["spans_mm"][0],340);near(rear["spans_mm"][1],43);
    const auto disc=reopen(dir/"front_disc_reference.step",checked("front_disc_reference.step"));
    near(disc["spans_mm"][0],375);near(disc["spans_mm"][1],48);
}
#endif
} // namespace

int main(int argc,char**argv)try{
    if(argc!=2)throw std::invalid_argument("Provide configuration directory");
    fs::path config=argv[1];
    auto temp=fs::current_path()/"test-output";
    fs::create_directories(temp);
    auto file=config/"wheels.json";
    auto sets=readSetups(file);
    wheels(file,temp,sets);
    crossSections(temp);
    gaugeTests(temp);
    scanPatchTests(temp);
    {
        auto fine=referenceEnvelope();
        near(high(fine).x-low(fine).x,4606,.001);
        require(fine.NumTri()>500000&&fine.NumTri()<2000000,"Adaptive surface resolution");
        near(low(fine).z,146,.001);
    }
    auto skin=buildSkin();
    survey(config.parent_path()/"tests"/"fixtures",temp,skin);
    vehicle(skin,sets,config,temp);
#ifdef P2_HAS_STEP
    // Release the exterior and cabin meshes before the large STEP assemblies.
    vehicleCad(skin,sets.front(),temp/"cad");
#endif
    std::cout<<checkedCount<<" assertions passed.\n";
    return 0;
}catch(std::exception& e){
    std::cerr<<"After "<<checkedCount<<" checks: "<<e.what()<<"\n";return 1;
}
