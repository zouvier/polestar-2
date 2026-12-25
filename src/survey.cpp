#include "p2/contact.hpp"
#include <algorithm>
#include <charconv>
#include <bit>
#include <cstring>
#include <iomanip>
#include <cmath>
#include <fstream>
#include <numeric>
#include <set>
#include <stdexcept>

namespace p2 {
namespace {
Json xyz(V p){return {p.x,p.y,p.z};}

struct Frame {
    V x{1,0,0}, y{0,1,0}, z{0,0,1};
    V source{}, target{};
    Json report={{"mode","Input already in car frame"},{"scale",1.}};
    V rotate(V p) const {return {dot(p,x),dot(p,y),dot(p,z)};}
    V point(V p) const {return target+rotate(p-source);}
};

V coordinate(const Json& a){
    if(!a.is_array()||a.size()!=3)throw std::invalid_argument("Expected three coordinates in mm");
    V q;
    for(int i=0;i<3;i++){
        if(!a[i].is_number())throw std::invalid_argument("Expected numeric coordinates");
        q[i]=a[i].get<double>();
        if(!std::isfinite(q[i]))throw std::invalid_argument("Nonfinite coordinate");
    }
    return q;
}

// Optional independent floor observations in the scanner coordinate system.
// First resolve the four hubs. Fit z = a x + b y + c in that initial basis,
// without modifying either the input or the model. A hub-only alignment
// erases pitch and cannot recover the original height above the road.
void floorReference(Frame& f,const Json& j){
    const auto mode=j.value("alignment",std::string("hubs"));
    if(mode!="hubs"&&mode!="floor")throw std::invalid_argument("Hub alignment must be hubs or floor");
    f.report["reference"]=mode;
    if(!j.contains("floor_mm")){
        if(mode=="floor")throw std::invalid_argument("Floor alignment requires floor_mm observations");
        f.report["ground_observed"]=false;
        f.report["limits"]="Relative to hubs only. Absolute height, pitch and alignment to the body are unknown.";
        return;
    }
    const auto& samples=j.at("floor_mm");
    if(!samples.is_array()||samples.size()<3)
        throw std::invalid_argument("Provide three or more noncollinear floor points in scanner coordinates");
    std::vector<V> floor;
    V mean{};
    double minX=1e30,maxX=-1e30,minY=1e30,maxY=-1e30;
    for(const auto& row:samples){
        auto p=f.point(coordinate(row));
        mean+=p;floor.push_back(p);
        minX=std::min(minX,p.x);maxX=std::max(maxX,p.x);
        minY=std::min(minY,p.y);maxY=std::max(maxY,p.y);
    }
    mean=mean/double(floor.size());
    double xx=0,xy=0,yy=0,xz=0,yz=0;
    for(auto p:floor){
        V d=p-mean;
        xx+=d.x*d.x;xy+=d.x*d.y;yy+=d.y*d.y;xz+=d.x*d.z;yz+=d.y*d.z;
    }
    double det=xx*yy-xy*xy;
    if(!(det>1.e-8*sqr(xx+yy)))throw std::invalid_argument("Floor observations are coincident, collinear or poorly spread");
    double a=(xz*yy-yz*xy)/det,b=(yz*xx-xz*xy)/det;
    auto elevation=[&](double x,double y){return mean.z+a*(x-mean.x)+b*(y-mean.y);};
    V normal=normalize(V{-a,-b,1.});
    if(!(normal.z>.95))throw std::invalid_argument("Implausible floor slope relative to the hub plane");
    double ss=0.,maximum=0.;
    Json errors=Json::array();
    for(auto p:floor){
        double d=dot(p-mean,normal);
        errors.push_back(d);ss+=d*d;maximum=std::max(maximum,std::abs(d));
    }
    // Keep the before/after transform. Floor points are not independent
    // body checks. Three noncollinear points give zero fit residual by design.
    f.report["ground_observed"]=true;
    f.report["floor"]={{"fit","Least squares along initial hub Z. Residuals perpendicular to fitted plane."},
        {"count",floor.size()},{"footprint_in_hub_axes_mm",{{minX,minY},{maxX,maxY}}},
        {"normal_in_hub_axes",xyz(normal)},{"orthogonal_residuals_mm",errors},
        {"orthogonal_rms_mm",std::sqrt(ss/double(floor.size()))},{"orthogonal_max_mm",maximum},
        {"hub_frame_floor_at_centreline_mm",{{"nose",elevation(0.,0.)},{"front",elevation(Car::front,0.)},
            {"rear",elevation(Car::rear,0.)},{"tail",elevation(Car::length,0.)}}},
        {"pitch_of_hub_axis_deg",std::asin(std::clamp(normal.x,-1.,1.))/deg},
        {"right_axis_elevation_deg",std::asin(std::clamp(normal.y,-1.,1.))/deg}};
    f.report["limits"]="Record load, tyres, pitch and independent body checks. Floor residuals do not establish body agreement.";
    if(mode=="floor"){
        f.report["initial_hub_basis_rows"]={xyz(f.x),xyz(f.y),xyz(f.z)};
        V up=normalize(f.x*normal.x+f.y*normal.y+f.z*normal.z);
        f.target.z=dot(f.target-mean,normal);
        f.x=normalize(f.x-up*dot(f.x,up));f.y=normalize(cross(up,f.x));f.z=up;
        f.report["mode"]="Rigid floor alignment with projected axle midpoints. No scale correction";
    }
}

// Hold-outs have no influence on either transform. Preserve vectors so
// the sign of a cross-year discrepancy and local drift remain visible.
void witness(Frame& f,const Json& j){
    f.report["fit_verified"]=false;
    auto& checks=f.report["independent_checks"]=Json::array();
    if(!j.contains("check_targets"))return;
    if(!j.at("check_targets").is_array())throw std::invalid_argument("check_targets must be a list");
    std::set<std::string> ids;
    double maximum=0.,ss=0.;
    for(auto& row:j.at("check_targets")){
        std::string id=row.at("id").get<std::string>();
        if(id.empty()||!ids.insert(id).second)throw std::invalid_argument("Check IDs must be unique and nonempty");
        V source=coordinate(row.at("source")),goal=coordinate(row.at("target"));
        V point=f.point(source),d=point-goal;
        double n=length(d);
        maximum=std::max(maximum,n);ss+=n*n;
        checks.push_back({{"id",id},{"observed_mm",xyz(point)},{"reference_mm",xyz(goal)},
                          {"delta_xyz_mm",xyz(d)},{"distance_mm",n}});
    }
    if(!checks.empty()){
        f.report["check_rms_mm"]=std::sqrt(ss/double(checks.size()));
        f.report["check_max_mm"]=maximum;
    }
}

Frame frameFrom(const fs::path& file) {
    if(file.empty()) return {};
    Json j=readJson(file);
    if(j.at("units")!="mm") throw std::invalid_argument("The survey must be in mm");
    auto read=[&](const char* label){return coordinate(j.at(label));};
    if(j.contains("source")||j.contains("target")){
        if(j.contains("floor_mm")||j.contains("alignment")||j.contains("front_left")||
           j.contains("front_right")||j.contains("rear_left")||j.contains("rear_right"))
            throw std::invalid_argument("Local targets and hub frame inputs cannot be mixed");
        // Three corresponding targets provide a local registration when
        // the scan only contains one component. The first point is the
        // origin, the second defines X and the third defines the XY plane.
        auto triad=[&](const char* label){
            const auto& list=j.at(label);
            if(!list.is_array()||list.size()!=3)throw std::invalid_argument("Three corresponding points required for "+std::string(label));
            std::array<V,3> p;
            for(int i=0;i<3;i++)p[i]=coordinate(list[i]);
            return p;
        };
        auto basis=[](const std::array<V,3>& p){
            V a=p[1]-p[0],b=p[2]-p[0],c=cross(a,b);
            if(!(length(a)>1e-5&&length(b)>1e-5&&length(c)>1e-3*length(a)*length(b)))
                throw std::invalid_argument("Collinear or coincident datum targets");
            auto x=normalize(a),z=normalize(c);
            return std::array<V,3>{x,cross(z,x),z};
        };
        const auto src=triad("source"),dst=triad("target");
        const auto from=basis(src),to=basis(dst);
        auto row=[&](int i){return from[0]*to[0][i]+from[1]*to[1][i]+from[2]*to[2][i];};
        Frame out;out.source=src[0];out.target=dst[0];out.x=row(0);out.y=row(1);out.z=row(2);
        out.report={{"mode","Three corresponding targets. Rigid registration, not best fit"},{"scale",1.},
                    {"source_origin",xyz(src[0])},{"target_origin",xyz(dst[0])},{"basis_rows",{xyz(out.x),xyz(out.y),xyz(out.z)}}};
        for(int i=0;i<3;i++)out.report["target_residuals_mm"].push_back(xyz(out.point(src[i])-dst[i]));
        out.report["reference"]="triad";
        witness(out,j);
        return out;
    }
    V fl=read("front_left"),fr=read("front_right"),rl=read("rear_left"),rr=read("rear_right");
    V a=(fl+fr)*.5,b=(rl+rr)*.5;
    V width=(fr-fl+rr-rl)*.5;
    if(!(length(b-a)>2100&&length(b-a)<3300&&length(width)>1300&&length(width)<2100&&
         dot(fr-fl,rr-rl)>0&&std::abs(dot(normalize(width),normalize(b-a)))<.2))
        throw std::invalid_argument("Implausible hub frame. Check units, datum centres and left/right labels");
    // Use both axle midpoints to define X. Orthogonalise without scaling or
    // stretching the measurements to agree with the model.
    Frame out;
    out.source=a;out.target={Car::front,0,Car::centerZ};
    out.x=normalize(b-a);out.z=normalize(cross(out.x,width));out.y=cross(out.z,out.x);
    if(!(dot(read("above")-a,out.z)>0))throw std::invalid_argument("The above-hub check point must map above the axle plane");
    out.report["mode"]="Rigid hub-face centre alignment. No scale correction";
    floorReference(out,j);
    auto residual=[&](V p,bool front,int side){
        Axle axle{front,{}};
        V expected{axle.x(),side*axle.face(),Car::centerZ};
        return xyz(out.point(p)-expected);
    };
    out.report.update(Json{{"scale",1.},
        {"basis_rows",{xyz(out.x),xyz(out.y),xyz(out.z)}},{"source_origin",xyz(a)},
        {"target_origin",xyz(out.target)},{"observed_midpoint_distance_mm",length(b-a)},
        {"observed_front_face_span_mm",length(fr-fl)},{"observed_rear_face_span_mm",length(rr-rl)},
        {"residuals_vs_inferred_hub_centres_mm",{{"front_left",residual(fl,true,-1)},{"front_right",residual(fr,true,1)},
            {"rear_left",residual(rl,false,-1)},{"rear_right",residual(rr,false,1)}}}});
    witness(out,j);
    return out;
}

double number(const std::string& s){
    double v=0;
    auto [p,ec]=std::from_chars(s.data(),s.data()+s.size(),v);
    if(ec!=std::errc()||p!=s.data()+s.size()||!std::isfinite(v))
        throw std::invalid_argument("Invalid finite number '"+s+"'");
    return v;
}
using Row=std::vector<std::string>;
void rows(const fs::path& file,std::string header,const std::function<void(const Row&)>& process,bool allowComponent=false) {
    std::ifstream in(file);
    if(!in)throw std::runtime_error("Cannot open "+file.string());
    std::string line;
    auto count=std::count(header.begin(),header.end(),',')+1;
    std::set<std::string> seen;
    size_t n=0;
    while(std::getline(in,line)) {
        n++;
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(n==1){
            if(allowComponent&&line==header+",component_id")++count;
            else if(line!=header)throw std::invalid_argument("CSV header should be "+header);
            continue;
        }
        if(line.empty())continue;
        Row fields;
        size_t i=0;
        while(true){
            size_t k=line.find(',',i);
            fields.push_back(line.substr(i,k-i));
            if(k==std::string::npos)break;
            i=k+1;
        }
        try {
            auto& id=fields.front();
            if(int(fields.size())!=count||id.empty()||id.size()>100||
                id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")!=std::string::npos)
                throw std::invalid_argument("Check field count and sample ID");
            if(!seen.insert(id).second)throw std::invalid_argument("Duplicate ID "+id);
            process(fields);
        }catch(const std::exception& e){throw std::invalid_argument(file.string()+", line "+std::to_string(n)+": "+e.what());}
    }
    if(!in.eof()||seen.empty())throw std::invalid_argument("No data rows or unreadable CSV");
}
V vectorAt(const Row& row,int k){return {number(row[k]),number(row[k+1]),number(row[k+2])};}
Json stats(std::vector<double> values){
    if(values.empty())return nullptr;
    double sum=0,ss=0;
    for(auto& v:values){sum+=v;ss+=v*v;v=std::abs(v);}
    std::sort(values.begin(),values.end());
    auto n=values.size();
    return {{"samples",n},{"mean_signed",sum/n},{"rms",std::sqrt(ss/n)},
            {"p95_absolute_nearest_rank",values[size_t(std::ceil(.95*n))-1]},
            {"max_absolute",values.back()}};
}
} // namespace

Json inspectFrame(const fs::path& file){
    if(file.empty())throw std::invalid_argument("Missing datum survey");
    return frameFrom(file).report;
}

static Json compareImpl(const fs::path& file,const fs::path& output,const Solid& skin,const fs::path& frame,
                        const contact::Selection* selected) {
    const auto f=frameFrom(frame);
    std::map<std::string,std::vector<double>> byComponent;
    Json identities=Json::object();
    Json samples=Json::array();
    std::map<std::string,std::vector<double>> byView;
    std::vector<double> delta;
    rows(file,"id,view,x_mm,y_mm,z_mm",[&](const Row& row){
        V p=f.point(vectorAt(row,2)),axis=contact::axes(row[1]).out;
        V c{2303,0,735};
        if(!(length(p-c)<5000))throw std::invalid_argument("Point far outside the vehicle. Check units and frame");
        Json sample={{"id",row[0]},{"view",row[1]},{"observed_mm",xyz(p)}};
        if(selected) {
            if(row.size()==6&&row[5].empty())throw std::invalid_argument("Missing component_id");
            sample.update(contact::probe(*selected,p,axis,row.size()==6?row[5]:""));
            if(!sample["component_id"].is_null()) {
                auto key=sample["component_id"].get<std::string>();
                identities[key]=selected->members.at(key).identity;
                if(sample["status"]=="hit"){
                    double err=sample["delta_mm"];
                    delta.push_back(err);byView[row[1]].push_back(err);byComponent[key].push_back(err);
                }
            }
            samples.push_back(std::move(sample));
            return;
        }
        V base=p-axis*dot(p-c,axis);
        auto hits=skin.RayCast(base+axis*3000.,base-axis*3000.);
        if(hits.empty()){
            sample["status"]="miss";
            sample["delta_mm"]=nullptr;
        }else {
            auto hit=std::min_element(hits.begin(),hits.end(),[](auto& a,auto& b){return a.distance<b.distance;});
            double err=dot(p-hit->position,axis);
            sample["status"]="hit";sample["model_mm"]=xyz(hit->position);sample["delta_mm"]=err;
            delta.push_back(err);byView[row[1]].push_back(err);
        }
        samples.push_back(std::move(sample));
    },selected!=nullptr);
    Json groups=Json::object();
    for(auto& [view,vals]:byView)groups[view]=stats(vals);
    Json summary={{"frame",f.report},{"hits",delta.size()},{"misses",samples.size()-delta.size()},
        {"description","Outermost hit on the reconstructed base body, excluding trim. Positive is outward along the chosen axis."},
        {"statistics_mm",stats(delta)},{"by_view_mm",groups},{"fit_verified",false}};
    if(selected) {
        summary["description"]="Outermost model hit on the requested component. Positive means the observed point is farther outward along the car-frame view axis.";
        summary["source"]="Reconstructed installed component selection";
        summary["units"]="mm";
        summary["selection"]=selected->description;
        summary["components"]=std::move(identities);
        auto& groupsById=summary["by_component_mm"]=Json::object();
        for(auto& [id,vals]:byComponent)groupsById[id]=stats(vals);
    }
    Json report=summary;
    report["samples"]=std::move(samples);
    writeJson(output,report);
    return summary;
}

Json compareScan(const fs::path& file,const fs::path& output,const Solid& skin,const fs::path& frame) {
    return compareImpl(file,output,skin,frame,nullptr);
}
Json contact::compare(const fs::path& file,const fs::path& output,const Selection& target,const fs::path& frame) {
    return compareImpl(file,output,{},frame,&target);
}

static std::vector<Mount> readMounts(const fs::path& file,const Frame& f){
    std::vector<Mount> mounts;
    rows(file,"id,x_mm,y_mm,z_mm,nx,ny,nz,diameter_mm",[&](const Row& row){
        V p=f.point(vectorAt(row,1)),n=f.rotate(vectorAt(row,4));
        double d=number(row[7]);
        if(!(length(n)>1e-10&&length(n)<1e6&&d>0&&d<1000&&length(p-V{2303,0,735})<5000))
            throw std::invalid_argument("Invalid feature. Check position, nonzero normal and positive diameter");
        mounts.push_back({row[0],p,normalize(n),d});
    });
    return mounts;
}

Json compareMounts(const fs::path& baseline,const fs::path& candidate,
                   const fs::path& baselineFrame,const fs::path& candidateFrame) {
    auto f=frameFrom(baselineFrame),g=frameFrom(candidateFrame);
    auto a=readMounts(baseline,f),b=readMounts(candidate,g);
    Json missed=Json::array(),extra=Json::array(),matches=Json::array(),pairs=Json::array();
    std::map<std::string,Mount> second;
    for(auto& m:b)second.emplace(m.id,m);
    std::vector<std::pair<Mount,Mount>> shared;
    std::vector<double> centres,diameters,gaps;
    for(auto& ref:a){
        auto cur=second.find(ref.id);
        if(cur==second.end()){missed.push_back(ref.id);continue;}
        auto& q=cur->second;
        V delta=q.center-ref.center;
        double axial=dot(delta,ref.normal);
        double angle=std::atan2(length(cross(ref.normal,q.normal)),dot(ref.normal,q.normal))/deg;
        double dd=q.diameter-ref.diameter;
        centres.push_back(length(delta));diameters.push_back(dd);
        matches.push_back({{"id",ref.id},{"baseline_mm",xyz(ref.center)},{"candidate_mm",xyz(q.center)},
            {"delta_xyz_mm",xyz(delta)},{"centre_distance_mm",length(delta)},
            {"axial_delta_mm",axial},{"lateral_distance_mm",length(delta-ref.normal*axial)},
            {"diameter_delta_mm",dd},{"directed_normal_angle_deg",angle},
            {"undirected_axis_angle_deg",std::min(angle,180.-angle)}});
        shared.emplace_back(ref,q);
        second.erase(cur);
    }
    for(auto& [id,m]:second)extra.push_back(id);
    if(shared.size()>256)throw std::invalid_argument("Split comparisons into regions with at most 256 matching features");
    // Chord distances are unchanged by either rigid transform. They allow a
    // second check even when two scans have a small registration offset.
    for(size_t i=0;i<shared.size();++i)for(size_t j=i+1;j<shared.size();++j){
        auto& [p,q]=shared[i];auto& [r,s]=shared[j];
        double x=length(p.center-r.center),y=length(q.center-s.center);
        gaps.push_back(y-x);
        pairs.push_back({{"from",p.id},{"to",r.id},{"baseline_mm",x},{"candidate_mm",y},{"delta_mm",y-x}});
    }
    // Compare held-out body points only when the ID and the intended
    // reference position both agree. Never fit the transformation to them.
    Json evidence={{"shared_body_checks",Json::array()},{"conflicting_reference_ids",Json::array()},
        {"baseline_reference",f.report.value("reference","supplied")},
        {"candidate_reference",g.report.value("reference","supplied")},
        {"limits","Different ride heights and datum choices can mimic changes in position. Check witnesses separately from mount spacing."}};
    std::map<std::string,Json> holds;
    for(auto& q:g.report.value("independent_checks",Json::array()))holds.emplace(q.at("id").get<std::string>(),q);
    for(auto& p:f.report.value("independent_checks",Json::array())){
        auto key=p.at("id").get<std::string>();
        auto it=holds.find(key);
        if(it==holds.end())continue;
        auto& q=it->second;
        if(length(coordinate(p.at("reference_mm"))-coordinate(q.at("reference_mm")))>1e-6){
            evidence["conflicting_reference_ids"].push_back(key);
            continue;
        }
        V diff=coordinate(q.at("observed_mm"))-coordinate(p.at("observed_mm"));
        evidence["shared_body_checks"].push_back({{"id",key},{"delta_xyz_mm",xyz(diff)},{"distance_mm",length(diff)}});
    }
    evidence["common_check_count"]=evidence.at("shared_body_checks").size();
    return {{"frame_comparison",evidence},{"units","mm"},{"convention","Candidate minus baseline by ID. Position and direction require a common datum. Spacings are invariant to rigid registration."},
        {"baseline_frame",f.report},{"candidate_frame",g.report},{"baseline_only",missed},{"candidate_only",extra},
        {"matched_count",shared.size()},{"matched",matches},{"pair_distances",pairs},
        {"centre_distances_mm",stats(centres)},{"diameter_deltas_mm",stats(diameters)},
        {"spacing_deltas_mm",stats(gaps)},{"fit_verified",false},
        {"limits","Differences only. Equal distances cannot verify handedness, tolerances, thread form, stack-up, panel curvature or vehicle compatibility."}};
}

static void preserveSurvey(const fs::path& dir,const fs::path& file,const fs::path& frame,
                           std::initializer_list<const char*> names){
    for(auto name:names){
        auto path=dir/name;
        if(fs::exists(path)&&(fs::equivalent(path,file)||(!frame.empty()&&fs::equivalent(path,frame))))
            throw std::invalid_argument("Output would overwrite survey input or frame");
    }
}

Json surveyMounts(const fs::path& file,const fs::path& dir,const fs::path& frame){
    const auto f=frameFrom(frame);
    Json report={{"frame",f.report},{"units","mm"},{"fit_verified",false},
                 {"source","User input. No manufacturer or vehicle verification."}};
    preserveSurvey(dir,file,frame,{"measured-mounts.json","measured-mounts.step"});
    auto mounts=readMounts(file,f);
    fs::create_directories(dir);
    // Retain depth and surface normal even for non-coplanar features.
    // Report pair distances without manufacturing allowances.
    auto& first=mounts.front();
    for(const auto& m:mounts){
        double h=dot(m.center-first.center,first.normal);
        auto radial=m.center-first.center-first.normal*h;
        report["mounts"].push_back({{"id",m.id},{"center_mm",xyz(m.center)},{"normal",xyz(m.normal)},
            {"diameter_mm",m.diameter},{"axial_mm_from_first",h},{"in_plane_mm_from_first",length(radial)},
            {"distance_mm_from_first",length(m.center-first.center)}});
    }
#ifdef P2_HAS_STEP
    report["cad"]=writeMountCad(dir/"measured-mounts.step",mounts);
#endif
    writeJson(dir/"measured-mounts.json",report);
    return report;
}
Json surveyPatch(const fs::path& file,const fs::path& dir,const fs::path& frame) {
    const auto f=frameFrom(frame);
    preserveSurvey(dir,file,frame,{"survey-patch.json","survey-grid.dxf","survey-patch.step"});
    std::map<std::pair<int,int>,V> vertices;
    int m=0,n=0;
    rows(file,"id,u,v,x_mm,y_mm,z_mm",[&](const Row& r){
        double a=number(r[1]),b=number(r[2]);
        if(a!=std::floor(a)||b!=std::floor(b)||a<0||b<0||a>=200||b>=200)
            throw std::invalid_argument("Grid indices must be integers from 0 to 199");
        int u=int(a),v=int(b);
        auto p=f.point(vectorAt(r,3));
        if(!(length(p-V{2303,0,735})<5000))throw std::invalid_argument("Check grid frame and units");
        if(!vertices.emplace(std::make_pair(u,v),p).second)throw std::invalid_argument("Duplicate grid position");
        m=std::max(m,u+1);n=std::max(n,v+1);
    });
    if(m<2||n<2||int(vertices.size())!=m*n)throw std::invalid_argument("Incomplete rectangular grid. Start u and v at zero");
    SurveyGrid grid(m,std::vector<V>(n));
    double longest=0;
    V normal{};
    for(int i=0;i<m;++i)for(int j=0;j<n;++j){
        V q=grid[i][j]=vertices.at({i,j});
        if(i)longest=std::max(longest,length(q-grid[i-1][j]));
        if(j)longest=std::max(longest,length(q-grid[i][j-1]));
        if(i&&j){
            V a=grid[i-1][j-1], b=grid[i][j-1], d=grid[i-1][j];
            if(i==1&&j==1)normal=cross(b-a,d-a);
            // Require a small patch with a consistent projection. Split
            // strongly curved regions into separate measurements.
            for(V v:{cross(b-a,d-a),cross(q-b,a-b),cross(d-q,b-q),cross(a-d,q-d)})
                if(!(length(v)>1e-8&&dot(v,normal)>1.e-4*length(v)*length(normal)))
                    throw std::invalid_argument("Folded or degenerate cell. Split the patch or correct grid order");
        }
    }
    fs::create_directories(dir);
    std::ofstream dx(dir/"survey-grid.dxf");
    dx.exceptions(std::ios::badbit|std::ios::failbit);
    dx<<std::fixed<<std::setprecision(9)
      <<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n9\n$INSUNITS\n70\n4\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n";
    auto edge=[&](V p,V q){
        dx<<"0\nLINE\n100\nAcDbEntity\n8\nINPUT_GRID\n100\nAcDbLine\n10\n"<<p.x<<"\n20\n"<<p.y<<"\n30\n"<<p.z
          <<"\n11\n"<<q.x<<"\n21\n"<<q.y<<"\n31\n"<<q.z<<"\n";
    };
    Json info={{"frame",f.report},{"u_count",m},{"v_count",n},{"max_sample_spacing_mm",longest},
               {"description","User input points in mm. Interpolation between samples is unverified."},{"fit_verified",false}};
    for(int i=0;i<m;++i)for(int j=0;j<n;++j){
        V p=grid[i][j];
        info["points"].push_back({{"u",i},{"v",j},{"point_mm",xyz(p)}});
        if(i)edge(p,grid[i-1][j]);
        if(j)edge(p,grid[i][j-1]);
    }
    dx<<"0\nENDSEC\n0\nEOF\n";dx.close();
#ifdef P2_HAS_STEP
    info["cad"]=writeSurveyCad(dir/"survey-patch.step",grid);
#endif
    writeJson(dir/"survey-patch.json",info);
    info.erase("points");
    return info;
}

Json registerStl(const fs::path& file,const fs::path& dir,const fs::path& frame) {
    static_assert(std::endian::native==std::endian::little&&sizeof(float)==4);
    auto f=frameFrom(frame);
    auto path=dir/"registered-mm.stl";
    preserveSurvey(dir,file,frame,{"registered-mm.stl","registered-mm.json","registered-mm.stl.partial"});
    std::ifstream in(file,std::ios::binary);
    if(!in)throw std::runtime_error("Cannot open "+file.string());
    in.exceptions(std::ios::badbit|std::ios::failbit);
    in.seekg(80);
    uint32_t count=0;
    in.read(reinterpret_cast<char*>(&count),4);
    if(count==0||fs::file_size(file)!=84+50ull*count)
        throw std::invalid_argument("Expected a nonempty little-endian binary triangle STL in mm");
    fs::create_directories(dir);
    auto partial=dir/"registered-mm.stl.partial";
    if(fs::exists(partial))throw std::invalid_argument("Output staging path already exists");
    V lo(1e9),hi(-1e9);
    size_t flat=0;
    double rounding=0;
    try{
        std::ofstream out(partial,std::ios::binary);
        out.exceptions(std::ios::badbit|std::ios::failbit);
        char label[80]="Registered scan | mm | input geometry preserved | no fit or topology validation";
        out.write(label,sizeof(label));out.write(reinterpret_cast<char*>(&count),4);
        for(uint32_t i=0;i<count;++i){
            std::array<float,12> fields{};
            uint16_t attrib;
            in.read(reinterpret_cast<char*>(fields.data()),48);
            in.read(reinterpret_cast<char*>(&attrib),2);
            auto point=[&](int at){
                V p=f.point({fields[at],fields[at+1],fields[at+2]});
                if(!(length(p-V{2303,0,735})<5000))throw std::invalid_argument("Invalid STL coordinates. Check units and registration");
                for(int k=0;k<3;++k){
                    fields[at+k]=float(p[k]);
                    rounding=std::max(rounding,std::abs(p[k]-fields[at+k]));
                    p[k]=fields[at+k];lo[k]=std::min(lo[k],p[k]);hi[k]=std::max(hi[k],p[k]);
                }
                return p;
            };
            V a=point(3),b=point(6),c=point(9);
            auto v=cross(b-a,c-a);
            if(length(v)>0)v=normalize(v);else ++flat;
            for(int k=0;k<3;k++)fields[k]=float(v[k]);
            out.write(reinterpret_cast<char*>(fields.data()),48);
            out.write(reinterpret_cast<char*>(&attrib),2);
        }
        out.close();fs::rename(partial,path);
    }catch(...){std::error_code ec;fs::remove(partial,ec);throw;}
    Json report={{"frame",f.report},{"triangles",count},{"degenerate_triangles",flat},
                 {"max_coordinate_rounding_mm",rounding},{"min_mm",xyz(lo)},{"max_mm",xyz(hi)},
                 {"fit_verified",false},{"topology_checked",false}};
    writeJson(dir/"registered-mm.json",report);
    return report;
}
} // namespace p2
